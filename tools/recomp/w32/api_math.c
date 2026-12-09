/* UCRT math (impor satu sumber). Fungsi IEEE dasar (sqrt, floor, ceil, fabs, fmod, ldexp, frexp, modf, round)
   eksak di semua platform. Fungsi transenden memakai libm host (glibc di referensi, bionic di Android); hasilnya
   bisa berbeda beberapa ULP dari UCRT. Perbedaannya diukur oleh uji M8 terhadap Windows asli, bukan disembunyikan. */
#include "api.h"
#include <math.h>
/* Aturan NaN x86 (sama dengan lifter, recomp_rt.h): input NaN -> NaN input pertama yang di-quiet; NaN yang
   dihasilkan dari input bukan NaN -> "real indefinite" bertanda negatif. ARM64 menghasilkan NaN positif
   (diukur M8: sqrtf(-1) Windows 0xffc00000, bionic 0x7fc00000). */
static f64 nd(f64 r, int n, f64 a, f64 b) {
    if (!isnan(r)) return r;
    u64 u;
    if (isnan(a)) { memcpy(&u, &a, 8); u |= 0x8000000000000ull; } else if (n > 1 && isnan(b)) { memcpy(&u, &b, 8); u |= 0x8000000000000ull; }
    else u = 0xFFF8000000000000ull;
    memcpy(&r, &u, 8); return r;
}
static f32 nf(f32 r, int n, f32 a, f32 b) {
    if (!isnan(r)) return r;
    u32 u;
    if (isnan(a)) { memcpy(&u, &a, 4); u |= 0x400000u; } else if (n > 1 && isnan(b)) { memcpy(&u, &b, 4); u |= 0x400000u; }
    else u = 0xFFC00000u;
    memcpy(&r, &u, 4); return r;
}
/*@ api-ms-win-crt-math-l1-1-0 sqrt */
API f64 m_sqrt(f64 x) { return nd(sqrt(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 sqrtf */
API f32 m_sqrtf(f32 x) { return nf(sqrtf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 floor */
API f64 m_floor(f64 x) { return nd(floor(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 floorf */
API f32 m_floorf(f32 x) { return nf(floorf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 ceil */
API f64 m_ceil(f64 x) { return nd(ceil(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 fabs */
API f64 m_fabs(f64 x) { return nd(fabs(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 fmod */
API f64 m_fmod(f64 x, f64 y) { return nd(fmod(x, y), 2, x, y); }
/*@ api-ms-win-crt-math-l1-1-0 roundf */
API f32 m_roundf(f32 x) { return nf(roundf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 ldexp */
API f64 m_ldexp(f64 x, i32 e) { return nd(ldexp(x, e), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 frexp */
API f64 m_frexp(f64 x, i32 *e) { int k; double r = frexp(x, &k); *e = k; return r; }
/*@ api-ms-win-crt-math-l1-1-0 modf */
API f64 m_modf(f64 x, f64 *ip) { return modf(x, ip); }
/*@ api-ms-win-crt-math-l1-1-0 modff */
API f32 m_modff(f32 x, f32 *ip) { return modff(x, ip); }
/*@ api-ms-win-crt-math-l1-1-0 sin */
API f64 m_sin(f64 x) { return nd(sin(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 cos */
API f64 m_cos(f64 x) { return nd(cos(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 tan */
API f64 m_tan(f64 x) { return nd(tan(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 asin */
API f64 m_asin(f64 x) { return nd(asin(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 acos */
API f64 m_acos(f64 x) { return nd(acos(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 atan */
API f64 m_atan(f64 x) { return nd(atan(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 atan2 */
API f64 m_atan2(f64 y, f64 x) { return nd(atan2(y, x), 2, y, x); }
/*@ api-ms-win-crt-math-l1-1-0 sinh */
API f64 m_sinh(f64 x) { return nd(sinh(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 cosh */
API f64 m_cosh(f64 x) { return nd(cosh(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 tanh */
API f64 m_tanh(f64 x) { return nd(tanh(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 exp */
API f64 m_exp(f64 x) { return nd(exp(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 log */
API f64 m_log(f64 x) { return nd(log(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 log10 */
API f64 m_log10(f64 x) { return nd(log10(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 pow */
API f64 m_pow(f64 x, f64 y) { return nd(pow(x, y), 2, x, y); }
/*@ api-ms-win-crt-math-l1-1-0 sinf */
API f32 m_sinf(f32 x) { return nf(sinf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 cosf */
API f32 m_cosf(f32 x) { return nf(cosf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 tanf */
API f32 m_tanf(f32 x) { return nf(tanf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 asinf */
API f32 m_asinf(f32 x) { return nf(asinf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 acosf */
API f32 m_acosf(f32 x) { return nf(acosf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 atanf */
API f32 m_atanf(f32 x) { return nf(atanf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 atan2f */
API f32 m_atan2f(f32 y, f32 x) { return nf(atan2f(y, x), 2, y, x); }
/*@ api-ms-win-crt-math-l1-1-0 sinhf */
API f32 m_sinhf(f32 x) { return nf(sinhf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 coshf */
API f32 m_coshf(f32 x) { return nf(coshf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 tanhf */
API f32 m_tanhf(f32 x) { return nf(tanhf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 expf */
API f32 m_expf(f32 x) { return nf(expf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 logf */
API f32 m_logf(f32 x) { return nf(logf(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 log10f */
API f32 m_log10f(f32 x) { return nf(log10f(x), 1, x, 0); }
/*@ api-ms-win-crt-math-l1-1-0 powf */
API f32 m_powf(f32 x, f32 y) { return nf(powf(x, y), 2, x, y); }
/*@ api-ms-win-crt-math-l1-1-0 _isnan */
API i32 m__isnan(f64 x) { return isnan(x) ? 1 : 0; }
/*@ api-ms-win-crt-math-l1-1-0 _finite */
API i32 m__finite(f64 x) { return isfinite(x) ? 1 : 0; }
/* _dtest: _INFCODE 1, _NANCODE 2, _FINITE -1, _DENORM -2, nol 0 */
/*@ api-ms-win-crt-math-l1-1-0 _dtest */
API i16 m__dtest(const f64 *p) {
    switch (fpclassify(*p)) { case FP_INFINITE: return 1; case FP_NAN: return 2; case FP_SUBNORMAL: return -2; case FP_ZERO: return 0; default: return -1; }
}
