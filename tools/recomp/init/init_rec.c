#define _GNU_SOURCE
/*
 * Titik pemeriksaan inisialisasi dengan kode hasil rekompilasi (host atau ARM64).
 *   init_rec NSUNSC.exe start         loader TLS attach -> entry point; berhenti di WinMain (--stop) atau batas _initterm
 *   init_rec NSUNSC.exe fn 0xVA       panggil satu fungsi tanpa argumen
 * NSCM_XC_LIMIT=N : jalankan N initializer C++ (__xc) pertama lalu titik pemeriksaan.
 */
#include <stdlib.h>
#define _GNU_SOURCE
#include <signal.h>
#include <ucontext.h>
#if defined(__GLIBC__)
#include <execinfo.h>
#endif
#include <unistd.h>
#include "init_common.h"
void recomp_init(cpu_t *c);
void w32_rec_init(cpu_t *c, const w32_config_t *cfg);
#if defined(__x86_64__)
#define HOST_PC(uc) ((void *)(uc)->uc_mcontext.gregs[REG_RIP])
#elif defined(__aarch64__)
#define HOST_PC(uc) ((void *)(uc)->uc_mcontext.pc)
#else
#define HOST_PC(uc) ((void *)0)
#endif
static cpu_t C;
static void s_rd(uint64_t va, void *p, size_t n) { for (size_t i = 0; i < n; i++) ((uint8_t *)p)[i] = rd8(&C, va + i); }
static void s_wr(uint64_t va, const void *p, size_t n) { for (size_t i = 0; i < n; i++) wr8(&C, va + i, ((const uint8_t *)p)[i]); }
static int s_page(uint64_t va, uint8_t out[4096]) { const uint8_t *p = rt_page_peek(va); if (!p) return 0; memcpy(out, p, 4096); return 1; }
static const side_t S = { s_rd, s_wr, s_page };

static void finish(const char *why, const uint64_t *regs) {
    fprintf(stderr, "TITIK PEMERIKSAAN: %s; fungsi guest terakhir yang selesai 0x%llx; dispatch tidak langsung %llu, impor tidak langsung %llu, jump table %llu\n",
            why, (unsigned long long)C.last_done, rt_stat.ind_func, rt_stat.ind_import, rt_stat.jt);
    fprintf(stdout, "STOP %s\n", why);
    report(&S, regs, stdout);
    fflush(stdout);
    exit(0);
}
void rt_stop(cpu_t *c, uint64_t va) {
    char b[64]; snprintf(b, sizeof b, "masuk 0x%llx", (unsigned long long)va);
    uint64_t regs[16]; memcpy(regs, c->r, sizeof regs);
    finish(b, regs);
}
void w32_rec_stop(const char *why) { finish(why, NULL); }

/* Crash host (mis. rekursi tak berujung dari tail call/loop) dilaporkan dengan jalur panggilan guest. */
static void on_crash(int sig, siginfo_t *si, void *uc_) {
    ucontext_t *uc = uc_;
    char b[256]; int n = snprintf(b, sizeof b, "TRAP: sinyal host %d (pc host %p, alamat %p); fungsi guest terakhir selesai 0x%llx; kedalaman call guest %u; call site terdalam:\n",
                                  sig, HOST_PC(uc), si->si_addr, (unsigned long long)C.last_done, C.csn);
    write(2, b, (size_t)n);
    for (unsigned k = 0; k < 12 && k < C.csn; k++) { n = snprintf(b, sizeof b, "    #%u 0x%llx\n", k, (unsigned long long)C.cs[(C.csn - 1 - k) % RT_CS_DEPTH]); write(2, b, (size_t)n); }
#if defined(__GLIBC__)
    if (getenv("NSCM_HOST_BT")) { void *f[24]; int k = backtrace(f, 24); backtrace_symbols_fd(f, k, 2); }
#endif
    _exit(3);
}

int main(int argc, char **argv) {
    static char alt[1 << 16]; stack_t ss = { alt, 0, sizeof alt }; sigaltstack(&ss, NULL);
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_crash; sa.sa_flags = SA_ONSTACK | SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL);
    char err[128];
    if (argc < 3) { fprintf(stderr, "pakai: %s NSUNSC.exe start | fn 0xVA\n", argv[0]); return 2; }
    if (rt_load_image(argv[1], err, sizeof err)) { fprintf(stderr, "%s\n", err); return 2; }
    size_t fl; const uint8_t *fb = rt_file_bytes(&fl); uint8_t d[32]; char h[65]; sha256(fb, fl, d); hex32(d, h);
    if (strcmp(h, NSUNSC_SHA)) { fprintf(stderr, "SHA-256 bukan build yang dianalisis\n"); return 2; }
    rt_cpu_init(&C);
    recomp_init(&C);
    if (rt_map(G_TEB, 0x10000, 1) || rt_map(G_STACK_LO, G_STACK_HI - G_STACK_LO, 1)) { fprintf(stderr, "rt_map gagal\n"); return 2; }
    const char *lim = getenv("NSCM_XC_LIMIT");
    w32_config_t cfg = { 8, 0x1000, 0xF00, lim ? strtoll(lim, 0, 0) : -1 };
    w32_rec_init(&C, &cfg);
    {   /* akar game = folder exe (atau NSCM_GAME_ROOT); folder save = NSCM_SAVE_DIR (tanpa: tidak ada folder tulis) */
        void w32_fs_config(const char *, const char *) __attribute__((weak)); char root[1024]; const char *r = getenv("NSCM_GAME_ROOT");
        if (r) snprintf(root, sizeof root, "%s", r); else { snprintf(root, sizeof root, "%s", argv[1]); char *sl = strrchr(root, '/'); if (sl) *sl = 0; else snprintf(root, sizeof root, "."); }
        if (w32_fs_config) w32_fs_config(root, getenv("NSCM_SAVE_DIR"));
    }
#ifdef W32_MT
    { void w32_mt_init(cpu_t *, uint32_t); w32_mt_init(&C, cfg.thread_id); }   /* thread utama = GetCurrentThreadId konfigurasi */
#endif
    teb_setup(&S);
    C.gs_base = G_TEB;
    C.r[4] = G_SP_TOP;
    if (strcmp(argv[2], "start") == 0) {
        uint64_t cb[16]; int n = tls_callbacks(&S, cb, 16);
        w32_loader_tls_attach(0x140000000ull, cb, n);
        uint64_t r = w32_guest_call(ENTRY_VA, 0, 0, 0, 0);
        char b[64]; snprintf(b, sizeof b, "entry kembali (eax=%u)", (unsigned)r);
        finish(b, NULL);
    }
    uint64_t fn = strtoull(argv[3], 0, 16);
    w32_guest_call(fn, 0, 0, 0, 0);
    finish("fungsi kembali", C.r);
}
