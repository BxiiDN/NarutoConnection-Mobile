/*
 * Sistem file Win32 di atas POSIX (impor satu sumber: hasil rekompilasi DAN referensi x86 memakai kode ini).
 *
 * Ruang nama yang dilihat game:
 *   C:\NSUNSC\...        -> akar game (folder NSConnection milik pengguna), hanya baca
 *   path relatif         -> relatif ke direktori kerja C:\NSUNSC
 *   C:\NSCSAVE\...       -> folder tulis (save/konfigurasi), satu-satunya tempat tulis/hapus/buat direktori
 * Path lain -> ERROR_PATH_NOT_FOUND (game sering menguji keberadaan file). Tulis di luar C:\NSCSAVE ->
 * ERROR_ACCESS_DENIED. Nama dicocokkan per komponen tanpa peka huruf, seperti NTFS.
 * Belum dimodelkan -> trap: kelas informasi selain FileStandardInfo, berbagi/penguncian file, mapping tulis.
 */
#include "api.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pthread.h>
static pthread_mutex_t g_fx = PTHREAD_MUTEX_INITIALIZER;
#define FS_LOCK() pthread_mutex_lock(&g_fx)
#define FS_UNLOCK() pthread_mutex_unlock(&g_fx)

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

#define FS_H_BASE 0x80000ull          /* handle file: 0x80000 + 4k (tidak bentrok dengan objek sinkronisasi) */
#define FS_MAX 1024
enum { FH_FILE = 1, FH_DIR, FH_FIND, FH_MAP };
typedef struct { int used, kind, fd, writable; char path[1024]; char pattern[256]; DIR *dp; u64 map_size; } fh_t;
static fh_t g_fh[FS_MAX];
static char g_root[1024] = ".", g_save[1024] = "";
static const char *VROOT = "c:\\nsunsc", *VSAVE = "c:\\nscsave";

void w32_fs_config(const char *game_root, const char *save_dir) {
    snprintf(g_root, sizeof g_root, "%s", game_root);
    snprintf(g_save, sizeof g_save, "%s", save_dir ? save_dir : "");
}
#define set_err w32_set_last_error
static u32 errno_to_win(int e) {
    switch (e) {
    case ENOENT: return ERROR_FILE_NOT_FOUND; case ENOTDIR: return ERROR_PATH_NOT_FOUND; case EACCES: case EPERM: case EROFS: return ERROR_ACCESS_DENIED;
    case EEXIST: return ERROR_ALREADY_EXISTS; case ENOTEMPTY: return ERROR_DIR_NOT_EMPTY; default: return ERROR_INVALID_PARAMETER;
    }
}

/* ---- pemetaan path ---- */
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
/* Windows path (UTF-8) -> path host. kind: 0 tidak dikenal, 1 akar game (baca), 2 folder tulis. Komponen terakhir
   boleh tidak ada (untuk CREATE_*), komponen tengah harus ada. */
int w32_map_path(const char *win, char *out, size_t n, int *kind) {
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
        if (!ci_join(cur, comp, nx, sizeof nx) && !last) return 0;
        snprintf(cur, sizeof cur, "%s", nx);
    }
    snprintf(out, n, "%s", cur);
    return 1;
}

/* ---- handle ---- */
static u64 fh_new(int kind) {
    for (int k = 0; k < FS_MAX; k++) if (!g_fh[k].used) { memset(&g_fh[k], 0, sizeof g_fh[k]); g_fh[k].used = 1; g_fh[k].kind = kind; g_fh[k].fd = -1; return FS_H_BASE + 4ull * (u64)k; }
    return 0;
}
static fh_t *fh_of(u64 h) { if (h < FS_H_BASE || (h - FS_H_BASE) % 4 || (h - FS_H_BASE) / 4 >= FS_MAX) return NULL; fh_t *f = &g_fh[(h - FS_H_BASE) / 4]; return f->used ? f : NULL; }
int w32_fs_is_handle(uint64_t h) { return fh_of(h) != NULL; }
int w32_fs_close(uint64_t h) {
    FS_LOCK(); fh_t *f = fh_of(h); int ok = f != NULL;
    if (f) { if (f->fd >= 0) close(f->fd); if (f->dp) closedir(f->dp); f->used = 0; }
    FS_UNLOCK(); return ok;
}
static fh_t *need(u64 h) { fh_t *f = fh_of(h); if (!f) set_err(ERROR_INVALID_HANDLE); return f; }

static u64 create_file(const char *name, u32 access, u32 disp, u32 flags) {
    char hp[1024]; int kind;
    if (!w32_map_path(name, hp, sizeof hp, &kind)) { set_err(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE; }
    int want_write = (access & (0x40000000u | 0x10000000u | 2u | 4u)) != 0;
    if ((want_write || disp == 1 || disp == 2 || disp == 4 || disp == 5) && kind != 2) { set_err(ERROR_ACCESS_DENIED); return INVALID_HANDLE; }
    struct stat st; int exists = stat(hp, &st) == 0;
    if (exists && S_ISDIR(st.st_mode)) {
        if (!(flags & 0x02000000u /* FILE_FLAG_BACKUP_SEMANTICS */)) { set_err(ERROR_ACCESS_DENIED); return INVALID_HANDLE; }
        FS_LOCK(); u64 h = fh_new(FH_DIR); if (h) snprintf(fh_of(h)->path, sizeof g_fh[0].path, "%s", hp); FS_UNLOCK();
        set_err(0); return h ? h : INVALID_HANDLE;
    }
    int of = want_write ? ((access & 0x80000000u) || (access & 1u) ? O_RDWR : O_WRONLY) : O_RDONLY;
    u32 err_after = 0;
    switch (disp) {
    case 1: if (exists) { set_err(ERROR_FILE_EXISTS); return INVALID_HANDLE; } of |= O_CREAT | O_EXCL; break;
    case 2: of |= O_CREAT | O_TRUNC; if (exists) err_after = ERROR_ALREADY_EXISTS; break;
    case 3: if (!exists) { set_err(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE; } break;
    case 4: of |= O_CREAT; if (exists) err_after = ERROR_ALREADY_EXISTS; break;
    case 5: if (!exists) { set_err(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE; } of |= O_TRUNC; break;
    default: set_err(ERROR_INVALID_PARAMETER); return INVALID_HANDLE;
    }
    int fd = open(hp, of | O_CLOEXEC, 0644);
    if (fd < 0) { set_err(errno_to_win(errno)); return INVALID_HANDLE; }
    FS_LOCK(); u64 h = fh_new(FH_FILE);
    if (h) { fh_t *f = fh_of(h); f->fd = fd; f->writable = want_write; snprintf(f->path, sizeof f->path, "%s", hp); }
    FS_UNLOCK();
    if (!h) { close(fd); w32_api_fatal("tabel handle file penuh (%d)", FS_MAX); }
    set_err(err_after);
    return h;
}
/*@ KERNEL32 CreateFileW */
API u64 f_CreateFileW(const u16 *name, u32 access, u32 share, void *sa, u32 disp, u32 flags, u64 tmpl) {
    (void)share; (void)sa; (void)tmpl; char n[1024]; w16_to_utf8(name, n, sizeof n); return create_file(n, access, disp, flags);
}
/*@ KERNEL32 CreateFileA */
API u64 f_CreateFileA(const char *name, u32 access, u32 share, void *sa, u32 disp, u32 flags, u64 tmpl) {
    (void)share; (void)sa; (void)tmpl; return create_file(name, access, disp, flags);
}

/* OVERLAPPED x64: Internal +0, InternalHigh +8, Offset +16, OffsetHigh +20, hEvent +24. I/O dikerjakan sinkron. */
typedef struct { u64 internal, internal_high; u32 off, off_hi; u64 ev; } OVL;
void w32_mt_signal_event_h(uint64_t h) __attribute__((weak));
static void ov_done(OVL *ov, u64 n, u32 status) {
    ov->internal = status; ov->internal_high = n;
    if (ov->ev) { if (w32_mt_signal_event_h) w32_mt_signal_event_h(ov->ev); else w32_SetEvent(ov->ev); }
}
/*@ KERNEL32 ReadFile */
API i32 f_ReadFile(u64 h, void *buf, u32 n, u32 *outp, OVL *ov) {
    fh_t *f = need(h); if (!f || f->fd < 0) return 0;
    ssize_t r;
    if (ov) { u64 off = ov->off | (u64)ov->off_hi << 32; r = pread(f->fd, buf, n, (off_t)off); if (r >= 0) lseek(f->fd, (off_t)(off + (u64)r), SEEK_SET); }
    else r = read(f->fd, buf, n);
    if (r < 0) { set_err(errno_to_win(errno)); return 0; }
    if (outp) *outp = (u32)r;
    if (ov && r == 0 && n) { ov_done(ov, 0, 0xC0000011u); set_err(ERROR_HANDLE_EOF); return 0; }
    if (ov) ov_done(ov, (u64)r, 0);
    set_err(0); return 1;
}
/*@ KERNEL32 WriteFile */
API i32 f_WriteFile(u64 h, const void *buf, u32 n, u32 *outp, OVL *ov) {
    fh_t *f = need(h); if (!f || f->fd < 0) return 0;
    if (!f->writable) { set_err(ERROR_ACCESS_DENIED); return 0; }
    ssize_t r = ov ? pwrite(f->fd, buf, n, (off_t)(ov->off | (u64)ov->off_hi << 32)) : write(f->fd, buf, n);
    if (r < 0) { set_err(errno_to_win(errno)); return 0; }
    if (outp) *outp = (u32)r;
    if (ov) ov_done(ov, (u64)r, 0);
    set_err(0); return 1;
}
/*@ KERNEL32 SetFilePointerEx */
API i32 f_SetFilePointerEx(u64 h, i64 dist, i64 *np, u32 m) {
    fh_t *f = need(h); if (!f || f->fd < 0) return 0;
    if (m > 2) { set_err(ERROR_INVALID_PARAMETER); return 0; }
    off_t r = lseek(f->fd, (off_t)dist, m == 0 ? SEEK_SET : m == 1 ? SEEK_CUR : SEEK_END);
    if (r < 0) { set_err(ERROR_INVALID_PARAMETER); return 0; }
    if (np) *np = (i64)r;
    set_err(0); return 1;
}
/*@ KERNEL32 SetFilePointer */
API u32 f_SetFilePointer(u64 h, i32 lo, i32 *hip, u32 m) {
    fh_t *f = need(h); if (!f || f->fd < 0) return 0xFFFFFFFFu;
    i64 d = hip ? (i64)((u64)(u32)*hip << 32 | (u32)lo) : lo;
    off_t r = lseek(f->fd, (off_t)d, m == 0 ? SEEK_SET : m == 1 ? SEEK_CUR : SEEK_END);
    if (r < 0) { set_err(ERROR_INVALID_PARAMETER); return 0xFFFFFFFFu; }
    if (hip) *hip = (i32)((u64)r >> 32);
    set_err(0); return (u32)r;
}
/*@ KERNEL32 GetFileSizeEx */
API i32 f_GetFileSizeEx(u64 h, i64 *sz) {
    fh_t *f = need(h); struct stat st; if (!f || f->fd < 0 || fstat(f->fd, &st)) return 0;
    *sz = (i64)st.st_size; set_err(0); return 1;
}
/*@ KERNEL32 GetFileSize */
API u32 f_GetFileSize(u64 h, u32 *hi) {
    fh_t *f = need(h); struct stat st; if (!f || f->fd < 0 || fstat(f->fd, &st)) return 0xFFFFFFFFu;
    if (hi) *hi = (u32)((u64)st.st_size >> 32);
    set_err(0); return (u32)st.st_size;
}
/*@ KERNEL32 GetFileType */
API u32 f_GetFileType(u64 h) { return fh_of(h) ? 1u : (h == 0x10 || h == 0x14 || h == 0x18) ? 2u /* FILE_TYPE_CHAR */ : 0u; }
/*@ KERNEL32 FlushFileBuffers */
API i32 f_FlushFileBuffers(u64 h) { fh_t *f = need(h); return f && f->fd >= 0 && fsync(f->fd) == 0; }
/*@ KERNEL32 SetEndOfFile */
API i32 f_SetEndOfFile(u64 h) {
    fh_t *f = need(h); if (!f || f->fd < 0 || !f->writable) { if (f) set_err(ERROR_ACCESS_DENIED); return 0; }
    return ftruncate(f->fd, lseek(f->fd, 0, SEEK_CUR)) == 0;
}
/*@ KERNEL32 GetFileInformationByHandleEx */
API i32 f_GetFileInformationByHandleEx(u64 h, u32 cls, u8 *b, u32 size) {
    fh_t *f = need(h); if (!f) return 0;
    if (cls != 1) w32_api_fatal("GetFileInformationByHandleEx: kelas %u belum dimodelkan", cls);
    if (size < 24) { set_err(24 /* ERROR_BAD_LENGTH */); return 0; }
    struct stat st; if (f->fd >= 0 ? fstat(f->fd, &st) : stat(f->path, &st)) { set_err(errno_to_win(errno)); return 0; }
    u64 v[2] = { ((u64)st.st_size + 4095) & ~4095ull, (u64)st.st_size }; u32 links = (u32)st.st_nlink;
    memcpy(b, v, 16); memcpy(b + 16, &links, 4); b[20] = 0; b[21] = S_ISDIR(st.st_mode) ? 1 : 0;
    set_err(0); return 1;
}

/* ---- atribut / direktori ---- */
static u32 attrs_of(const struct stat *st, int kind) {
    if (S_ISDIR(st->st_mode)) return FILE_ATTRIBUTE_DIRECTORY;
    return kind == 1 ? FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE : FILE_ATTRIBUTE_ARCHIVE;
}
static u32 get_attrs(const char *name) {
    char hp[1024]; int kind; struct stat st;
    if (!w32_map_path(name, hp, sizeof hp, &kind)) { set_err(ERROR_PATH_NOT_FOUND); return INVALID_ATTR; }
    if (stat(hp, &st)) { set_err(ERROR_FILE_NOT_FOUND); return INVALID_ATTR; }
    set_err(0); return attrs_of(&st, kind);
}
/*@ KERNEL32 GetFileAttributesW */
API u32 f_GetFileAttributesW(const u16 *n) { char b[1024]; w16_to_utf8(n, b, sizeof b); return get_attrs(b); }
/*@ KERNEL32 GetFileAttributesA */
API u32 f_GetFileAttributesA(const char *n) { return get_attrs(n); }
static int mutate_path(const char *name, char *hp, size_t n) {
    int kind; if (!w32_map_path(name, hp, n, &kind)) { set_err(ERROR_PATH_NOT_FOUND); return 0; }
    if (kind != 2) { set_err(ERROR_ACCESS_DENIED); return 0; }
    return 1;
}
static i32 do_mkdir(const char *n) { char hp[1024]; if (!mutate_path(n, hp, sizeof hp)) return 0; if (mkdir(hp, 0755)) { set_err(errno_to_win(errno)); return 0; } set_err(0); return 1; }
/*@ KERNEL32 CreateDirectoryW */
API i32 f_CreateDirectoryW(const u16 *n, void *sa) { (void)sa; char b[1024]; w16_to_utf8(n, b, sizeof b); return do_mkdir(b); }
/*@ KERNEL32 CreateDirectoryA */
API i32 f_CreateDirectoryA(const char *n, void *sa) { (void)sa; return do_mkdir(n); }
static i32 do_unlink(const char *n, int dir) { char hp[1024]; if (!mutate_path(n, hp, sizeof hp)) return 0; if (dir ? rmdir(hp) : unlink(hp)) { set_err(errno_to_win(errno)); return 0; } set_err(0); return 1; }
/*@ KERNEL32 DeleteFileW */
API i32 f_DeleteFileW(const u16 *n) { char b[1024]; w16_to_utf8(n, b, sizeof b); return do_unlink(b, 0); }
/*@ KERNEL32 DeleteFileA */
API i32 f_DeleteFileA(const char *n) { return do_unlink(n, 0); }
/*@ KERNEL32 RemoveDirectoryW */
API i32 f_RemoveDirectoryW(const u16 *n) { char b[1024]; w16_to_utf8(n, b, sizeof b); return do_unlink(b, 1); }
static i32 do_move(const char *a, const char *b) {
    char ha[1024], hb[1024]; if (!mutate_path(a, ha, sizeof ha) || !mutate_path(b, hb, sizeof hb)) return 0;
    struct stat st; if (stat(hb, &st) == 0) { set_err(ERROR_ALREADY_EXISTS); return 0; }
    if (rename(ha, hb)) { set_err(errno_to_win(errno)); return 0; } set_err(0); return 1;
}
/*@ KERNEL32 MoveFileW */
API i32 f_MoveFileW(const u16 *a, const u16 *b) { char x[1024], y[1024]; w16_to_utf8(a, x, sizeof x); w16_to_utf8(b, y, sizeof y); return do_move(x, y); }
/*@ KERNEL32 MoveFileA */
API i32 f_MoveFileA(const char *a, const char *b) { return do_move(a, b); }
/*@ KERNEL32 CopyFileW */
API i32 f_CopyFileW(const u16 *a, const u16 *b, i32 fail_if_exists) {
    char x[1024], y[1024], ha[1024], hb[1024]; int kind = 0; w16_to_utf8(a, x, sizeof x); w16_to_utf8(b, y, sizeof y);
    if (!w32_map_path(x, ha, sizeof ha, &kind)) { set_err(ERROR_PATH_NOT_FOUND); return 0; }
    if (!mutate_path(y, hb, sizeof hb)) return 0;
    int in = open(ha, O_RDONLY | O_CLOEXEC); if (in < 0) { set_err(errno_to_win(errno)); return 0; }
    int out = open(hb, O_WRONLY | O_CREAT | O_CLOEXEC | (fail_if_exists ? O_EXCL : O_TRUNC), 0644);
    if (out < 0) { close(in); set_err(errno == EEXIST ? ERROR_FILE_EXISTS : errno_to_win(errno)); return 0; }
    char buf[65536]; ssize_t r; int ok = 1;
    while ((r = read(in, buf, sizeof buf)) > 0) if (write(out, buf, (size_t)r) != r) { ok = 0; break; }
    close(in); close(out); set_err(ok ? 0 : ERROR_ACCESS_DENIED); return ok;
}

/* ---- FindFirstFile / FindNextFile ---- */
static int wild(const char *p, const char *s) {
    for (; *p; p++, s++) {
        if (*p == '*') { for (; *s; s++) if (wild(p + 1, s)) return 1; return wild(p + 1, s); }
        if (!*s) return 0;
        if (*p != '?' && tolower((unsigned char)*p) != tolower((unsigned char)*s)) return 0;
    }
    return *s == 0;
}
/* WIN32_FIND_DATA: attrs +0, ctime +4, atime +12, mtime +20, sizeHigh +28, sizeLow +32, res +36/+40, name +44 */
static int find_fill(fh_t *f, u8 *out, int wide) {
    struct dirent *e;
    while ((e = readdir(f->dp))) {
        if (!wild(f->pattern, e->d_name)) continue;
        char full[1300]; snprintf(full, sizeof full, "%s/%s", f->path, e->d_name);
        struct stat st; if (stat(full, &st)) continue;
        u32 a = attrs_of(&st, f->writable ? 2 : 1); u64 t = (u64)st.st_mtime * 10000000ull + 116444736000000000ull;
        u32 hi = (u32)((u64)st.st_size >> 32), lo = (u32)st.st_size, z = 0;
        memcpy(out, &a, 4); memcpy(out + 4, &t, 8); memcpy(out + 12, &t, 8); memcpy(out + 20, &t, 8);
        memcpy(out + 28, &hi, 4); memcpy(out + 32, &lo, 4); memcpy(out + 36, &z, 4); memcpy(out + 40, &z, 4);
        if (wide) { utf8_to_w16(e->d_name, (u16 *)(out + 44), 260); memset(out + 564, 0, 2); }
        else { size_t n = strlen(e->d_name); if (n > 259) n = 259; memcpy(out + 44, e->d_name, n); out[44 + n] = 0; out[304] = 0; }
        return 1;
    }
    return 0;
}
static u64 find_first(const char *name, u8 *out, int wide) {
    char dirw[1024]; snprintf(dirw, sizeof dirw, "%s", name);
    char *sl = strrchr(dirw, '\\'); if (!sl) sl = strrchr(dirw, '/');
    char pat[256];
    if (sl) { snprintf(pat, sizeof pat, "%s", sl + 1); *sl = 0; } else { snprintf(pat, sizeof pat, "%s", dirw); dirw[0] = 0; }
    char hp[1024]; int kind;
    if (!w32_map_path(dirw[0] ? dirw : ".", hp, sizeof hp, &kind)) { set_err(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE; }
    DIR *d = opendir(hp); if (!d) { set_err(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE; }
    FS_LOCK(); u64 h = fh_new(FH_FIND); FS_UNLOCK();
    fh_t *f = fh_of(h); f->dp = d; f->writable = kind == 2; snprintf(f->path, sizeof f->path, "%s", hp); snprintf(f->pattern, sizeof f->pattern, "%s", pat);
    if (!find_fill(f, out, wide)) { w32_fs_close(h); set_err(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE; }
    set_err(0); return h;
}
/*@ KERNEL32 FindFirstFileW */
API u64 f_FindFirstFileW(const u16 *n, u8 *out) { char b[1024]; w16_to_utf8(n, b, sizeof b); return find_first(b, out, 1); }
/*@ KERNEL32 FindFirstFileA */
API u64 f_FindFirstFileA(const char *n, u8 *out) { return find_first(n, out, 0); }
/*@ KERNEL32 FindNextFileW */
API i32 f_FindNextFileW(u64 h, u8 *out) {
    fh_t *f = need(h); if (!f || !f->dp) return 0;
    if (!find_fill(f, out, 1)) { set_err(ERROR_NO_MORE_FILES); return 0; }
    set_err(0); return 1;
}
/*@ KERNEL32 FindClose */
API i32 f_FindClose(u64 h) { return w32_fs_close(h); }

/*@ KERNEL32 GetModuleFileNameA */
API u32 f_GetModuleFileNameA(u64 mod, char *b, u32 n) {
    static const char p[] = "C:\\NSUNSC\\NSUNSC.exe";
    if (mod && mod != 0x140000000ull) w32_api_fatal("GetModuleFileNameA(hModule=0x%llx): hanya exe utama dimodelkan", (unsigned long long)mod);
    u32 L = (u32)strlen(p), k = L < n ? L : (n ? n - 1 : 0);
    memcpy(b, p, k); if (n) b[k] = 0;
    set_err(L < n ? 0 : 122); return L < n ? L : n;
}

/* ---- file mapping (hanya baca): CreateFileMappingA + MapViewOfFile memetakan file langsung (mmap) ---- */
static struct { void *p; u64 n; } g_views[256];
/*@ KERNEL32 CreateFileMappingA */
API u64 f_CreateFileMappingA(u64 hfile, void *sa, u32 prot, u32 hi, u32 lo, const char *name) {
    (void)sa;
    if (name) w32_api_fatal("CreateFileMappingA: mapping bernama belum dimodelkan");
    if (prot != 2 /* PAGE_READONLY */) w32_api_fatal("CreateFileMappingA: proteksi 0x%x belum dimodelkan (hanya PAGE_READONLY)", prot);
    fh_t *f = need(hfile); if (!f || f->fd < 0) return 0;
    struct stat st; fstat(f->fd, &st);
    u64 size = (u64)hi << 32 | lo; if (!size) size = (u64)st.st_size;
    if (!size) { set_err(1006 /* ERROR_FILE_INVALID */); return 0; }
    FS_LOCK(); u64 h = fh_new(FH_MAP); fh_t *m = fh_of(h); m->fd = dup(f->fd); m->map_size = size; FS_UNLOCK();
    set_err(0); return h;
}
/*@ KERNEL32 MapViewOfFile */
API void *f_MapViewOfFile(u64 hmap, u32 access, u32 hi, u32 lo, u64 n) {
    fh_t *m = need(hmap); if (!m || m->kind != FH_MAP) return NULL;
    if (access & ~4u /* FILE_MAP_READ */) w32_api_fatal("MapViewOfFile: akses 0x%x belum dimodelkan", access);
    u64 off = (u64)hi << 32 | lo; if (off & 0xFFFF) { set_err(1132 /* ERROR_MAPPED_ALIGNMENT */); return NULL; }
    if (!n) n = m->map_size - off;
    void *p = mmap(NULL, n, PROT_READ, MAP_PRIVATE, m->fd, (off_t)off);
    if (p == MAP_FAILED) { set_err(8); return NULL; }
    FS_LOCK(); int k = 0; while (k < 256 && g_views[k].p) k++; if (k < 256) { g_views[k].p = p; g_views[k].n = n; } FS_UNLOCK();
    if (k == 256) w32_api_fatal("MapViewOfFile: lebih dari 256 view aktif");
    set_err(0); return p;
}
/* UnmapViewOfFile tidak membawa ukuran: ukuran dicatat saat MapViewOfFile. */
/*@ KERNEL32 UnmapViewOfFile */
API i32 f_UnmapViewOfFile(void *p) {
    FS_LOCK(); int k = 0; while (k < 256 && g_views[k].p != p) k++; u64 n = k < 256 ? g_views[k].n : 0; if (k < 256) g_views[k].p = NULL; FS_UNLOCK();
    if (!n) { set_err(487 /* ERROR_INVALID_ADDRESS */); return 0; }
    munmap(p, n); return 1;
}

/* ---- INI (GetPrivateProfile*): ANSI (CP1252 via UTF-8 sederhana) atau UTF-16LE dengan BOM ---- */
static char *ini_load(const char *winpath, size_t *len, int *wide, char *hp, int *kind) {
    if (!w32_map_path(winpath, hp, 1024, kind)) return NULL;
    FILE *f = fopen(hp, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *raw = malloc((size_t)n + 2); size_t r = fread(raw, 1, (size_t)n, f); fclose(f); raw[r] = raw[r + 1] = 0;
    *wide = r >= 2 && (u8)raw[0] == 0xFF && (u8)raw[1] == 0xFE;
    if (*wide) { char *u = malloc(r * 2 + 4); w16_to_utf8((const u16 *)(raw + 2), u, r * 2 + 4); free(raw); raw = u; r = strlen(u); }
    *len = r; return raw;
}
static void trim(char **a, char **b) { while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++; while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--; }
/* nilai untuk [sec] key; 1 = ditemukan */
static int ini_get(const char *t, const char *sec, const char *key, char *out, size_t n) {
    int in = 0;
    for (const char *l = t; *l;) {
        const char *e = strchr(l, '\n'); if (!e) e = l + strlen(l);
        char *a = (char *)l, *b = (char *)e; trim(&a, &b);
        if (a < b && *a == '[') { char *c = memchr(a, ']', (size_t)(b - a)); in = c && (size_t)(c - a - 1) == strlen(sec) && strncasecmp(a + 1, sec, strlen(sec)) == 0; }
        else if (in && a < b && *a != ';') {
            char *eq = memchr(a, '=', (size_t)(b - a));
            if (eq) { char *ka = a, *kb = eq; trim(&ka, &kb); if ((size_t)(kb - ka) == strlen(key) && strncasecmp(ka, key, strlen(key)) == 0) {
                char *va = eq + 1, *vb = b; trim(&va, &vb);
                if (vb - va >= 2 && ((*va == '"' && vb[-1] == '"') || (*va == '\'' && vb[-1] == '\''))) { va++; vb--; }
                size_t m = (size_t)(vb - va); if (m >= n) m = n - 1; memcpy(out, va, m); out[m] = 0; return 1; } }
        }
        l = *e ? e + 1 : e;
    }
    return 0;
}
/*@ KERNEL32 GetPrivateProfileIntW */
API u32 f_GetPrivateProfileIntW(const u16 *sec, const u16 *key, i32 def, const u16 *file) {
    char s[256], k[256], fp[1024], hp[1024], v[256]; int wide, kind; size_t len;
    w16_to_utf8(sec, s, sizeof s); w16_to_utf8(key, k, sizeof k); w16_to_utf8(file, fp, sizeof fp);
    char *t = ini_load(fp, &len, &wide, hp, &kind);
    u32 r = (u32)def;
    if (t && ini_get(t, s, k, v, sizeof v)) {
        /* Windows: angka desimal awal (tanda minus diterima), atau 0x heksadesimal; teks non-angka -> 0 */
        const char *p = v; int neg = 0; if (*p == '-') { neg = 1; p++; }
        u32 x = 0;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) for (p += 2; isxdigit((unsigned char)*p); p++) x = x * 16 + (u32)(isdigit((unsigned char)*p) ? *p - '0' : (tolower((unsigned char)*p) - 'a' + 10));
        else for (; isdigit((unsigned char)*p); p++) x = x * 10 + (u32)(*p - '0');
        r = neg ? (u32)-(i32)x : x;
    }
    free(t);
    return r;
}
/*@ KERNEL32 GetPrivateProfileStringW */
API u32 f_GetPrivateProfileStringW(const u16 *sec, const u16 *key, const u16 *def, u16 *out, u32 n, const u16 *file) {
    if (!sec || !key) w32_api_fatal("GetPrivateProfileStringW: enumerasi section/key (NULL) belum dimodelkan");
    if (!n) return 0;
    char s[256], k[256], fp[1024], hp[1024], v[1024]; int wide, kind; size_t len;
    w16_to_utf8(sec, s, sizeof s); w16_to_utf8(key, k, sizeof k); w16_to_utf8(file, fp, sizeof fp);
    char *t = ini_load(fp, &len, &wide, hp, &kind);
    int found = t && ini_get(t, s, k, v, sizeof v);
    free(t);
    if (!found) {
        if (!def) { out[0] = 0; return 0; }
        char d[1024]; w16_to_utf8(def, d, sizeof d);
        size_t L = strlen(d); while (L && d[L - 1] == ' ') d[--L] = 0;   /* Windows memangkas spasi akhir default */
        snprintf(v, sizeof v, "%s", d);
    }
    u16 w[1024]; size_t m = utf8_to_w16(v, w, 1024);
    if (m >= n) { memcpy(out, w, 2 * (n - 1)); out[n - 1] = 0; set_err(234 /* ERROR_MORE_DATA */); return n - 1; }
    memcpy(out, w, 2 * (m + 1)); set_err(found ? 0 : ERROR_FILE_NOT_FOUND);
    return (u32)m;
}
/*@ KERNEL32 WritePrivateProfileStringW */
API i32 f_WritePrivateProfileStringW(const u16 *sec, const u16 *key, const u16 *val, const u16 *file) {
    char s[256], k[256], fp[1024], hp[1024], v[1024]; int wide = 0, kind = 0; size_t len = 0;
    if (!sec) { set_err(ERROR_INVALID_PARAMETER); return 0; }
    if (!key || !val) w32_api_fatal("WritePrivateProfileStringW: hapus section/key belum dimodelkan");
    w16_to_utf8(sec, s, sizeof s); w16_to_utf8(key, k, sizeof k); w16_to_utf8(val, v, sizeof v); w16_to_utf8(file, fp, sizeof fp);
    char *t = ini_load(fp, &len, &wide, hp, &kind);
    if (!t) { if (!w32_map_path(fp, hp, sizeof hp, &kind)) { set_err(ERROR_PATH_NOT_FOUND); return 0; } t = calloc(1, 1); len = 0; }
    if (kind != 2) { free(t); set_err(ERROR_ACCESS_DENIED); return 0; }
    /* bangun ulang: ganti baris key di section, atau sisipkan di akhir section, atau tambah section baru */
    size_t cap = len + strlen(s) + strlen(k) + strlen(v) + 64; char *o = malloc(cap); size_t ol = 0;
    int in = 0, done = 0, seen = 0;
    for (const char *l = t; *l;) {
        const char *e = strchr(l, '\n'); const char *nx = e ? e + 1 : l + strlen(l); if (!e) e = nx;
        char *a = (char *)l, *b = (char *)e; trim(&a, &b);
        if (a < b && *a == '[') {
            if (in && !done) { ol += (size_t)sprintf(o + ol, "%s=%s\r\n", k, v); done = 1; }
            char *c = memchr(a, ']', (size_t)(b - a)); in = c && (size_t)(c - a - 1) == strlen(s) && strncasecmp(a + 1, s, strlen(s)) == 0; seen |= in;
        } else if (in && !done && a < b) {
            char *eq = memchr(a, '=', (size_t)(b - a));
            if (eq) { char *ka = a, *kb = eq; trim(&ka, &kb); if ((size_t)(kb - ka) == strlen(k) && strncasecmp(ka, k, strlen(k)) == 0) {
                ol += (size_t)sprintf(o + ol, "%s=%s\r\n", k, v); done = 1; l = nx; continue; } }
        }
        memcpy(o + ol, l, (size_t)(nx - l)); ol += (size_t)(nx - l);
        l = nx;
    }
    if (!done) { if (!seen) ol += (size_t)sprintf(o + ol, "%s[%s]\r\n", ol && o[ol - 1] != '\n' ? "\r\n" : "", s); else if (ol && o[ol - 1] != '\n') ol += (size_t)sprintf(o + ol, "\r\n");
                 ol += (size_t)sprintf(o + ol, "%s=%s\r\n", k, v); }
    free(t);
    FILE *f = fopen(hp, "wb"); int ok = 0;
    if (f) {
        if (wide) { u16 *w = malloc(2 * (ol + 2)); size_t m = utf8_to_w16(o, w, ol + 2); fwrite("\xFF\xFE", 1, 2, f); ok = fwrite(w, 2, m, f) == m; free(w); }
        else ok = fwrite(o, 1, ol, f) == ol;
        fclose(f);
    }
    free(o);
    set_err(ok ? 0 : ERROR_ACCESS_DENIED); return ok;
}
