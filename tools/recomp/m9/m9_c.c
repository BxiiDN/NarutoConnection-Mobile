/* M9: SEH (__C_specific_handler) dan setjmp/longjmp, kode C. */
#include <windows.h>
#include <setjmp.h>
#include "m9.h"
__declspec(noinline) int m9_c_seh_except(void (*cb)(int), int v) {
    int r = 0;
    __try { cb(v); r = 1; }
    __except (EXCEPTION_EXECUTE_HANDLER) { r = (int)GetExceptionCode(); }
    return r;
}
__declspec(noinline) int m9_c_seh_finally(void (*cb)(int), int v) {
    int r = 0;
    __try { cb(v); r = 2; }
    __finally { m9_log("finally abnormal", AbnormalTermination()); }
    return r;
}
static jmp_buf g_jb;
__declspec(noinline) static void jdeep2(int n) { if (m9_vol == 0) longjmp(g_jb, n * 3); }
__declspec(noinline) static void jdeep1(int n) { volatile int pad[20]; pad[0] = n; jdeep2(pad[0] + 1); m9_log("never", 0); }
__declspec(noinline) int m9_c_setjmp(int rounds) {
    volatile int acc = 0, i = 0;
    int r = setjmp(g_jb);
    acc += r;
    m9_log("setjmp ret", r);
    if (i < rounds) { i++; jdeep1(i * 10); }
    return acc;
}
