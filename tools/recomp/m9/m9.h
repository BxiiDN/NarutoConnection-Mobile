// M9: pencatat bersama (urutan kejadian = hasil uji; dibandingkan baris demi baris dengan Windows asli).
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
void m9_log(const char *ev, long long v);
void m9_logs(const char *ev, const char *s);
extern volatile int m9_vol;                 // selalu 0: mencegah compiler membuktikan throw/longjmp tidak terjadi
int m9_c_seh_except(void (*cb)(int), int v);
int m9_c_seh_finally(void (*cb)(int), int v);
int m9_c_setjmp(int rounds);
#ifdef __cplusplus
}
#endif
#define NOINLINE __declspec(noinline)
