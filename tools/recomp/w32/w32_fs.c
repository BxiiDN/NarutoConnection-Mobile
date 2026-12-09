/*
 * Sistem file Win32 untuk kode hasil rekompilasi (host atau Android), di atas POSIX.
 *
 * Ruang nama yang dilihat game:
 *   C:\NSUNSC\...        -> akar game (folder NSConnection milik pengguna), hanya baca
 *   C:\NSUNSC\NSUNSC.exe -> GetModuleFileName
 *   path relatif         -> relatif ke direktori kerja C:\NSUNSC
 *   C:\NSCSAVE\...       -> folder tulis (save/konfigurasi), satu-satunya tempat tulis/hapus/buat direktori
 * Path lain -> ERROR_PATH_NOT_FOUND (bukan trap: game sering menguji keberadaan file). Tulis di luar C:\NSCSAVE ->
 * ERROR_ACCESS_DENIED. Pencarian nama tidak peka huruf besar/kecil per komponen, seperti NTFS.
 * Error terakhir disimpan di TEB.LastErrorValue (gs:[0x68]) thread pemanggil, seperti Windows.
 * Belum dimodelkan -> trap dengan nama fungsi: I/O asinkron sungguhan dengan completion port, file mapping tulis,
 * kelas informasi selain FileStandardInfo, berbagi/penguncian file.
 */
#include "recomp_rt.h"
#include "w32.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef W32_MT
#include <pthread.h>
static pthread_mutex_t g_fx = PTHREAD_MUTEX_INITIALIZER;
#define FS_LOCK() pthread_mutex_lock(&g_fx)
#define FS_UNLOCK() pthread_mutex_unlock(&g_fx)
#else
#define FS_LOCK() ((void)0)
#define FS_UNLOCK() ((void)0)
#endif

#define A(n) rt_arg(c, n)
#define RET(v) (c->r[0] = (uint64_t)(v))
#define RET32(v) (c->r[0] = (uint64_t)(uint32_t)(v))

#define ERROR_SUCCESS 0u
#define ERROR_FILE_NOT_FOUND 2u
#define ERROR_PATH_NOT_FOUND 3u
#define ERROR_ACCESS_DENIED 5u
#define ERROR_INVALID_HANDLE 6u
#define ERROR_NO_MORE_FILES 18u
#define ERROR_HANDLE_EOF 38u
#define ERROR_FILE_EXISTS 80u
#define ERROR_INVALID_PARAMETER 87u
#define ERROR_DIR_NOT_EMPTY 145u
#define ERROR_ALREADY_EXISTS 183u
#define INVALID_HANDLE ~0ull
#define INVALID_ATTR 0xFFFFFFFFu
#define FILE_ATTRIBUTE_READONLY 1u
#define FILE_ATTRIBUTE_DIRECTORY 0x10u
#define FILE_ATTRIBUTE_ARCHIVE 0x20u
#define FILE_ATTRIBUTE_NORMAL 0x80u

#define FS_H_BASE 0x80000ull          /* handle file: 0x80000 + 4k (tidak bentrok dengan objek sinkronisasi) */
#define FS_MAX 1024
typedef struct { int used, fd, dir, writable; char path[1024]; char pattern[256]; DIR *dp; } fh_t;
static fh_t g_fh[FS_MAX];
static char g_root[1024] = ".", g_save[1024] = "";
static const char *VROOT = "c:\\nsunsc", *VSAVE = "c:\\nscsave";

void w32_fs_config(const char *game_root, const char *save_dir) {
    snprintf(g_root, sizeof g_root, "%s", game_root);
    snprintf(g_save, sizeof g_save, "%s", save_dir ? save_dir : "");
}
static void set_err(cpu_t *c, uint32_t e) { if (c->gs_base) wr32(c, c->gs_base + 0x68, e); }
void imp_KERNEL32_GetLastError(cpu_t *c) { RET32(c->gs_base ? rd32(c, c->gs_base + 0x68) : 0); }
void imp_KERNEL32_SetLastError(cpu_t *c) { set_err(c, (uint32_t)A(0)); }
static uint32_t errno_to_win(int e) {
    switch (e) {
    case ENOENT: return ERROR_FILE_NOT_FOUND; case ENOTDIR: return ERROR_PATH_NOT_FOUND; case EACCES: case EPERM: case EROFS: return ERROR_ACCESS_DENIED;
    case EEXIST: return ERROR_ALREADY_EXISTS; case ENOTEMPTY: return ERROR_DIR_NOT_EMPTY; default: return ERROR_INVALID_PARAMETER;
    }
}

/* ---- string guest ---- */
static void rd_a(cpu_t *c, uint64_t p, char *o, size_t n) { size_t i = 0; for (; i + 1 < n; i++) { o[i] = (char)rd8(c, p + i); if (!o[i]) return; } o[i] = 0; }
/* UTF-16LE -> UTF-8 */
static void rd_w(cpu_t *c, uint64_t p, char *o, size_t n) {
    size_t k = 0;
    for (uint64_t i = 0;; i += 2) {
        uint32_t u = rd16(c, p + i);
        if (u >= 0xD800 && u < 0xDC00) { uint32_t lo = rd16(c, p + i + 2); u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); i += 2; }
        if (!u) break;
        char b[4]; int m;
        if (u < 0x80) { b[0] = (char)u; m = 1; } else if (u < 0x800) { b[0] = (char)(0xC0 | u >> 6); b[1] = (char)(0x80 | (u & 63)); m = 2; }
        else if (u < 0x10000) { b[0] = (char)(0xE0 | u >> 12); b[1] = (char)(0x80 | (u >> 6 & 63)); b[2] = (char)(0x80 | (u & 63)); m = 3; }
        else { b[0] = (char)(0xF0 | u >> 18); b[1] = (char)(0x80 | (u >> 12 & 63)); b[2] = (char)(0x80 | (u >> 6 & 63)); b[3] = (char)(0x80 | (u & 63)); m = 4; }
        if (k + (size_t)m + 1 > n) break;
        memcpy(o + k, b, (size_t)m); k += (size_t)m;
    }
    o[k] = 0;
}
/* UTF-8 -> UTF-16LE di guest; kembalikan jumlah unit (tanpa NUL) */
static uint32_t wr_w(cpu_t *c, uint64_t p, const char *s, uint32_t cap) {
    uint32_t k = 0; const unsigned char *u = (const unsigned char *)s;
    while (*u && k + 1 < cap) {
        uint32_t cp; int m;
        if (*u < 0x80) { cp = *u; m = 1; } else if ((*u >> 5) == 6) { cp = (*u & 31u) << 6 | (u[1] & 63u); m = 2; }
        else if ((*u >> 4) == 14) { cp = (*u & 15u) << 12 | (u[1] & 63u) << 6 | (u[2] & 63u); m = 3; }
        else { cp = (*u & 7u) << 18 | (u[1] & 63u) << 12 | (u[2] & 63u) << 6 | (u[3] & 63u); m = 4; }
        if (cp >= 0x10000) { if (k + 2 >= cap) break; cp -= 0x10000; wr16(c, p + 2ull * k++, (uint16_t)(0xD800 + (cp >> 10))); wr16(c, p + 2ull * k++, (uint16_t)(0xDC00 + (cp & 1023))); }
        else wr16(c, p + 2ull * k++, (uint16_t)cp);
        u += m;
    }
    if (cap) wr16(c, p + 2ull * k, 0);
    return k;
}

/* ---- pemetaan path ---- */
/* Cari komponen tanpa peka huruf: dir + "/" + name; tulis hasil ke out. 1 = ada */
static int ci_join(const char *dir, const char *name, char *out, size_t n) {
    snprintf(out, n, "%s/%s", dir, name);
    struct stat st;
    if (lstat(out, &st) == 0) return 1;
    DIR *d = opendir(dir); if (!d) return 0;
    struct dirent *e; int found = 0;
    while ((e = readdir(d))) if (strcasecmp(e->d_name, name) == 0) { snprintf(out, n, "%s/%s", dir, e->d_name); found = 1; break; }
    closedir(d);
    return found;
}
/* Windows path -> path host. kind: 0 tidak dikenal, 1 akar game (baca), 2 folder tulis. Komponen terakhir boleh
   tidak ada (untuk CREATE_*), komponen tengah harus ada. */
static int map_path(const char *win, char *out, size_t n, int *kind) {
    char p[1024]; size_t k = 0;
    for (const char *s = win; *s && k + 1 < sizeof p; s++) p[k++] = *s == '/' ? '\\' : *s;
    p[k] = 0;
    if (strncmp(p, "\\\\?\\", 4) == 0) memmove(p, p + 4, strlen(p + 4) + 1);
    const char *rest; const char *base;
    size_t lr = strlen(VROOT), ls = strlen(VSAVE);
    if (strncasecmp(p, VROOT, lr) == 0 && (p[lr] == 0 || p[lr] == '\\')) { rest = p + lr; base = g_root; *kind = 1; }
    else if (g_save[0] && strncasecmp(p, VSAVE, ls) == 0 && (p[ls] == 0 || p[ls] == '\\')) { rest = p + ls; base = g_save; *kind = 2; }
    else if (p[0] && p[1] == ':') { *kind = 0; return 0; }
    else if (p[0] == '\\') { *kind = 0; return 0; }
    else { rest = p; base = g_root; *kind = 1; }
    char cur[1024]; snprintf(cur, sizeof cur, "%s", base);
    char comp[256]; const char *s = rest;
    while (*s) {
        while (*s == '\\') s++;
        if (!*s) break;
        size_t m = 0; while (s[m] && s[m] != '\\') m++;
        if (m >= sizeof comp) return 0;
        memcpy(comp, s, m); comp[m] = 0; s += m;
        if (strcmp(comp, ".") == 0) continue;
        if (strcmp(comp, "..") == 0) { char *sl = strrchr(cur, '/'); if (sl && strlen(cur) > strlen(base)) *sl = 0; continue; }
        char nx[1024];
        int last = (*s == 0) || (s[0] == '\\' && s[1] == 0);
        if (!ci_join(cur, comp, nx, sizeof nx) && !last) return 0;   /* direktori tengah tidak ada */
        snprintf(cur, sizeof cur, "%s", nx);
    }
    snprintf(out, n, "%s", cur);
    return 1;
}

/* ---- handle ---- */
static uint64_t fh_new(void) { for (int k = 0; k < FS_MAX; k++) if (!g_fh[k].used) { memset(&g_fh[k], 0, sizeof g_fh[k]); g_fh[k].used = 1; g_fh[k].fd = -1; return FS_H_BASE + 4ull * (uint64_t)k; } return 0; }
static fh_t *fh_of(uint64_t h) { if (h < FS_H_BASE || (h - FS_H_BASE) % 4 || (h - FS_H_BASE) / 4 >= FS_MAX) return NULL; fh_t *f = &g_fh[(h - FS_H_BASE) / 4]; return f->used ? f : NULL; }
int w32_fs_is_handle(uint64_t h) { return fh_of(h) != NULL; }
int w32_fs_close(uint64_t h) {
    FS_LOCK(); fh_t *f = fh_of(h); int ok = f != NULL;
    if (f) { if (f->fd >= 0) close(f->fd); if (f->dp) closedir(f->dp); f->used = 0; }
    FS_UNLOCK(); return ok;
}

/* CreateFile(name, access, share, sa, disposition, flags, template) */
static uint64_t create_file(cpu_t *c, const char *name, uint32_t access, uint32_t disp, uint32_t flags) {
    char hp[1024]; int kind;
    if (!map_path(name, hp, sizeof hp, &kind)) { set_err(c, ERROR_PATH_NOT_FOUND); return INVALID_HANDLE; }
    int want_write = (access & (0x40000000u /* GENERIC_WRITE */ | 0x10000000u /* GENERIC_ALL */ | 2u /* FILE_WRITE_DATA */ | 4u)) != 0;
    if ((want_write || disp == 1 || disp == 2 || disp == 4 || disp == 5) && kind != 2) { set_err(c, ERROR_ACCESS_DENIED); return INVALID_HANDLE; }
    struct stat st; int exists = stat(hp, &st) == 0;
    if (exists && S_ISDIR(st.st_mode)) {
        if (!(flags & 0x02000000u /* FILE_FLAG_BACKUP_SEMANTICS */)) { set_err(c, ERROR_ACCESS_DENIED); return INVALID_HANDLE; }
        FS_LOCK(); uint64_t h = fh_new(); if (h) { fh_t *f = fh_of(h); f->dir = 1; snprintf(f->path, sizeof f->path, "%s", hp); } FS_UNLOCK();
        set_err(c, ERROR_SUCCESS); return h ? h : INVALID_HANDLE;
    }
    int of = want_write ? ((access & 0x80000000u) || (access & 1u) ? O_RDWR : O_WRONLY) : O_RDONLY;
    uint32_t err_after = ERROR_SUCCESS;
    switch (disp) {
    case 1: /* CREATE_NEW */ if (exists) { set_err(c, ERROR_FILE_EXISTS); return INVALID_HANDLE; } of |= O_CREAT | O_EXCL; break;
    case 2: /* CREATE_ALWAYS */ of |= O_CREAT | O_TRUNC; if (exists) err_after = ERROR_ALREADY_EXISTS; break;
    case 3: /* OPEN_EXISTING */ if (!exists) { set_err(c, ERROR_FILE_NOT_FOUND); return INVALID_HANDLE; } break;
    case 4: /* OPEN_ALWAYS */ of |= O_CREAT; if (exists) err_after = ERROR_ALREADY_EXISTS; break;
    case 5: /* TRUNCATE_EXISTING */ if (!exists) { set_err(c, ERROR_FILE_NOT_FOUND); return INVALID_HANDLE; } of |= O_TRUNC; break;
    default: set_err(c, ERROR_INVALID_PARAMETER); return INVALID_HANDLE;
    }
    int fd = open(hp, of | O_CLOEXEC, 0644);
    if (fd < 0) { set_err(c, errno_to_win(errno)); return INVALID_HANDLE; }
    FS_LOCK(); uint64_t h = fh_new();
    if (h) { fh_t *f = fh_of(h); f->fd = fd; f->writable = want_write; snprintf(f->path, sizeof f->path, "%s", hp); }
    FS_UNLOCK();
    if (!h) { close(fd); rt_trapf(c, "tabel handle file penuh (%d)", FS_MAX); }
    set_err(c, err_after);
    return h;
}
void imp_KERNEL32_CreateFileW(cpu_t *c) { char n[1024]; rd_w(c, A(0), n, sizeof n); RET(create_file(c, n, (uint32_t)A(1), (uint32_t)A(4), (uint32_t)A(5))); }
void imp_KERNEL32_CreateFileA(cpu_t *c) { char n[1024]; rd_a(c, A(0), n, sizeof n); RET(create_file(c, n, (uint32_t)A(1), (uint32_t)A(4), (uint32_t)A(5))); }

static fh_t *need(cpu_t *c, uint64_t h) { fh_t *f = fh_of(h); if (!f) set_err(c, ERROR_INVALID_HANDLE); return f; }
/* OVERLAPPED x64: Internal +0, InternalHigh +8, Offset +16, OffsetHigh +20, hEvent +24. I/O dikerjakan sinkron:
   offset dari OVERLAPPED dipakai, hasil ditulis ke Internal/InternalHigh, event diberi sinyal. */
void w32_mt_signal_event(cpu_t *c, uint64_t h) __attribute__((weak));
static uint64_t ov_off(cpu_t *c, uint64_t ov) { return rd32(c, ov + 16) | (uint64_t)rd32(c, ov + 20) << 32; }
static void overlapped_done(cpu_t *c, uint64_t ov, uint64_t n, uint32_t status) {
    wr64(c, ov + 0, status); wr64(c, ov + 8, n);
    uint64_t ev = rd64(c, ov + 24);
    if (ev && w32_mt_signal_event) w32_mt_signal_event(c, ev);
}
/* ReadFile(h, buf, n, &read, ov) */
void imp_KERNEL32_ReadFile(cpu_t *c) {
    fh_t *f = need(c, A(0)); uint64_t buf = A(1), ov = A(4); uint32_t n = (uint32_t)A(2); uint64_t outp = A(3);
    if (!f || f->fd < 0) { RET32(0); return; }
    ssize_t r;
    if (ov) { uint64_t off = ov_off(c, ov); r = pread(f->fd, (void *)(uintptr_t)buf, n, (off_t)off); if (r >= 0) lseek(f->fd, (off_t)(off + (uint64_t)r), SEEK_SET); }
    else r = read(f->fd, (void *)(uintptr_t)buf, n);
    if (r < 0) { set_err(c, errno_to_win(errno)); RET32(0); return; }
    if (outp) wr32(c, outp, (uint32_t)r);
    if (ov && r == 0 && n) { overlapped_done(c, ov, 0, 0xC0000011u /* STATUS_END_OF_FILE */); set_err(c, ERROR_HANDLE_EOF); RET32(0); return; }
    if (ov) overlapped_done(c, ov, (uint64_t)r, 0);   /* EOF dengan OVERLAPPED = gagal, seperti Windows */
    set_err(c, ERROR_SUCCESS); RET32(1);
}
void imp_KERNEL32_WriteFile(cpu_t *c) {
    fh_t *f = need(c, A(0)); uint64_t buf = A(1), ov = A(4); uint32_t n = (uint32_t)A(2); uint64_t outp = A(3);
    if (!f || f->fd < 0) { RET32(0); return; }
    if (!f->writable) { set_err(c, ERROR_ACCESS_DENIED); RET32(0); return; }
    ssize_t r;
    if (ov) { uint64_t off = ov_off(c, ov); r = pwrite(f->fd, (const void *)(uintptr_t)buf, n, (off_t)off); }
    else r = write(f->fd, (const void *)(uintptr_t)buf, n);
    if (r < 0) { set_err(c, errno_to_win(errno)); RET32(0); return; }
    if (outp) wr32(c, outp, (uint32_t)r);
    if (ov) overlapped_done(c, ov, (uint64_t)r, 0);
    set_err(c, ERROR_SUCCESS); RET32(1);
}
/* SetFilePointerEx(h, dist, &newpos, method) */
void imp_KERNEL32_SetFilePointerEx(cpu_t *c) {
    fh_t *f = need(c, A(0)); if (!f || f->fd < 0) { RET32(0); return; }
    uint32_t m = (uint32_t)A(3); if (m > 2) { set_err(c, ERROR_INVALID_PARAMETER); RET32(0); return; }
    off_t r = lseek(f->fd, (off_t)(int64_t)A(1), m == 0 ? SEEK_SET : m == 1 ? SEEK_CUR : SEEK_END);
    if (r < 0) { set_err(c, ERROR_INVALID_PARAMETER); RET32(0); return; }
    if (A(2)) wr64(c, A(2), (uint64_t)r);
    set_err(c, ERROR_SUCCESS); RET32(1);
}
/* SetFilePointer(h, lo, &hi, method) -> posisi rendah, INVALID_SET_FILE_POINTER saat gagal */
void imp_KERNEL32_SetFilePointer(cpu_t *c) {
    fh_t *f = need(c, A(0)); if (!f || f->fd < 0) { RET32(0xFFFFFFFFu); return; }
    int64_t d = (int32_t)A(1); uint64_t hip = A(2); if (hip) d = (int64_t)((uint64_t)rd32(c, hip) << 32 | (uint32_t)A(1));
    uint32_t m = (uint32_t)A(3);
    off_t r = lseek(f->fd, (off_t)d, m == 0 ? SEEK_SET : m == 1 ? SEEK_CUR : SEEK_END);
    if (r < 0) { set_err(c, ERROR_INVALID_PARAMETER); RET32(0xFFFFFFFFu); return; }
    if (hip) wr32(c, hip, (uint32_t)((uint64_t)r >> 32));
    set_err(c, ERROR_SUCCESS); RET32((uint32_t)r);
}
void imp_KERNEL32_GetFileSizeEx(cpu_t *c) {
    fh_t *f = need(c, A(0)); struct stat st; if (!f || f->fd < 0 || fstat(f->fd, &st)) { RET32(0); return; }
    wr64(c, A(1), (uint64_t)st.st_size); set_err(c, ERROR_SUCCESS); RET32(1);
}
void imp_KERNEL32_GetFileSize(cpu_t *c) {
    fh_t *f = need(c, A(0)); struct stat st; if (!f || f->fd < 0 || fstat(f->fd, &st)) { RET32(0xFFFFFFFFu); return; }
    if (A(1)) wr32(c, A(1), (uint32_t)((uint64_t)st.st_size >> 32));
    set_err(c, ERROR_SUCCESS); RET32((uint32_t)st.st_size);
}
void imp_KERNEL32_GetFileType(cpu_t *c) { RET32(fh_of(A(0)) ? 1u /* FILE_TYPE_DISK */ : 0u); }
void imp_KERNEL32_FlushFileBuffers(cpu_t *c) { fh_t *f = need(c, A(0)); RET32(f && f->fd >= 0 && fsync(f->fd) == 0); }
void imp_KERNEL32_SetEndOfFile(cpu_t *c) {
    fh_t *f = need(c, A(0)); if (!f || f->fd < 0 || !f->writable) { if (f) set_err(c, ERROR_ACCESS_DENIED); RET32(0); return; }
    off_t p = lseek(f->fd, 0, SEEK_CUR); RET32(ftruncate(f->fd, p) == 0);
}
/* GetFileInformationByHandleEx(h, class, buf, size): hanya FileStandardInfo (1) */
void imp_KERNEL32_GetFileInformationByHandleEx(cpu_t *c) {
    fh_t *f = need(c, A(0)); uint32_t cls = (uint32_t)A(1); uint64_t b = A(2);
    if (!f) { RET32(0); return; }
    if (cls != 1) rt_trapf(c, "GetFileInformationByHandleEx: kelas %u belum dimodelkan", cls);
    struct stat st; if (f->fd >= 0 ? fstat(f->fd, &st) : stat(f->path, &st)) { set_err(c, errno_to_win(errno)); RET32(0); return; }
    uint64_t alloc = ((uint64_t)st.st_size + 4095) & ~4095ull;
    wr64(c, b, alloc); wr64(c, b + 8, (uint64_t)st.st_size); wr32(c, b + 16, (uint32_t)st.st_nlink); wr8(c, b + 20, 0); wr8(c, b + 21, S_ISDIR(st.st_mode) ? 1 : 0);
    set_err(c, ERROR_SUCCESS); RET32(1);
}

/* ---- atribut / direktori ---- */
static uint32_t attrs_of(const struct stat *st, int kind) {
    if (S_ISDIR(st->st_mode)) return FILE_ATTRIBUTE_DIRECTORY;
    return kind == 1 ? FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE : FILE_ATTRIBUTE_ARCHIVE;
}
static uint32_t get_attrs(cpu_t *c, const char *name) {
    char hp[1024]; int kind; struct stat st;
    if (!map_path(name, hp, sizeof hp, &kind)) { set_err(c, ERROR_PATH_NOT_FOUND); return INVALID_ATTR; }
    if (stat(hp, &st)) { set_err(c, ERROR_FILE_NOT_FOUND); return INVALID_ATTR; }
    set_err(c, ERROR_SUCCESS); return attrs_of(&st, kind);
}
void imp_KERNEL32_GetFileAttributesW(cpu_t *c) { char n[1024]; rd_w(c, A(0), n, sizeof n); RET32(get_attrs(c, n)); }
void imp_KERNEL32_GetFileAttributesA(cpu_t *c) { char n[1024]; rd_a(c, A(0), n, sizeof n); RET32(get_attrs(c, n)); }
static int mutate_path(cpu_t *c, const char *name, char *hp, size_t n) {
    int kind; if (!map_path(name, hp, n, &kind)) { set_err(c, ERROR_PATH_NOT_FOUND); return 0; }
    if (kind != 2) { set_err(c, ERROR_ACCESS_DENIED); return 0; }
    return 1;
}
static uint32_t do_mkdir(cpu_t *c, const char *n) { char hp[1024]; if (!mutate_path(c, n, hp, sizeof hp)) return 0; if (mkdir(hp, 0755)) { set_err(c, errno_to_win(errno)); return 0; } set_err(c, 0); return 1; }
void imp_KERNEL32_CreateDirectoryW(cpu_t *c) { char n[1024]; rd_w(c, A(0), n, sizeof n); RET32(do_mkdir(c, n)); }
void imp_KERNEL32_CreateDirectoryA(cpu_t *c) { char n[1024]; rd_a(c, A(0), n, sizeof n); RET32(do_mkdir(c, n)); }
static uint32_t do_unlink(cpu_t *c, const char *n, int dir) { char hp[1024]; if (!mutate_path(c, n, hp, sizeof hp)) return 0; if (dir ? rmdir(hp) : unlink(hp)) { set_err(c, errno_to_win(errno)); return 0; } set_err(c, 0); return 1; }
void imp_KERNEL32_DeleteFileW(cpu_t *c) { char n[1024]; rd_w(c, A(0), n, sizeof n); RET32(do_unlink(c, n, 0)); }
void imp_KERNEL32_DeleteFileA(cpu_t *c) { char n[1024]; rd_a(c, A(0), n, sizeof n); RET32(do_unlink(c, n, 0)); }
void imp_KERNEL32_RemoveDirectoryW(cpu_t *c) { char n[1024]; rd_w(c, A(0), n, sizeof n); RET32(do_unlink(c, n, 1)); }
static uint32_t do_move(cpu_t *c, const char *a, const char *b) {
    char ha[1024], hb[1024]; if (!mutate_path(c, a, ha, sizeof ha) || !mutate_path(c, b, hb, sizeof hb)) return 0;
    struct stat st; if (stat(hb, &st) == 0) { set_err(c, ERROR_ALREADY_EXISTS); return 0; }   /* MoveFile tidak menimpa */
    if (rename(ha, hb)) { set_err(c, errno_to_win(errno)); return 0; } set_err(c, 0); return 1;
}
void imp_KERNEL32_MoveFileW(cpu_t *c) { char a[1024], b[1024]; rd_w(c, A(0), a, sizeof a); rd_w(c, A(1), b, sizeof b); RET32(do_move(c, a, b)); }
void imp_KERNEL32_MoveFileA(cpu_t *c) { char a[1024], b[1024]; rd_a(c, A(0), a, sizeof a); rd_a(c, A(1), b, sizeof b); RET32(do_move(c, a, b)); }
void imp_KERNEL32_CopyFileW(cpu_t *c) {
    char a[1024], b[1024], ha[1024], hb[1024]; int kind; rd_w(c, A(0), a, sizeof a); rd_w(c, A(1), b, sizeof b);
    if (!map_path(a, ha, sizeof ha, &kind) || !mutate_path(c, b, hb, sizeof hb)) { if (!kind) set_err(c, ERROR_PATH_NOT_FOUND); RET32(0); return; }
    int in = open(ha, O_RDONLY | O_CLOEXEC); if (in < 0) { set_err(c, errno_to_win(errno)); RET32(0); return; }
    int out = open(hb, O_WRONLY | O_CREAT | O_CLOEXEC | ((uint32_t)A(2) ? O_EXCL : O_TRUNC), 0644);
    if (out < 0) { close(in); set_err(c, errno == EEXIST ? ERROR_FILE_EXISTS : errno_to_win(errno)); RET32(0); return; }
    char buf[65536]; ssize_t r; int ok = 1;
    while ((r = read(in, buf, sizeof buf)) > 0) if (write(out, buf, (size_t)r) != r) { ok = 0; break; }
    close(in); close(out); set_err(c, ok ? 0 : ERROR_ACCESS_DENIED); RET32(ok);
}

/* ---- FindFirstFile / FindNextFile (pola wildcard * dan ? pada komponen terakhir) ---- */
static int wild(const char *p, const char *s) {
    for (; *p; p++, s++) {
        if (*p == '*') { for (; *s; s++) if (wild(p + 1, s)) return 1; return wild(p + 1, s); }
        if (!*s) return 0;
        if (*p != '?' && tolower((unsigned char)*p) != tolower((unsigned char)*s)) return 0;
    }
    return *s == 0;
}
/* WIN32_FIND_DATAW: attrs +0, ctime +4, atime +12, mtime +20, sizeHigh +28, sizeLow +32, res +36, name +44 (260 WCHAR), alt +564 */
static uint64_t ft_of(time_t t) { return (uint64_t)t * 10000000ull + 116444736000000000ull; }
static int find_fill(cpu_t *c, fh_t *f, uint64_t out, int wide) {
    struct dirent *e;
    while ((e = readdir(f->dp))) {
        if (!wild(f->pattern, e->d_name)) continue;
        char full[1100]; snprintf(full, sizeof full, "%s/%s", f->path, e->d_name);
        struct stat st; if (stat(full, &st)) continue;
        int kind = f->writable ? 2 : 1;
        wr32(c, out, attrs_of(&st, kind));
        uint64_t t = ft_of(st.st_mtime);
        wr64(c, out + 4, t); wr64(c, out + 12, t); wr64(c, out + 20, t);
        wr32(c, out + 28, (uint32_t)((uint64_t)st.st_size >> 32)); wr32(c, out + 32, (uint32_t)st.st_size);
        wr32(c, out + 36, 0); wr32(c, out + 40, 0);
        if (wide) { wr_w(c, out + 44, e->d_name, 260); wr16(c, out + 564, 0); }
        else { size_t n = strlen(e->d_name); if (n > 259) n = 259; for (size_t i = 0; i < n; i++) wr8(c, out + 44 + i, (uint8_t)e->d_name[i]); wr8(c, out + 44 + n, 0); wr8(c, out + 304, 0); }
        return 1;
    }
    return 0;
}
static uint64_t find_first(cpu_t *c, const char *name, uint64_t out, int wide) {
    char dirw[1024]; snprintf(dirw, sizeof dirw, "%s", name);
    char *sl = strrchr(dirw, '\\'); if (!sl) sl = strrchr(dirw, '/');
    char pat[256];
    if (sl) { snprintf(pat, sizeof pat, "%s", sl + 1); *sl = 0; } else { snprintf(pat, sizeof pat, "%s", dirw); dirw[0] = 0; }
    char hp[1024]; int kind;
    if (!map_path(dirw[0] ? dirw : ".", hp, sizeof hp, &kind)) { set_err(c, ERROR_PATH_NOT_FOUND); return INVALID_HANDLE; }
    DIR *d = opendir(hp); if (!d) { set_err(c, ERROR_PATH_NOT_FOUND); return INVALID_HANDLE; }
    FS_LOCK(); uint64_t h = fh_new(); FS_UNLOCK();
    fh_t *f = fh_of(h); f->dp = d; f->writable = kind == 2; snprintf(f->path, sizeof f->path, "%s", hp); snprintf(f->pattern, sizeof f->pattern, "%s", pat);
    if (!find_fill(c, f, out, wide)) { w32_fs_close(h); set_err(c, ERROR_FILE_NOT_FOUND); return INVALID_HANDLE; }
    set_err(c, ERROR_SUCCESS); return h;
}
void imp_KERNEL32_FindFirstFileW(cpu_t *c) { char n[1024]; rd_w(c, A(0), n, sizeof n); RET(find_first(c, n, A(1), 1)); }
void imp_KERNEL32_FindFirstFileA(cpu_t *c) { char n[1024]; rd_a(c, A(0), n, sizeof n); RET(find_first(c, n, A(1), 0)); }
void imp_KERNEL32_FindNextFileW(cpu_t *c) {
    fh_t *f = need(c, A(0)); if (!f || !f->dp) { RET32(0); return; }
    if (!find_fill(c, f, A(1), 1)) { set_err(c, ERROR_NO_MORE_FILES); RET32(0); return; }
    set_err(c, 0); RET32(1);
}
void imp_KERNEL32_FindClose(cpu_t *c) { RET32(w32_fs_close(A(0))); }

/* ---- modul / direktori kerja ---- */
void imp_KERNEL32_GetModuleFileNameA(cpu_t *c) {
    static const char p[] = "C:\\NSUNSC\\NSUNSC.exe"; uint64_t b = A(1); uint32_t n = (uint32_t)A(2);
    if (A(0)) rt_trapf(c, "GetModuleFileNameA(hModule=0x%llx): hanya exe utama dimodelkan", (unsigned long long)A(0));
    uint32_t L = (uint32_t)strlen(p), k = L < n ? L : (n ? n - 1 : 0);
    for (uint32_t i = 0; i < k; i++) wr8(c, b + i, (uint8_t)p[i]);
    if (n) wr8(c, b + k, 0);
    set_err(c, L < n ? 0 : 122 /* ERROR_INSUFFICIENT_BUFFER */); RET32(L < n ? L : n);
}
void imp_KERNEL32_GetCurrentDirectoryW(cpu_t *c) {
    static const char p[] = "C:\\NSUNSC"; uint32_t n = (uint32_t)A(0); uint32_t L = (uint32_t)strlen(p);
    if (n <= L) { RET32(L + 1); return; }   /* ukuran buffer yang dibutuhkan termasuk NUL */
    RET32(wr_w(c, A(1), p, n));
}
