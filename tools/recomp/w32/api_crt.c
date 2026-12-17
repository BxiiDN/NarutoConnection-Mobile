/*
 * UCRT: string, ctype, konversi, utilitas, lingkungan, locale (impor satu sumber; lihat gen_api.py).
 * Semantik mengikuti UCRT Windows, bukan libc host: long 32 bit, wchar_t 16 bit, locale "C", fungsi _s
 * memanggil invalid parameter handler (bawaan Windows: menghentikan proses) -> trap dengan nama fungsi.
 */
#include "api.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define W_EINVAL 22
#define W_ERANGE 34
#define W_STRUNCATE 80
_Noreturn static void invalid(const char *fn) { w32_api_fatal("%s: parameter tidak valid (invalid parameter handler UCRT menghentikan proses)", fn); }

/* errno per thread di halaman TEB guest (TEB + 0xF000): alamatnya terlihat game lewat _errno() */
static i32 *errno_p(void) { return (i32 *)(uintptr_t)(w32_teb() + 0xF000); }
void w32_set_errno(i32 e) { *errno_p() = e; }
/*@ api-ms-win-crt-runtime-l1-1-0 _errno */
API i32 *c__errno(void) { return errno_p(); }

/* ---- ctype (locale "C"; nilai di luar 0..255 selain EOF = parameter tidak valid di debug CRT, di sini 0) ---- */
static int cls(i32 c, int m) {
    if (c < 0 || c > 127) return 0;
    static const u16 T[128] = {
        0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x28,0x28,0x28,0x28,0x28,0x20,0x20,
        0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
        0x48,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,
        0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x10,0x10,0x10,0x10,0x10,0x10,
        0x10,0x81,0x81,0x81,0x81,0x81,0x81,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,
        0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x10,0x10,0x10,0x10,0x10,
        0x10,0x82,0x82,0x82,0x82,0x82,0x82,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,
        0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x10,0x10,0x10,0x10,0x20 };
    return T[c] & m;
}
/* bit UCRT (tabel locale "C": huruf hanya _UPPER/_LOWER [+_HEX], tanpa _ALPHA 0x100; diukur M8): _UPPER 1, _LOWER 2, _DIGIT 4, _SPACE 8, _PUNCT 0x10, _CONTROL 0x20, _BLANK 0x40, _HEX 0x80, _ALPHA 0x100 */
/*@ api-ms-win-crt-string-l1-1-0 isdigit */
API i32 c_isdigit(i32 c) { return cls(c, 4); }
/*@ api-ms-win-crt-string-l1-1-0 isspace */
API i32 c_isspace(i32 c) { return cls(c, 8); }
/*@ api-ms-win-crt-string-l1-1-0 isalpha */
API i32 c_isalpha(i32 c) { return cls(c, 0x103); }
/*@ api-ms-win-crt-string-l1-1-0 isalnum */
API i32 c_isalnum(i32 c) { return cls(c, 0x107); }
/*@ api-ms-win-crt-string-l1-1-0 isupper */
API i32 c_isupper(i32 c) { return cls(c, 1); }
/*@ api-ms-win-crt-string-l1-1-0 islower */
API i32 c_islower(i32 c) { return cls(c, 2); }
/*@ api-ms-win-crt-string-l1-1-0 isxdigit */
API i32 c_isxdigit(i32 c) { return cls(c, 0x80); }
/*@ api-ms-win-crt-string-l1-1-0 ispunct */
API i32 c_ispunct(i32 c) { return cls(c, 0x10); }
/*@ api-ms-win-crt-string-l1-1-0 iscntrl */
API i32 c_iscntrl(i32 c) { return cls(c, 0x20); }
/*@ api-ms-win-crt-string-l1-1-0 isgraph */
API i32 c_isgraph(i32 c) { return cls(c, 0x117); }
/*@ api-ms-win-crt-string-l1-1-0 isprint */
API i32 c_isprint(i32 c) { return cls(c, 0x157); }
/*@ api-ms-win-crt-string-l1-1-0 tolower */
API i32 c_tolower(i32 c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
/*@ api-ms-win-crt-string-l1-1-0 toupper */
API i32 c_toupper(i32 c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int lo(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* ---- string sempit ---- */
/*@ api-ms-win-crt-string-l1-1-0 strlen */
API u64 c_strlen(const char *s) { return strlen(s); }
/*@ api-ms-win-crt-string-l1-1-0 strcmp */
API i32 c_strcmp(const u8 *a, const u8 *b) { while (*a && *a == *b) a++, b++; return *a < *b ? -1 : *a > *b; }
/*@ api-ms-win-crt-string-l1-1-0 strcoll */
API i32 c_strcoll(const u8 *a, const u8 *b) { return c_strcmp(a, b); }
/*@ api-ms-win-crt-string-l1-1-0 _stricmp */
API i32 c__stricmp(const u8 *a, const u8 *b) { int x, y; do { x = lo(*a++); y = lo(*b++); } while (x && x == y); return x - y; }
/*@ api-ms-win-crt-string-l1-1-0 _strnicmp */
API i32 c__strnicmp(const u8 *a, const u8 *b, u64 n) { int x = 0, y = 0; while (n--) { x = lo(*a++); y = lo(*b++); if (!x || x != y) break; } return x - y; }
/*@ api-ms-win-crt-string-l1-1-0 strcspn */
API u64 c_strcspn(const char *s, const char *r) { return strcspn(s, r); }
/*@ api-ms-win-crt-string-l1-1-0 strspn */
API u64 c_strspn(const char *s, const char *r) { return strspn(s, r); }
/*@ api-ms-win-crt-string-l1-1-0 strpbrk */
API char *c_strpbrk(const char *s, const char *r) { return strpbrk(s, r); }
/*@ api-ms-win-crt-string-l1-1-0 strncat */
API char *c_strncat(char *d, const char *s, u64 n) { return strncat(d, s, n); }
/*@ api-ms-win-crt-string-l1-1-0 _strdup */
API char *c__strdup(const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1; char *d = (char *)(uintptr_t)w32_malloc(n); if (d) memcpy(d, s, n); return d;
}
static char *tok(char *s, const char *d, char **ctx) {
    if (!s) s = *ctx;
    if (!s) return NULL;
    s += strspn(s, d);
    if (!*s) { *ctx = s; return NULL; }
    char *e = s + strcspn(s, d);
    if (*e) *e++ = 0;
    *ctx = e; return s;
}
static _Thread_local char *t_strtok;
/*@ api-ms-win-crt-string-l1-1-0 strtok */
API char *c_strtok(char *s, const char *d) { return tok(s, d, &t_strtok); }
/*@ api-ms-win-crt-string-l1-1-0 strtok_s */
API char *c_strtok_s(char *s, const char *d, char **ctx) { if (!ctx || !d || (!s && !*ctx)) invalid("strtok_s"); return tok(s, d, ctx); }
/*@ api-ms-win-crt-string-l1-1-0 strcpy_s */
API i32 c_strcpy_s(char *d, u64 n, const char *s) {
    if (!d || !n) invalid("strcpy_s");
    if (!s) { d[0] = 0; invalid("strcpy_s"); }
    size_t L = strlen(s); if (L >= n) { d[0] = 0; invalid("strcpy_s (buffer terlalu kecil)"); }
    memcpy(d, s, L + 1); return 0;
}
/*@ api-ms-win-crt-string-l1-1-0 strcat_s */
API i32 c_strcat_s(char *d, u64 n, const char *s) {
    if (!d || !n || !s) invalid("strcat_s");
    size_t a = strnlen(d, n); if (a == n) { d[0] = 0; invalid("strcat_s (tujuan tidak berakhir NUL)"); }
    size_t L = strlen(s); if (a + L >= n) { d[0] = 0; invalid("strcat_s (buffer terlalu kecil)"); }
    memcpy(d + a, s, L + 1); return 0;
}
#define TRUNC ((u64)-1)
/*@ api-ms-win-crt-string-l1-1-0 strncpy_s */
API i32 c_strncpy_s(char *d, u64 n, const char *s, u64 cnt) {
    if (!cnt && !d && !n) return 0;
    if (!d || !n) invalid("strncpy_s");
    if (!cnt) { d[0] = 0; return 0; }
    if (!s) { d[0] = 0; invalid("strncpy_s"); }
    size_t L = strnlen(s, cnt == TRUNC ? n : cnt);
    if (cnt == TRUNC && L >= n) { memcpy(d, s, n - 1); d[n - 1] = 0; return W_STRUNCATE; }
    if (L >= n) { d[0] = 0; invalid("strncpy_s (buffer terlalu kecil)"); }
    memcpy(d, s, L); d[L] = 0; return 0;
}
/*@ api-ms-win-crt-string-l1-1-0 strncat_s */
API i32 c_strncat_s(char *d, u64 n, const char *s, u64 cnt) {
    if (!d || !n) invalid("strncat_s");
    size_t a = strnlen(d, n); if (a == n) { d[0] = 0; invalid("strncat_s"); }
    if (!cnt) return 0;
    if (!s) { d[0] = 0; invalid("strncat_s"); }
    size_t L = strnlen(s, cnt == TRUNC ? n - a : cnt);
    if (cnt == TRUNC && a + L >= n) { memcpy(d + a, s, n - 1 - a); d[n - 1] = 0; return W_STRUNCATE; }
    if (a + L >= n) { d[0] = 0; invalid("strncat_s (buffer terlalu kecil)"); }
    memcpy(d + a, s, L); d[a + L] = 0; return 0;
}

/* ---- string lebar (wchar_t = u16) ---- */
static u16 wlo(u16 c) { return c >= 'A' && c <= 'Z' ? (u16)(c + 32) : c; }
/*@ api-ms-win-crt-string-l1-1-0 wcslen */
API u64 c_wcslen(const u16 *s) { return w16len(s); }
/*@ api-ms-win-crt-string-l1-1-0 wcsnlen */
API u64 c_wcsnlen(const u16 *s, u64 n) { u64 k = 0; while (k < n && s[k]) k++; return k; }
/*@ api-ms-win-crt-string-l1-1-0 wcscmp */
API i32 c_wcscmp(const u16 *a, const u16 *b) { while (*a && *a == *b) a++, b++; return *a < *b ? -1 : *a > *b; }
/*@ api-ms-win-crt-string-l1-1-0 wcscoll */
API i32 c_wcscoll(const u16 *a, const u16 *b) { return c_wcscmp(a, b); }
/*@ api-ms-win-crt-string-l1-1-0 _wcsicmp */
API i32 c__wcsicmp(const u16 *a, const u16 *b) { int x, y; do { x = wlo(*a++); y = wlo(*b++); } while (x && x == y); return x - y; }
/*@ api-ms-win-crt-string-l1-1-0 _wcsicoll */
API i32 c__wcsicoll(const u16 *a, const u16 *b) { return c__wcsicmp(a, b); }
/*@ api-ms-win-crt-string-l1-1-0 wcscpy_s */
API i32 c_wcscpy_s(u16 *d, u64 n, const u16 *s) {
    if (!d || !n) invalid("wcscpy_s");
    if (!s) { d[0] = 0; invalid("wcscpy_s"); }
    size_t L = w16len(s); if (L >= n) { d[0] = 0; invalid("wcscpy_s (buffer terlalu kecil)"); }
    memcpy(d, s, 2 * (L + 1)); return 0;
}
/*@ api-ms-win-crt-string-l1-1-0 wcscat_s */
API i32 c_wcscat_s(u16 *d, u64 n, const u16 *s) {
    if (!d || !n || !s) invalid("wcscat_s");
    size_t a = c_wcsnlen(d, n); if (a == n) { d[0] = 0; invalid("wcscat_s"); }
    size_t L = w16len(s); if (a + L >= n) { d[0] = 0; invalid("wcscat_s (buffer terlalu kecil)"); }
    memcpy(d + a, s, 2 * (L + 1)); return 0;
}
/*@ api-ms-win-crt-string-l1-1-0 wcsncpy_s */
API i32 c_wcsncpy_s(u16 *d, u64 n, const u16 *s, u64 cnt) {
    if (!cnt && !d && !n) return 0;
    if (!d || !n) invalid("wcsncpy_s");
    if (!cnt) { d[0] = 0; return 0; }
    if (!s) { d[0] = 0; invalid("wcsncpy_s"); }
    size_t L = c_wcsnlen(s, cnt == TRUNC ? n : cnt);
    if (cnt == TRUNC && L >= n) { memcpy(d, s, 2 * (n - 1)); d[n - 1] = 0; return W_STRUNCATE; }
    if (L >= n) { d[0] = 0; invalid("wcsncpy_s (buffer terlalu kecil)"); }
    memcpy(d, s, 2 * L); d[L] = 0; return 0;
}
/*@ VCRUNTIME140 wcsstr */
API const u16 *c_wcsstr(const u16 *h, const u16 *n) {
    if (!*n) return h;
    for (; *h; h++) { size_t i = 0; while (n[i] && h[i] == n[i]) i++; if (!n[i]) return h; }
    return NULL;
}

/* ---- konversi ---- */
static int digv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99; }
/* parser bilangan bulat UCRT: spasi, tanda, prefiks basis; overflow -> batas + ERANGE. width = 32 atau 64 */
static u64 parse_int(const void *s0, int wide, char **end, int base, int is_signed, int width) {
    const u8 *s8 = s0; const u16 *s16 = s0; size_t i = 0;
#define CH(k) (wide ? (int)s16[k] : (int)s8[k])
    if (base < 0 || base == 1 || base > 36) { if (end) *end = (char *)s0; w32_set_errno(W_EINVAL); return 0; }
    while (CH(i) == ' ' || (CH(i) >= 9 && CH(i) <= 13)) i++;
    int neg = 0; if (CH(i) == '-' || CH(i) == '+') { neg = CH(i) == '-'; i++; }
    if ((base == 0 || base == 16) && CH(i) == '0' && (CH(i + 1) == 'x' || CH(i + 1) == 'X')) {
        if (digv(CH(i + 2)) >= 16) { if (end) *end = (char *)s0; return 0; }   /* UCRT: "0x" tanpa digit = tidak ada konversi */
        i += 2; base = 16;
    }
    else if (base == 0) base = CH(i) == '0' ? 8 : 10;
    u64 lim = width == 64 ? UINT64_MAX : UINT32_MAX, v = 0; int any = 0, ovf = 0;
    for (; digv(CH(i)) < base; i++) {
        any = 1; u64 d = (u64)digv(CH(i));
        if (v > (lim - d) / (u64)base) ovf = 1; else v = v * (u64)base + d;
    }
    if (end) *end = (char *)(any ? (wide ? (const void *)(s16 + i) : (const void *)(s8 + i)) : s0);
#undef CH
    if (is_signed) {
        u64 maxp = width == 64 ? (u64)INT64_MAX : (u64)INT32_MAX;
        if (ovf || (!neg && v > maxp) || (neg && v > maxp + 1)) { w32_set_errno(W_ERANGE); return neg ? (width == 64 ? (u64)INT64_MIN : (u64)(i64)INT32_MIN) : maxp; }
        return neg ? (u64)(-(i64)v) : v;
    }
    if (ovf) { w32_set_errno(W_ERANGE); return lim; }
    return neg ? (width == 64 ? (u64)(-(i64)v) : (u64)(u32)(-(i32)(u32)v)) : v;
}
/*@ api-ms-win-crt-convert-l1-1-0 strtol */
API i32 c_strtol(const char *s, char **e, i32 b) { return (i32)parse_int(s, 0, e, b, 1, 32); }
/*@ api-ms-win-crt-convert-l1-1-0 strtoul */
API u32 c_strtoul(const char *s, char **e, i32 b) { return (u32)parse_int(s, 0, e, b, 0, 32); }
/*@ api-ms-win-crt-convert-l1-1-0 strtoll */
API i64 c_strtoll(const char *s, char **e, i32 b) { return (i64)parse_int(s, 0, e, b, 1, 64); }
/*@ api-ms-win-crt-convert-l1-1-0 strtoull */
API u64 c_strtoull(const char *s, char **e, i32 b) { return parse_int(s, 0, e, b, 0, 64); }
/*@ api-ms-win-crt-convert-l1-1-0 _strtoi64 */
API i64 c__strtoi64(const char *s, char **e, i32 b) { return (i64)parse_int(s, 0, e, b, 1, 64); }
/*@ api-ms-win-crt-convert-l1-1-0 _strtoui64 */
API u64 c__strtoui64(const char *s, char **e, i32 b) { return parse_int(s, 0, e, b, 0, 64); }
/*@ api-ms-win-crt-convert-l1-1-0 wcstol */
API i32 c_wcstol(const u16 *s, u16 **e, i32 b) { return (i32)parse_int(s, 1, (char **)e, b, 1, 32); }
/*@ api-ms-win-crt-convert-l1-1-0 _wtoi64 */
API i64 c__wtoi64(const u16 *s) { return (i64)parse_int(s, 1, NULL, 10, 1, 64); }
/*@ api-ms-win-crt-convert-l1-1-0 atoi */
API i32 c_atoi(const char *s) { return (i32)parse_int(s, 0, NULL, 10, 1, 32); }
/* strtod: UCRT membulatkan dengan benar (sejak VS2015), sama dengan strtod host; locale "C". */
static f64 ucrt_strtod(const char *s, char **e) {
    errno = 0; double v = strtod(s, e);
    if (errno == ERANGE && (isinf(v) || v == 0)) w32_set_errno(W_ERANGE);   /* subnormal: UCRT tidak memberi ERANGE */
    if (isnan(v)) { u64 b = 0x7FFFFFFFFFFFFFFFull | (signbit(v) ? 1ull << 63 : 0); memcpy(&v, &b, 8); }   /* NaN UCRT */
    return v;
}
/*@ api-ms-win-crt-convert-l1-1-0 strtod */
API f64 c_strtod(const char *s, char **e) { return ucrt_strtod(s, e); }
/*@ api-ms-win-crt-convert-l1-1-0 atof */
API f64 c_atof(const char *s) { return ucrt_strtod(s, NULL); }
static i32 itoa_core(u64 v, int neg, void *buf, u64 n, i32 radix, int wide, const char *fn) {
    if (!buf || !n) invalid(fn);
    if (radix < 2 || radix > 36) { if (wide) ((u16 *)buf)[0] = 0; else ((char *)buf)[0] = 0; invalid(fn); }
    char t[72]; int k = 0;
    do { int d = (int)(v % (u64)radix); t[k++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= (u64)radix; } while (v);
    if (neg) t[k++] = '-';
    if ((u64)k + 1 > n) { if (wide) ((u16 *)buf)[0] = 0; else ((char *)buf)[0] = 0; invalid(fn); }
    for (int i = 0; i < k; i++) { char ch = t[k - 1 - i]; if (wide) ((u16 *)buf)[i] = (u16)ch; else ((char *)buf)[i] = ch; }
    if (wide) ((u16 *)buf)[k] = 0; else ((char *)buf)[k] = 0;
    return 0;
}
/*@ api-ms-win-crt-convert-l1-1-0 _itoa_s */
API i32 c__itoa_s(i32 v, char *buf, u64 n, i32 radix) { int neg = radix == 10 && v < 0; return itoa_core(neg ? (u64)(-(i64)v) : (u64)(u32)v, neg, buf, n, radix, 0, "_itoa_s"); }
/*@ api-ms-win-crt-convert-l1-1-0 _itow_s */
API i32 c__itow_s(i32 v, u16 *buf, u64 n, i32 radix) { int neg = radix == 10 && v < 0; return itoa_core(neg ? (u64)(-(i64)v) : (u64)(u32)v, neg, buf, n, radix, 1, "_itow_s"); }
/* locale "C": byte -> unit 1:1 */
/*@ api-ms-win-crt-convert-l1-1-0 mbstowcs */
API u64 c_mbstowcs(u16 *d, const u8 *s, u64 n) {
    u64 L = strlen((const char *)s);
    if (!d) return L;
    u64 k = 0; for (; k < n && s[k]; k++) d[k] = s[k];
    if (k < n) d[k] = 0;
    return k;
}
/*@ api-ms-win-crt-convert-l1-1-0 wcstombs_s */
API i32 c_wcstombs_s(u64 *ret, char *d, u64 dn, const u16 *s, u64 cnt) {
    if (!s || (!d && dn)) invalid("wcstombs_s");
    u64 L = w16len(s); if (cnt != TRUNC && L > cnt) L = cnt;
    for (u64 i = 0; i < L; i++) if (s[i] > 0xFF) { if (d && dn) d[0] = 0; w32_set_errno(42 /* EILSEQ */); if (ret) *ret = (u64)-1; return 42; }
    if (!d) { if (ret) *ret = L + 1; return 0; }
    if (L + 1 > dn) { if (cnt == TRUNC) { L = dn - 1; for (u64 i = 0; i < L; i++) d[i] = (char)s[i]; d[L] = 0; if (ret) *ret = dn; return W_STRUNCATE; }
                      d[0] = 0; invalid("wcstombs_s (buffer terlalu kecil)"); }
    for (u64 i = 0; i < L; i++) d[i] = (char)s[i];
    d[L] = 0; if (ret) *ret = L + 1; return 0;
}
/* _ecvt_s: digit desimal 'count' signifikan, posisi titik desimal dan tanda */
/*@ api-ms-win-crt-convert-l1-1-0 _ecvt_s */
API i32 c__ecvt_s(char *buf, u64 n, f64 v, i32 count, i32 *dec, i32 *sign) {
    if (!buf || !n || !dec || !sign) invalid("_ecvt_s");
    if ((u64)(count > 0 ? count : 1) + 1 > n) { buf[0] = 0; invalid("_ecvt_s (buffer terlalu kecil)"); }
    *sign = signbit(v) ? 1 : 0; v = fabs(v);
    if (count <= 0) { buf[0] = 0; *dec = 0; return 0; }   /* tidak ada digit */
    if (v == 0) { memset(buf, '0', (size_t)count); buf[count] = 0; *dec = 0; return 0; }
    char t[400]; snprintf(t, sizeof t, "%.*e", count - 1, v);
    char *e = strchr(t, 'e'); int x = atoi(e + 1); int k = 0;
    for (char *p = t; p < e; p++) if (*p >= '0' && *p <= '9') buf[k++] = *p;
    buf[k] = 0; *dec = x + 1;
    return 0;
}

/* ---- utilitas ---- */
static _Thread_local u32 t_rand = 1;
/*@ api-ms-win-crt-utility-l1-1-0 srand */
API void c_srand(u32 s) { t_rand = s; }
/*@ api-ms-win-crt-utility-l1-1-0 rand */
API i32 c_rand(void) { t_rand = t_rand * 214013u + 2531011u; return (i32)((t_rand >> 16) & 0x7FFF); }
/* qsort deterministik (pembanding guest dipanggil dalam urutan yang sama di x86 dan ARM64): heapsort tidak
   dipakai karena urutan elemen sama berbeda; quicksort median-of-3 + insertion sort kecil seperti UCRT. */
static void swapb(u8 *a, u8 *b, u64 w) { while (w--) { u8 t = *a; *a++ = *b; *b++ = t; } }
static i32 cmpg(u64 fn, const void *a, const void *b) { return (i32)w32_guest_call(fn, (u64)(uintptr_t)a, (u64)(uintptr_t)b, 0, 0); }
static void qs(u8 *base, u64 n, u64 w, u64 fn) {
    while (n > 8) {
        u8 *lo_ = base, *hi = base + (n - 1) * w, *mid = base + (n / 2) * w;
        if (cmpg(fn, lo_, mid) > 0) swapb(lo_, mid, w);
        if (cmpg(fn, lo_, hi) > 0) swapb(lo_, hi, w);
        if (cmpg(fn, mid, hi) > 0) swapb(mid, hi, w);
        u8 *l = lo_, *h = hi;
        for (;;) {
            if (mid > l) { do l += w; while (l < mid && cmpg(fn, l, mid) <= 0); }
            if (mid <= l) { do l += w; while (l <= hi && cmpg(fn, l, mid) <= 0); }
            do h -= w; while (h > mid && cmpg(fn, h, mid) > 0);
            if (h < l) break;
            swapb(l, h, w);
            if (mid == h) mid = l;
        }
        h += w;
        if (mid < h) { do h -= w; while (h > mid && cmpg(fn, h, mid) == 0); }
        if (mid >= h) { do h -= w; while (h > lo_ && cmpg(fn, h, mid) == 0); }
        u64 nl = h < lo_ ? 0 : (u64)(h - lo_) / w + 1, nr = l > hi ? 0 : (u64)(hi - l) / w + 1;
        if (nl < nr) { qs(lo_, nl, w, fn); base = l; n = nr; } else { qs(l, nr, w, fn); base = lo_; n = nl; }
    }
    for (u64 i = 1; i < n; i++)
        for (u64 j = i; j > 0 && cmpg(fn, base + (j - 1) * w, base + j * w) > 0; j--) swapb(base + (j - 1) * w, base + j * w, w);
}
/*@ api-ms-win-crt-utility-l1-1-0 qsort */
API void c_qsort(void *base, u64 n, u64 w, u64 cmp) { if (n > 1 && w) qs(base, n, w, cmp); }
/*@ api-ms-win-crt-utility-l1-1-0 bsearch_s */
API void *c_bsearch_s(const void *key, const void *base, u64 n, u64 w, u64 cmp, void *ctx) {
    if (!cmp || (n && (!base || !w))) invalid("bsearch_s");
    const u8 *b = base;
    while (n) {
        u64 h = n / 2; const u8 *m = b + h * w;
        i32 r = (i32)w32_guest_call(cmp, (u64)(uintptr_t)ctx, (u64)(uintptr_t)key, (u64)(uintptr_t)m, 0);
        if (!r) return (void *)m;
        if (r > 0) { b = m + w; n -= h + 1; } else n = h;
    }
    return NULL;
}

/* ---- lingkungan: proses game tidak menerima variabel lingkungan ---- */
/*@ api-ms-win-crt-environment-l1-1-0 getenv */
API char *c_getenv(const char *n) { if (!n) invalid("getenv"); return NULL; }
/*@ api-ms-win-crt-environment-l1-1-0 getenv_s */
API i32 c_getenv_s(u64 *req, char *buf, u64 n, const char *name) {
    if (!req || !name || (!buf && n)) invalid("getenv_s");
    *req = 0; if (buf && n) buf[0] = 0; return 0;
}

/* ---- locale: hanya "C" ---- */
static char *g_cname;
static char *cname(void) { if (!g_cname) { g_cname = (char *)(uintptr_t)w32_malloc(2); g_cname[0] = 'C'; g_cname[1] = 0; } return g_cname; }
/*@ api-ms-win-crt-locale-l1-1-0 setlocale */
API char *c_setlocale(i32 cat, const char *name) {
    if (cat < 0 || cat > 5) { w32_set_errno(W_EINVAL); return NULL; }
    if (!name || strcmp(name, "C") == 0) return cname();
    w32_api_fatal("setlocale(%d, \"%s\"): hanya locale \"C\" yang dimodelkan", cat, name);
}
/*@ api-ms-win-crt-locale-l1-1-0 ___mb_cur_max_func */
API i32 c____mb_cur_max_func(void) { return 1; }
/* struct lconv UCRT: 10 char*, 8 char, 10 wchar_t* (152 byte) */
static u8 *g_lconv;
/*@ api-ms-win-crt-locale-l1-1-0 localeconv */
API void *c_localeconv(void) {
    if (!g_lconv) {
        g_lconv = (u8 *)(uintptr_t)w32_malloc(152 + 16);
        char *s = (char *)(g_lconv + 152); s[0] = '.'; s[1] = 0; s[2] = 0;   /* "." dan "" */
        u16 *ws = (u16 *)(uintptr_t)w32_malloc(8); ws[0] = '.'; ws[1] = 0; ws[2] = 0;
        u64 p[10]; for (int i = 0; i < 10; i++) p[i] = (u64)(uintptr_t)(i == 0 ? s : s + 2);
        memcpy(g_lconv, p, 80); memset(g_lconv + 80, 0x7F /* CHAR_MAX */, 8);
        u64 w[10]; for (int i = 0; i < 10; i++) w[i] = (u64)(uintptr_t)(i == 0 ? ws : ws + 2);
        memcpy(g_lconv + 88, w, 80);
    }
    return g_lconv;
}
/*@ api-ms-win-crt-locale-l1-1-0 _create_locale */
API void *c__create_locale(i32 cat, const char *name) {
    if (!name || strcmp(name, "C") != 0) w32_api_fatal("_create_locale(%d, \"%s\"): hanya locale \"C\" yang dimodelkan", cat, name ? name : "(null)");
    void *p = (void *)(uintptr_t)w32_malloc(16); memset(p, 0, 16); return p;
}
