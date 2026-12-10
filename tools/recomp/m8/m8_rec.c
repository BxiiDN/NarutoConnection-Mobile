/* M8: uji kesesuaian Win32/UCRT, kode hasil rekompilasi (host atau ARM64 Android).
   Keluaran dibandingkan dengan PE yang sama dijalankan di Windows asli (m8/compare.py).
   pakai: m8 m8_test.exe > hasil.txt */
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

int main(int argc, char **argv) {
    char err[160], p[1200];
    if (argc < 2 || rt_load_image(argv[1], err, sizeof err)) { fprintf(stderr, "pakai: %s m8_test.exe\n", argv[0]); return 2; }
    rt_cpu_init(&C); recomp_init(&C);
    if (rt_map(TEB, 0x10000, 1)) { fprintf(stderr, "rt_map TEB gagal\n"); return 2; }
    C.gs_base = TEB;
    C.r[4] = GUEST_STACK_TOP - 0x1000 - 8;   /* seperti di dalam fungsi: rsp = 8 mod 16, panggilan berikut sejajar ABI x64 */
    w32_config_t cfg = { 8, 0x1000, 0xF00, -1 };
    w32_rec_init(&C, &cfg);
    w32_mt_init(&C, cfg.thread_id);
    w32_mt_main_teb(TEB, cfg.thread_id, GUEST_STACK_TOP - GUEST_STACK_SIZE, GUEST_STACK_TOP);
    uint32_t n = (uint32_t)w32_rec_call_on(&C, export_va("run_all"), 0, 0, 0, 0);
    const char *buf = (const char *)(uintptr_t)w32_rec_call_on(&C, export_va("out_buf"), 0, 0, 0, 0);
    fwrite(buf, 1, n, stdout);
    return 0;
}
