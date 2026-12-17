/* Impor satu sumber (lihat gen_api.py). Dipakai bersama oleh hasil rekompilasi (mode identity) dan referensi x86. */
#ifndef W32_API_H
#define W32_API_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include "w32.h"
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t i8; typedef int16_t i16; typedef int32_t i32; typedef int64_t i64;
typedef float f32; typedef double f64;
#if defined(__x86_64__)
#define API __attribute__((ms_abi))
#else
#define API
#endif
typedef struct { const char *dll, *name; void *fn; } w32_api_bind_t;
/* Lingkungan yang dilihat game (api_kernel32.c). Bawaan deterministik untuk uji; launcher mengisi nilai nyata. */
typedef struct {
    int real_clock;                 /* 0 = jam sintetis w32.c (uji), 1 = jam nyata */
    const char *locale;             /* "en-US", "ja-JP", ... */
    int32_t tz_bias_min;            /* UTC = lokal + bias (menit) */
    uint64_t phys_total, phys_avail, disk_total, disk_free;
    void (*debug_log)(const char *s);
} w32_env_t;
extern w32_env_t w32_env;
uint64_t w32_now_filetime(void);
extern const w32_api_bind_t W32_API_BIND[];

/* error terakhir: TEB.LastErrorValue thread pemanggil (gs:[0x68]); disediakan oleh sisi masing-masing */
void w32_set_last_error(u32 e);
u32 w32_get_last_error(void);
_Noreturn void w32_api_fatal(const char *fmt, ...);
uint64_t w32_teb(void);                   /* TEB thread pemanggil */
void w32_set_errno(int32_t e);
int w32_map_path(const char *win, char *out, size_t n, int *kind);
/* string lebar Windows (UTF-16) */
size_t w16len(const u16 *s);
int w16cmp(const u16 *a, const u16 *b);
size_t w16_to_utf8(const u16 *s, char *o, size_t n);       /* hasil: panjang byte */
size_t utf8_to_w16(const char *s, u16 *o, size_t cap);     /* hasil: unit ditulis tanpa NUL */
#endif
