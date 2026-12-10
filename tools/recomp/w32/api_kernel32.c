/* KERNEL32: proses, lingkungan, waktu, locale, string (impor satu sumber; lihat gen_api.py). */
#include "api.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

/* Konfigurasi lingkungan yang dilihat game. Bawaan = nilai tetap (uji deterministik, referensi == rekompilasi);
   launcher Android mengisi nilai nyata (jam, bahasa, memori, disk). */
w32_env_t w32_env = {
    .real_clock = 0,
    .locale = "en-US",
    .tz_bias_min = 0,
    .phys_total = 8ull << 30, .phys_avail = 4ull << 30,
    .disk_total = 128ull << 30, .disk_free = 32ull << 30,
};

static const char CWD[] = "C:\\NSUNSC";

/*@ KERNEL32 GetCurrentDirectoryW */
API u32 k_GetCurrentDirectoryW(u32 n, u16 *buf) {
    u32 L = (u32)(sizeof CWD - 1);
    if (n <= L) return L + 1;   /* ukuran yang dibutuhkan termasuk NUL */
    return (u32)utf8_to_w16(CWD, buf, n);
}

/*@ KERNEL32 lstrcatW */
API u16 *k_lstrcatW(u16 *d, const u16 *s) { u16 *p = d + w16len(d); while ((*p++ = *s++)) { } return d; }

static u16 *g_cmdline;
/*@ KERNEL32 GetCommandLineW */
API u16 *k_GetCommandLineW(void) {
    if (!g_cmdline) { static const char cl[] = "\"C:\\NSUNSC\\NSUNSC.exe\""; g_cmdline = (u16 *)(uintptr_t)w32_malloc(2 * sizeof cl); utf8_to_w16(cl, g_cmdline, sizeof cl); }
    return g_cmdline;
}

/* ---- waktu ---- */
#define FT_UNIX 116444736000000000ull
u64 w32_now_filetime(void) {           /* UTC, satuan 100 ns sejak 1601 */
    if (w32_env.real_clock) { struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); return FT_UNIX + (u64)ts.tv_sec * 10000000ull + (u64)ts.tv_nsec / 100; }
    u64 ft; w32_GetSystemTimeAsFileTime((u64)(uintptr_t)&ft); return ft;
}
/*@ KERNEL32 GetTickCount64 */
API u64 k_GetTickCount64(void) {
    if (w32_env.real_clock) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (u64)ts.tv_sec * 1000 + (u64)ts.tv_nsec / 1000000; }
    return w32_GetTickCount();
}
/* tanggal sipil <-> hari sejak 1970 (algoritma Howard Hinnant) */
static i64 days_from_civil(i64 y, u32 m, u32 d) {
    y -= m <= 2; i64 era = (y >= 0 ? y : y - 399) / 400; u32 yoe = (u32)(y - era * 400);
    u32 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; u32 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (i64)doe - 719468;
}
static void civil_from_days(i64 z, i64 *y, u32 *m, u32 *d) {
    z += 719468; i64 era = (z >= 0 ? z : z - 146096) / 146097; u32 doe = (u32)(z - era * 146097);
    u32 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; i64 yy = (i64)yoe + era * 400;
    u32 doy = doe - (365 * yoe + yoe / 4 - yoe / 100); u32 mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1; *m = mp < 10 ? mp + 3 : mp - 9; *y = yy + (*m <= 2);
}
typedef struct { u16 y, mo, dow, d, h, mi, s, ms; } SYSTEMTIME;
static int ft_to_st(u64 ft, SYSTEMTIME *st) {
    if (ft >> 63) return 0;
    i64 t = (i64)(ft / 10000) - (i64)(FT_UNIX / 10000);   /* ms sejak 1970 */
    i64 days = t >= 0 ? t / 86400000 : -((-t + 86399999) / 86400000); i64 rem = t - days * 86400000;
    i64 y; u32 m, d; civil_from_days(days, &y, &m, &d);
    st->y = (u16)y; st->mo = (u16)m; st->d = (u16)d; st->dow = (u16)(((days % 7) + 11) % 7);   /* 1970-01-01 = Kamis (4) */
    st->h = (u16)(rem / 3600000); st->mi = (u16)(rem / 60000 % 60); st->s = (u16)(rem / 1000 % 60); st->ms = (u16)(rem % 1000);
    return 1;
}
/*@ KERNEL32 FileTimeToSystemTime */
API i32 k_FileTimeToSystemTime(const u64 *ft, SYSTEMTIME *st) { return ft_to_st(*ft, st); }
/*@ KERNEL32 SystemTimeToFileTime */
API i32 k_SystemTimeToFileTime(const SYSTEMTIME *st, u64 *ft) {
    static const u8 dim[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    u32 leap = (st->y % 4 == 0 && st->y % 100) || st->y % 400 == 0;
    if (st->y < 1601 || st->y > 30827 || st->mo < 1 || st->mo > 12 || st->d < 1 || st->d > dim[st->mo - 1] + (st->mo == 2 ? leap : 0) ||
        st->h > 23 || st->mi > 59 || st->s > 59 || st->ms > 999) { w32_set_last_error(87); return 0; }
    i64 days = days_from_civil(st->y, st->mo, st->d);
    i64 ms = days * 86400000 + st->h * 3600000LL + st->mi * 60000LL + st->s * 1000LL + st->ms;
    *ft = (u64)(ms * 10000 + (i64)FT_UNIX);
    return 1;
}
/*@ KERNEL32 GetSystemTime */
API void k_GetSystemTime(SYSTEMTIME *st) { ft_to_st(w32_now_filetime(), st); }
/*@ KERNEL32 FileTimeToLocalFileTime */
API i32 k_FileTimeToLocalFileTime(const u64 *ft, u64 *lt) { *lt = *ft - (u64)((i64)w32_env.tz_bias_min * 600000000LL); return 1; }
/*@ KERNEL32 LocalFileTimeToFileTime */
API i32 k_LocalFileTimeToFileTime(const u64 *lt, u64 *ft) { *ft = *lt + (u64)((i64)w32_env.tz_bias_min * 600000000LL); return 1; }
/* TIME_ZONE_INFORMATION: Bias, StandardName[32], StandardDate, StandardBias, DaylightName[32], DaylightDate, DaylightBias (172 byte) */
/*@ KERNEL32 GetTimeZoneInformation */
API u32 k_GetTimeZoneInformation(u8 *tzi) {
    memset(tzi, 0, 172);
    i32 b = w32_env.tz_bias_min; memcpy(tzi, &b, 4);
    utf8_to_w16("Coordinated Universal Time", (u16 *)(tzi + 4), 32);
    return 0;   /* TIME_ZONE_ID_UNKNOWN: tanpa daylight saving */
}

/* ---- locale ---- */
/*@ KERNEL32 GetUserDefaultLocaleName */
API i32 k_GetUserDefaultLocaleName(u16 *buf, i32 n) {
    size_t L = strlen(w32_env.locale);
    if ((size_t)n < L + 1) { w32_set_last_error(122); return 0; }
    return (i32)utf8_to_w16(w32_env.locale, buf, (size_t)n) + 1;
}
static const struct { const char *name; u32 lcid; } LCIDS[] = {
    { "en-US", 0x0409 }, { "ja-JP", 0x0411 }, { "fr-FR", 0x040C }, { "de-DE", 0x0407 }, { "it-IT", 0x0410 }, { "es-ES", 0x0C0A },
    { "pt-BR", 0x0416 }, { "ru-RU", 0x0419 }, { "pl-PL", 0x0415 }, { "ko-KR", 0x0412 }, { "zh-CN", 0x0804 }, { "zh-TW", 0x0404 },
    { "ar-SA", 0x0401 }, { "th-TH", 0x041E }, { "id-ID", 0x0421 }, { "es-MX", 0x080A }, { "en-GB", 0x0809 },
};
static u32 lcid_of(const char *n) {
    for (size_t i = 0; i < sizeof LCIDS / sizeof *LCIDS; i++) if (strcasecmp(LCIDS[i].name, n) == 0) return LCIDS[i].lcid;
    return 0;
}
/*@ KERNEL32 LocaleNameToLCID */
API u32 k_LocaleNameToLCID(const u16 *name, u32 flags) {
    (void)flags; char b[96];
    if (!name) return lcid_of(w32_env.locale);
    w16_to_utf8(name, b, sizeof b);
    u32 r = lcid_of(b);
    if (!r) w32_set_last_error(87);
    return r;
}
/*@ KERNEL32 GetSystemDefaultLCID */
API u32 k_GetSystemDefaultLCID(void) { u32 r = lcid_of(w32_env.locale); return r ? r : 0x0409; }

/* ---- MultiByteToWideChar / WideCharToMultiByte: CP_ACP(0)=1252 seperti Windows Barat, CP_UTF8(65001) ---- */
/* Dekoder UTF-8 dengan perilaku galat Windows (diukur oleh uji M8 terhadap Windows asli): lead tidak valid atau
   byte lanjutan liar = 1 U+FFFD per byte; lead valid + byte lanjutan kedua di luar rentang ketat (E0:A0-BF,
   ED:80-9F, F0:90-BF, F4:80-8F) = 1 U+FFFD untuk kedua byte; urutan terpotong = 1 U+FFFD untuk prefiks validnya. */
static int decode_utf8(const u8 *s, i32 n, i32 *used, u32 *cp) {
    u8 b = s[0];
    if (b < 0x80) { *used = 1; *cp = b; return 1; }
    int m = b >= 0xC2 && b <= 0xDF ? 2 : b >= 0xE0 && b <= 0xEF ? 3 : b >= 0xF0 && b <= 0xF4 ? 4 : 0;
    *cp = 0xFFFD;
    if (!m || n < 2 || (s[1] & 0xC0) != 0x80) { *used = 1; return 0; }
    u8 lo2 = b == 0xE0 ? 0xA0 : b == 0xF0 ? 0x90 : 0x80, hi2 = b == 0xED ? 0x9F : b == 0xF4 ? 0x8F : 0xBF;
    if (s[1] < lo2 || s[1] > hi2) { *used = 2; return 0; }
    for (int k = 2; k < m; k++) if (k >= n || (s[k] & 0xC0) != 0x80) { *used = k; return 0; }
    u32 v = m == 2 ? b & 0x1Fu : m == 3 ? b & 0x0Fu : b & 0x07u;
    for (int k = 1; k < m; k++) v = v << 6 | (s[k] & 63u);
    *used = m; *cp = v; return 1;
}
static const u16 CP1252_HI[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
                                   0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
/*@ KERNEL32 MultiByteToWideChar */
API i32 k_MultiByteToWideChar(u32 cp, u32 flags, const u8 *s, i32 n, u16 *out, i32 cap) {
    if (cp != 0 && cp != 65001 && cp != 1252 && cp != 3) w32_api_fatal("MultiByteToWideChar: code page %u belum dimodelkan", cp);
    if (n == -1) n = (i32)strlen((const char *)s) + 1;
    if (n == 0 || cap < 0) { w32_set_last_error(87); return 0; }
    i32 k = 0;
    for (i32 i = 0; i < n;) {
        u32 v; i32 used;
        if (cp == 65001) { if (!decode_utf8(s + i, n - i, &used, &v) && (flags & 8 /* MB_ERR_INVALID_CHARS */)) { w32_set_last_error(1113); return 0; } }
        else { v = s[i] >= 0x80 && s[i] < 0xA0 ? CP1252_HI[s[i] - 0x80] : s[i]; used = 1; }
        i += used;
        i32 need = v >= 0x10000 ? 2 : 1;
        if (cap) {
            if (k + need > cap) { w32_set_last_error(122); return 0; }
            if (need == 2) { out[k] = (u16)(0xD800 + ((v - 0x10000) >> 10)); out[k + 1] = (u16)(0xDC00 + ((v - 0x10000) & 1023)); }
            else out[k] = (u16)v;
        }
        k += need;
    }
    return k;
}
/*@ KERNEL32 WideCharToMultiByte */
API i32 k_WideCharToMultiByte(u32 cp, u32 flags, const u16 *s, i32 n, u8 *out, i32 cap, const char *defch, i32 *useddef) {
    (void)flags;
    if (cp != 0 && cp != 65001 && cp != 1252 && cp != 3) w32_api_fatal("WideCharToMultiByte: code page %u belum dimodelkan", cp);
    if (cp == 65001 && (defch || useddef)) { w32_set_last_error(87); return 0; }
    if (n == -1) n = (i32)w16len(s) + 1;
    if (n == 0 || cap < 0) { w32_set_last_error(87); return 0; }
    i32 k = 0; int def = 0;
    for (i32 i = 0; i < n; i++) {
        u32 v = s[i]; u8 b[4]; int m;
        if (cp == 65001) {   /* ACP memetakan tiap separuh surrogate sendiri-sendiri ('?') */
            if (v >= 0xD800 && v < 0xDC00 && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) { v = 0x10000 + ((v - 0xD800) << 10) + (s[i + 1] - 0xDC00); i++; }
            else if (v >= 0xD800 && v < 0xE000) v = 0xFFFD;
        }
        if (cp == 65001) {
            if (v < 0x80) { b[0] = (u8)v; m = 1; } else if (v < 0x800) { b[0] = (u8)(0xC0 | v >> 6); b[1] = (u8)(0x80 | (v & 63)); m = 2; }
            else if (v < 0x10000) { b[0] = (u8)(0xE0 | v >> 12); b[1] = (u8)(0x80 | (v >> 6 & 63)); b[2] = (u8)(0x80 | (v & 63)); m = 3; }
            else { b[0] = (u8)(0xF0 | v >> 18); b[1] = (u8)(0x80 | (v >> 12 & 63)); b[2] = (u8)(0x80 | (v >> 6 & 63)); b[3] = (u8)(0x80 | (v & 63)); m = 4; }
        } else {
            m = 1;
            if (v < 0x80 || (v >= 0xA0 && v < 0x100)) b[0] = (u8)v;
            else { int f = -1; for (int j = 0; j < 32; j++) if (CP1252_HI[j] == v) f = j; if (f >= 0) b[0] = (u8)(0x80 + f); else { b[0] = defch ? (u8)*defch : '?'; def = 1; } }
        }
        if (cap) { if (k + m > cap) { w32_set_last_error(122); return 0; } memcpy(out + k, b, (size_t)m); }
        k += m;
    }
    if (useddef) *useddef = def;
    return k;
}

/* ---- lingkungan & sistem ---- */
/* Lingkungan proses kosong: semua variabel %X% tidak dikenal dibiarkan apa adanya, seperti Windows. */
/*@ KERNEL32 ExpandEnvironmentStringsA */
API u32 k_ExpandEnvironmentStringsA(const char *s, char *out, u32 n) {
    u32 L = (u32)strlen(s) + 1;
    if (n >= L) memcpy(out, s, L);
    return L;
}
/*@ KERNEL32 SetErrorMode */
API u32 k_SetErrorMode(u32 m) { static u32 prev; u32 o = prev; prev = m; return o; }
/*@ KERNEL32 GetDiskFreeSpaceExW */
API i32 k_GetDiskFreeSpaceExW(const u16 *dir, u64 *avail, u64 *total, u64 *freeb) {
    (void)dir;
    if (avail) *avail = w32_env.disk_free;
    if (total) *total = w32_env.disk_total;
    if (freeb) *freeb = w32_env.disk_free;
    return 1;
}
/* MEMORYSTATUSEX: dwLength, dwMemoryLoad, ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual */
/*@ KERNEL32 GlobalMemoryStatusEx */
API i32 k_GlobalMemoryStatusEx(u8 *m) {
    u32 len; memcpy(&len, m, 4);
    if (len != 64) { w32_set_last_error(87); return 0; }
    u32 load = (u32)(100 - w32_env.phys_avail * 100 / w32_env.phys_total);
    u64 v[7] = { w32_env.phys_total, w32_env.phys_avail, w32_env.phys_total * 2, w32_env.phys_avail * 2, 0x7FFFFFFE0000ull, W32_ARENA_SIZE, 0 };
    memcpy(m + 4, &load, 4); memcpy(m + 8, v, sizeof v);
    return 1;
}
/*@ KERNEL32 OutputDebugStringA */
API void k_OutputDebugStringA(const char *s) { if (w32_env.debug_log) w32_env.debug_log(s); }
/*@ KERNEL32 GetSystemDirectoryA */
API u32 k_GetSystemDirectoryA(char *b, u32 n) {
    static const char d[] = "C:\\Windows\\system32"; u32 L = sizeof d - 1;
    if (n <= L) return L + 1;
    memcpy(b, d, L + 1); return L;
}
/*@ KERNEL32 GetModuleHandleA */
API u64 k_GetModuleHandleA(const char *name) {
    if (!name) return 0x140000000ull;   /* modul utama = ImageBase */
    if (strcasecmp(name, "kernel32.dll") == 0 || strcasecmp(name, "kernel32") == 0) return W32_HMOD_KERNEL32;
    w32_set_last_error(126);   /* ERROR_MOD_NOT_FOUND */
    return 0;
}
/* Hanya modul yang benar-benar tersedia: tidak ada DLL Windows lain yang bisa dimuat di Android. Game menerima
   NULL dan kode galat, sama seperti DLL yang tidak terpasang di Windows. */
static u64 load_lib(const char *n) {
    if (strcasecmp(n, "kernel32.dll") == 0) return W32_HMOD_KERNEL32;
    w32_set_last_error(126);
    return 0;
}
/*@ KERNEL32 LoadLibraryExA */
API u64 k_LoadLibraryExA(const char *name, u64 file, u32 flags) { (void)file; (void)flags; return load_lib(name); }
/*@ KERNEL32 LoadLibraryExW */
API u64 k_LoadLibraryExW(const u16 *name, u64 file, u32 flags) { (void)file; (void)flags; char b[260]; w16_to_utf8(name, b, sizeof b); return load_lib(b); }
/*@ KERNEL32 FreeLibrary */
API i32 k_FreeLibrary(u64 h) { if (h == W32_HMOD_KERNEL32) return 1; w32_set_last_error(6); return 0; }

/* VerifyVersionInfo: sistem yang dilaporkan = Windows 10 22H2 (10.0.19045), sama dengan GetVersion lainnya */
/*@ KERNEL32 VerSetConditionMask */
API u64 k_VerSetConditionMask(u64 mask, u32 type, u8 cond) {
    if (!type) return mask;
    for (int i = 0; i < 8; i++) if (type & (1u << i)) mask |= (u64)(cond & 7) << (3 * i);
    return mask | 1ull << 63;   /* Windows menandai mask yang berisi kondisi dengan bit 63 */
}
/* OSVERSIONINFOEXA: size +0, major +4, minor +8, build +12, platform +16, csd[128] +20, spMajor u16 +148, spMinor +150, suite +152, product u8 +154 */
/*@ KERNEL32 VerifyVersionInfoA */
API i32 k_VerifyVersionInfoA(const u8 *vi, u32 type, u64 mask) {
    u32 have[3] = { 10, 0, 19045 }; u32 want[3]; memcpy(want, vi + 4, 12);
    u16 sp[2] = { 0, 0 }, wsp[2]; memcpy(wsp, vi + 148, 4);
    /* VER_MINORVERSION 1, MAJOR 2, BUILD 4, SERVICEPACKMINOR 0x10, SERVICEPACKMAJOR 0x20 dibandingkan bersama (leksikografis) */
    const u32 bits[5] = { 2, 1, 4, 0x20, 0x10 };
    u32 hv[5] = { have[0], have[1], have[2], sp[0], sp[1] }, wv[5] = { want[0], want[1], want[2], wsp[0], wsp[1] };
    if (type & ~0x37u) w32_api_fatal("VerifyVersionInfoA: type 0x%x belum dimodelkan", type);
    int cmp = 0, cond = 0;
    for (int i = 0; i < 5 && !cmp; i++) {
        if (!(type & bits[i])) continue;
        int bit = __builtin_ctz(bits[i]); cond = (int)(mask >> (3 * bit) & 7);
        cmp = hv[i] < wv[i] ? -1 : hv[i] > wv[i];
    }
    int ok;
    switch (cond) { case 1: ok = cmp == 0; break; case 2: ok = cmp > 0; break; case 3: ok = cmp >= 0; break; case 4: ok = cmp < 0; break; case 5: ok = cmp <= 0; break;
                    default: ok = cmp == 0; }
    if (!ok) w32_set_last_error(1150);   /* ERROR_OLD_WIN_VERSION */
    return ok;
}
/*@ KERNEL32 GetStdHandle */
API u64 k_GetStdHandle(u32 which) {
    switch (which) { case 0xFFFFFFF6u: return 0x10; case 0xFFFFFFF5u: return 0x14; case 0xFFFFFFF4u: return 0x18; }
    w32_set_last_error(6); return ~0ull;
}
/* Proses GUI tanpa konsol: tidak ada pipa yang bisa diintip. */
/*@ KERNEL32 PeekNamedPipe */
API i32 k_PeekNamedPipe(u64 h, void *buf, u32 n, u32 *read, u32 *avail, u32 *left) {
    (void)h; (void)buf; (void)n; (void)read; (void)avail; (void)left; w32_set_last_error(6); return 0;
}
/*@ KERNEL32 FormatMessageA */
API u32 k_FormatMessageA(u32 flags, const void *src, u32 id, u32 lang, char *buf, u32 n, void *args) {
    (void)src; (void)lang; (void)args;
    if ((flags & ~0x2FFu) != 0x1000u || (flags & 0x100u)) w32_api_fatal("FormatMessageA: flag 0x%x belum dimodelkan", flags);
    char m[96]; snprintf(m, sizeof m, "Win32 error %u\r\n", id);
    u32 L = (u32)strlen(m);
    if (n <= L) { w32_set_last_error(122); return 0; }
    memcpy(buf, m, L + 1); return L;
}

/*@ KERNEL32 GetLastError */
API u32 k_GetLastError(void) { return w32_get_last_error(); }
/*@ KERNEL32 SetLastError */
API void k_SetLastError(u32 e) { w32_set_last_error(e); }
