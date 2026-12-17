/* UCRT waktu (impor satu sumber). Jam dari w32_now_filetime (sintetis untuk uji, nyata di perangkat);
   zona waktu dari w32_env.tz_bias_min, tanpa daylight saving. struct tm MSVC = 9 int. */
#include "api.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct { i32 sec, min, hour, mday, mon, year, wday, yday, isdst; } wtm;
#define FT_UNIX 116444736000000000ull
#define MAX_T64 32535244799LL   /* 3000-12-31 23:59:59, batas _time64 UCRT */
#define MAX_LOCAL 43200          /* _gmtime64_s/_localtime64_s menerima +-12 jam di luar rentang (UCRT) */

static i64 days_from_civil(i64 y, u32 m, u32 d) {
    y -= m <= 2; i64 era = (y >= 0 ? y : y - 399) / 400; u32 yoe = (u32)(y - era * 400);
    u32 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; u32 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (i64)doe - 719468;
}
static int leap(i64 y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static void to_tm(i64 t, wtm *o) {
    i64 days = t / 86400, rem = t % 86400; if (rem < 0) { rem += 86400; days--; }
    o->hour = (i32)(rem / 3600); o->min = (i32)(rem / 60 % 60); o->sec = (i32)(rem % 60);
    o->wday = (i32)((((t / 86400) % 7) + 11) % 7);   /* UCRT: hari dihitung dengan pembagian terpotong ke nol (t=-1 -> Kamis), diukur M8 */
    i64 z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097; u32 doe = (u32)(z - era * 146097);
    u32 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; i64 y = (i64)yoe + era * 400;
    u32 doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    u32 d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9; y += m <= 2;
    o->mday = (i32)d; o->mon = (i32)m - 1; o->year = (i32)(y - 1900);
    o->yday = (i32)(days - days_from_civil(y, 1, 1)); o->isdst = 0;
}
/* normalisasi seperti mktime: bidang di luar rentang dibawa ke bidang di atasnya */
static i64 from_tm(wtm *t) {
    i64 mon = t->mon, y = (i64)t->year + 1900 + (mon >= 0 ? mon / 12 : -((11 - mon) / 12));
    mon = ((mon % 12) + 12) % 12;
    i64 days = days_from_civil(y, (u32)mon + 1, 1) + t->mday - 1;
    return days * 86400 + (i64)t->hour * 3600 + (i64)t->min * 60 + t->sec;
}
static i64 now_t(void) { return (i64)((w32_now_filetime() - FT_UNIX) / 10000000ull); }

/*@ api-ms-win-crt-time-l1-1-0 _time64 */
API i64 t__time64(i64 *p) { i64 t = now_t(); if (p) *p = t; return t; }
/* clock(): milidetik sejak proses mulai (CLOCKS_PER_SEC = 1000 di Windows) */
static u64 g_clock0; static int g_clock_set;
/*@ api-ms-win-crt-time-l1-1-0 clock */
API i32 t_clock(void) {
    u64 ft = w32_now_filetime();
    if (!g_clock_set) { g_clock0 = ft; g_clock_set = 1; }
    return (i32)((ft - g_clock0) / 10000);
}
/*@ api-ms-win-crt-time-l1-1-0 _difftime64 */
API f64 t__difftime64(i64 a, i64 b) { return (f64)(a - b); }
/*@ api-ms-win-crt-time-l1-1-0 _gmtime64_s */
API i32 t__gmtime64_s(wtm *o, const i64 *t) {
    if (!o) w32_api_fatal("_gmtime64_s: parameter tidak valid");
    if (!t || *t < -MAX_LOCAL || *t > MAX_T64 + MAX_LOCAL) { memset(o, 0xFF, sizeof *o); w32_set_errno(22); return 22; }
    to_tm(*t, o); return 0;
}
/*@ api-ms-win-crt-time-l1-1-0 _localtime64_s */
API i32 t__localtime64_s(wtm *o, const i64 *t) {
    if (!o) w32_api_fatal("_localtime64_s: parameter tidak valid");
    if (!t || *t < -MAX_LOCAL || *t > MAX_T64 + MAX_LOCAL) { memset(o, 0xFF, sizeof *o); w32_set_errno(22); return 22; }
    to_tm(*t - (i64)w32_env.tz_bias_min * 60, o); return 0;
}
/* _gmtime64/_localtime64 mengembalikan buffer per thread milik CRT (di heap guest) */
static _Thread_local wtm *t_tmbuf;
static wtm *tmbuf(void) { if (!t_tmbuf) t_tmbuf = (wtm *)(uintptr_t)w32_malloc(sizeof(wtm)); return t_tmbuf; }
/*@ api-ms-win-crt-time-l1-1-0 _gmtime64 */
API wtm *t__gmtime64(const i64 *t) { wtm *b = tmbuf(); return t__gmtime64_s(b, t) ? NULL : b; }
/*@ api-ms-win-crt-time-l1-1-0 _localtime64 */
API wtm *t__localtime64(const i64 *t) { wtm *b = tmbuf(); return t__localtime64_s(b, t) ? NULL : b; }
/*@ api-ms-win-crt-time-l1-1-0 _mkgmtime64 */
API i64 t__mkgmtime64(wtm *t) {
    i64 v = from_tm(t);
    if (v < -43200 || v > MAX_T64) { w32_set_errno(22); return -1; }
    to_tm(v, t); return v;
}
/*@ api-ms-win-crt-time-l1-1-0 _mktime64 */
API i64 t__mktime64(wtm *t) {
    i64 v = from_tm(t) + (i64)w32_env.tz_bias_min * 60;
    if (v < 0 || v > MAX_T64) { w32_set_errno(22); return -1; }
    to_tm(v - (i64)w32_env.tz_bias_min * 60, t); return v;
}
/* struct __timeb64: time i64, millitm u16, timezone i16 (menit barat UTC), dstflag i16 */
/*@ api-ms-win-crt-time-l1-1-0 _ftime64 */
API void t__ftime64(u8 *tb) {
    u64 ft = w32_now_filetime() - FT_UNIX; i64 s = (i64)(ft / 10000000ull); u16 ms = (u16)(ft / 10000 % 1000);
    i16 tz = (i16)w32_env.tz_bias_min, dst = 0;
    memcpy(tb, &s, 8); memcpy(tb + 8, &ms, 2); memcpy(tb + 10, &tz, 2); memcpy(tb + 12, &dst, 2);
}
/* strftime locale "C" (nama hari/bulan Inggris; %c = "%a %b %e %H:%M:%S %Y", %#x tanggal panjang; diukur M8 terhadap Windows) */
static const char *DAYS[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char *MONS[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static size_t ftime_r(char *o, size_t n, const char *f, const wtm *t);
static int put(char *o, size_t n, size_t *k, const char *s) { size_t L = strlen(s); if (*k + L >= n) return 0; memcpy(o + *k, s, L); *k += L; return 1; }
static size_t ftime_r(char *o, size_t n, const char *f, const wtm *t) {
    size_t k = 0; char b[64];
    for (; *f; f++) {
        if (*f != '%') { if (k + 1 >= n) return 0; o[k++] = *f; continue; }
        f++; int alt = 0; if (*f == '#') { alt = 1; f++; }
        if ((*f == 'a' || *f == 'A') && (t->wday < 0 || t->wday > 6)) w32_api_fatal("strftime: tm_wday di luar rentang");
        if ((*f == 'b' || *f == 'B' || *f == 'm') && (t->mon < 0 || t->mon > 11)) w32_api_fatal("strftime: tm_mon di luar rentang");
        switch (*f) {
        case 'a': snprintf(b, sizeof b, "%.3s", DAYS[t->wday]); break;
        case 'A': snprintf(b, sizeof b, "%s", DAYS[t->wday]); break;
        case 'b': case 'h': snprintf(b, sizeof b, "%.3s", MONS[t->mon]); break;
        case 'B': snprintf(b, sizeof b, "%s", MONS[t->mon]); break;
        case 'c': { size_t r = ftime_r(b, sizeof b, alt ? "%A, %B %d, %Y %H:%M:%S" : "%a %b %e %H:%M:%S %Y", t); if (!r) return 0; break; }
        case 'd': snprintf(b, sizeof b, "%02d", t->mday); break;
        case 'e': snprintf(b, sizeof b, "%2d", t->mday); break;
        case 'H': snprintf(b, sizeof b, "%02d", t->hour); break;
        case 'I': snprintf(b, sizeof b, "%02d", t->hour % 12 ? t->hour % 12 : 12); break;
        case 'j': snprintf(b, sizeof b, "%03d", t->yday + 1); break;
        case 'm': snprintf(b, sizeof b, "%02d", t->mon + 1); break;
        case 'M': snprintf(b, sizeof b, "%02d", t->min); break;
        case 'p': snprintf(b, sizeof b, "%s", t->hour < 12 ? "AM" : "PM"); break;
        case 'S': snprintf(b, sizeof b, "%02d", t->sec); break;
        case 'w': snprintf(b, sizeof b, "%d", t->wday); break;
        case 'x': if (alt) { if (!ftime_r(b, sizeof b, "%A, %B %d, %Y", t)) return 0; break; } /* fallthrough */
        case 'D': snprintf(b, sizeof b, "%02d/%02d/%02d", t->mon + 1, t->mday, (t->year + 1900) % 100); break;
        case 'X': case 'T': snprintf(b, sizeof b, "%02d:%02d:%02d", t->hour, t->min, t->sec); break;
        case 'y': snprintf(b, sizeof b, "%02d", (t->year + 1900) % 100); break;
        case 'Y': snprintf(b, sizeof b, "%d", t->year + 1900); break;
        case 'F': snprintf(b, sizeof b, "%d-%02d-%02d", t->year + 1900, t->mon + 1, t->mday); break;
        case 'R': snprintf(b, sizeof b, "%02d:%02d", t->hour, t->min); break;
        case 'z': snprintf(b, sizeof b, "%c%02d%02d", w32_env.tz_bias_min > 0 ? '-' : '+', abs(w32_env.tz_bias_min) / 60, abs(w32_env.tz_bias_min) % 60); break;
        case 'Z': snprintf(b, sizeof b, "Coordinated Universal Time"); break;
        case 'n': snprintf(b, sizeof b, "\n"); break;
        case 't': snprintf(b, sizeof b, "\t"); break;
        case '%': snprintf(b, sizeof b, "%%"); break;
        default: w32_api_fatal("strftime: penentu %%%c belum dimodelkan", *f);
        }
        /* '#' pada penentu angka: buang nol di depan (UCRT) */
        if (alt && strchr("dHIjmMSUwWyY", *f)) { char *p = b; while (p[0] == '0' && p[1]) p++; memmove(b, p, strlen(p) + 1); }
        if (!put(o, n, &k, b)) return 0;
    }
    if (k >= n) return 0;
    o[k] = 0; return k;
}
/*@ api-ms-win-crt-time-l1-1-0 strftime */
API u64 t_strftime(char *o, u64 n, const char *f, const wtm *t) {
    if (!o || !n || !f || !t) w32_api_fatal("strftime: parameter tidak valid");
    size_t r = ftime_r(o, n, f, t); if (!r) { o[0] = 0; w32_set_errno(34); }
    return r;
}
