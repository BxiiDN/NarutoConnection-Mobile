// M6: uji multi-thread sintetis milik proyek (bukan kode game). Setiap hasil deterministik menurut konstruksi;
// harness membandingkannya dengan nilai yang dihitung sendiri. x86-64 MSVC ABI, tanpa CRT.
typedef unsigned long long u64; typedef unsigned int u32; typedef long long i64;
#define W extern "C" __declspec(dllimport)
typedef u32 (*thr_t)(void *);
W void *CreateThread(void *, u64, thr_t, void *, u32, u32 *);
W void ExitThread(u32);
W u32 ResumeThread(void *);
W int GetExitCodeThread(void *, u32 *);
W u32 GetCurrentThreadId();
W u32 WaitForSingleObject(void *, u32);
W u32 WaitForMultipleObjects(u32, void *const *, int, u32);
W int CloseHandle(void *);
W void Sleep(u32);
W int SwitchToThread();
struct CS { void *a; long b, c; void *d, *e; u64 f; };
W void InitializeCriticalSection(CS *); W void EnterCriticalSection(CS *); W int TryEnterCriticalSection(CS *);
W void LeaveCriticalSection(CS *); W void DeleteCriticalSection(CS *);
struct SRW { void *p; };
W void InitializeSRWLock(SRW *); W void AcquireSRWLockExclusive(SRW *); W void ReleaseSRWLockExclusive(SRW *);
W void AcquireSRWLockShared(SRW *); W void ReleaseSRWLockShared(SRW *);
W void *CreateEventW(void *, int, int, const wchar_t *); W int SetEvent(void *);
W void *CreateSemaphoreA(void *, long, long, const char *); W int ReleaseSemaphore(void *, long, long *);
W void *CreateMutexA(void *, int, const char *); W int ReleaseMutex(void *);
W u32 TlsAlloc(); W void *TlsGetValue(u32); W int TlsSetValue(u32, void *);
struct CV { void *p; };
W void InitializeConditionVariable(CV *); W int SleepConditionVariableCS(CV *, CS *, u32); W void WakeAllConditionVariable(CV *);
extern "C" __declspec(dllimport) u64 _beginthreadex(void *, u32, u32 (*)(void *), void *, u32, u32 *);
extern "C" __declspec(dllimport) void _endthreadex(u32);
#define INF 0xFFFFFFFFu
#define EXPORT extern "C" __declspec(dllexport)

static void join(void **h, int n) { WaitForMultipleObjects((u32)n, h, 1, INF); for (int i = 0; i < n; i++) CloseHandle(h[i]); }

// ---- 1. interlocked (lock xadd, lock cmpxchg) ----
static volatile i64 g_cnt;
EXPORT u32 th_interlocked(void *) {
    for (int i = 0; i < 200000; i++) __atomic_fetch_add(&g_cnt, 1, __ATOMIC_SEQ_CST);
    for (int i = 0; i < 100000; i++) { i64 o = g_cnt; while (!__atomic_compare_exchange_n(&g_cnt, &o, o + 3, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {} }
    return 0;
}
EXPORT u64 t_interlocked(u64, u64) { g_cnt = 0; void *h[8]; for (int i = 0; i < 8; i++) h[i] = CreateThread(0, 0, th_interlocked, 0, 0, 0); join(h, 8); return (u64)g_cnt; }

// ---- 2. critical section (rekursif) + TryEnter ----
static CS g_cs; static volatile u64 g_x; static volatile long g_try;
EXPORT u32 th_cs(void *) {
    for (int i = 0; i < 100000; i++) { EnterCriticalSection(&g_cs); EnterCriticalSection(&g_cs); g_x = g_x + 1; LeaveCriticalSection(&g_cs); LeaveCriticalSection(&g_cs); }
    if (TryEnterCriticalSection(&g_cs)) { __atomic_fetch_add(&g_try, 1, __ATOMIC_SEQ_CST); LeaveCriticalSection(&g_cs); }
    return 0;
}
EXPORT u64 t_critsec(u64, u64) { InitializeCriticalSection(&g_cs); g_x = 0; g_try = 0; void *h[8]; for (int i = 0; i < 8; i++) h[i] = CreateThread(0, 0, th_cs, 0, 0, 0); join(h, 8); DeleteCriticalSection(&g_cs); return g_x * 100 + (g_try > 0); }

// ---- 3. SRW: penulis menjaga a == b, pembaca memeriksa ----
static SRW g_srw; static volatile u64 g_a, g_b, g_bad;
EXPORT u32 th_srw_w(void *) { for (int i = 0; i < 50000; i++) { AcquireSRWLockExclusive(&g_srw); g_a = g_a + 1; g_b = g_b + 1; ReleaseSRWLockExclusive(&g_srw); } return 0; }
EXPORT u32 th_srw_r(void *) { for (int i = 0; i < 50000; i++) { AcquireSRWLockShared(&g_srw); if (g_a != g_b) __atomic_fetch_add(&g_bad, 1, __ATOMIC_SEQ_CST); ReleaseSRWLockShared(&g_srw); } return 0; }
EXPORT u64 t_srw(u64, u64) {
    InitializeSRWLock(&g_srw); g_a = g_b = g_bad = 0; void *h[8];
    for (int i = 0; i < 8; i++) h[i] = CreateThread(0, 0, (i & 1) ? th_srw_r : th_srw_w, 0, 0, 0);
    join(h, 8); return g_a * 1000 + g_b * 0 + g_bad;
}

// ---- 4. event ping-pong (auto-reset) ----
static void *g_ea, *g_eb; static volatile u64 g_v;
EXPORT u32 th_pong(void *) { for (u64 i = 0; i < 20000; i++) { WaitForSingleObject(g_ea, INF); g_v = g_v * 3 + i; SetEvent(g_eb); } return 0; }
EXPORT u64 t_events(u64, u64) {
    g_ea = CreateEventW(0, 0, 0, 0); g_eb = CreateEventW(0, 0, 0, 0); g_v = 0;
    void *h = CreateThread(0, 0, th_pong, 0, 0, 0);
    for (int i = 0; i < 20000; i++) { SetEvent(g_ea); WaitForSingleObject(g_eb, INF); }
    join(&h, 1); CloseHandle(g_ea); CloseHandle(g_eb); return g_v;
}

// ---- 5. semaphore: buffer terbatas 4 produsen / 4 konsumen ----
static void *g_empty, *g_full; static CS g_qcs; static u64 g_q[16]; static u32 g_qh, g_qt; static volatile u64 g_sum;
EXPORT u32 th_prod(void *p) { u64 base = (u64)p * 1000000ull; for (u64 k = 0; k < 20000; k++) { WaitForSingleObject(g_empty, INF); EnterCriticalSection(&g_qcs); g_q[g_qt++ & 15] = base + k; LeaveCriticalSection(&g_qcs); ReleaseSemaphore(g_full, 1, 0); } return 0; }
EXPORT u32 th_cons(void *) { u64 s = 0; for (int k = 0; k < 20000; k++) { WaitForSingleObject(g_full, INF); EnterCriticalSection(&g_qcs); s += g_q[g_qh++ & 15]; LeaveCriticalSection(&g_qcs); ReleaseSemaphore(g_empty, 1, 0); } __atomic_fetch_add(&g_sum, s, __ATOMIC_SEQ_CST); return 0; }
EXPORT u64 t_semaphore(u64, u64) {
    g_empty = CreateSemaphoreA(0, 16, 16, 0); g_full = CreateSemaphoreA(0, 0, 16, 0); InitializeCriticalSection(&g_qcs); g_qh = g_qt = 0; g_sum = 0;
    long prev = -1; int over = ReleaseSemaphore(g_empty, 1, &prev);   // melebihi maksimum: harus gagal
    void *h[8]; for (int i = 0; i < 8; i++) h[i] = CreateThread(0, 0, i < 4 ? th_prod : th_cons, (void *)(u64)(i + 1), 0, 0);
    join(h, 8); CloseHandle(g_empty); CloseHandle(g_full); return g_sum * 2 + (u64)(over != 0);
}

// ---- 6. mutex kernel (rekursif) ----
static void *g_mx; static volatile u64 g_mc;
EXPORT u32 th_mutex(void *) { for (int i = 0; i < 20000; i++) { WaitForSingleObject(g_mx, INF); WaitForSingleObject(g_mx, INF); g_mc = g_mc + 1; ReleaseMutex(g_mx); ReleaseMutex(g_mx); } return 0; }
EXPORT u64 t_mutex(u64, u64) { g_mx = CreateMutexA(0, 0, 0); g_mc = 0; void *h[4]; for (int i = 0; i < 4; i++) h[i] = CreateThread(0, 0, th_mutex, 0, 0, 0); join(h, 4); int notown = ReleaseMutex(g_mx); CloseHandle(g_mx); return g_mc * 10 + (u64)(notown != 0); }

// ---- 7. TLS dinamis + TLS statis (thread_local, template bernilai awal) + kode keluar thread ----
static u32 g_slot; static thread_local u64 tl_val = 5;
EXPORT u32 th_tls(void *p) {
    u64 id = (u64)p; TlsSetValue(g_slot, (void *)(id * 7));
    for (u64 i = 0; i < 1000 + id; i++) { tl_val = tl_val + 1; if ((i & 255) == 0) SwitchToThread(); }
    if ((u64)TlsGetValue(g_slot) != id * 7) return 0xBAD;
    return (u32)tl_val;   // 5 + 1000 + id
}
EXPORT u64 t_tls(u64, u64) {
    g_slot = TlsAlloc(); TlsSetValue(g_slot, (void *)99); void *h[8]; u64 s = 0;
    for (int i = 0; i < 8; i++) h[i] = CreateThread(0, 0, th_tls, (void *)(u64)i, 0, 0);
    WaitForMultipleObjects(8, h, 1, INF);
    for (int i = 0; i < 8; i++) { u32 code = 0; GetExitCodeThread(h[i], &code); s = s * 4099 + code; CloseHandle(h[i]); }
    return s + ((u64)TlsGetValue(g_slot) == 99) + (tl_val == 5) * 2;   // thread utama tidak tersentuh
}

// ---- 8. condition variable + CS: antrean ----
static CS g_ccs; static CV g_cv; static u64 g_cq[8]; static u32 g_ch, g_ct, g_done; static volatile u64 g_csum;
EXPORT u32 th_cvprod(void *) {
    for (u64 i = 0; i < 50000; i++) { EnterCriticalSection(&g_ccs); while (g_ct - g_ch == 8) SleepConditionVariableCS(&g_cv, &g_ccs, INF); g_cq[g_ct++ & 7] = i; WakeAllConditionVariable(&g_cv); LeaveCriticalSection(&g_ccs); }
    EnterCriticalSection(&g_ccs); g_done = 1; WakeAllConditionVariable(&g_cv); LeaveCriticalSection(&g_ccs); return 0;
}
EXPORT u32 th_cvcons(void *) {
    u64 s = 0;
    for (;;) { EnterCriticalSection(&g_ccs); while (g_ct == g_ch && !g_done) SleepConditionVariableCS(&g_cv, &g_ccs, INF);
               if (g_ct == g_ch) { LeaveCriticalSection(&g_ccs); break; } s += g_cq[g_ch++ & 7]; WakeAllConditionVariable(&g_cv); LeaveCriticalSection(&g_ccs); }
    __atomic_fetch_add(&g_csum, s, __ATOMIC_SEQ_CST); return 0;
}
EXPORT u64 t_condvar(u64, u64) {
    InitializeCriticalSection(&g_ccs); InitializeConditionVariable(&g_cv); g_ch = g_ct = g_done = 0; g_csum = 0;
    void *h[3]; h[0] = CreateThread(0, 0, th_cvprod, 0, 0, 0); h[1] = CreateThread(0, 0, th_cvcons, 0, 0, 0); h[2] = CreateThread(0, 0, th_cvcons, 0, 0, 0);
    join(h, 3); return g_csum;
}

// ---- 9. ExitThread dari dalam fungsi bersarang, _beginthreadex/_endthreadex, CREATE_SUSPENDED ----
static __declspec(noinline) void deep_exit(u32 v) { ExitThread(v); }
EXPORT u32 th_exit(void *) { deep_exit(77); return 1; }
EXPORT u32 th_endex(void *) { _endthreadex(55); return 2; }
static volatile u32 g_started;
EXPORT u32 th_susp(void *) { g_started = 1; return 33; }
EXPORT u64 t_exit(u64, u64) {
    u32 a = 0, b = 0, d = 0;
    void *h1 = CreateThread(0, 0, th_exit, 0, 0, 0); WaitForSingleObject(h1, INF); GetExitCodeThread(h1, &a); CloseHandle(h1);
    void *h2 = (void *)_beginthreadex(0, 0, th_endex, 0, 0, 0); WaitForSingleObject(h2, INF); GetExitCodeThread(h2, &b); CloseHandle(h2);
    g_started = 0; u32 tid = 0; void *h3 = CreateThread(0, 0, th_susp, 0, 4 /* CREATE_SUSPENDED */, &tid);
    Sleep(20); u32 before = g_started; u32 timeout = WaitForSingleObject(h3, 0);
    ResumeThread(h3); WaitForSingleObject(h3, INF); GetExitCodeThread(h3, &d); CloseHandle(h3);
    return (u64)a * 1000000 + b * 10000 + d * 100 + before * 10 + (timeout == 0x102) + (tid != GetCurrentThreadId() && tid != 0) * 2;
}

// ---- 10. litmus message passing: tanpa TSO, pembaca bisa melihat flag baru dengan data lama ----
static volatile u64 g_data, g_flag;
EXPORT u32 th_mp_w(void *) { for (u64 i = 1; i <= 2000000; i++) { g_data = i; g_flag = i; } return 0; }
EXPORT u32 th_mp_r(void *) { u64 viol = 0; for (;;) { u64 f = g_flag; u64 d = g_data; if (d < f) viol++; if (f == 2000000) break; } return (u32)viol; }
EXPORT u64 t_litmus(u64, u64) {
    g_data = g_flag = 0; void *h[2]; h[1] = CreateThread(0, 0, th_mp_r, 0, 0, 0); h[0] = CreateThread(0, 0, th_mp_w, 0, 0, 0);
    WaitForMultipleObjects(2, h, 1, INF); u32 v = 0; GetExitCodeThread(h[1], &v); CloseHandle(h[0]); CloseHandle(h[1]); return v;
}

// ---- callback TLS (DLL_THREAD_ATTACH/DETACH) ----
static volatile u64 g_attach, g_detach;
EXPORT void tls_cb(void *, u32 reason, void *) { if (reason == 2) __atomic_fetch_add(&g_attach, 1, __ATOMIC_SEQ_CST); if (reason == 3) __atomic_fetch_add(&g_detach, 1, __ATOMIC_SEQ_CST); }
EXPORT u64 t_tlscb(u64, u64) { return g_attach * 100000 + g_detach; }
EXPORT u32 m6_entry() { return 0; }
