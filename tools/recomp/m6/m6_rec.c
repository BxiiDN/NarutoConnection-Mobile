/* M6: uji multi-thread atas PE sintetis milik proyek, dengan kode hasil rekompilasi (host atau ARM64 Android).
   Hasil setiap uji dibandingkan dengan nilai yang dihitung secara analitis di sini. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "recomp_rt.h"
#include "w32.h"

void recomp_init(cpu_t *c);
void w32_rec_init(cpu_t *c, const w32_config_t *cfg);
uint64_t w32_rec_call_on(cpu_t *c, uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3);
void w32_mt_init(cpu_t *main_cpu, uint32_t main_tid);
void w32_mt_main_teb(uint64_t teb, uint32_t tid, uint64_t stack_lo, uint64_t stack_hi);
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
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + t.tv_nsec * 1e-9; }

int main(int argc, char **argv) {
    char err[160];
    if (argc < 2 || rt_load_image(argv[1], err, sizeof err)) { fprintf(stderr, "pakai: %s m6_test.exe [uji]\n", argv[0]); return 2; }
    rt_cpu_init(&C); recomp_init(&C);
    if (rt_map(TEB, 0x10000, 1)) { fprintf(stderr, "rt_map TEB gagal\n"); return 2; }
    C.gs_base = TEB;
    C.r[4] = GUEST_STACK_TOP - 0x1000 - 8;   /* seperti di dalam fungsi: rsp = 8 mod 16, panggilan berikut sejajar ABI x64 */
    w32_config_t cfg = { 8, 0x1000, 0xF00, -1 };
    w32_rec_init(&C, &cfg);
    w32_mt_init(&C, cfg.thread_id);
    w32_mt_main_teb(TEB, cfg.thread_id, GUEST_STACK_TOP - GUEST_STACK_SIZE, GUEST_STACK_TOP);

    uint64_t ev = 0; for (uint64_t i = 0; i < 20000; i++) ev = ev * 3 + i;
    uint64_t tls = 0; for (uint64_t i = 0; i < 8; i++) tls = tls * 4099 + 1005 + i; tls += 3;
    struct { const char *n; uint64_t want; } T[] = {
        { "t_interlocked", 4000000ull },          /* 8 x (200000 xadd + 100000 x cmpxchg +3) */
        { "t_critsec", 80000001ull },             /* 800000 kenaikan + TryEnter berhasil */
        { "t_srw", 200000000ull },                /* a = 200000, pelanggaran a != b = 0 */
        { "t_events", ev },
        { "t_semaphore", 401599920000ull },       /* 2 x jumlah 4x20000 item; ReleaseSemaphore melebihi maks gagal */
        { "t_mutex", 800000ull },                 /* 80000 kenaikan; ReleaseMutex bukan pemilik gagal */
        { "t_tls", tls },
        { "t_condvar", 1249975000ull },           /* jumlah 0..49999 */
        { "t_exit", 77553303ull },                /* ExitThread 77, _endthreadex 55, suspended 33, belum jalan sebelum Resume */
        { "t_litmus", 0ull },                     /* pelanggaran message passing (harus 0 dengan TSO) */
        { "t_tlscb", 5300053ull },                /* 53 thread: DLL_THREAD_ATTACH 53, DETACH 53 */
    };
    int bad = 0; char rep[4096]; size_t rl = 0;
    for (size_t k = 0; k < sizeof T / sizeof *T; k++) {
        if (argc > 2 && strcmp(argv[2], T[k].n)) continue;
        double t0 = now_s();
        uint64_t got = w32_rec_call_on(&C, export_va(T[k].n), 0, 0, 0, 0);
        int ok = got == T[k].want; bad += !ok;
        printf("%-14s %20llu  %s  (%.2f s)\n", T[k].n, (unsigned long long)got, ok ? "OK" : "SALAH", now_s() - t0);
        rl += (size_t)snprintf(rep + rl, sizeof rep - rl, "%s=%llu\n", T[k].n, (unsigned long long)got);
        fflush(stdout);
    }
    uint8_t d[32]; sha256((const uint8_t *)rep, rl, d);
    printf("HASIL %s, DIGEST ", bad ? "GAGAL" : "SEMUA OK"); for (int i = 0; i < 32; i++) printf("%02x", d[i]); printf("\n");
    return bad ? 1 : 0;
}
