/*
 * Runtime minimal untuk kode hasil x64recomp.py.
 * Memori guest: tabel halaman 4 KiB yang diisi saat pertama disentuh dari section PE asli
 * (NSUNSC.exe milik pengguna, diverifikasi SHA-256). Tulis ke section read-only atau
 * alamat yang tidak dipetakan menghentikan program (trap); tidak ada nilai karangan.
 */
#ifndef RECOMP_RT_H
#define RECOMP_RT_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define RT_CS_DEPTH 64
typedef struct {
    uint64_t r[16];
    uint8_t zf, sf, cf, of;
    uint64_t last_ret;
    /* Shadow call stack (alamat instruksi call) hanya untuk laporan trap; tidak memengaruhi semantik. */
    uint64_t cs[RT_CS_DEPTH];
    uint32_t csn;
    uint8_t pf;
    uint64_t x[16][2];        /* xmm0..15 (128-bit, little-endian: [0]=bit 0..63) */
    uint64_t gs_base;         /* alamat TEB guest; 0 = belum ada TEB */
    uint64_t last_done;       /* fungsi terakhir yang selesai (ret) -- untuk laporan */
    void *eh_top;             /* rantai titik pendaratan EH (rt_ehrec) thread ini */
    void *eh_catch;           /* catch C++ yang sedang aktif (rt_eh.c) */
} cpu_t;

/* Titik pendaratan EH/longjmp: dipasang pembungkus fungsi yang punya label resume (catch, __except,
   setelah setjmp). Runtime EH (rt_eh.c) mencocokkan frame guest target (fungsi + rsp masuk), memulihkan
   register guest, lalu siglongjmp ke sini; pembungkus memasuki lagi badan fungsi di label lanjutan. */
#include <setjmp.h>
typedef struct rt_ehrec {
    struct rt_ehrec *next;
    uint64_t func, entry_rsp, cont;
    uint32_t csn;
    sigjmp_buf jb;
} rt_ehrec;
static inline void rt_eh_link(cpu_t *c, rt_ehrec *r, uint64_t func) {
    r->next = (rt_ehrec *)c->eh_top; r->func = func; r->entry_rsp = c->r[4]; r->csn = c->csn; r->cont = 0; c->eh_top = r;
}
static inline void rt_eh_unlink(cpu_t *c, rt_ehrec *r) { c->eh_top = r->next; }
uint64_t rt_eh_landed(rt_ehrec *r);
typedef struct { uint64_t va; uint8_t kind; } rt_eh_kind_t;            /* 0 tanpa EH, 3 FH3, 4 FH4, 5 SEH, 255 ? */
typedef struct { uint64_t base; uint32_t size; uint64_t pdata; uint32_t npdata; } rt_eh_image_t;

typedef void (*rt_fn)(cpu_t *);
/* Penghitung mekanisme (bukti bahwa jalur tidak langsung benar-benar dieksekusi). */
typedef struct { unsigned long long ind_func, ind_import, jt; } rt_stat_t;
extern rt_stat_t rt_stat;
/* Sentinel untuk slot IAT di memori guest: pointer impor yang dipakai sebagai nilai
   (callback, call reg) tetap dikenali dispatcher sebagai impor, bukan kode. */
#define RT_IMPORT_SENTINEL_BASE 0x00007FFE00000000ull
#define RT_IMPORT_SENTINEL_STEP 16ull

#define RECOMP_RET_SENTINEL 0x00000000DEADC0DEull
#define GUEST_STACK_SIZE    0x0000000000100000ull
#define GUEST_SCRATCH_SIZE  0x0000000003000000ull
#ifdef RT_IDENTITY
/* Identity map: alamat guest = alamat host. VA Pad 6 hanya 39 bit, jadi stack/scratch bawaan (yang dipilih
   harness, bukan alamat milik game) dipindah ke bawah 0x8000000000. Image tetap di ImageBase asli. */
#define GUEST_STACK_TOP     0x0000000500100000ull
#define GUEST_SCRATCH_BASE  0x0000000510000000ull
#else
#define GUEST_STACK_TOP     0x00007FF000100000ull
/* Region data uji (buffer input harness); bukan bagian image game. */
#define GUEST_SCRATCH_BASE  0x00007FE000000000ull
#endif

_Noreturn void trap(const char *why);
_Noreturn void rt_trapf(cpu_t *c, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
/* Region guest tambahan (heap impor, data uji). Tumpang tindih dengan region lain = gagal. */
int rt_map(uint64_t va, uint64_t size, int writable);
/* Tulis ke memori guest tanpa cek proteksi: hanya untuk loader (mis. isi IAT). */
void rt_poke64(uint64_t va, uint64_t v);
/* Klasifikasi alamat tujuan yang tidak bisa di-dispatch (untuk laporan). */
const char *rt_classify(uint64_t va, char *buf, size_t n);
int rt_is_func_start(uint64_t va);
int rt_load_image(const char *path, char *err, size_t errlen);
uint64_t rt_image_base(void);
const uint8_t *rt_file_bytes(size_t *len);
int rt_section(const char *name, uint64_t *va, uint32_t *vsize, uint32_t *rawsize);
void rt_cpu_init(cpu_t *c);
void rt_set_current(cpu_t *c);   /* cpu guest thread ini (laporan trap) */

uint8_t  *rt_page(uint64_t va, int write);
/* Halaman guest yang sudah dimaterialisasi, atau NULL (belum pernah disentuh). Untuk perbandingan state. */
const uint8_t *rt_page_peek(uint64_t va);
/* Isi awal halaman dari file image (0 untuk BSS / di luar image). */
void rt_page_initial(uint64_t va, uint8_t out[4096]);
/* Argumen ke-n (0-based) impor menurut ABI Windows x64: 0..3 di rcx rdx r8 r9, sisanya di [rsp+0x28+8*(n-4)]. */
static inline uint64_t rt_arg(cpu_t *c, int n);
/* Disediakan harness: titik pemeriksaan (--stop) dan fungsi eksternal dinamis (mis. hasil GetProcAddress).
   rt_dispatch_extern mengembalikan 1 jika target dikenali dan sudah dijalankan. */
void rt_stop(cpu_t *c, uint64_t va) __attribute__((weak));
int rt_dispatch_extern(cpu_t *c, uint64_t t, uint64_t from) __attribute__((weak));
/* Profil CPU virtual (cpuid/xgetbv) dari harness; tanpa profil -> trap. */
void rt_cpuid(cpu_t *c) __attribute__((weak));
void rt_xgetbv(cpu_t *c) __attribute__((weak));

#ifdef RT_IDENTITY
/* Akses langsung: guest memory dipetakan di alamat aslinya dengan proteksi section. Akses ke alamat tak
   terpetakan atau tulis ke halaman read-only menjadi SIGSEGV, yang dilaporkan harness sebagai trap.
   RT_TSO: model memori x86 (TSO) di ARM64. Load rata = load-acquire (LDAPR dengan +rcpc), store rata =
   store-release (STLR); akses tak rata = memcpy + fence. Tanpa RT_TSO akses memakai urutan bebas ARM, yang hanya
   benar untuk satu thread. */
#ifdef RT_TSO
#define RT_LD(T, a) ({ uint64_t a_ = (a); T v_; \
    if (!(a_ & (sizeof(T) - 1))) v_ = __atomic_load_n((T *)(uintptr_t)a_, __ATOMIC_ACQUIRE); \
    else { memcpy(&v_, (const void *)(uintptr_t)a_, sizeof v_); __atomic_thread_fence(__ATOMIC_ACQUIRE); } v_; })
#define RT_ST(T, a, v) do { uint64_t a_ = (a); T v_ = (v); \
    if (!(a_ & (sizeof(T) - 1))) __atomic_store_n((T *)(uintptr_t)a_, v_, __ATOMIC_RELEASE); \
    else { __atomic_thread_fence(__ATOMIC_RELEASE); memcpy((void *)(uintptr_t)a_, &v_, sizeof v_); } } while (0)
#else
#define RT_LD(T, a) ({ T v_; memcpy(&v_, (const void *)(uintptr_t)(a), sizeof v_); v_; })
#define RT_ST(T, a, v) do { T v_ = (v); memcpy((void *)(uintptr_t)(a), &v_, sizeof v_); } while (0)
#endif
static inline uint8_t rd8(cpu_t *c, uint64_t a) { (void)c; return RT_LD(uint8_t, a); }
static inline uint16_t rd16(cpu_t *c, uint64_t a) { (void)c; return RT_LD(uint16_t, a); }
static inline uint32_t rd32(cpu_t *c, uint64_t a) { (void)c; return RT_LD(uint32_t, a); }
static inline uint64_t rd64(cpu_t *c, uint64_t a) { (void)c; return RT_LD(uint64_t, a); }
static inline void wr8(cpu_t *c, uint64_t a, uint8_t v) { (void)c; RT_ST(uint8_t, a, v); }
static inline void wr16(cpu_t *c, uint64_t a, uint16_t v) { (void)c; RT_ST(uint16_t, a, v); }
static inline void wr32(cpu_t *c, uint64_t a, uint32_t v) { (void)c; RT_ST(uint32_t, a, v); }
static inline void wr64(cpu_t *c, uint64_t a, uint64_t v) { (void)c; RT_ST(uint64_t, a, v); }
#else
static inline uint8_t rd8(cpu_t *c, uint64_t a) { (void)c; return *rt_page(a, 0); }
static inline uint16_t rd16(cpu_t *c, uint64_t a) { return (uint16_t)(rd8(c, a) | (uint16_t)rd8(c, a + 1) << 8); }
static inline uint32_t rd32(cpu_t *c, uint64_t a) { return rd16(c, a) | (uint32_t)rd16(c, a + 2) << 16; }
static inline uint64_t rd64(cpu_t *c, uint64_t a) { return rd32(c, a) | (uint64_t)rd32(c, a + 4) << 32; }
static inline void wr8(cpu_t *c, uint64_t a, uint8_t v) { (void)c; *rt_page(a, 1) = v; }
static inline void wr16(cpu_t *c, uint64_t a, uint16_t v) { wr8(c, a, (uint8_t)v); wr8(c, a + 1, (uint8_t)(v >> 8)); }
static inline void wr32(cpu_t *c, uint64_t a, uint32_t v) { wr16(c, a, (uint16_t)v); wr16(c, a + 2, (uint16_t)(v >> 16)); }
static inline void wr64(cpu_t *c, uint64_t a, uint64_t v) { wr32(c, a, (uint32_t)v); wr32(c, a + 4, (uint32_t)(v >> 32)); }
#endif

/* ---- Read-modify-write atomik (prefiks lock / xchg memori), dipakai kode hasil lifter ----
   RT_ALD: baca nilai awal. RT_CAS: tulis nv bila memori masih *old; bila tidak, *old = nilai sekarang, hasil 0.
   Mode halaman: satu thread, CAS selalu berhasil (semantik sama dengan read-modify-write biasa).
   Mode identity: __atomic seq_cst (x86 lock = full barrier). Alamat tak rata (split lock x86) memakai spinlock
   global; benar terhadap RMW atomik lain, tidak terhadap store biasa yang bersamaan (sama rapuhnya dengan x86). */
#if defined(RT_IDENTITY) && !defined(RT_ATOMIC_OFF)   /* RT_ATOMIC_OFF: kontrol negatif uji M6 saja */
extern volatile int rt_split_lock;
static inline uint64_t RT_ALD(cpu_t *c, uint64_t a, size_t n) {
    (void)c;
    if (!(a & (n - 1))) switch (n) {
        case 1: return __atomic_load_n((uint8_t *)(uintptr_t)a, __ATOMIC_SEQ_CST);
        case 2: return __atomic_load_n((uint16_t *)(uintptr_t)a, __ATOMIC_SEQ_CST);
        case 4: return __atomic_load_n((uint32_t *)(uintptr_t)a, __ATOMIC_SEQ_CST);
        default: return __atomic_load_n((uint64_t *)(uintptr_t)a, __ATOMIC_SEQ_CST);
    }
    uint64_t v = 0; memcpy(&v, (const void *)(uintptr_t)a, n); return v;
}
static inline int rt_cas_split(uint64_t a, void *old, uint64_t nv, size_t n) {
    while (__atomic_exchange_n(&rt_split_lock, 1, __ATOMIC_ACQUIRE)) { }
    uint64_t cur = 0, o = 0; memcpy(&cur, (const void *)(uintptr_t)a, n); memcpy(&o, old, n);
    int ok = cur == o;
    if (ok) memcpy((void *)(uintptr_t)a, &nv, n); else memcpy(old, &cur, n);
    __atomic_store_n(&rt_split_lock, 0, __ATOMIC_RELEASE);
    return ok;
}
#define RT_CAS(c, a, oldp, nv, n) ({ uint64_t a_ = (a); (void)(c); (a_ & ((n) - 1)) ? rt_cas_split(a_, (oldp), (uint64_t)(nv), (n)) : \
    __atomic_compare_exchange_n((__typeof__(*(oldp)) *)(uintptr_t)a_, (oldp), (nv), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); })
static inline uint8_t RT_AOR8(cpu_t *c, uint64_t a, uint8_t m) { (void)c; return __atomic_fetch_or((uint8_t *)(uintptr_t)a, m, __ATOMIC_SEQ_CST); }
static inline uint8_t RT_AANDN8(cpu_t *c, uint64_t a, uint8_t m) { (void)c; return __atomic_fetch_and((uint8_t *)(uintptr_t)a, (uint8_t)~m, __ATOMIC_SEQ_CST); }
static inline uint8_t RT_AXOR8(cpu_t *c, uint64_t a, uint8_t m) { (void)c; return __atomic_fetch_xor((uint8_t *)(uintptr_t)a, m, __ATOMIC_SEQ_CST); }
#define RT_MFENCE() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#else
static inline uint64_t RT_ALD(cpu_t *c, uint64_t a, size_t n) {
    switch (n) { case 1: return rd8(c, a); case 2: return rd16(c, a); case 4: return rd32(c, a); default: return rd64(c, a); }
}
#define RT_CAS(c, a, oldp, nv, n) ({ uint64_t a_ = (a); uint64_t v_ = (uint64_t)(nv); switch (n) { \
    case 1: wr8((c), a_, (uint8_t)v_); break; case 2: wr16((c), a_, (uint16_t)v_); break; \
    case 4: wr32((c), a_, (uint32_t)v_); break; default: wr64((c), a_, v_); } (void)(oldp); 1; })
static inline uint8_t RT_AOR8(cpu_t *c, uint64_t a, uint8_t m) { uint8_t v = rd8(c, a); wr8(c, a, v | m); return v; }
static inline uint8_t RT_AANDN8(cpu_t *c, uint64_t a, uint8_t m) { uint8_t v = rd8(c, a); wr8(c, a, (uint8_t)(v & ~m)); return v; }
static inline uint8_t RT_AXOR8(cpu_t *c, uint64_t a, uint8_t m) { uint8_t v = rd8(c, a); wr8(c, a, v ^ m); return v; }
#define RT_MFENCE() ((void)0)
#endif

/* TEB: hanya field yang dimodelkan yang boleh diakses lewat gs:; selain itu TRAP dengan offsetnya. */
static inline uint64_t rt_gs(cpu_t *c, uint64_t off) {
    if (!c->gs_base) rt_trapf(c, "akses gs:[0x%llx] tanpa TEB", (unsigned long long)off);
    if (off != 0x08 && off != 0x10 && off != 0x30 && off != 0x58) rt_trapf(c, "akses gs:[0x%llx] (field TEB) belum dimodelkan", (unsigned long long)off);
    return c->gs_base + off;
}
static inline uint64_t rt_align16(cpu_t *c, uint64_t a, uint64_t va) {
    if (a & 15) rt_trapf(c, "#GP: operand SSE 128-bit tidak sejajar 16 byte (0x%llx) di 0x%llx", (unsigned long long)a, (unsigned long long)va);
    return a;
}

/* ---- Semantik float skalar SSE (MXCSR bawaan: round-to-nearest, tanpa FTZ/DAZ, eksepsi dimask) ----
 * Dikerjakan pada pola bit agar hasil NaN mengikuti x86, bukan ARM:
 *  - operand NaN: hasil = NaN operand PERTAMA (tujuan) yang di-quiet, kalau tidak NaN operand kedua;
 *  - operasi tidak valid tanpa operand NaN: "real indefinite" (bit tanda 1);
 *  - konversi float->int di luar jangkauan/NaN: "integer indefinite" (0x80000000...).
 * Kompilasi wajib -ffp-contract=off (tanpa FMA) dan tanpa -ffast-math. */
#include <string.h>
#include <math.h>
static inline uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static inline float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint64_t d2u(double f) { uint64_t u; memcpy(&u, &f, 8); return u; }
static inline double u2d(uint64_t u) { double f; memcpy(&f, &u, 8); return f; }
#define SS_INDEF 0xFFC00000u
#define SD_INDEF 0xFFF8000000000000ull
static inline int ss_nan(uint32_t u) { return (u & 0x7F800000u) == 0x7F800000u && (u & 0x7FFFFFu); }
static inline int sd_nan(uint64_t u) { return (u & 0x7FF0000000000000ull) == 0x7FF0000000000000ull && (u & 0xFFFFFFFFFFFFFull); }
enum { FP_ADD, FP_SUB, FP_MUL, FP_DIV, FP_MAX, FP_MIN, FP_SQRT };
static inline uint32_t ss_op(int op, uint32_t a, uint32_t b) {
    if (op == FP_MAX) return u2f(a) > u2f(b) ? a : b;      /* NaN / +-0: operand kedua */
    if (op == FP_MIN) return u2f(a) < u2f(b) ? a : b;
    if (op == FP_SQRT) { if (ss_nan(b)) return b | 0x400000u; if ((b >> 31) && (b << 1)) return SS_INDEF; return f2u(sqrtf(u2f(b))); }
    if (ss_nan(a)) return a | 0x400000u;
    if (ss_nan(b)) return b | 0x400000u;
    float x = u2f(a), y = u2f(b), r;
    switch (op) { case FP_ADD: r = x + y; break; case FP_SUB: r = x - y; break; case FP_MUL: r = x * y; break; default: r = x / y; }
    uint32_t u = f2u(r);
    return ss_nan(u) ? SS_INDEF : u;
}
static inline uint64_t sd_op(int op, uint64_t a, uint64_t b) {
    if (op == FP_MAX) return u2d(a) > u2d(b) ? a : b;
    if (op == FP_MIN) return u2d(a) < u2d(b) ? a : b;
    if (op == FP_SQRT) { if (sd_nan(b)) return b | 0x8000000000000ull; if ((b >> 63) && (b << 1)) return SD_INDEF; return d2u(sqrt(u2d(b))); }
    if (sd_nan(a)) return a | 0x8000000000000ull;
    if (sd_nan(b)) return b | 0x8000000000000ull;
    double x = u2d(a), y = u2d(b), r;
    switch (op) { case FP_ADD: r = x + y; break; case FP_SUB: r = x - y; break; case FP_MUL: r = x * y; break; default: r = x / y; }
    uint64_t u = d2u(r);
    return sd_nan(u) ? SD_INDEF : u;
}
/* cvtt*2si: truncation; NaN/di luar jangkauan -> integer indefinite */
static inline uint64_t cvtt_f2i(double x, int bits) {
    if (bits == 64) return (x >= -9223372036854775808.0 && x < 9223372036854775808.0) ? (uint64_t)(int64_t)x : 0x8000000000000000ull;
    return (x > -2147483649.0 && x < 2147483648.0) ? (uint32_t)(int32_t)x : 0x80000000u;
}
/* cvt*2si: pembulatan round-to-nearest-even */
static inline uint64_t cvt_f2i(double x, int bits) {
    double r = nearbyint(x);
    if (bits == 64) return (r >= -9223372036854775808.0 && r < 9223372036854775808.0) ? (uint64_t)(int64_t)r : 0x8000000000000000ull;
    return (r >= -2147483648.0 && r < 2147483648.0) ? (uint32_t)(int32_t)r : 0x80000000u;
}
static inline uint64_t ss2sd(uint32_t a) {
    if (ss_nan(a)) return ((uint64_t)(a >> 31) << 63) | 0x7FF8000000000000ull | ((uint64_t)(a & 0x3FFFFFu) << 29);
    return d2u((double)u2f(a));
}
static inline uint32_t sd2ss(uint64_t a) {
    if (sd_nan(a)) return ((uint32_t)(a >> 63) << 31) | 0x7FC00000u | (uint32_t)((a >> 29) & 0x3FFFFFu);
    return f2u((float)u2d(a));
}
/* comiss/ucomiss/comisd/ucomisd: unordered ZF=PF=CF=1; > : 0,0,0; < : CF=1; == : ZF=1; OF=SF=0 */
static inline void fcmp_flags(cpu_t *c, double x, double y) {
    if (x != x || y != y) { c->zf = c->pf = c->cf = 1; }
    else if (x > y) { c->zf = c->pf = c->cf = 0; }
    else if (x < y) { c->zf = c->pf = 0; c->cf = 1; }
    else { c->zf = 1; c->pf = c->cf = 0; }
    c->of = c->sf = 0;
}

static inline uint64_t rt_arg(cpu_t *c, int n) {
    static const int R[4] = { 1, 2, 8, 9 };
    return n < 4 ? c->r[R[n]] : rd64(c, c->r[4] + 0x28 + 8 * (uint64_t)(n - 4));
}

void sha256(const uint8_t *data, size_t len, uint8_t out[32]);
typedef struct { uint32_t h[8]; uint64_t n; uint8_t buf[64]; size_t blen; } sha256_ctx;
void sha256_init(sha256_ctx *s);
void sha256_update(sha256_ctx *s, const void *d, size_t n);
void sha256_final(sha256_ctx *s, uint8_t out[32]);
#endif
