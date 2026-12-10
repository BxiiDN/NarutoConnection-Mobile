// M8: uji kesesuaian Win32/UCRT milik proyek (bukan kode game). Dijalankan:
//   - di Windows asli (KERNEL32/UCRT sungguhan) -> kebenaran acuan,
//   - lewat hasil rekompilasi (host x86-64 dan ARM64 Pad 6) di atas lapisan w32/api_*.c.
// Setiap pemeriksaan mencatat "tag nilai". Tag berawalan "u:" = bit hasil floating point transenden (dibandingkan
// dalam ULP), lainnya harus sama persis.
typedef unsigned long long u64; typedef long long i64; typedef unsigned int u32; typedef int i32;
typedef unsigned short u16; typedef unsigned char u8; typedef u64 size_t_;
#define I extern "C" __declspec(dllimport)
#define EXPORT extern "C" __declspec(dllexport)
I void *GetStdHandle(u32); I int WriteFile(void *, const void *, u32, u32 *, void *);
I wchar_t *lstrcatW(wchar_t *, const wchar_t *);
I int MultiByteToWideChar(u32, u32, const char *, int, wchar_t *, int);
I int WideCharToMultiByte(u32, u32, const wchar_t *, int, char *, int, const char *, int *);
I int FileTimeToSystemTime(const u64 *, u16 *); I int SystemTimeToFileTime(const u16 *, u64 *);
I u64 VerSetConditionMask(u64, u32, u8); I u32 GetLastError(); I void SetLastError(u32);
I u32 ExpandEnvironmentStringsA(const char *, char *, u32);
I int isdigit(int); I int isspace(int); I int isalpha(int); I int isalnum(int); I int isupper(int); I int islower(int);
I int isxdigit(int); I int ispunct(int); I int iscntrl(int); I int isgraph(int); I int isprint(int); I int tolower(int); I int toupper(int);
I size_t_ strlen(const char *); I int strcmp(const char *, const char *); I int _stricmp(const char *, const char *);
I int _strnicmp(const char *, const char *, size_t_); I size_t_ strcspn(const char *, const char *); I size_t_ strspn(const char *, const char *);
I char *strpbrk(const char *, const char *); I char *strncat(char *, const char *, size_t_); I char *strtok(char *, const char *);
I char *strtok_s(char *, const char *, char **); I int strcpy_s(char *, size_t_, const char *); I int strcat_s(char *, size_t_, const char *);
I int strncpy_s(char *, size_t_, const char *, size_t_); I int strncat_s(char *, size_t_, const char *, size_t_);
I size_t_ wcslen(const wchar_t *); I size_t_ wcsnlen(const wchar_t *, size_t_); I int wcscmp(const wchar_t *, const wchar_t *);
I int _wcsicmp(const wchar_t *, const wchar_t *); I int wcscpy_s(wchar_t *, size_t_, const wchar_t *); I int wcscat_s(wchar_t *, size_t_, const wchar_t *);
I int wcsncpy_s(wchar_t *, size_t_, const wchar_t *, size_t_); I const wchar_t *wcsstr(const wchar_t *, const wchar_t *);
I long strtol(const char *, char **, int); I unsigned long strtoul(const char *, char **, int); I i64 strtoll(const char *, char **, int);
I u64 strtoull(const char *, char **, int); I i64 _strtoi64(const char *, char **, int); I u64 _strtoui64(const char *, char **, int);
I long wcstol(const wchar_t *, wchar_t **, int); I i64 _wtoi64(const wchar_t *); I int atoi(const char *); I double strtod(const char *, char **);
I double atof(const char *); I int _itoa_s(int, char *, size_t_, int); I int _itow_s(int, wchar_t *, size_t_, int);
I size_t_ mbstowcs(wchar_t *, const char *, size_t_); I int wcstombs_s(size_t_ *, char *, size_t_, const wchar_t *, size_t_);
I int _ecvt_s(char *, size_t_, double, int, int *, int *);
I void srand(u32); I int rand(); I void qsort(void *, size_t_, size_t_, int (*)(const void *, const void *));
I void *bsearch_s(const void *, const void *, size_t_, size_t_, int (*)(void *, const void *, const void *), void *);
I int *_errno();
struct tm_ { int sec, min, hour, mday, mon, year, wday, yday, isdst; };
I i64 _mkgmtime64(tm_ *); I int _gmtime64_s(tm_ *, const i64 *); I size_t_ strftime(char *, size_t_, const char *, const tm_ *); I double _difftime64(i64, i64);
I double sqrt(double); I float sqrtf(float); I double floor(double); I float floorf(float); I double ceil(double); I double fabs(double);
I double fmod(double, double); I float roundf(float); I double ldexp(double, int); I double frexp(double, int *); I double modf(double, double *);
I float modff(float, float *); I double sin(double); I double cos(double); I double tan(double); I double asin(double); I double acos(double);
I double atan(double); I double atan2(double, double); I double sinh(double); I double cosh(double); I double tanh(double); I double exp(double);
I double log(double); I double log10(double); I double pow(double, double); I float sinf(float); I float cosf(float); I float tanf(float);
I float asinf(float); I float acosf(float); I float atanf(float); I float atan2f(float, float); I float sinhf(float); I float coshf(float);
I float tanhf(float); I float expf(float); I float logf(float); I float log10f(float); I float powf(float, float);
I int _isnan(double); I int _finite(double); I short _dtest(double *);

extern "C" int _fltused = 0;   // penanda CRT untuk kode floating point (tanpa CRT statis)
// ---- pencatat ----
static char g_out[1 << 21]; static u32 g_len;
static void puts_(const char *s) { while (*s) g_out[g_len++] = *s++; }
static void hex(u64 v) { char b[17]; for (int i = 15; i >= 0; i--) { b[i] = "0123456789abcdef"[v & 15]; v >>= 4; } b[16] = 0; puts_(b); }
static void rec(const char *tag, u64 v) { puts_(tag); puts_(" "); hex(v); puts_("\n"); }
static void recn(const char *tag, int n, u64 v) { char t[64]; int k = 0; while (*tag) t[k++] = *tag++; t[k++] = '#'; char d[12]; int m = 0; u32 x = (u32)n; do d[m++] = (char)('0' + x % 10); while (x /= 10); while (m) t[k++] = d[--m]; t[k] = 0; rec(t, v); }
static u64 mix(u64 h, u64 v) { return (h ^ v) * 0x100000001B3ull; }
static u64 hs(u64 h, const char *s) { while (*s) h = mix(h, (u8)*s++); return mix(h, 0); }
static u64 hw(u64 h, const wchar_t *s) { while (*s) h = mix(h, (u16)*s++); return mix(h, 0); }
static u64 db(double d) { u64 u; __builtin_memcpy(&u, &d, 8); return u; }
static u64 fb(float f) { u32 u; __builtin_memcpy(&u, &f, 4); return u; }

static void t_ctype() {
    int (*F[])(int) = { isdigit, isspace, isalpha, isalnum, isupper, islower, isxdigit, ispunct, iscntrl, isgraph, isprint, tolower, toupper };
    for (int f = 0; f < 13; f++) for (int c = -1; c < 128; c++) { char t[24] = "ctype_"; t[6] = (char)('a' + f); t[7] = 0; recn(t, c + 1, (u32)F[f](c)); }
}
static void t_string() {
    const char *A[] = { "", "a", "abc", "abd", "ABC", "ab", "Zebra", "zebra", "hello world", "\x80\xff" };
    u64 h = 0;
    for (int i = 0; i < 10; i++) for (int j = 0; j < 10; j++) { h = mix(h, (u32)strcmp(A[i], A[j])); h = mix(h, (u32)_stricmp(A[i], A[j])); h = mix(h, (u32)_strnicmp(A[i], A[j], 2)); }
    rec("cmp", h);
    rec("strlen", strlen("hello world")); rec("strcspn", strcspn("hello, world", ",! ")); rec("strspn", strspn("aaabbc", "ab"));
    rec("strpbrk", (u64)(strpbrk("hello", "lo") - "hello" + 0) * 0 + (u64)(strpbrk("hello", "xyz") == 0));
    char b[64] = "abc"; strncat(b, "defgh", 3); rec("strncat", hs(0, b));
    char t[] = "  one,two;;three  four"; u64 th = 0; for (char *p = strtok(t, " ,;"); p; p = strtok(0, " ,;")) th = hs(th, p); rec("strtok", th);
    char t2[] = "a=1&b=2&&c"; char *ctx; u64 th2 = 0; for (char *p = strtok_s(t2, "&", &ctx); p; p = strtok_s(0, "&", &ctx)) th2 = hs(th2, p); rec("strtok_s", th2);
    char d[16]; u64 sh = 0;
    sh = mix(sh, (u32)strcpy_s(d, 16, "hello")); sh = hs(sh, d);
    sh = mix(sh, (u32)strcat_s(d, 16, " you")); sh = hs(sh, d);
    sh = mix(sh, (u32)strncpy_s(d, 16, "abcdefghij", 4)); sh = hs(sh, d);
    sh = mix(sh, (u32)strncpy_s(d, 8, "abcdefghij", (size_t_)-1)); sh = hs(sh, d);
    sh = mix(sh, (u32)strncpy_s(d, 16, "xy", 0)); sh = hs(sh, d);
    strcpy_s(d, 16, "12"); sh = mix(sh, (u32)strncat_s(d, 16, "3456", 2)); sh = hs(sh, d);
    sh = mix(sh, (u32)strncat_s(d, 8, "abcdefgh", (size_t_)-1)); sh = hs(sh, d);
    rec("str_s", sh);
    wchar_t w[32]; u64 wh = 0;
    wh = mix(wh, (u32)wcscpy_s(w, 32, L"Hello")); wh = mix(wh, (u32)wcscat_s(w, 32, L" W\u00e9rld")); wh = hw(wh, w);
    wh = mix(wh, wcslen(w)); wh = mix(wh, wcsnlen(w, 3)); wh = mix(wh, (u32)wcscmp(L"abc", L"abd")); wh = mix(wh, (u32)_wcsicmp(L"ABC", L"abd"));
    wh = mix(wh, (u32)wcsncpy_s(w, 4, L"abcdef", (size_t_)-1)); wh = hw(wh, w);
    wh = mix(wh, (u64)(wcsstr(L"needle in haystack", L"hay") != 0)); wh = mix(wh, (u64)(wcsstr(L"abc", L"x") == 0));
    wchar_t l[32] = L"C:\\NSUNSC"; lstrcatW(l, L"\\data"); wh = hw(wh, l);
    rec("wide", wh);
}
static void t_convert() {
    const char *S[] = { "0", "42", "-42", "  +17xyz", "0x1F", "0X", "077", "2147483647", "2147483648", "-2147483648", "-2147483649",
                        "4294967295", "4294967296", "9223372036854775807", "9223372036854775808", "-9223372036854775809",
                        "18446744073709551615", "18446744073709551616", "-1", "zz", "", "   ", "1e5", "z9" };
    int B[] = { 0, 10, 16, 8, 36, 2 };
    for (int b = 0; b < 6; b++) for (int i = 0; i < 24; i++) {
        char *e; char t[24] = "sX_"; t[3] = (char)('0' + b); t[5] = 0; int k = b * 100 + i;
        *_errno() = 0; t[4] = 'l'; u64 v = (u64)(u32)strtol(S[i], &e, B[b]); recn(t, k, v * 1000 + (u64)(e - S[i]) + ((u64)*_errno() << 56));
        *_errno() = 0; t[4] = 'u'; v = (u64)(u32)strtoul(S[i], &e, B[b]); recn(t, k, v * 1000 + (u64)(e - S[i]) + ((u64)*_errno() << 56));
        *_errno() = 0; t[4] = 'L'; v = (u64)strtoll(S[i], &e, B[b]); recn(t, k, v); t[4] = 'e'; recn(t, k, (u64)(e - S[i]) + ((u64)*_errno() << 32));
        *_errno() = 0; t[4] = 'U'; v = strtoull(S[i], &e, B[b]); recn(t, k, v); t[4] = 'f'; recn(t, k, (u64)(e - S[i]) + ((u64)*_errno() << 32));
    }
    u64 h = 0; for (int i = 0; i < 24; i++) { *_errno() = 0; h = mix(h, (u32)atoi(S[i])); } rec("atoi", h);
    wchar_t *we; rec("wcstol", mix((u64)(u32)wcstol(L"  -0x7fffffff", &we, 0), (u64)(we - L"  -0x7fffffff" + 0) * 0) ^ (u64)_wtoi64(L"-123456789012"));
    const char *D[] = { "0", "-0", "1.5", "3.14159265358979323846", "1e308", "1e309", "-1e-320", "2.2250738585072011e-308", "0x1.8p3", "inf", "-INF", "nan",
                        "123abc", ".5e-3", "4.9406564584124654e-324", "1.7976931348623157e308", "9007199254740993", "  -12.5e+2x" };
    for (int i = 0; i < 18; i++) { char *e; *_errno() = 0; double v = strtod(D[i], &e); recn("strtod", i, db(v)); recn("strtod_e", i, (u64)(e - D[i]) + ((u64)*_errno() << 32)); recn("atof", i, db(atof(D[i]))); }
    char b[40]; wchar_t wb[40]; h = 0;
    int V[] = { 0, 1, -1, 255, -255, 2147483647, (int)0x80000000, 123456 }; int R[] = { 10, 16, 2, 36, 8 };
    for (int v = 0; v < 8; v++) for (int r = 0; r < 5; r++) { _itoa_s(V[v], b, 40, R[r]); h = hs(h, b); _itow_s(V[v], wb, 40, R[r]); h = hw(h, wb); }
    rec("itoa", h);
    h = mix(0, mbstowcs(0, "abc\xe9", 0)); h = mix(h, mbstowcs(wb, "abc\xe9", 40)); h = hw(h, wb);
    size_t_ n; h = mix(h, (u32)wcstombs_s(&n, b, 40, L"hello", (size_t_)-1)); h = mix(h, n); h = hs(h, b);
    h = mix(h, (u32)wcstombs_s(&n, b, 4, L"hello", (size_t_)-1)); h = mix(h, n); h = hs(h, b);
    rec("mbcs", h);
    h = 0; double E[] = { 0.0, 1.0, -3.14159, 123456.789, 1e-10, 9.99999, 0.5 };
    for (int i = 0; i < 7; i++) for (int c = 1; c < 8; c += 3) { int dec, sg; _ecvt_s(b, 40, E[i], c, &dec, &sg); h = hs(h, b); h = mix(h, (u32)dec); h = mix(h, (u32)sg); }
    rec("ecvt", h);
}
static int g_ncmp;
static int cmp_int(const void *a, const void *b) { g_ncmp++; int x = *(const int *)a, y = *(const int *)b; return x < y ? -1 : x > y; }
static int cmp_ctx(void *ctx, const void *a, const void *b) { (*(int *)ctx)++; int x = *(const int *)a, y = *(const int *)b; return x < y ? -1 : x > y; }
static void t_util() {
    srand(42); u64 h = 0; for (int i = 0; i < 100; i++) h = mix(h, (u32)rand()); rec("rand42", h);
    srand(1); h = 0; for (int i = 0; i < 5; i++) h = mix(h, (u32)rand()); rec("rand1", h);
    int a[200]; u32 s = 12345; for (int i = 0; i < 200; i++) { s = s * 1103515245u + 12345u; a[i] = (int)(s >> 8) ^ i; }
    qsort(a, 200, 4, cmp_int); h = 0; for (int i = 0; i < 200; i++) h = mix(h, (u32)a[i]); rec("qsort", h);
    int ctx = 0, key = a[137]; int *f = (int *)bsearch_s(&key, a, 200, 4, cmp_ctx, &ctx);
    int key2 = a[3] + 1; int *g = (int *)bsearch_s(&key2, a, 200, 4, cmp_ctx, &ctx);
    rec("bsearch", (u64)(f - a) * 2 + (g == 0 || *g == key2));
}
static void t_time() {
    tm_ t = { 30, 45, 12, 15, 5, 124, 0, 0, 0 }; i64 v = _mkgmtime64(&t);
    u64 h = mix((u64)v, (u32)t.wday); h = mix(h, (u32)t.yday);
    tm_ n = { 70, 70, 25, 40, 14, 99, 0, 0, 0 }; i64 v2 = _mkgmtime64(&n);   // dinormalisasi
    h = mix(h, (u64)v2); h = mix(h, (u32)n.sec); h = mix(h, (u32)n.min); h = mix(h, (u32)n.hour); h = mix(h, (u32)n.mday); h = mix(h, (u32)n.mon); h = mix(h, (u32)n.year);
    i64 T[] = { 0, 86399, 951782400, 1709251199, 4102444800LL, 32535244799LL, -1, 32535244800LL };
    rec("mkgmtime", h);
    for (int i = 0; i < 8; i++) { tm_ o; int e = _gmtime64_s(&o, &T[i]); recn("gm_err", i, (u32)e); u64 v = ((u64)(u32)o.year << 40) | ((u64)(u32)o.mon << 32) | ((u64)(u32)o.mday << 24) | ((u64)(u32)o.wday << 16) | ((u64)(u32)o.yday << 4) | (u32)o.hour;
        if (!e) recn("gm", i, v); else recn("gm_bad", i, (u64)(u32)o.year); }
    char b[128] = {}; size_t_ r = strftime(b, 128, "%a %A %b %B %d %H:%M:%S %j %m %p %w %y %Y %x %X %c %%", &t); rec("strftime_n", r);
    for (int i = 0; i < 128; i += 8) { u64 v; __builtin_memcpy(&v, b + i, 8); recn("strftime", i / 8, v); }
    rec("strftime0", strftime(b, 5, "%Y-%m-%d", &t));
    tm_ t1 = { 5, 4, 3, 2, 0, 101, 2, 1, 0 }; char c1[128] = {}; rec("strftime_c1n", strftime(c1, 128, "%c|%x|%X|%I%p|%#d|%#x", &t1));
    for (int i = 0; i < 128; i += 8) { u64 v; __builtin_memcpy(&v, c1 + i, 8); recn("strftime_c1", i / 8, v); }
    rec("difftime", db(_difftime64(1000, 1)));
    u16 st[8]; u64 ft = 133500000000000000ull; FileTimeToSystemTime(&ft, st); h = 0; for (int i = 0; i < 8; i++) h = mix(h, st[i]);
    u64 ft2 = 0; SystemTimeToFileTime(st, &ft2); h = mix(h, ft2);
    u16 bad[8] = { 2023, 2, 0, 29, 0, 0, 0, 0 }; SetLastError(0); h = mix(h, (u32)SystemTimeToFileTime(bad, &ft2)); h = mix(h, GetLastError());
    rec("systime", h);
}
static void t_codepage() {
    const char *U[] = { "hello", "caf\xc3\xa9", "\xe6\x97\xa5\xe6\x9c\xac", "\xf0\x9f\x98\x80", "bad\xff", "\xc0\xaf", "\xed\xa0\x80", "trunc\xe6\x97",
                        "\xe0\x80\x80", "\xf4\x90\x80\x80", "\xf0\x80\x80\x80", "\xe0\xa0", "\xed\x9f\xbf", "\xe6\x97x", "\xed\xbf\xbfz", "\xf8\x88\x80\x80\x80",
                        "\xc2", "\xc2\xc2\xa9", "\xf0\x9f\x98", "\xf0\x9f\x98z", "\x80\x80", "\xe0\x9f\xbf", "\xf4\x8f\xbf\xbf", "\xf5\x80" };
    u64 h = 0; wchar_t w[64]; char b[64];
    for (int i = 0; i < 24; i++) {
        SetLastError(0); int n = MultiByteToWideChar(65001, 0, U[i], -1, w, 64); recn("m2w_n", i, (u32)n | (u64)GetLastError() << 32); if (n > 0) recn("m2w_s", i, hw(0, w));
        if (n > 0) for (int k = 0; k < n; k++) recn("m2w_c", i * 100 + k, (u16)w[k]);
        SetLastError(0); n = MultiByteToWideChar(65001, 8, U[i], -1, w, 64); recn("m2w_strict", i, (u32)n | (u64)GetLastError() << 32);
        recn("m2w_need", i, (u32)MultiByteToWideChar(65001, 0, U[i], -1, 0, 0));
        SetLastError(0); n = MultiByteToWideChar(0, 0, U[i], -1, w, 64); recn("m2w_acp", i, (u32)n); if (n > 0) for (int k = 0; k < n; k++) recn("m2w_acpc", i * 100 + k, (u16)w[k]);
    }
    rec("mb2wc", h);
    const wchar_t *W[] = { L"hello", L"caf\u00e9", L"\u65e5\u672c", L"\xd83d\xde00", L"lone\xd800x", L"\u20ac\u2122\u0152" };
    h = 0;
    for (int i = 0; i < 6; i++) {
        SetLastError(0); int n = WideCharToMultiByte(65001, 0, W[i], -1, b, 64, 0, 0); recn("w2m_n", i, (u32)n | (u64)GetLastError() << 32); if (n > 0) for (int k = 0; k < n; k++) recn("w2m_c", i * 100 + k, (u8)b[k]);
        int used = 7; n = WideCharToMultiByte(0, 0, W[i], -1, b, 64, 0, &used); recn("w2m_acp", i, (u32)n | (u64)(u32)used << 32); if (n > 0) for (int k = 0; k < n; k++) recn("w2m_acpc", i * 100 + k, (u8)b[k]);
        SetLastError(0); n = WideCharToMultiByte(65001, 0, W[i], -1, b, 2, 0, 0); recn("w2m_small", i, (u32)n | (u64)GetLastError() << 32);
    }
    rec("wc2mb", h);
    u64 m = VerSetConditionMask(0, 2, 3); m = VerSetConditionMask(m, 1, 3); m = VerSetConditionMask(m, 0x20, 3); rec("vermask", m);
    char e[64]; u32 n = ExpandEnvironmentStringsA("abc def", e, 64); rec("expand", hs(n, e));
}
static void t_math() {
    double X[] = { 0.0, -0.0, 0.5, 1.0, -1.0, 2.0, 3.14159265358979, 10.0, 100.5, 1e-5, -7.25, 1e10, 1e22, 709.0, -745.0 };
    float FX[] = { 0.0f, 0.5f, 1.0f, -1.0f, 2.5f, 3.14159f, 10.0f, 88.0f, -0.75f, 1e-3f };
    for (int i = 0; i < 15; i++) {
        double x = X[i], ip; int e; double fr = frexp(x, &e); double mf = modf(x, &ip);
        recn("sqrt", i, db(sqrt(fabs(x)))); recn("floor", i, db(floor(x))); recn("ceil", i, db(ceil(x))); recn("fabs", i, db(fabs(x)));
        recn("fmod", i, db(fmod(x, 0.75))); recn("ldexp", i, db(ldexp(x, 7))); recn("frexp", i, db(fr)); recn("frexp_e", i, (u32)e);
        recn("modf", i, db(mf)); recn("modf_i", i, db(ip)); recn("isnan", i, (u32)_isnan(x)); recn("finite", i, (u32)_finite(x)); recn("dtest", i, (u16)_dtest(&x));
    }
    for (int i = 0; i < 10; i++) { float ip; float mf = modff(FX[i], &ip); recn("sqrtf", i, fb(sqrtf(FX[i]))); recn("floorf", i, fb(floorf(FX[i]))); recn("roundf", i, fb(roundf(FX[i]))); recn("modff", i, fb(mf)); recn("modff_i", i, fb(ip)); }
    double sp[3] = { 0, 0, 0 }; sp[1] = 1.0 / sp[0]; sp[2] = sp[1] - sp[1];
    for (int i = 0; i < 3; i++) { recn("sp_isnan", i, (u32)_isnan(sp[i])); recn("sp_finite", i, (u32)_finite(sp[i])); recn("sp_dtest", i, (u16)_dtest(&sp[i])); recn("sp_bits", i, db(sp[i])); }
    double (*D1[])(double) = { sin, cos, tan, atan, sinh, cosh, tanh, exp };
    for (int f = 0; f < 8; f++) for (int i = 0; i < 15; i++) { char t[16] = "u:d1_"; t[5] = (char)('a' + f); t[6] = (char)('a' + i); t[7] = 0; rec(t, db(D1[f](X[i] * (f >= 4 ? 0.01 : 1)))); }
    double P[] = { 1e-300, 0.001, 0.5, 1.0, 2.0, 10.0, 12345.678, 1e300 };
    for (int i = 0; i < 8; i++) { char t[] = "u:lg_a"; t[5] = (char)('a' + i); rec(t, db(log(P[i]))); t[3] = 'l'; t[4] = 'x'; rec(t, db(log10(P[i]))); }
    double Q[] = { -1.0, -0.5, 0.0, 0.3, 0.999 };
    for (int i = 0; i < 5; i++) { char t[] = "u:as_a"; t[5] = (char)('a' + i); rec(t, db(asin(Q[i]))); t[3] = 'c'; rec(t, db(acos(Q[i]))); t[3] = 't'; rec(t, db(atan2(Q[i], 0.7))); }
    for (int i = 0; i < 8; i++) { char t[] = "u:pw_a"; t[5] = (char)('a' + i); rec(t, db(pow(P[i] < 1e200 ? P[i] : 2.0, 1.37))); }
    float (*F1[])(float) = { sinf, cosf, tanf, atanf, sinhf, coshf, tanhf, expf, logf, log10f, asinf, acosf };
    for (int f = 0; f < 12; f++) for (int i = 0; i < 10; i++) {
        float x = FX[i]; if (f >= 8) x = f >= 10 ? x / 4 : (x <= 0 ? 1.5f : x); if (f >= 4 && f <= 7) x *= 0.1f;
        char t[16] = "u:f1_"; t[5] = (char)('a' + f); t[6] = (char)('a' + i); t[7] = 0; rec(t, fb(F1[f](x)));
    }
    for (int i = 0; i < 10; i++) { char t[] = "u:fp_a"; t[5] = (char)('a' + i); rec(t, fb(powf(FX[i] < 0 ? 0.75f : FX[i], 2.2f))); t[3] = 'a'; rec(t, fb(atan2f(FX[i], 0.6f))); }
}
EXPORT u32 run_all() { g_len = 0; t_ctype(); t_string(); t_convert(); t_util(); t_time(); t_codepage(); t_math(); return g_len; }
EXPORT char *out_buf() { return g_out; }
EXPORT u32 m8_entry() { u32 n = run_all(), w; WriteFile(GetStdHandle((u32)-11), g_out, n, &w, 0); return 0; }
