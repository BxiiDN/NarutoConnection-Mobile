/* M7: uji sistem file Win32 atas PE sintetis milik proyek, kode hasil rekompilasi (host atau ARM64 Android).
   Harness membuat data uji deterministik lalu menghitung hasil yang diharapkan menurut semantik Windows.
   pakai: m7 m7_test.exe <akar_game_uji> <folder_save_uji> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "recomp_rt.h"
#include "w32.h"

void recomp_init(cpu_t *c);
void w32_rec_init(cpu_t *c, const w32_config_t *cfg);
uint64_t w32_rec_call_on(cpu_t *c, uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3);
void w32_mt_init(cpu_t *main_cpu, uint32_t main_tid);
void w32_mt_main_teb(uint64_t teb, uint32_t tid, uint64_t stack_lo, uint64_t stack_hi);
void w32_fs_config(const char *game_root, const char *save_dir);
void sha256(const uint8_t *data, size_t len, uint8_t out[32]);
static cpu_t C;
#define TEB 0x400000000ull

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t export_va(const char *name) {
    size_t fl; const uint8_t *f = rt_file_bytes(&fl); uint32_t pe = le32(f + 0x3c); const uint8_t *oh = f + pe + 24;
    uint32_t erva = le32(oh + 112); uint16_t nsec = (uint16_t)(f[pe + 6] | f[pe + 7] << 8), opt = (uint16_t)(f[pe + 20] | f[pe + 21] << 8);
    const uint8_t *sh = oh + opt;
    #define R2O(r) ({ uint32_t r_ = (r), o_ = 0; const uint8_t *s_ = sh; for (int i_ = 0; i_ < nsec; i_++, s_ += 40) \
        if (r_ >= le32(s_ + 12) && r_ < le32(s_ + 12) + le32(s_ + 8)) o_ = le32(s_ + 20) + (r_ - le32(s_ + 12)); o_; })
    const uint8_t *ed = f + R2O(erva);
    uint32_t n = le32(ed + 24); const uint8_t *fns = f + R2O(le32(ed + 28)), *nms = f + R2O(le32(ed + 32)), *ord = f + R2O(le32(ed + 36));
    for (uint32_t i = 0; i < n; i++)
        if (strcmp((const char *)f + R2O(le32(nms + 4 * i)), name) == 0) return rt_image_base() + le32(fns + 4u * (ord[2 * i] | ord[2 * i + 1] << 8));
    fprintf(stderr, "ekspor %s tidak ada\n", name); exit(2);
}

/* ---- data uji ---- */
#define TB 100000
static uint8_t tb[TB];
static void put(const char *path, const uint8_t *b, size_t n) { FILE *f = fopen(path, "wb"); if (!f || fwrite(b, 1, n, f) != n) { perror(path); exit(2); } fclose(f); }
static uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 0x100000001B3ull; }
static uint64_t hb(uint64_t h, const uint8_t *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) h = mix(h, b[i]); return h; }
#define FNV 0xcbf29ce484222325ull

int main(int argc, char **argv) {
    char err[160], p[1200];
    if (argc < 4 || rt_load_image(argv[1], err, sizeof err)) { fprintf(stderr, "pakai: %s m7_test.exe akar save\n", argv[0]); return 2; }
    const char *root = argv[2], *save = argv[3];
    for (int i = 0; i < TB; i++) tb[i] = (uint8_t)(i * 7 + 3);
    snprintf(p, sizeof p, "rm -rf '%s' '%s' && mkdir -p '%s/data' '%s'", root, save, root, save); if (system(p)) return 2;
    snprintf(p, sizeof p, "%s/data/test.bin", root); put(p, tb, TB);
    snprintf(p, sizeof p, "%s/data/a.cpk", root); put(p, tb, 1000);
    snprintf(p, sizeof p, "%s/data/B.CPK", root); put(p, tb + 7, 2345);
    snprintf(p, sizeof p, "%s/data/c.txt", root); put(p, (const uint8_t *)"halo dunia", 10);

    rt_cpu_init(&C); recomp_init(&C);
    if (rt_map(TEB, 0x10000, 1)) { fprintf(stderr, "rt_map TEB gagal\n"); return 2; }
    C.gs_base = TEB;
    C.r[4] = GUEST_STACK_TOP - 0x1000 - 8;   /* seperti di dalam fungsi: rsp = 8 mod 16, panggilan berikut sejajar ABI x64 */
    w32_config_t cfg = { 8, 0x1000, 0xF00, -1 };
    w32_rec_init(&C, &cfg);
    w32_mt_init(&C, cfg.thread_id);
    w32_mt_main_teb(TEB, cfg.thread_id, GUEST_STACK_TOP - GUEST_STACK_SIZE, GUEST_STACK_TOP);
    w32_fs_config(root, save);

    /* hasil yang diharapkan, menurut semantik Windows */
    uint64_t e_read = mix(mix(hb(FNV, tb, TB), TB), TB) ^ 1;
    uint64_t r = 0;
    r = mix(r, 50000); r = hb(r, tb + 50000, 4);
    r = mix(r, 49904); r = hb(r, tb + 49904, 4);
    r = mix(r, 99997); r = mix(r, 3); r = hb(r, tb + 99997, 3);
    r = mix(r, 12345); r = hb(r, tb + 12345, 4);
    uint64_t e_seek = mix(r, 0);
    uint64_t e_ov = mix(mix(mix(hb(mix(mix(mix(1, 10000), 10000), 0), tb + 90000, 10000), 0), 38 /* ERROR_HANDLE_EOF */), 0);
    r = 0;
    r = mix(mix(r, 1), 5); r = mix(mix(r, 1), 5); r = mix(mix(r, 1), 3); r = mix(mix(r, 1), 2); r = mix(mix(r, 1), 3); r = mix(mix(r, 0), 5);
    uint64_t e_denied = r;
    uint8_t sv[1000]; for (int i = 0; i < 1000; i++) sv[i] = (uint8_t)(i * 13 + 1);
    r = 0;
    r = mix(r, 1); r = mix(r, 0); r = mix(r, 183); r = mix(r, 0); r = mix(r, 3000); r = mix(mix(r, 1000), 0);
    r = mix(mix(r, 1000), 0); r = mix(r, 1000); r = hb(r, sv, 1000);
    r = mix(mix(r, 1), 80); r = mix(r, 183);
    r = mix(r, 1); r = mix(mix(r, 0), 80);
    r = mix(r, 1); r = mix(mix(r, 0xFFFFFFFFu), 2); r = mix(r, 0x20);
    r = mix(mix(r, 0), 145); r = mix(mix(r, 1), 1); r = mix(r, 1);
    uint64_t e_save = r;
    uint64_t e_find = 2 * 1000000000ull + 3345 * 100 + 2 * 10 + 1 + 1000000;
    r = 0; r = mix(r, 0x10); r = mix(r, 0x21); r = mix(mix(r, 0xFFFFFFFFu), 2); r = mix(mix(r, 10), 9);
    for (const char *s = "C:\\NSUNSC"; *s; s++) r = mix(r, (uint8_t)*s);
    r = mix(r, 1); r = mix(r, 1);
    uint64_t e_attrs = r;
    r = 0; for (int k = 0; k < 4; k++) r = mix(r, hb(FNV, tb + 25000 * k, 25000));
    uint64_t e_mt = r;

    struct { const char *n; uint64_t want; } T[] = {
        { "t_read", e_read }, { "t_seek", e_seek }, { "t_overlapped", e_ov }, { "t_denied", e_denied },
        { "t_save", e_save }, { "t_find", e_find }, { "t_attrs", e_attrs }, { "t_mtread", e_mt },
    };
    int bad = 0; char rep[4096]; size_t rl = 0;
    for (size_t k = 0; k < sizeof T / sizeof *T; k++) {
        uint64_t got = w32_rec_call_on(&C, export_va(T[k].n), 0, 0, 0, 0);
        int ok = got == T[k].want; bad += !ok;
        printf("%-14s %20llu  %s\n", T[k].n, (unsigned long long)got, ok ? "OK" : "SALAH");
        if (!ok) printf("%-14s %20llu  (diharapkan)\n", "", (unsigned long long)T[k].want);
        rl += (size_t)snprintf(rep + rl, sizeof rep - rl, "%s=%llu\n", T[k].n, (unsigned long long)got);
        fflush(stdout);
    }
    struct stat st; snprintf(p, sizeof p, "%s/new.txt", root);
    int leak = stat(p, &st) == 0;   /* akar game tidak boleh tersentuh */
    uint8_t d[32]; sha256((const uint8_t *)rep, rl, d);
    printf("akar game tidak berubah: %s\n", leak ? "TIDAK" : "ya");
    printf("HASIL %s, DIGEST ", bad || leak ? "GAGAL" : "SEMUA OK"); for (int i = 0; i < 32; i++) printf("%02x", d[i]); printf("\n");
    return bad || leak ? 1 : 0;
}
