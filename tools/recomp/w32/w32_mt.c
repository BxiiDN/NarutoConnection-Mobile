/*
 * Lapisan thread nyata untuk kode hasil rekompilasi (host atau ARM64 Android), dibangun dengan -DW32_MT.
 * Setiap thread guest = satu pthread dengan cpu_t, TEB, stack, dan blok TLS statis sendiri. Objek sinkronisasi
 * Windows (thread, event, semaphore, mutex) dan critical section/SRW/condition variable diimplementasikan nyata.
 *
 * Desain:
 * - Satu mutex global + satu condvar global untuk semua objek. Sederhana dan benar (semua tunggu memeriksa ulang
 *   kondisinya setelah bangun); optimasi per objek bisa menyusul bila profil menunjukkannya perlu.
 * - State CRITICAL_SECTION disimpan di field guest RTL_CRITICAL_SECTION (OwningThread +16, RecursionCount +12),
 *   persis seperti w32.c satu thread, jadi startup satu thread menghasilkan memori yang sama.
 * - Kasus yang belum dimodelkan (objek bernama, SuspendThread thread lain, wait alertable dengan APC) -> trap
 *   dengan nama fungsi. Tidak ada nilai sukses karangan.
 * Butuh -DRT_IDENTITY (memori guest = memori host, aman dibagi antar thread) dan sebaiknya -DRT_TSO.
 */
#include "recomp_rt.h"
#include "w32.h"
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef RT_IDENTITY
#error "w32_mt.c butuh -DRT_IDENTITY"
#endif

#define A(n) rt_arg(c, n)
#define RET(v) (c->r[0] = (uint64_t)(v))
#define RET32(v) (c->r[0] = (uint64_t)(uint32_t)(v))

#define WAIT_OBJECT_0 0u
#define WAIT_ABANDONED_0 0x80u
#define WAIT_TIMEOUT 0x102u
#define WAIT_FAILED 0xFFFFFFFFu
#define INFINITE_MS 0xFFFFFFFFu
#define ERROR_TIMEOUT 1460u

/* Region guest untuk thread baru (di bawah VA 39 bit, di luar image/arena/TEB utama). */
#define MT_TEB_BASE   0x4F0000000ull     /* TEB + larik TLS + blok TLS per thread: 64 KiB per slot */
#define MT_TEB_STRIDE 0x10000ull
#define MT_STACK_BASE 0x600000000ull     /* stack per thread: 16 MiB per slot */
#define MT_STACK_STRIDE 0x1000000ull
#define MT_MAX_THREADS 256
#define MT_TEB_TLSSLOTS 0x1480            /* TEB.TlsSlots[64] */

enum { O_FREE, O_THREAD, O_EVENT, O_SEM, O_MUTEX };
typedef struct {
    int kind, refs;
    /* thread */
    pthread_t pt; uint32_t tid; int done, started, suspend; uint32_t exit_code; int prio;
    uint64_t start, param;
    /* event */
    int manual, signaled;
    /* semaphore */
    int32_t count, max;
    /* mutex */
    uint32_t owner; uint32_t rec;
} obj_t;

#define MT_MAX_OBJ 4096
#define H_BASE 0x1000u
static obj_t g_obj[MT_MAX_OBJ];
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;
static uint32_t g_next_tid;
static uint32_t g_nthreads_slot;
static uint64_t g_tls_bitmap;                     /* TlsAlloc: 64 slot TEB.TlsSlots */
static uint64_t g_fls_cb[64];                     /* FlsAlloc: callback per slot (memakai slot TLS) */
static uint64_t g_fls_bitmap;

/* TLS statis image (IMAGE_TLS_DIRECTORY) */
static uint64_t g_tls_lo, g_tls_hi, g_tls_index_va, g_tls_cb_va; static uint32_t g_tls_zero;
static uint64_t g_image_base;

static _Thread_local cpu_t *t_cpu;
static _Thread_local uint32_t t_tid;
static _Thread_local int t_obj = -1;              /* objek thread milik thread ini (-1 = thread utama) */
static _Thread_local jmp_buf t_exit;

uint64_t w32_rec_call_on(cpu_t *c, uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3);
void rt_set_current(cpu_t *c);

/* ---------- utilitas ---------- */
static uint64_t now_ns(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec; }
static void deadline(struct timespec *ts, uint32_t ms) {
    clock_gettime(CLOCK_REALTIME, ts);
    uint64_t ns = (uint64_t)ts->tv_nsec + (uint64_t)ms * 1000000ull;
    ts->tv_sec += (time_t)(ns / 1000000000ull); ts->tv_nsec = (long)(ns % 1000000000ull);
}
/* tunggu g_cv dengan g_mx terkunci; 0 = waktu habis */
static int cv_wait(uint32_t ms, const struct timespec *dl) {
    if (ms == INFINITE_MS) { pthread_cond_wait(&g_cv, &g_mx); return 1; }
    return pthread_cond_timedwait(&g_cv, &g_mx, dl) != ETIMEDOUT;
}
static obj_t *obj_of(cpu_t *c, uint64_t h, const char *fn) {
    if (h >= H_BASE && (h - H_BASE) % 4 == 0 && (h - H_BASE) / 4 < MT_MAX_OBJ) {
        obj_t *o = &g_obj[(h - H_BASE) / 4];
        if (o->kind != O_FREE) return o;
    }
    rt_trapf(c, "%s: handle tidak dikenal 0x%llx", fn, (unsigned long long)h);
}
static uint64_t obj_new(cpu_t *c, int kind) {
    for (int k = 0; k < MT_MAX_OBJ; k++)
        if (g_obj[k].kind == O_FREE) { memset(&g_obj[k], 0, sizeof g_obj[k]); g_obj[k].kind = kind; g_obj[k].refs = 1; return H_BASE + 4u * (uint64_t)k; }
    rt_trapf(c, "tabel handle penuh (%d objek)", MT_MAX_OBJ);
}
static void name_check(cpu_t *c, uint64_t name, const char *fn) {
    if (name) rt_trapf(c, "%s: objek bernama belum dimodelkan (nama di 0x%llx)", fn, (unsigned long long)name);
}

/* ---------- inisialisasi ---------- */
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }

/* Thread utama: cpu dan TEB sudah disiapkan harness (gs_base). tid = GetCurrentThreadId konfigurasi. */
void w32_mt_init(cpu_t *main_cpu, uint32_t main_tid) {
    t_cpu = main_cpu; t_tid = main_tid; g_next_tid = main_tid + 4;
    g_image_base = rt_image_base();
    size_t fl; const uint8_t *f = rt_file_bytes(&fl);
    uint32_t pe = le32(f + 0x3c); const uint8_t *oh = f + pe + 24;
    uint32_t tls_rva = le32(oh + 112 + 9 * 8), tls_sz = le32(oh + 112 + 9 * 8 + 4);
    if (tls_rva && tls_sz >= 40) {
        /* RVA -> offset file lewat tabel section */
        uint16_t nsec = (uint16_t)(f[pe + 6] | f[pe + 7] << 8), opt = (uint16_t)(f[pe + 20] | f[pe + 21] << 8);
        const uint8_t *sh = oh + opt;
        for (int i = 0; i < nsec; i++, sh += 40) {
            uint32_t va = le32(sh + 12), vs = le32(sh + 8), raw = le32(sh + 20);
            if (tls_rva >= va && tls_rva < va + vs) {
                const uint8_t *d = f + raw + (tls_rva - va);
                g_tls_lo = le64(d); g_tls_hi = le64(d + 8); g_tls_index_va = le64(d + 16); g_tls_cb_va = le64(d + 24); g_tls_zero = le32(d + 32);
                break;
            }
        }
    }
}

/* ---------- thread ---------- */
static void tls_setup(uint64_t teb, uint32_t tid, uint64_t stack_lo, uint64_t stack_hi) {
    cpu_t *c = t_cpu;
    uint64_t arr = teb + 0x1000, blk = teb + 0x2000;
    wr64(c, teb + 0x30, teb); wr64(c, teb + 0x08, stack_hi); wr64(c, teb + 0x10, stack_lo);
    wr64(c, teb + 0x48, tid);                         /* ClientId.UniqueThread */
    wr64(c, teb + 0x58, arr);
    if (g_tls_hi > g_tls_lo) {
        uint64_t n = g_tls_hi - g_tls_lo;
        if (n + g_tls_zero > MT_TEB_STRIDE - 0x2000) rt_trapf(c, "template TLS terlalu besar (%llu byte)", (unsigned long long)n);
        memcpy((void *)(uintptr_t)blk, (const void *)(uintptr_t)g_tls_lo, n);
        uint32_t idx = rd32(c, g_tls_index_va);
        wr64(c, arr + 8ull * idx, blk);
    }
}
static void run_tls_callbacks(cpu_t *c, uint32_t reason) {
    if (!g_tls_cb_va) return;
    for (uint64_t p = g_tls_cb_va;; p += 8) {
        uint64_t fn = rd64(c, p);
        if (!fn) break;
        w32_rec_call_on(c, fn, g_image_base, reason, 0, 0);
    }
}
static void fls_run_callbacks(cpu_t *c) {
    for (int k = 0; k < 64; k++)
        if ((g_fls_bitmap >> k & 1) && g_fls_cb[k]) {
            uint64_t v = rd64(c, c->gs_base + MT_TEB_TLSSLOTS + 8ull * (uint64_t)k);
            if (v) w32_rec_call_on(c, g_fls_cb[k], v, 0, 0, 0);
        }
}
static void *thread_main(void *arg) {
    int k = (int)(intptr_t)arg; obj_t *o = &g_obj[k];
    cpu_t *c = calloc(1, sizeof *c);
    uint32_t slot;
    pthread_mutex_lock(&g_mx);
    slot = g_nthreads_slot++;
    while (o->suspend > 0) pthread_cond_wait(&g_cv, &g_mx);
    pthread_mutex_unlock(&g_mx);
    if (!c || slot >= MT_MAX_THREADS) { fprintf(stderr, "TRAP: thread guest ke-%u melebihi batas %d\n", slot, MT_MAX_THREADS); _exit(3); }
    uint64_t teb = MT_TEB_BASE + MT_TEB_STRIDE * slot, slo = MT_STACK_BASE + MT_STACK_STRIDE * slot, shi = slo + MT_STACK_STRIDE;
    t_cpu = c; t_tid = o->tid; t_obj = k;
    rt_set_current(c);
    if (rt_map(teb, MT_TEB_STRIDE, 1) || rt_map(slo, MT_STACK_STRIDE, 1)) rt_trapf(c, "thread %u: region TEB/stack tidak bisa dipetakan", o->tid);
    c->gs_base = teb; c->r[4] = shi - 0x1000 - 8;
    tls_setup(teb, o->tid, slo, shi);
    uint32_t code;
    if (setjmp(t_exit) == 0) {
        run_tls_callbacks(c, 2 /* DLL_THREAD_ATTACH */);
        code = (uint32_t)w32_rec_call_on(c, o->start, o->param, 0, 0, 0);
    } else code = o->exit_code;
    fls_run_callbacks(c);
    run_tls_callbacks(c, 3 /* DLL_THREAD_DETACH */);
    pthread_mutex_lock(&g_mx);
    o->exit_code = code; o->done = 1;
    if (--o->refs <= 0) o->kind = O_FREE;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mx);
    return NULL;
}
static uint64_t create_thread(cpu_t *c, uint64_t start, uint64_t param, uint32_t flags, uint64_t tid_out) {
    if (flags & ~(4u /* CREATE_SUSPENDED */ | 0x10000u /* STACK_SIZE_PARAM_IS_A_RESERVATION */))
        rt_trapf(c, "CreateThread: flag 0x%x belum dimodelkan", flags);
    pthread_mutex_lock(&g_mx);
    uint64_t h = obj_new(c, O_THREAD); obj_t *o = &g_obj[(h - H_BASE) / 4];
    o->tid = g_next_tid; g_next_tid += 4;
    o->start = start; o->param = param; o->suspend = (flags & 4u) ? 1 : 0; o->refs = 2;   /* handle + thread itu sendiri */
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 8u << 20);   /* stack host untuk rekursi C */
    int e = pthread_create(&o->pt, &at, thread_main, (void *)(intptr_t)((h - H_BASE) / 4));
    pthread_attr_destroy(&at);
    if (e) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "pthread_create gagal (%d)", e); }
    pthread_detach(o->pt);
    pthread_mutex_unlock(&g_mx);
    if (tid_out) wr32(c, tid_out, o->tid);
    return h;
}
/* CreateThread(attr, stack, start, param, flags, &tid) */
void imp_KERNEL32_CreateThread(cpu_t *c) { RET(create_thread(c, A(2), A(3), (uint32_t)A(4), A(5))); }
/* _beginthreadex(security, stack, start, arg, initflag, &thrdaddr): uintptr_t handle */
void imp_api_ms_win_crt_runtime_l1_1_0__beginthreadex(cpu_t *c) { RET(create_thread(c, A(2), A(3), (uint32_t)A(4), A(5))); }
static _Noreturn void thread_exit(cpu_t *c, uint32_t code, const char *fn) {
    if (t_obj < 0) rt_trapf(c, "%s(%u) dari thread utama (keluar proses belum dimodelkan)", fn, code);
    g_obj[t_obj].exit_code = code;
    longjmp(t_exit, 1);
}
void imp_KERNEL32_ExitThread(cpu_t *c) { thread_exit(c, (uint32_t)A(0), "ExitThread"); }
void imp_api_ms_win_crt_runtime_l1_1_0__endthreadex(cpu_t *c) { thread_exit(c, (uint32_t)A(0), "_endthreadex"); }
void imp_KERNEL32_ResumeThread(cpu_t *c) {
    pthread_mutex_lock(&g_mx);
    obj_t *o = obj_of(c, A(0), "ResumeThread");
    if (o->kind != O_THREAD) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "ResumeThread: bukan thread"); }
    uint32_t prev = (uint32_t)o->suspend;
    if (o->suspend > 0) o->suspend--;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mx);
    RET32(prev);
}
void imp_KERNEL32_SuspendThread(cpu_t *c) {
    /* Penangguhan asinkron thread yang sedang berjalan tidak bisa dibuat tanpa sinyal + titik aman; belum dimodelkan. */
    rt_trapf(c, "SuspendThread(0x%llx): penangguhan thread yang berjalan belum dimodelkan", (unsigned long long)A(0));
}
void imp_KERNEL32_GetExitCodeThread(cpu_t *c) {
    pthread_mutex_lock(&g_mx);
    obj_t *o = obj_of(c, A(0), "GetExitCodeThread");
    uint32_t v = o->done ? o->exit_code : 259u /* STILL_ACTIVE */;
    pthread_mutex_unlock(&g_mx);
    wr32(c, A(1), v); RET32(1);
}
void imp_KERNEL32_GetCurrentThreadId(cpu_t *c) { RET32(t_tid); }
void imp_KERNEL32_GetCurrentThread(cpu_t *c) { RET(~1ull); }   /* pseudo-handle -2 */
void imp_KERNEL32_SetThreadPriority(cpu_t *c) {
    uint64_t h = A(0); int p = (int)(int32_t)A(1);
    pthread_mutex_lock(&g_mx);
    if (h != ~1ull) { obj_t *o = obj_of(c, h, "SetThreadPriority"); o->prio = p; }
    pthread_mutex_unlock(&g_mx);
    RET32(1);   /* prioritas dicatat; penjadwal Android tidak diubah (bukan root) */
}
void imp_KERNEL32_GetThreadPriority(cpu_t *c) {
    uint64_t h = A(0); int p = 0;
    pthread_mutex_lock(&g_mx);
    if (h != ~1ull) p = obj_of(c, h, "GetThreadPriority")->prio;
    pthread_mutex_unlock(&g_mx);
    RET32((uint32_t)p);
}
static uint64_t affinity_all(void) { return 0xFFull; }          /* Snapdragon 870: 8 inti */
void imp_KERNEL32_SetThreadAffinityMask(cpu_t *c) { RET(A(1) & affinity_all() ? affinity_all() : 0); }   /* dicatat, tidak dipaksakan */
void imp_KERNEL32_GetProcessAffinityMask(cpu_t *c) { wr64(c, A(1), affinity_all()); wr64(c, A(2), affinity_all()); RET32(1); }
void imp_KERNEL32_SwitchToThread(cpu_t *c) { sched_yield(); RET32(1); }
static void sleep_ms(uint32_t ms) {
    if (ms == 0) { sched_yield(); return; }
    struct timespec ts = { (time_t)(ms / 1000), (long)(ms % 1000) * 1000000L };
    while (nanosleep(&ts, &ts) && errno == EINTR) { }
}
void imp_KERNEL32_Sleep(cpu_t *c) { sleep_ms((uint32_t)A(0)); }
void imp_KERNEL32_SleepEx(cpu_t *c) { sleep_ms((uint32_t)A(0)); RET32(0); }   /* tanpa APC: tidak pernah WAIT_IO_COMPLETION */

/* ---------- event / semaphore / mutex ---------- */
static uint64_t create_event(cpu_t *c, uint64_t name, uint32_t manual, uint32_t init, const char *fn) {
    name_check(c, name, fn);
    pthread_mutex_lock(&g_mx);
    uint64_t h = obj_new(c, O_EVENT); obj_t *o = &g_obj[(h - H_BASE) / 4];
    o->manual = manual != 0; o->signaled = init != 0;
    pthread_mutex_unlock(&g_mx);
    return h;
}
void imp_KERNEL32_CreateEventW(cpu_t *c) { RET(create_event(c, A(3), (uint32_t)A(1), (uint32_t)A(2), "CreateEventW")); }
void imp_KERNEL32_CreateEventA(cpu_t *c) { RET(create_event(c, A(3), (uint32_t)A(1), (uint32_t)A(2), "CreateEventA")); }
static void event_set(cpu_t *c, uint64_t h, int v, const char *fn) {
    pthread_mutex_lock(&g_mx);
    obj_t *o = obj_of(c, h, fn);
    if (o->kind != O_EVENT) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "%s: handle 0x%llx bukan event", fn, (unsigned long long)h); }
    o->signaled = v;
    if (v) pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mx);
}
void w32_mt_signal_event(cpu_t *c, uint64_t h) { event_set(c, h, 1, "OVERLAPPED.hEvent"); }
cpu_t *rt_current(void);
void w32_mt_signal_event_h(uint64_t h) { event_set(rt_current(), h, 1, "OVERLAPPED.hEvent"); }
void imp_KERNEL32_SetEvent(cpu_t *c) { event_set(c, A(0), 1, "SetEvent"); RET32(1); }
void imp_KERNEL32_ResetEvent(cpu_t *c) { event_set(c, A(0), 0, "ResetEvent"); RET32(1); }
void imp_KERNEL32_CreateSemaphoreA(cpu_t *c) {
    name_check(c, A(3), "CreateSemaphoreA");
    int32_t init = (int32_t)A(1), max = (int32_t)A(2);
    if (max <= 0 || init < 0 || init > max) { RET(0); return; }   /* ERROR_INVALID_PARAMETER: NULL seperti Windows */
    pthread_mutex_lock(&g_mx);
    uint64_t h = obj_new(c, O_SEM); obj_t *o = &g_obj[(h - H_BASE) / 4]; o->count = init; o->max = max;
    pthread_mutex_unlock(&g_mx);
    RET(h);
}
void imp_KERNEL32_CreateSemaphoreW(cpu_t *c) { imp_KERNEL32_CreateSemaphoreA(c); }
void imp_KERNEL32_ReleaseSemaphore(cpu_t *c) {
    int32_t n = (int32_t)A(1); uint64_t prevp = A(2);
    pthread_mutex_lock(&g_mx);
    obj_t *o = obj_of(c, A(0), "ReleaseSemaphore");
    if (o->kind != O_SEM || n <= 0 || o->count > o->max - n) { pthread_mutex_unlock(&g_mx); RET32(0); return; }   /* ERROR_TOO_MANY_POSTS */
    int32_t prev = o->count; o->count += n;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mx);
    if (prevp) wr32(c, prevp, (uint32_t)prev);
    RET32(1);
}
static void create_mutex(cpu_t *c, uint64_t name, uint32_t own, const char *fn) {
    name_check(c, name, fn);
    pthread_mutex_lock(&g_mx);
    uint64_t h = obj_new(c, O_MUTEX); obj_t *o = &g_obj[(h - H_BASE) / 4];
    if (own) { o->owner = t_tid; o->rec = 1; }
    pthread_mutex_unlock(&g_mx);
    RET(h);
}
void imp_KERNEL32_CreateMutexA(cpu_t *c) { create_mutex(c, A(2), (uint32_t)A(1), "CreateMutexA"); }
void imp_KERNEL32_CreateMutexW(cpu_t *c) { create_mutex(c, A(2), (uint32_t)A(1), "CreateMutexW"); }
void imp_KERNEL32_ReleaseMutex(cpu_t *c) {
    pthread_mutex_lock(&g_mx);
    obj_t *o = obj_of(c, A(0), "ReleaseMutex");
    int ok = o->kind == O_MUTEX && o->owner == t_tid && o->rec > 0;
    if (ok && --o->rec == 0) { o->owner = 0; pthread_cond_broadcast(&g_cv); }
    pthread_mutex_unlock(&g_mx);
    RET32(ok);   /* ERROR_NOT_OWNER -> 0 */
}
int w32_fs_is_handle(uint64_t h) __attribute__((weak)); int w32_fs_close(uint64_t h) __attribute__((weak));
void imp_KERNEL32_CloseHandle(cpu_t *c) {
    uint64_t h = A(0);
    if (w32_fs_is_handle && w32_fs_is_handle(h)) { RET32(w32_fs_close(h)); return; }
    pthread_mutex_lock(&g_mx);
    obj_t *o = obj_of(c, h, "CloseHandle");
    if (--o->refs <= 0) o->kind = O_FREE;            /* thread yang masih jalan memegang referensinya sendiri */
    pthread_mutex_unlock(&g_mx);
    RET32(1);
}

/* ---------- wait ---------- */
static int signaled(obj_t *o) {
    switch (o->kind) {
    case O_THREAD: return o->done;
    case O_EVENT: return o->signaled;
    case O_SEM: return o->count > 0;
    case O_MUTEX: return o->owner == 0 || o->owner == t_tid;
    }
    return 0;
}
static void consume(obj_t *o) {
    if (o->kind == O_EVENT && !o->manual) o->signaled = 0;
    else if (o->kind == O_SEM) o->count--;
    else if (o->kind == O_MUTEX) { o->owner = t_tid; o->rec++; }
}
static uint32_t wait_objs(cpu_t *c, const uint64_t *h, uint32_t n, int all, uint32_t ms, const char *fn) {
    if (n == 0 || n > 64) rt_trapf(c, "%s: jumlah handle %u tidak valid", fn, n);
    struct timespec dl; if (ms != INFINITE_MS) deadline(&dl, ms);
    pthread_mutex_lock(&g_mx);
    obj_t *o[64];
    for (uint32_t i = 0; i < n; i++) {
        if (h[i] == ~1ull) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "%s: menunggu thread sendiri (deadlock)", fn); }
        o[i] = obj_of(c, h[i], fn);
    }
    uint32_t r = WAIT_TIMEOUT;
    for (;;) {
        if (all) {
            uint32_t ok = 1;
            for (uint32_t i = 0; i < n && ok; i++) ok = signaled(o[i]);
            if (ok) { for (uint32_t i = 0; i < n; i++) consume(o[i]); r = WAIT_OBJECT_0; break; }
        } else {
            uint32_t i = 0;
            for (; i < n; i++) if (signaled(o[i])) break;
            if (i < n) { consume(o[i]); r = WAIT_OBJECT_0 + i; break; }
        }
        if (ms == 0 || !cv_wait(ms, &dl)) break;
    }
    pthread_mutex_unlock(&g_mx);
    return r;
}
void imp_KERNEL32_WaitForSingleObject(cpu_t *c) { uint64_t h = A(0); RET32(wait_objs(c, &h, 1, 0, (uint32_t)A(1), "WaitForSingleObject")); }
void imp_KERNEL32_WaitForSingleObjectEx(cpu_t *c) { uint64_t h = A(0); RET32(wait_objs(c, &h, 1, 0, (uint32_t)A(1), "WaitForSingleObjectEx")); }
void imp_KERNEL32_WaitForMultipleObjects(cpu_t *c) {
    uint32_t n = (uint32_t)A(0); uint64_t arr = A(1), h[64];
    if (n == 0 || n > 64) rt_trapf(c, "WaitForMultipleObjects: jumlah handle %u tidak valid", n);
    for (uint32_t i = 0; i < n; i++) h[i] = rd64(c, arr + 8ull * i);
    RET32(wait_objs(c, h, n, (uint32_t)A(2) != 0, (uint32_t)A(3), "WaitForMultipleObjects"));
}

/* ---------- critical section (state di field guest) ---------- */
static void cs_init(cpu_t *c, uint64_t cs) {
    wr64(c, cs + 0, ~0ull); wr32(c, cs + 8, (uint32_t)-1); wr32(c, cs + 12, 0); wr64(c, cs + 16, 0); wr64(c, cs + 24, 0); wr64(c, cs + 32, 0);
}
void imp_KERNEL32_InitializeCriticalSection(cpu_t *c) { cs_init(c, A(0)); }
void imp_KERNEL32_InitializeCriticalSectionAndSpinCount(cpu_t *c) { cs_init(c, A(0)); RET32(1); }
void imp_KERNEL32_InitializeCriticalSectionEx(cpu_t *c) { cs_init(c, A(0)); RET32(1); }
void imp_KERNEL32_DeleteCriticalSection(cpu_t *c) { (void)c; }
static int cs_try(cpu_t *c, uint64_t cs) {   /* g_mx terkunci */
    uint64_t owner = rd64(c, cs + 16);
    if (owner && owner != t_tid) return 0;
    wr64(c, cs + 16, t_tid); wr32(c, cs + 12, rd32(c, cs + 12) + 1);
    return 1;
}
void imp_KERNEL32_EnterCriticalSection(cpu_t *c) {
    uint64_t cs = A(0);
    pthread_mutex_lock(&g_mx);
    while (!cs_try(c, cs)) pthread_cond_wait(&g_cv, &g_mx);
    pthread_mutex_unlock(&g_mx);
}
void imp_KERNEL32_TryEnterCriticalSection(cpu_t *c) {
    pthread_mutex_lock(&g_mx); int ok = cs_try(c, A(0)); pthread_mutex_unlock(&g_mx); RET32(ok);
}
static void cs_leave_locked(cpu_t *c, uint64_t cs) {
    uint64_t owner = rd64(c, cs + 16); uint32_t rec = rd32(c, cs + 12);
    if (owner != t_tid || rec == 0) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "LeaveCriticalSection 0x%llx tanpa Enter (owner %llu rec %u)", (unsigned long long)cs, (unsigned long long)owner, rec); }
    wr32(c, cs + 12, rec - 1);
    if (rec == 1) { wr64(c, cs + 16, 0); pthread_cond_broadcast(&g_cv); }
}
void imp_KERNEL32_LeaveCriticalSection(cpu_t *c) { pthread_mutex_lock(&g_mx); cs_leave_locked(c, A(0)); pthread_mutex_unlock(&g_mx); }

/* ---------- SRW lock (state di guest: 0 bebas, 1 eksklusif, 2n = n pembaca) ---------- */
void imp_KERNEL32_InitializeSRWLock(cpu_t *c) { wr64(c, A(0), 0); }
void imp_KERNEL32_AcquireSRWLockExclusive(cpu_t *c) {
    uint64_t l = A(0); pthread_mutex_lock(&g_mx);
    while (rd64(c, l) != 0) pthread_cond_wait(&g_cv, &g_mx);
    wr64(c, l, 1); pthread_mutex_unlock(&g_mx);
}
void imp_KERNEL32_TryAcquireSRWLockExclusive(cpu_t *c) {
    uint64_t l = A(0); pthread_mutex_lock(&g_mx); int ok = rd64(c, l) == 0; if (ok) wr64(c, l, 1); pthread_mutex_unlock(&g_mx); RET32(ok);
}
void imp_KERNEL32_ReleaseSRWLockExclusive(cpu_t *c) {
    uint64_t l = A(0); pthread_mutex_lock(&g_mx);
    if (rd64(c, l) != 1) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "ReleaseSRWLockExclusive 0x%llx: tidak dikunci eksklusif", (unsigned long long)l); }
    wr64(c, l, 0); pthread_cond_broadcast(&g_cv); pthread_mutex_unlock(&g_mx);
}
void imp_KERNEL32_AcquireSRWLockShared(cpu_t *c) {
    uint64_t l = A(0); pthread_mutex_lock(&g_mx);
    while (rd64(c, l) == 1) pthread_cond_wait(&g_cv, &g_mx);
    wr64(c, l, rd64(c, l) + 2); pthread_mutex_unlock(&g_mx);
}
void imp_KERNEL32_ReleaseSRWLockShared(cpu_t *c) {
    uint64_t l = A(0); pthread_mutex_lock(&g_mx);
    uint64_t v = rd64(c, l);
    if (v < 2 || (v & 1)) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "ReleaseSRWLockShared 0x%llx: tidak dikunci bersama", (unsigned long long)l); }
    wr64(c, l, v - 2); if (v == 2) pthread_cond_broadcast(&g_cv); pthread_mutex_unlock(&g_mx);
}

/* ---------- condition variable: generasi di tabel samping (memori guest tidak diubah, sama dengan Windows
   yang menyimpan daftar penunggu sendiri; WakeAll tanpa penunggu tidak meninggalkan jejak) ---------- */
#define CV_SLOTS 1024
static struct { uint64_t cv, gen; } g_cvt[CV_SLOTS];
static uint64_t *cv_gen(uint64_t cv) {
    uint32_t h = (uint32_t)((cv * 0x9E3779B97F4A7C15ull) >> 54) & (CV_SLOTS - 1);
    for (uint32_t i = 0; i < CV_SLOTS; i++) {
        uint32_t k = (h + i) & (CV_SLOTS - 1);
        if (g_cvt[k].cv == cv || g_cvt[k].cv == 0) { g_cvt[k].cv = cv; return &g_cvt[k].gen; }
    }
    return NULL;
}
void imp_KERNEL32_InitializeConditionVariable(cpu_t *c) { wr64(c, A(0), 0); }
static void cv_wake(uint64_t cv) {
    pthread_mutex_lock(&g_mx);
    uint64_t *g = cv_gen(cv); if (g) (*g)++;          /* bangunkan semua: WakeConditionVariable boleh bangun palsu */
    pthread_cond_broadcast(&g_cv); pthread_mutex_unlock(&g_mx);
}
void imp_KERNEL32_WakeAllConditionVariable(cpu_t *c) { cv_wake(A(0)); }
void imp_KERNEL32_WakeConditionVariable(cpu_t *c) { cv_wake(A(0)); }
void w32_mt_WakeAllConditionVariable(cpu_t *c) { cv_wake(A(0)); }
/* lepas kunci, tunggu generasi berubah atau waktu habis, ambil kunci lagi */
static uint32_t cv_sleep(cpu_t *c, uint64_t cv, uint64_t lock, uint32_t ms, int kind /* 0 CS, 1 SRW excl, 2 SRW shared */) {
    struct timespec dl; if (ms != INFINITE_MS) deadline(&dl, ms);
    pthread_mutex_lock(&g_mx);
    uint64_t *g = cv_gen(cv);
    if (!g) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "tabel condition variable penuh"); }
    uint64_t gen0 = *g; uint32_t rec = 0;
    if (kind == 0) { rec = rd32(c, lock + 12); if (rd64(c, lock + 16) != t_tid || !rec) { pthread_mutex_unlock(&g_mx); rt_trapf(c, "SleepConditionVariableCS: CS tidak dimiliki"); }
                     wr32(c, lock + 12, 0); wr64(c, lock + 16, 0); }
    else if (kind == 1) wr64(c, lock, 0);
    else wr64(c, lock, rd64(c, lock) - 2);
    pthread_cond_broadcast(&g_cv);
    int woke = 1;
    while (*g == gen0) if (ms == 0 || !cv_wait(ms, &dl)) { woke = 0; break; }
    if (kind == 0) { while (rd64(c, lock + 16) != 0) pthread_cond_wait(&g_cv, &g_mx); wr64(c, lock + 16, t_tid); wr32(c, lock + 12, rec); }
    else if (kind == 1) { while (rd64(c, lock) != 0) pthread_cond_wait(&g_cv, &g_mx); wr64(c, lock, 1); }
    else { while (rd64(c, lock) == 1) pthread_cond_wait(&g_cv, &g_mx); wr64(c, lock, rd64(c, lock) + 2); }
    pthread_mutex_unlock(&g_mx);
    return woke;
}
uint32_t w32_mt_SleepConditionVariableCS(cpu_t *c) { return cv_sleep(c, A(0), A(1), (uint32_t)A(2), 0); }
void imp_KERNEL32_SleepConditionVariableCS(cpu_t *c) { RET32(cv_sleep(c, A(0), A(1), (uint32_t)A(2), 0)); }
void imp_KERNEL32_SleepConditionVariableSRW(cpu_t *c) { RET32(cv_sleep(c, A(0), A(1), (uint32_t)A(2), (A(3) & 1) ? 2 : 1)); }

/* ---------- TLS / FLS dinamis: TEB.TlsSlots[64] milik thread pemanggil ---------- */
void imp_KERNEL32_TlsAlloc(cpu_t *c) {
    pthread_mutex_lock(&g_mx);
    uint32_t k = 0; while (k < 64 && (g_tls_bitmap >> k & 1)) k++;
    if (k < 64) g_tls_bitmap |= 1ull << k;
    pthread_mutex_unlock(&g_mx);
    RET32(k < 64 ? k : 0xFFFFFFFFu);   /* TLS_OUT_OF_INDEXES */
}
void imp_KERNEL32_TlsFree(cpu_t *c) { uint32_t k = (uint32_t)A(0); pthread_mutex_lock(&g_mx); int ok = k < 64 && (g_tls_bitmap >> k & 1); if (ok) g_tls_bitmap &= ~(1ull << k); pthread_mutex_unlock(&g_mx); RET32(ok); }
void imp_KERNEL32_TlsGetValue(cpu_t *c) { uint32_t k = (uint32_t)A(0); if (k >= 64) rt_trapf(c, "TlsGetValue(%u): slot ekspansi belum dimodelkan", k); RET(rd64(c, c->gs_base + MT_TEB_TLSSLOTS + 8ull * k)); }
void imp_KERNEL32_TlsSetValue(cpu_t *c) { uint32_t k = (uint32_t)A(0); if (k >= 64) rt_trapf(c, "TlsSetValue(%u): slot ekspansi belum dimodelkan", k); wr64(c, c->gs_base + MT_TEB_TLSSLOTS + 8ull * k, A(1)); RET32(1); }
void imp_KERNEL32_FlsAlloc(cpu_t *c) {
    pthread_mutex_lock(&g_mx);
    uint32_t k = 63; while (k > 0 && ((g_tls_bitmap | g_fls_bitmap) >> k & 1)) k--;   /* dari atas agar tidak bentrok TlsAlloc */
    int ok = !((g_tls_bitmap | g_fls_bitmap) >> k & 1);
    if (ok) { g_fls_bitmap |= 1ull << k; g_tls_bitmap |= 1ull << k; g_fls_cb[k] = A(0); }
    pthread_mutex_unlock(&g_mx);
    RET32(ok ? k : 0xFFFFFFFFu);
}
void imp_KERNEL32_FlsGetValue(cpu_t *c) { imp_KERNEL32_TlsGetValue(c); }
void imp_KERNEL32_FlsSetValue(cpu_t *c) { imp_KERNEL32_TlsSetValue(c); }
void imp_KERNEL32_FlsFree(cpu_t *c) {
    uint32_t k = (uint32_t)A(0);
    pthread_mutex_lock(&g_mx); int ok = k < 64 && (g_fls_bitmap >> k & 1); uint64_t cb = ok ? g_fls_cb[k] : 0;
    if (ok) { g_fls_bitmap &= ~(1ull << k); g_tls_bitmap &= ~(1ull << k); g_fls_cb[k] = 0; }
    pthread_mutex_unlock(&g_mx);
    if (ok && cb) { uint64_t v = rd64(c, c->gs_base + MT_TEB_TLSSLOTS + 8ull * k); if (v) w32_rec_call_on(c, cb, v, 0, 0, 0); }
    RET32(ok);
}

/* jumlah objek thread yang masih berjalan (laporan) */
int w32_mt_running(void) {
    int n = 0; pthread_mutex_lock(&g_mx);
    for (int k = 0; k < MT_MAX_OBJ; k++) if (g_obj[k].kind == O_THREAD && !g_obj[k].done) n++;
    pthread_mutex_unlock(&g_mx); return n;
}
uint64_t w32_mt_now_ns(void) { return now_ns(); }

/* TEB + TLS statis untuk thread utama (harness), sama dengan yang dibuat untuk thread baru. */
void w32_mt_main_teb(uint64_t teb, uint32_t tid, uint64_t stack_lo, uint64_t stack_hi) {
    t_tid = tid; tls_setup(teb, tid, stack_lo, stack_hi);
}
