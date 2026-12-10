/* Dukungan TLS statis minimal (pengganti tlssup.c CRT MSVC): direktori TLS, indeks, dan larik callback. */
typedef unsigned long long u64;
typedef void (*cb_t)(void *, unsigned, void *);
unsigned int _tls_index = 0;
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) char _tls_start = 0;
__declspec(allocate(".tls$ZZZ")) char _tls_end = 0;
#pragma section(".CRT$XLA", read)
#pragma section(".CRT$XLB", read)
#pragma section(".CRT$XLZ", read)
void tls_cb(void *, unsigned, void *);
__declspec(allocate(".CRT$XLA")) cb_t __xl_a = 0;
__declspec(allocate(".CRT$XLB")) cb_t __xl_b = tls_cb;
__declspec(allocate(".CRT$XLZ")) cb_t __xl_z = 0;
typedef struct { u64 start, end, index, callbacks; unsigned zero, ch; } tlsdir_t;
const tlsdir_t _tls_used = { (u64)&_tls_start, (u64)&_tls_end, (u64)&_tls_index, (u64)(&__xl_a + 1), 0, 0 };
