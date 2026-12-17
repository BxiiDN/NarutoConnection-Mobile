// M9: exception C++ MSVC (FH4, /EHsc), SEH, setjmp/longjmp, API unwind, dan EH multi-thread.
// Dijalankan di Windows asli (acuan) dan sebagai kode hasil rekompilasi (host x86-64, Pad 6 ARM64).
#include <windows.h>
#include <vcruntime_exception.h>
#include "m9.h"

static char g_out[1 << 20]; static unsigned g_len, g_seq;
extern "C" volatile int m9_vol = 0;
static int g_direct;   // main() di Windows: tulis langsung (untuk diagnosis bila proses berhenti di tengah)
static void put(const char *s) {
    const char *s0 = s; unsigned n = 0;
    while (*s && g_len < sizeof g_out - 1) { g_out[g_len++] = *s++; n++; }
    if (g_direct) { DWORD w; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s0, n, &w, nullptr); }
}
static void putn(unsigned long long v, int w) { char b[24]; int k = 0; do b[k++] = (char)('0' + v % 10); while (v /= 10); while (k < w) b[k++] = '0'; while (k) { char t[2] = { b[--k], 0 }; put(t); } }
static void puth(unsigned long long v) { char b[17]; for (int i = 15; i >= 0; i--) { b[i] = "0123456789abcdef"[v & 15]; v >>= 4; } b[16] = 0; put(b); }
static CRITICAL_SECTION g_lock; static int g_lock_init;
extern "C" void m9_log(const char *ev, long long v) {
    if (g_lock_init) EnterCriticalSection(&g_lock);
    put("e"); putn(g_seq++, 4); put(":"); put(ev); put(" "); puth((unsigned long long)v); put("\n");
    if (g_lock_init) LeaveCriticalSection(&g_lock);
}
extern "C" void m9_logs(const char *ev, const char *s) {
    unsigned long long h = 1469598103934665603ull; while (*s) h = (h ^ (unsigned char)*s++) * 1099511628211ull;
    m9_log(ev, (long long)h);
}

#include "m9_types.h"

NOINLINE void thr_int(int v) { if (m9_vol == 0) throw v; m9_log("never", 0); }
NOINLINE void deep3(int n) { Obj a(n); if (m9_vol == 0) throw Der(n); m9_log("never", 3); }
NOINLINE void deep2(int n) { Obj b(n + 1); deep3(n + 2); Obj never(99); }
NOINLINE void deep1(int n) { Obj c(n + 3); deep2(n); m9_log("never", 1); }

static void t_basic() {
    try { thr_int(7); m9_log("never", 0); } catch (int v) { m9_log("catch int", v); }
    try { thr_int(8); } catch (long) { m9_log("never", 0); } catch (unsigned) { m9_log("never", 0); } catch (const int &v) { m9_log("catch const int&", v); }
    try { thr_int(9); } catch (...) { m9_log("catch ...", 9); }
    m9_log("t_basic done", 0);
}
static void t_hierarchy() {
    try { deep1(10); } catch (const Base &e) { m9_log("catch Base& kind", e.kind()); m9_log("b", e.b); }
    try { deep3(20); } catch (Base e) { m9_log("catch Base byval kind", e.kind()); m9_log("b", e.b); }
    try { deep3(30); } catch (Obj &) { m9_log("never", 0); } catch (Mid &m) { m9_log("catch Mid&", m.b); } catch (...) { m9_log("never", 0); }
    try { deep3(35); } catch (Der d) { m9_log("catch Der byval", d.b); }
}
NOINLINE void rethrower() { try { deep3(40); } catch (Base &b) { m9_log("inner", b.b); b.b += 1; throw; } }
NOINLINE void translator() { try { thr_int(5); } catch (int v) { Obj local(v); throw Der(v * 2); } }
NOINLINE void catch_local() { try { thr_int(3); } catch (int v) { Obj inside(v); thr_int(v + 1); } }
NOINLINE void rethrow_twice() { try { try { deep3(60); } catch (Mid &m) { m9_log("lvl1", m.b); throw; } } catch (Base &b) { m9_log("lvl2", b.b); throw; } }
static void t_rethrow() {
    try { rethrower(); } catch (Der &d) { m9_log("outer", d.b); }
    try { translator(); } catch (Base &b) { m9_log("translated", b.b); }
    try { catch_local(); } catch (int w) { m9_log("escaped", w); }
    try { rethrow_twice(); } catch (Der &d) { m9_log("lvl3", d.b); }
    try { thr_int(1); } catch (int a) {
        try { thr_int(a + 1); } catch (int b) { m9_log("nested", a * 10 + b); }
        try { deep3(70); } catch (Der &d) { m9_log("nested obj", d.b); }
        m9_log("after nested", a);
    }
}
NOINLINE void thr_ptr(Der *d) { if (d) throw d; throw (Base *)nullptr; }
NOINLINE void thr_vd() { VD v; throw v; }
static void t_ptr_vbase() {
    Der d77(77);
    try { thr_ptr(&d77); } catch (Base *p) { m9_log("catch Base*", p->b); }
    try { thr_ptr(nullptr); } catch (Base *p) { m9_log("catch null Base*", p == nullptr); }
    try { thr_vd(); } catch (VB &v) { m9_log("catch VB&", v.v); }
    try { thr_vd(); } catch (VR r) { m9_log("catch VR byval", r.r + r.v); }
}
NOINLINE void thr_std(int k) { if (k) throw std::exception("boom-copy"); throw std::bad_alloc(); }
static void t_std() {
    try { thr_std(1); } catch (const std::exception &e) { m9_logs("what", e.what()); }
    try { thr_std(0); } catch (const std::bad_alloc &e) { m9_logs("bad_alloc", e.what()); }
    try { thr_std(1); } catch (std::exception e) { m9_logs("what byval", e.what()); }
}
NOINLINE int guarded(int n) {   // buffer lokal -> cookie GS + __GSHandlerCheck_EH4
    volatile char buf[96];
    for (int i = 0; i < 96; i++) buf[i] = (char)(i + n);
    Obj o(n);
    if (n % 3 == 0) throw n;
    return buf[n % 96];
}
static void t_loop() {
    long long sum = 0;
    for (int i = 0; i < 300; i++) {
        try { sum += guarded(i); } catch (int v) { sum += v * 7; }
    }
    m9_log("loop sum", sum);
}
typedef void (*cb_t)(int);
NOINLINE void cb_throw_int(int v) { throw v + 1; }
NOINLINE void cb_throw_der(int v) { Obj x(v); throw Der(v); }
NOINLINE void cb_noop(int v) { m9_log("cb_noop", v); }
static cb_t g_cbs[3] = { cb_throw_int, cb_throw_der, cb_noop };
static void t_indirect() {
    for (int k = 0; k < 3; k++) {
        try { g_cbs[k](k * 10); m9_log("no throw", k); } catch (int v) { m9_log("ind int", v); } catch (Base &b) { m9_log("ind Base", b.b); }
    }
}
// FH3 (m9_fh3.cpp, /d2FH4-)
int fh3_catch_from(cb_t f, int v);
void fh3_throw(int v);
int fh3_nested(int v);
int fh3_catch_local(int v);
static void t_fh3() {
    m9_log("fh3 a", fh3_catch_from(cb_throw_der, 80));
    m9_log("fh3 b", fh3_catch_from(cb_throw_int, 81));
    try { fh3_throw(82); } catch (Mid &m) { m9_log("fh4 caught fh3", m.b); }
    m9_log("fh3 nested", fh3_nested(83));
    try { fh3_catch_local(84); } catch (int v) { m9_log("fh3 escaped", v); }
}
// SEH (m9_c.c): C++ exception melewati frame __except / __finally
static void t_seh() {
    m9_log("seh except", m9_c_seh_except(cb_throw_int, 90));
    try { m9_c_seh_finally(cb_throw_der, 91); } catch (Base &b) { m9_log("after finally", b.b); }
    m9_log("seh no throw", m9_c_seh_except(cb_noop, 92));
}
static void t_setjmp() { m9_log("setjmp", m9_c_setjmp(5)); }
// API unwind: RtlCaptureContext + RtlLookupFunctionEntry + RtlVirtualUnwind
NOINLINE void walk_here(int depth) {
    CONTEXT ctx; RtlCaptureContext(&ctx);
    for (int f = 0; f < 3; f++) {   // walk_here, walk2, walk1+run_all: frame di atasnya milik pemanggil run_all (main vs harness)
        DWORD64 base = 0; PRUNTIME_FUNCTION rf = RtlLookupFunctionEntry(ctx.Rip, &base, nullptr);
        m9_log("walk rip rva", (long long)(ctx.Rip - base));
        m9_log("walk fn rva", rf ? (long long)rf->BeginAddress : -1);
        if (!rf) break;
        void *hd = nullptr; DWORD64 est = 0; DWORD64 sp = ctx.Rsp;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, ctx.Rip, rf, &ctx, &hd, &est, nullptr);
        m9_log("walk frame size", (long long)(ctx.Rsp - sp));
        m9_log("walk est-sp", (long long)(est - sp));
    }
    (void)depth;
}
NOINLINE void walk2(int d) { volatile char pad[40]; pad[0] = (char)d; walk_here(d + pad[0]); m9_vol += pad[0] - d; }
NOINLINE void walk1(int d) { volatile char pad[200]; pad[0] = (char)d; walk2(d + pad[0]); m9_vol += pad[0] - d; }
static void t_walk() { walk1(1); }
// multi-thread: tiap thread punya rantai catch/landing sendiri
static volatile long g_thr_sum[2];
static __declspec(thread) long t_dtors;                   // TLS statis per thread
struct Q { int b; Q(int x) : b(x) {} Q(const Q &o) : b(o.b + 1) {} ~Q() { t_dtors++; } };
NOINLINE void thr_q(int i) { Q local(i); if (i % 2) thr_int(i); throw Q(i * 2); }
static DWORD WINAPI thr_main(void *p) {
    int idx = (int)(size_t)p; long s = 0;
    for (int i = 0; i < 400; i++) {
        try { thr_q(i + idx); } catch (int v) { s += v; } catch (Q q) { s += q.b * 3; }
    }
    g_thr_sum[idx] = s * 1000 + t_dtors;
    return 0;
}
static void t_threads() {
    HANDLE h[2];
    g_lock_init = 0;   // log tidak dipakai di thread (urutan antarthread tidak deterministik)
    for (int k = 0; k < 2; k++) h[k] = CreateThread(nullptr, 0, thr_main, (void *)(size_t)k, 0, nullptr);
    WaitForSingleObject(h[0], INFINITE); WaitForSingleObject(h[1], INFINITE);
    CloseHandle(h[0]); CloseHandle(h[1]);
    m9_log("thread sum 0", g_thr_sum[0]); m9_log("thread sum 1", g_thr_sum[1]);
}

extern "C" __declspec(dllexport) unsigned run_all() {
    g_len = 0; g_seq = 0;
    t_basic(); t_hierarchy(); t_rethrow(); t_ptr_vbase(); t_std(); t_loop(); t_indirect(); t_fh3(); t_seh(); t_setjmp(); t_walk(); t_threads();
    m9_log("end", 0);
    return g_len;
}
extern "C" __declspec(dllexport) char *out_buf() { return g_out; }
extern "C" __declspec(dllexport) unsigned m9_entry() {
    unsigned n = run_all(); DWORD w; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), g_out, n, &w, nullptr); return 0;
}
int main() { g_direct = 1; run_all(); return 0; }
