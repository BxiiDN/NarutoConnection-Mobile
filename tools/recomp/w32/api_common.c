/* Bantuan bersama impor satu sumber: error terakhir di TEB, fatal, string UTF-16. */
#include "api.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#ifdef W32_REF
/* referensi dikompilasi dengan -masm=intel */
u32 w32_get_last_error(void) { u32 v; __asm__ volatile("mov %0, dword ptr gs:[0x68]" : "=r"(v)); return v; }
void w32_set_last_error(u32 e) { __asm__ volatile("mov dword ptr gs:[0x68], %0" : : "r"(e) : "memory"); }
u64 w32_teb(void) { u64 v; __asm__ volatile("mov %0, qword ptr gs:[0x30]" : "=r"(v)); return v; }
_Noreturn void w32_api_fatal(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); fprintf(stderr, "TRAP: "); vfprintf(stderr, fmt, ap); fprintf(stderr, "\n"); va_end(ap); _exit(3);
}
#else
#include "recomp_rt.h"
cpu_t *rt_current(void);
u32 w32_get_last_error(void) { cpu_t *c = rt_current(); return c && c->gs_base ? *(u32 *)(uintptr_t)(c->gs_base + 0x68) : 0; }
void w32_set_last_error(u32 e) { cpu_t *c = rt_current(); if (c && c->gs_base) *(u32 *)(uintptr_t)(c->gs_base + 0x68) = e; }
u64 w32_teb(void) { cpu_t *c = rt_current(); if (!c || !c->gs_base) w32_api_fatal("impor membutuhkan TEB tetapi thread belum punya TEB"); return c->gs_base; }
_Noreturn void w32_api_fatal(const char *fmt, ...) {
    char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    rt_trapf(rt_current(), "%s", b);
}
#endif
size_t w16len(const u16 *s) { size_t n = 0; while (s[n]) n++; return n; }
int w16cmp(const u16 *a, const u16 *b) { while (*a && *a == *b) a++, b++; return (int)*a - (int)*b; }
size_t w16_to_utf8(const u16 *s, char *o, size_t n) {
    size_t k = 0;
    for (; *s; s++) {
        u32 u = *s;
        if (u >= 0xD800 && u < 0xDC00 && s[1] >= 0xDC00 && s[1] < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (s[1] - 0xDC00); s++; }
        char b[4]; int m;
        if (u < 0x80) { b[0] = (char)u; m = 1; } else if (u < 0x800) { b[0] = (char)(0xC0 | u >> 6); b[1] = (char)(0x80 | (u & 63)); m = 2; }
        else if (u < 0x10000) { b[0] = (char)(0xE0 | u >> 12); b[1] = (char)(0x80 | (u >> 6 & 63)); b[2] = (char)(0x80 | (u & 63)); m = 3; }
        else { b[0] = (char)(0xF0 | u >> 18); b[1] = (char)(0x80 | (u >> 12 & 63)); b[2] = (char)(0x80 | (u >> 6 & 63)); b[3] = (char)(0x80 | (u & 63)); m = 4; }
        if (k + (size_t)m + 1 > n) break;
        memcpy(o + k, b, (size_t)m); k += (size_t)m;
    }
    if (n) o[k] = 0;
    return k;
}
size_t utf8_to_w16(const char *s, u16 *o, size_t cap) {
    size_t k = 0; const unsigned char *u = (const unsigned char *)s;
    while (*u && k + 1 < cap) {
        u32 cp; int m;
        if (*u < 0x80) { cp = *u; m = 1; } else if ((*u >> 5) == 6) { cp = (*u & 31u) << 6 | (u[1] & 63u); m = 2; }
        else if ((*u >> 4) == 14) { cp = (*u & 15u) << 12 | (u[1] & 63u) << 6 | (u[2] & 63u); m = 3; }
        else { cp = (*u & 7u) << 18 | (u[1] & 63u) << 12 | (u[2] & 63u) << 6 | (u[3] & 63u); m = 4; }
        if (cp >= 0x10000) { if (k + 2 >= cap) break; cp -= 0x10000; o[k++] = (u16)(0xD800 + (cp >> 10)); o[k++] = (u16)(0xDC00 + (cp & 1023)); }
        else o[k++] = (u16)cp;
        u += m;
    }
    if (cap) o[k] = 0;
    return k;
}
