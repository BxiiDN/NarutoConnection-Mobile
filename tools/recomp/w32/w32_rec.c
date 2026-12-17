#define _GNU_SOURCE   /* PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP (glibc) */
/* Wrapper impor untuk kode hasil rekompilasi: argumen menurut ABI Windows x64 dari cpu_t. */
#include "recomp_rt.h"
#include "w32.h"
#include <stdio.h>
#include <stdlib.h>
#define A(n) rt_arg(c, n)
#define RET(v) (c->r[0] = (uint64_t)(v))
#define RET32(v) (c->r[0] = (uint64_t)(uint32_t)(v))
#ifdef W32_MT
#include <pthread.h>
/* w32.c (heap, VirtualAlloc, jam, status CRT) ditulis untuk satu thread: di build multi-thread semua pemanggilannya
   lewat wrapper ini diserialkan dengan satu kunci rekursif. Fungsi yang bisa memblokir ada di w32_mt.c. */
static pthread_mutex_t g_big = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
#define BIG(x) do { pthread_mutex_lock(&g_big); x; pthread_mutex_unlock(&g_big); } while (0)
#else
#define BIG(x) do { x; } while (0)
#endif

void imp_KERNEL32_VirtualAlloc(cpu_t *c) { BIG(RET(w32_VirtualAlloc(A(0), A(1), (uint32_t)A(2), (uint32_t)A(3)));); }
void imp_KERNEL32_VirtualFree(cpu_t *c) { BIG(RET32(w32_VirtualFree(A(0), A(1), (uint32_t)A(2)));); }
void imp_KERNEL32_VirtualQuery(cpu_t *c) { BIG(RET(w32_VirtualQuery(A(0), A(1), A(2)));); }
void imp_KERNEL32_GetSystemInfo(cpu_t *c) { w32_GetSystemInfo(A(0)); }
void imp_KERNEL32_IsProcessorFeaturePresent(cpu_t *c) { RET32(w32_IsProcessorFeaturePresent((uint32_t)A(0))); }
void imp_KERNEL32_GetCurrentProcess(cpu_t *c) { RET(w32_GetCurrentProcess()); }
#ifndef W32_MT
void imp_KERNEL32_GetCurrentThreadId(cpu_t *c) { RET32(w32_GetCurrentThreadId()); }
#endif
#ifndef W32_MT
void imp_KERNEL32_InitializeCriticalSection(cpu_t *c) { w32_InitializeCriticalSection(A(0)); }
#endif
#ifndef W32_MT
void imp_KERNEL32_EnterCriticalSection(cpu_t *c) { w32_EnterCriticalSection(A(0)); }
#endif
#ifndef W32_MT
void imp_KERNEL32_LeaveCriticalSection(cpu_t *c) { w32_LeaveCriticalSection(A(0)); }
#endif
#ifndef W32_MT
void imp_KERNEL32_DeleteCriticalSection(cpu_t *c) { w32_DeleteCriticalSection(A(0)); }
#endif
#ifndef W32_MT
void imp_KERNEL32_SetEvent(cpu_t *c) { RET32(w32_SetEvent(A(0))); }
#endif
#ifndef W32_MT
void imp_KERNEL32_ResetEvent(cpu_t *c) { RET32(w32_ResetEvent(A(0))); }
#endif
#ifndef W32_MT
void imp_KERNEL32_WaitForSingleObjectEx(cpu_t *c) { RET32(w32_WaitForSingleObjectEx(A(0), (uint32_t)A(1), (uint32_t)A(2))); }
#endif
#ifndef W32_MT
void imp_KERNEL32_Sleep(cpu_t *c) { w32_Sleep((uint32_t)A(0)); }
#endif
void imp_VCRUNTIME140_memcpy(cpu_t *c) {
    uint64_t d = A(0), s = A(1), n = A(2);
    for (uint64_t i = 0; i < n; i++) wr8(c, d + i, rd8(c, s + i));
    RET(d);
}
void imp_VCRUNTIME140_memset(cpu_t *c) {
    uint64_t d = A(0), n = A(2); uint8_t v = (uint8_t)A(1);
    for (uint64_t i = 0; i < n; i++) wr8(c, d + i, v);
    RET(d);
}
void imp_VCRUNTIME140__purecall(cpu_t *c) { rt_trapf(c, "_purecall: pemanggilan fungsi virtual murni (fatal di Windows juga)"); }
void imp_api_ms_win_crt_heap_l1_1_0_malloc(cpu_t *c) { BIG(RET(w32_malloc(A(0)));); }
void imp_api_ms_win_crt_heap_l1_1_0_free(cpu_t *c) { BIG(w32_free(A(0));); }
void imp_api_ms_win_crt_heap_l1_1_0__aligned_malloc(cpu_t *c) { BIG(RET(w32_aligned_malloc(A(0), A(1)));); }
void imp_api_ms_win_crt_heap_l1_1_0__aligned_free(cpu_t *c) { BIG(w32_aligned_free(A(0));); }
void imp_api_ms_win_crt_math_l1_1_0_ceilf(cpu_t *c) { c->x[0][0] = w32_ceilf((uint32_t)c->x[0][0]); c->x[0][1] = 0; }
void imp_api_ms_win_crt_runtime_l1_1_0__crt_atexit(cpu_t *c) { RET32(w32_crt_atexit(A(0))); }
void imp_api_ms_win_crt_runtime_l1_1_0__register_onexit_function(cpu_t *c) { RET32(w32_register_onexit_function(A(0), A(1))); }
void imp_api_ms_win_crt_runtime_l1_1_0_abort(cpu_t *c) { rt_trapf(c, "abort() dipanggil game"); }
void imp_api_ms_win_crt_stdio_l1_1_0___acrt_iob_func(cpu_t *c) { RET(w32_acrt_iob_func((uint32_t)A(0))); }
void imp_api_ms_win_crt_stdio_l1_1_0___stdio_common_vfprintf(cpu_t *c) { RET32(w32_stdio_common_vfprintf(A(0), A(1), A(2), A(3), A(4))); }

/* Akses memori untuk lapisan w32 dari sisi rekompilasi */
static _Thread_local cpu_t *CC;   /* cpu guest thread pemanggil */
static void m_rd(uint64_t va, void *p, size_t n) { for (size_t i = 0; i < n; i++) ((uint8_t *)p)[i] = rd8(CC, va + i); }
static void m_wr(uint64_t va, const void *p, size_t n) { for (size_t i = 0; i < n; i++) wr8(CC, va + i, ((const uint8_t *)p)[i]); }
static int m_commit(uint64_t va, uint64_t n) { return rt_map(va, n, 1); }
static _Noreturn void m_fatal(const char *msg) { rt_trapf(CC, "impor: %s", msg); }

/* ---- startup CRT ---- */
void imp_KERNEL32_GetModuleHandleW(cpu_t *c) { RET(w32_GetModuleHandleW(A(0))); }
void imp_KERNEL32_GetProcAddress(cpu_t *c) { RET(w32_GetProcAddress(A(0), A(1))); }
#ifndef W32_MT
void imp_KERNEL32_InitializeCriticalSectionAndSpinCount(cpu_t *c) { RET32(w32_InitializeCriticalSectionAndSpinCount(A(0), (uint32_t)A(1))); }
#endif
void imp_KERNEL32_InitializeSListHead(cpu_t *c) { w32_InitializeSListHead(A(0)); }
void imp_KERNEL32_GetStartupInfoW(cpu_t *c) { w32_GetStartupInfoW(A(0)); }
void imp_KERNEL32_IsDebuggerPresent(cpu_t *c) { RET32(w32_IsDebuggerPresent()); }
void imp_KERNEL32_SetUnhandledExceptionFilter(cpu_t *c) { RET(w32_SetUnhandledExceptionFilter(A(0))); }
void imp_KERNEL32_GetSystemTimeAsFileTime(cpu_t *c) { BIG(w32_GetSystemTimeAsFileTime(A(0));); }
void imp_KERNEL32_QueryPerformanceCounter(cpu_t *c) { BIG(RET32(w32_QueryPerformanceCounter(A(0)));); }
void imp_KERNEL32_QueryPerformanceFrequency(cpu_t *c) { RET32(w32_QueryPerformanceFrequency(A(0))); }
void imp_KERNEL32_GetCurrentProcessId(cpu_t *c) { RET32(w32_GetCurrentProcessId()); }
#ifndef W32_MT
void imp_KERNEL32_CreateEventW(cpu_t *c) { RET(w32_CreateEventW(A(0), (uint32_t)A(1), (uint32_t)A(2), A(3))); }
#endif
#ifndef W32_MT
int w32_fs_is_handle(uint64_t h) __attribute__((weak)); int w32_fs_close(uint64_t h) __attribute__((weak));
void imp_KERNEL32_CloseHandle(cpu_t *c) { if (w32_fs_is_handle && w32_fs_is_handle(A(0))) { RET32(w32_fs_close(A(0))); return; } RET32(w32_CloseHandle(A(0))); }
#endif
void imp_api_ms_win_crt_runtime_l1_1_0__set_app_type(cpu_t *c) { w32_set_app_type((uint32_t)A(0)); }
void imp_api_ms_win_crt_locale_l1_1_0__configthreadlocale(cpu_t *c) { RET32(w32_configthreadlocale((int32_t)A(0))); }
void imp_api_ms_win_crt_math_l1_1_0___setusermatherr(cpu_t *c) { w32_setusermatherr(A(0)); }
void imp_api_ms_win_crt_runtime_l1_1_0__configure_wide_argv(cpu_t *c) { RET32(w32_configure_wide_argv((uint32_t)A(0))); }
void imp_api_ms_win_crt_runtime_l1_1_0__initialize_wide_environment(cpu_t *c) { RET32(w32_initialize_wide_environment()); }
void imp_api_ms_win_crt_runtime_l1_1_0__initialize_onexit_table(cpu_t *c) { RET32(w32_initialize_onexit_table(A(0))); }
void imp_api_ms_win_crt_runtime_l1_1_0__initterm(cpu_t *c) { w32_initterm(A(0), A(1)); }
void imp_api_ms_win_crt_runtime_l1_1_0__initterm_e(cpu_t *c) { RET32(w32_initterm_e(A(0), A(1))); }
void imp_api_ms_win_crt_runtime_l1_1_0__register_thread_local_exe_atexit_callback(cpu_t *c) { w32_register_thread_local_exe_atexit_callback(A(0)); }
void imp_api_ms_win_crt_runtime_l1_1_0__get_wide_winmain_command_line(cpu_t *c) { RET(w32_get_wide_winmain_command_line()); }
void imp_api_ms_win_crt_stdio_l1_1_0___p__commode(cpu_t *c) { RET(w32_p_commode()); }
void imp_api_ms_win_crt_stdio_l1_1_0__set_fmode(cpu_t *c) { RET32(w32_set_fmode((int32_t)A(0))); }
void imp_api_ms_win_crt_runtime_l1_1_0__cexit(cpu_t *c) { (void)c; w32_exit("_cexit", 0); }
void imp_api_ms_win_crt_runtime_l1_1_0__exit(cpu_t *c) { w32_exit("_exit", (int32_t)A(0)); }
void imp_api_ms_win_crt_runtime_l1_1_0_exit(cpu_t *c) { w32_exit("exit", (int32_t)A(0)); }

void imp_api_ms_win_crt_stdio_l1_1_0___stdio_common_vsprintf(cpu_t *c) { RET32(w32_stdio_common_vsprintf(A(0), A(1), A(2), A(3), A(4), A(5))); }
void imp_VCRUNTIME140_memmove(cpu_t *c) { RET(w32_memmove(A(0), A(1), A(2))); }
void imp_VCRUNTIME140_memchr(cpu_t *c) { RET(w32_memchr(A(0), (uint32_t)A(1), A(2))); }
void imp_VCRUNTIME140_memcmp(cpu_t *c) { RET32(w32_memcmp(A(0), A(1), A(2))); }
void imp_VCRUNTIME140_strchr(cpu_t *c) { RET(w32_strchr(A(0), (uint32_t)A(1))); }
void imp_VCRUNTIME140_strrchr(cpu_t *c) { RET(w32_strrchr(A(0), (uint32_t)A(1))); }
void imp_VCRUNTIME140_strstr(cpu_t *c) { RET(w32_strstr(A(0), A(1))); }
void imp_api_ms_win_crt_string_l1_1_0_strncmp(cpu_t *c) { RET32(w32_strncmp(A(0), A(1), A(2))); }
void imp_api_ms_win_crt_string_l1_1_0_strncpy(cpu_t *c) { RET(w32_strncpy(A(0), A(1), A(2))); }
void imp_api_ms_win_crt_heap_l1_1_0__set_new_mode(cpu_t *c) { RET32(w32_set_new_mode((int32_t)A(0))); }
void imp_api_ms_win_crt_math_l1_1_0_fmodf(cpu_t *c) { c->x[0][0] = w32_fmodf((uint32_t)c->x[0][0], (uint32_t)c->x[1][0]); c->x[0][1] = 0; }
void imp_api_ms_win_crt_math_l1_1_0_lrintf(cpu_t *c) { RET32(w32_lrintf((uint32_t)c->x[0][0])); }
void imp_api_ms_win_crt_runtime_l1_1_0_terminate(cpu_t *c) { rt_trapf(c, "std::terminate() dipanggil game"); }
void imp_KERNEL32_TerminateProcess(cpu_t *c) { rt_trapf(c, "TerminateProcess(0x%llx, %u) dipanggil game", (unsigned long long)A(0), (unsigned)A(1)); }
void imp_MSVCP140_mfa9213fba7(cpu_t *c) { rt_trapf(c, "std::_Xlength_error: pengecualian C++ (penanganan exception belum dimodelkan)"); }
void imp_MSVCP140_m82870670e1(cpu_t *c) { rt_trapf(c, "std::_Xout_of_range: pengecualian C++ (penanganan exception belum dimodelkan)"); }

void imp_KERNEL32_LoadLibraryA(cpu_t *c) { RET(w32_LoadLibraryA(A(0))); }
void imp_WINMM_timeGetTime(cpu_t *c) { BIG(RET32(w32_timeGetTime());); }

void imp_KERNEL32_GetTickCount(cpu_t *c) { BIG(RET32(w32_GetTickCount());); }
/* CPU virtual */
void rt_cpuid(cpu_t *c) {
    uint32_t o[4]; w32_cpuid((uint32_t)c->r[0], (uint32_t)c->r[1], o);
    c->r[0] = o[0]; c->r[3] = o[1]; c->r[1] = o[2]; c->r[2] = o[3];
}
void rt_xgetbv(cpu_t *c) { rt_trapf(c, "xgetbv: #UD (profil CPU virtual tidak mengiklankan OSXSAVE)"); }

/* Fungsi dinamis hasil GetProcAddress */
int rt_dispatch_extern(cpu_t *c, uint64_t t, uint64_t from) {
    (void)from;
    if (t < W32_DYN_BASE || (t - W32_DYN_BASE) % W32_STEP || (t - W32_DYN_BASE) / W32_STEP >= W32_NDYN) return 0;
    switch ((int)((t - W32_DYN_BASE) / W32_STEP)) {
#ifdef W32_MT
    case W32_DYN_WakeAllConditionVariable: { void w32_mt_WakeAllConditionVariable(cpu_t *); w32_mt_WakeAllConditionVariable(c); } break;
    case W32_DYN_SleepConditionVariableCS: { uint32_t w32_mt_SleepConditionVariableCS(cpu_t *); RET32(w32_mt_SleepConditionVariableCS(c)); } break;
    case W32_DYN_InitializeCriticalSectionAndSpinCount: { void imp_KERNEL32_InitializeCriticalSectionAndSpinCount(cpu_t *); imp_KERNEL32_InitializeCriticalSectionAndSpinCount(c); } break;
#else
    case W32_DYN_WakeAllConditionVariable: w32_WakeAllConditionVariable(A(0)); break;
    case W32_DYN_SleepConditionVariableCS: RET32(w32_SleepConditionVariableCS(A(0), A(1), (uint32_t)A(2))); break;
    case W32_DYN_InitializeCriticalSectionAndSpinCount: RET32(w32_InitializeCriticalSectionAndSpinCount(A(0), (uint32_t)A(1))); break;
#endif
    }
    return 1;
}

/* Panggilan guest dari dalam impor: rsp guest -0x28 (shadow + perataan), push alamat kembali sentinel. */
void recomp_dispatch(cpu_t *c, uint64_t t, uint64_t from);
uint64_t w32_rec_call_on(cpu_t *c, uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3) {
    cpu_t *saved = CC; CC = c;
    uint64_t sp = c->r[4];
    c->r[1] = a0; c->r[2] = a1; c->r[8] = a2; c->r[9] = a3;
    c->r[4] = sp - 0x28 - 8; wr64(c, c->r[4], RECOMP_RET_SENTINEL);
    recomp_dispatch(c, fn, c->csn ? c->cs[(c->csn - 1) % RT_CS_DEPTH] : 0);
    if (c->last_ret != RECOMP_RET_SENTINEL) rt_trapf(c, "panggilan guest 0x%llx kembali ke alamat salah", (unsigned long long)fn);
    if (c->r[4] != sp - 0x28) rt_trapf(c, "panggilan guest 0x%llx: rsp tidak seimbang", (unsigned long long)fn);
    c->r[4] = sp;
    CC = saved ? saved : c;
    return c->r[0];
}
static uint64_t m_call(uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3) { return w32_rec_call_on(CC, fn, a0, a1, a2, a3); }
void w32_rec_stop(const char *why) __attribute__((weak));
static void m_stop(const char *why) {
    if (!w32_rec_stop) rt_trapf(CC, "titik pemeriksaan tanpa handler: %s", why);
    w32_rec_stop(why); abort();
}

void w32_rec_init(cpu_t *c, const w32_config_t *cfg) {
    static w32_mem_t m = { m_rd, m_wr, m_commit, m_fatal, m_call, m_stop };
    CC = c; w32_init(&m, cfg);
}

/* Diagnosis (NSCM_WATCH): which _initterm entry is running when the watched address is written. */
void rt_watch_note(void) {
    fprintf(stderr, "  initializer berjalan: 0x%llx (ke-%llu, xc=%d)\n", (unsigned long long)w32_progress.initterm_next,
            (unsigned long long)w32_progress.initterm_done, w32_progress.in_xc);
}
