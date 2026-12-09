/*
 * Runtime penanganan exception x64 untuk kode hasil rekompilasi (bukan emulasi): exception C++ MSVC
 * (__CxxFrameHandler4 / __CxxFrameHandler3), SEH __except/__finally (__C_specific_handler), setjmp/longjmp,
 * dan API unwind KERNEL32 (RtlCaptureContext, RtlLookupFunctionEntry, RtlVirtualUnwind).
 *
 * Stack guest berisi alamat kembali dan register nonvolatil yang disimpan kode asli, sehingga frame guest
 * di-unwind dengan unwind info .pdata/.xdata image yang sama seperti Windows. Metadata FuncInfo/FH4 dibaca
 * dari image; funclet catch/unwind dan destruktor adalah fungsi hasil lift biasa (dipanggil lewat
 * recomp_dispatch). Lanjutan setelah catch: register guest dipulihkan dari konteks frame target, lalu
 * siglongjmp ke titik pendaratan (rt_ehrec) pembungkus fungsi target, yang masuk lagi di label resume.
 *
 * Urutan mengikuti vcruntime x64: fase 1 mencari handler (tanpa efek samping); fase 2 membangun objek catch,
 * menjalankan destruktor frame dalam -> luar dan frame target sampai tryLow, memanggil funclet catch,
 * menghancurkan objek exception (kecuali di-rethrow / masih dipegang catch luar), lalu melanjutkan.
 */
#include "recomp_rt.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

void recomp_dispatch(cpu_t *c, uint64_t t, uint64_t from) __attribute__((weak));
extern const rt_eh_image_t rt_eh_image __attribute__((weak));
extern const unsigned rt_eh_nkinds __attribute__((weak));
extern const rt_eh_kind_t rt_eh_kinds[] __attribute__((weak));

#define EH_RET_CATCH 0x00000000DEADE0C0ull   /* alamat kembali palsu funclet catch */
#define EH_RET_CALL  0x00000000DEADE0D0ull   /* destruktor / funclet unwind / filter / __finally */
#define EH_EXC_CODE  0xE06D7363u             /* 'msc' */
#define MAX_FRAMES   8192

typedef struct { uint64_t r[16]; uint64_t x[16][2]; uint64_t rip; } ctx_t;

static uint64_t IB(void) {
    if (!&rt_eh_image) trap("runtime EH: tabel rt_eh_image tidak ada (kode lift lama?)");
    return rt_eh_image.base;
}

/* ---------- .pdata / unwind info ---------- */
static int lookup_rf(cpu_t *c, uint64_t pc, uint32_t *idx) {
    uint64_t B = IB();
    if (pc < B || pc >= B + rt_eh_image.size) return 0;
    uint32_t rva = (uint32_t)(pc - B), lo = 0, hi = rt_eh_image.npdata;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        uint64_t e = rt_eh_image.pdata + 12ull * mid;
        if (rva < rd32(c, e)) hi = mid;
        else if (rva >= rd32(c, e + 4)) lo = mid + 1;
        else { *idx = mid; return 1; }
    }
    return 0;
}

typedef struct { uint64_t establisher, handler, hdata; uint32_t begin; uint8_t flags; int found; } fr_t;

/* RtlVirtualUnwind untuk titik call (bukan epilog). x: konteks frame -> menjadi konteks pemanggil. */
static void vunwind(cpu_t *c, ctx_t *x, fr_t *f) {
    uint64_t B = IB();
    uint32_t k;
    memset(f, 0, sizeof *f);
    if (!lookup_rf(c, x->rip, &k)) {
        /* fungsi leaf: tidak ada prolog, [rsp] = alamat kembali */
        f->establisher = x->r[4];
        x->rip = rd64(c, x->r[4]); x->r[4] += 8;
        return;
    }
    uint64_t rf = rt_eh_image.pdata + 12ull * k;
    uint32_t begin = rd32(c, rf), ui = rd32(c, rf + 8);
    f->found = 1; f->begin = begin;
    uint32_t pcoff = (uint32_t)(x->rip - B - begin);
    int first = 1;
    for (int guard = 0; guard < 32; guard++) {
        if (ui & 1) { ui = rd32(c, B + (ui & ~1u) + 8); continue; }
        uint64_t u = B + ui;
        uint8_t vf = rd8(c, u), psz = rd8(c, u + 1), cnt = rd8(c, u + 2), fr = rd8(c, u + 3);
        uint8_t flags = vf >> 3, freg = fr & 15, foff = fr >> 4;
        if ((vf & 7) != 1 && (vf & 7) != 2) rt_trapf(c, "unwind info versi %u di 0x%llx", vf & 7, (unsigned long long)u);
        uint64_t frame = x->r[4];
        if (freg) {
            if (!first || pcoff >= psz) frame = x->r[freg] - 16ull * foff;
            else for (unsigned i = 0; i < cnt; i++) {
                uint8_t off = rd8(c, u + 4 + 2 * i), op = rd8(c, u + 5 + 2 * i) & 15;
                if (op == 3 && off <= pcoff) { frame = x->r[freg] - 16ull * foff; break; }
            }
        }
        if (first) {
            f->establisher = frame;
            if (flags & 3) {
                uint64_t h = u + 4 + 2ull * ((cnt + 1u) & ~1u);
                f->handler = B + rd32(c, h); f->hdata = h + 4; f->flags = flags & 3;
            }
        }
        for (unsigned i = 0; i < cnt;) {
            uint64_t s = u + 4 + 2 * i;
            uint8_t off = rd8(c, s), op = rd8(c, s + 1) & 15, info = rd8(c, s + 1) >> 4;
            unsigned n = 1;
            int apply = !first || off <= pcoff;
            switch (op) {
            case 0: if (apply) { x->r[info] = rd64(c, x->r[4]); x->r[4] += 8; } break;                  /* PUSH_NONVOL */
            case 1: n = info ? 3 : 2;                                                                    /* ALLOC_LARGE */
                if (apply) x->r[4] += info ? rd32(c, s + 2) : 8ull * rd16(c, s + 2); break;
            case 2: if (apply) x->r[4] += 8ull * info + 8; break;                                       /* ALLOC_SMALL */
            case 3: if (apply) x->r[4] = frame; break;                                                  /* SET_FPREG */
            case 4: n = 2; if (apply) x->r[info] = rd64(c, frame + 8ull * rd16(c, s + 2)); break;       /* SAVE_NONVOL */
            case 5: n = 3; if (apply) x->r[info] = rd64(c, frame + rd32(c, s + 2)); break;              /* .._FAR */
            case 6: n = 2; break;                                                                       /* EPILOG (v2) */
            case 8: n = 2; if (apply) { uint64_t a = frame + 16ull * rd16(c, s + 2);                    /* SAVE_XMM128 */
                        x->x[info][0] = rd64(c, a); x->x[info][1] = rd64(c, a + 8); } break;
            case 9: n = 3; if (apply) { uint64_t a = frame + rd32(c, s + 2);
                        x->x[info][0] = rd64(c, a); x->x[info][1] = rd64(c, a + 8); } break;
            default: rt_trapf(c, "unwind opcode %u (UWOP_PUSH_MACHFRAME/tak dikenal) di 0x%llx", op, (unsigned long long)u);
            }
            i += n;
        }
        if (!(flags & 4)) break;
        uint64_t ch = u + 4 + 2ull * ((cnt + 1u) & ~1u);   /* UNW_FLAG_CHAININFO: RUNTIME_FUNCTION induk */
        ui = rd32(c, ch + 8);
        first = 0;
    }
    x->rip = rd64(c, x->r[4]); x->r[4] += 8;
}

static int handler_kind(uint64_t h) {
    unsigned lo = 0, hi = &rt_eh_nkinds ? rt_eh_nkinds : 0;
    while (lo < hi) { unsigned m = (lo + hi) / 2; if (rt_eh_kinds[m].va < h) lo = m + 1; else hi = m; }
    return (&rt_eh_nkinds && lo < rt_eh_nkinds && rt_eh_kinds[lo].va == h) ? rt_eh_kinds[lo].kind : 255;
}

/* ---------- pemanggilan kode guest dari runtime ---------- */
static uint64_t gcall_at(cpu_t *c, uint64_t sp, uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t ret) {
    uint64_t save = c->r[4];
    c->r[1] = a0; c->r[2] = a1; c->r[8] = a2; c->r[9] = a3;
    c->r[4] = sp; wr64(c, sp, ret);
    if (!recomp_dispatch) rt_trapf(c, "EH: tidak ada kode hasil lift");
    recomp_dispatch(c, fn, 0);
    if (c->last_ret != ret) rt_trapf(c, "EH: panggilan 0x%llx kembali ke 0x%llx", (unsigned long long)fn, (unsigned long long)c->last_ret);
    if (c->r[4] != sp + 8) rt_trapf(c, "EH: panggilan 0x%llx: rsp tidak seimbang", (unsigned long long)fn);
    c->r[4] = save;
    return c->r[0];
}
static uint64_t gsp(cpu_t *c) { return ((c->r[4] - 0x100) & ~15ull) - 8; }   /* rsp masuk = 8 mod 16 */
static uint64_t gcall(cpu_t *c, uint64_t fn, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3) {
    return gcall_at(c, gsp(c), fn, a0, a1, a2, a3, EH_RET_CALL);
}

/* ---------- FH4 (bilangan terkompresi) ---------- */
static uint32_t ru(cpu_t *c, uint64_t *p) {
    static const uint8_t L[16] = { 1, 2, 1, 3, 1, 2, 1, 4, 1, 2, 1, 3, 1, 2, 1, 5 };
    unsigned n = L[rd8(c, *p) & 15];
    uint32_t v;
    if (n == 5) v = rd32(c, *p + 1);
    else { uint64_t t = 0; for (unsigned k = 0; k < n; k++) t |= (uint64_t)rd8(c, *p + k) << (8 * k); v = (uint32_t)(t >> n); }
    *p += n;
    return v;
}
static int32_t ri(cpu_t *c, uint64_t *p) { int32_t v = (int32_t)rd32(c, *p); *p += 4; return v; }

typedef struct { uint8_t hdr; uint64_t uwm, tbm, ip2s; uint32_t disp_frame; } fi4_t;
static void fi4_read(cpu_t *c, uint64_t va, fi4_t *f) {
    uint64_t B = IB(), p = va;
    memset(f, 0, sizeof *f);
    f->hdr = rd8(c, p++);
    if (f->hdr & 2) rt_trapf(c, "FH4 isSeparated di 0x%llx belum didukung", (unsigned long long)va);
    if (f->hdr & 4) ru(c, &p);
    if (f->hdr & 8) f->uwm = B + (int64_t)ri(c, &p);
    if (f->hdr & 16) f->tbm = B + (int64_t)ri(c, &p);
    int32_t d = ri(c, &p);
    f->ip2s = d ? B + (int64_t)d : 0;
    if (f->hdr & 1) f->disp_frame = ru(c, &p);
}
static int fi4_state(cpu_t *c, const fi4_t *f, uint64_t fstart, uint64_t pc) {
    if (!f->ip2s) return -1;
    uint64_t p = f->ip2s;
    uint32_t n = ru(c, &p), rel = 0, k;
    int st = -1;
    for (k = 0; k < n; k++) {
        rel += ru(c, &p);
        if (pc < fstart + rel) break;
        st = (int)ru(c, &p) - 1;
    }
    return k == 0 ? -1 : st;
}

typedef struct { uint32_t lo, hi, ch; uint64_t ha; } try_t;
typedef struct { uint32_t adj; uint64_t type; uint32_t cobj; uint64_t fun; uint64_t cont[2]; int ncont; uint32_t disp_frame; } hnd_t;

static int fi4_tries(cpu_t *c, const fi4_t *f, try_t *t, int max) {
    if (!f->tbm) return 0;
    uint64_t B = IB(), p = f->tbm;
    int n = (int)ru(c, &p);
    if (n > max) rt_trapf(c, "FH4: %d blok try", n);
    for (int k = 0; k < n; k++) { t[k].lo = ru(c, &p); t[k].hi = ru(c, &p); t[k].ch = ru(c, &p); t[k].ha = B + (int64_t)ri(c, &p); }
    return n;
}
static int fi4_handlers(cpu_t *c, const try_t *t, uint64_t fstart, hnd_t *h, int max) {
    uint64_t B = IB(), p = t->ha;
    int n = (int)ru(c, &p);
    if (n > max) rt_trapf(c, "FH4: %d handler", n);
    for (int k = 0; k < n; k++) {
        uint8_t hh = rd8(c, p++);
        memset(&h[k], 0, sizeof h[k]);
        if (hh & 1) h[k].adj = ru(c, &p);
        if (hh & 2) { int32_t d = ri(c, &p); h[k].type = d ? B + (int64_t)d : 0; }
        if (hh & 4) h[k].cobj = ru(c, &p);
        h[k].fun = B + (int64_t)ri(c, &p);
        h[k].ncont = (hh >> 4) & 3;
        for (int j = 0; j < h[k].ncont && j < 2; j++)
            h[k].cont[j] = (hh & 8) ? B + (int64_t)ri(c, &p) : fstart + ru(c, &p);
    }
    return n;
}

/* Unwind FH4 dari state `from` ke `to` (mengikuti FrameUnwindToState: offset byte, berjalan mundur). */
static void fi4_unwind(cpu_t *c, const fi4_t *f, uint64_t est, int from, int to) {
    if (!f->uwm || from < 0 || from <= to) return;
    uint64_t B = IB(), p = f->uwm;
    uint32_t n = ru(c, &p);
    uint64_t start = p, *off = malloc(sizeof(uint64_t) * (n + 1));
    for (uint32_t k = 0; k < n; k++) {
        off[k] = p;
        uint32_t v = ru(c, &p), ty = v & 3;
        if (ty == 1 || ty == 2) { ri(c, &p); ru(c, &p); } else if (ty == 3) ri(c, &p);
    }
    if ((uint32_t)from >= n) rt_trapf(c, "FH4: state %d di luar peta unwind (%u)", from, n);
    uint64_t cur = off[from], end = to >= 0 ? off[to] : start - 1;
    while (cur >= start && cur > end) {
        uint64_t q = cur;
        uint32_t v = ru(c, &q), ty = v & 3, nxt = v >> 2;
        int32_t act = 0; uint32_t obj = 0;
        if (ty == 1 || ty == 2) { act = ri(c, &q); obj = ru(c, &q); } else if (ty == 3) act = ri(c, &q);
        cur -= nxt;
        if (!act || ty == 0) continue;
        if (ty == 1) gcall(c, B + (int64_t)act, est + obj, est, 0, 0);
        else if (ty == 2) gcall(c, B + (int64_t)act, rd64(c, est + obj), est, 0, 0);
        else gcall(c, B + (int64_t)act, B + (int64_t)act, est, 0x103, 0);
    }
    free(off);
}

/* ---------- FH3 ---------- */
typedef struct { uint32_t magic; int32_t maxs; uint64_t uwm; uint32_t ntry; uint64_t tbm; uint32_t nip; uint64_t ip; uint32_t flags; } fi3_t;
static void fi3_read(cpu_t *c, uint64_t va, fi3_t *f) {
    uint64_t B = IB();
    f->magic = rd32(c, va) & 0x1FFFFFFF;
    if (f->magic < 0x19930520 || f->magic > 0x19930522) rt_trapf(c, "FuncInfo FH3 tak dikenal di 0x%llx", (unsigned long long)va);
    f->maxs = (int32_t)rd32(c, va + 4);
    int32_t u = (int32_t)rd32(c, va + 8), t = (int32_t)rd32(c, va + 16), ip = (int32_t)rd32(c, va + 24);
    f->uwm = u ? B + u : 0; f->ntry = rd32(c, va + 12); f->tbm = t ? B + t : 0;
    f->nip = rd32(c, va + 20); f->ip = ip ? B + ip : 0;
    f->flags = f->magic >= 0x19930522 ? rd32(c, va + 36) : 0;
}
static int fi3_state(cpu_t *c, const fi3_t *f, uint64_t pc) {
    uint64_t B = IB();
    uint32_t k;
    for (k = 0; k < f->nip; k++) if (pc < B + rd32(c, f->ip + 8ull * k)) break;
    return k == 0 ? -1 : (int32_t)rd32(c, f->ip + 8ull * (k - 1) + 4);
}
static void fi3_try(cpu_t *c, const fi3_t *f, uint32_t k, try_t *t, uint32_t *nc) {
    uint64_t e = f->tbm + 20ull * k;
    t->lo = rd32(c, e); t->hi = rd32(c, e + 4); t->ch = rd32(c, e + 8); *nc = rd32(c, e + 12);
    t->ha = IB() + (int32_t)rd32(c, e + 16);
}
static void fi3_handler(cpu_t *c, const try_t *t, uint32_t j, hnd_t *h) {
    uint64_t B = IB(), e = t->ha + 20ull * j;
    memset(h, 0, sizeof *h);
    h->adj = rd32(c, e);
    int32_t ty = (int32_t)rd32(c, e + 4);
    h->type = ty ? B + ty : 0;
    h->cobj = rd32(c, e + 8);
    h->fun = B + (int32_t)rd32(c, e + 12);
    h->disp_frame = rd32(c, e + 16);
}
static void fi3_unwind(cpu_t *c, const fi3_t *f, uint64_t est, int from, int to) {
    uint64_t B = IB();
    int cur = from;
    while (cur > to && cur >= 0) {
        if (cur >= f->maxs) rt_trapf(c, "FH3: state %d di luar peta (%d)", cur, f->maxs);
        int nxt = (int32_t)rd32(c, f->uwm + 8ull * cur);
        int32_t act = (int32_t)rd32(c, f->uwm + 8ull * cur + 4);
        if (act) gcall(c, B + act, B + act, est, 0x103, 0);
        cur = nxt;
    }
}

/* ---------- tipe C++ ---------- */
static int gstreq(cpu_t *c, uint64_t a, uint64_t b) {
    for (;; a++, b++) { uint8_t x = rd8(c, a), y = rd8(c, b); if (x != y) return 0; if (!x) return 1; }
}
static uint64_t adjust_ptr(cpu_t *c, uint64_t p, uint64_t ct) {
    int32_t md = (int32_t)rd32(c, ct + 8), pd = (int32_t)rd32(c, ct + 12), vd = (int32_t)rd32(c, ct + 16);
    uint64_t r = p + (int64_t)md;
    if (pd >= 0) r += (int64_t)(int32_t)rd32(c, rd64(c, p + (int64_t)pd) + (int64_t)vd) + pd;
    return r;
}
static int type_match(cpu_t *c, const hnd_t *h, uint64_t ct, uint64_t ti) {
    if (!h->type || !rd8(c, h->type + 16)) return 1;                       /* catch (...) */
    uint32_t props = rd32(c, ct);
    if ((h->adj & 0x80) && (props & 0x10)) return 1;                       /* bad_alloc WinRT */
    uint64_t td = IB() + (int32_t)rd32(c, ct + 4);
    if (h->type != td && !gstreq(c, h->type + 16, td + 16)) return 0;
    uint32_t ta = rd32(c, ti);
    return (!(props & 2) || (h->adj & 8)) && (!(ta & 1) || (h->adj & 1)) && (!(ta & 4) || (h->adj & 4)) && (!(ta & 2) || (h->adj & 2));
}
static void build_catch_obj(cpu_t *c, uint64_t est, const hnd_t *h, uint64_t ct, uint64_t obj) {
    if (!h->type || !rd8(c, h->type + 16) || !h->cobj) return;
    uint64_t buf = est + h->cobj, B = IB();
    uint32_t props = rd32(c, ct), size = rd32(c, ct + 20);
    int32_t copy = (int32_t)rd32(c, ct + 24);
    if (h->adj & 8) { wr64(c, buf, adjust_ptr(c, obj, ct)); return; }      /* by reference */
    if (props & 1) {                                                        /* tipe sederhana */
        for (uint32_t k = 0; k < size; k++) wr8(c, buf + k, rd8(c, obj + k));
        if (size == 8 && rd64(c, buf)) wr64(c, buf, adjust_ptr(c, rd64(c, buf), ct));
        return;
    }
    uint64_t src = adjust_ptr(c, obj, ct);
    if (!copy) { for (uint32_t k = 0; k < size; k++) wr8(c, buf + k, rd8(c, src + k)); return; }
    if (props & 4) gcall(c, B + copy, buf, src, 1, 0);
    else gcall(c, B + copy, buf, src, 0, 0);
}
static void type_name(cpu_t *c, uint64_t ti, char *out, size_t n) {
    out[0] = 0;
    if (!ti) return;
    uint64_t B = IB(), cta = B + (int32_t)rd32(c, ti + 12);
    if (!(int32_t)rd32(c, cta)) return;
    uint64_t td = B + (int32_t)rd32(c, B + (int32_t)rd32(c, cta + 4) + 4) + 16;
    size_t k = 0;
    for (; k + 1 < n; k++) { char ch = (char)rd8(c, td + k); if (!ch) break; out[k] = ch; }
    out[k] = 0;
}


/* ---------- catch aktif (per thread, di cpu_t->eh_catch) ---------- */
typedef struct catchrec {
    struct catchrec *next;
    uint64_t obj, ti, sent_sp;
    ctx_t parent;            /* konteks frame induk saat catch dipilih */
    int try_lo, try_ch;      /* state induk: unwind mulai dari tryLow, pencarian dari catchHigh */
    uint64_t er[7];          /* EXCEPTION_RECORD (header + 4 parameter) untuk __current_exception */
} catchrec;

static void destroy_obj(cpu_t *c, uint64_t obj, uint64_t ti) {
    if (!obj || !ti) return;
    for (catchrec *k = c->eh_catch; k; k = k->next) if (k->obj == obj) return;   /* masih dipegang catch luar */
    int32_t d = (int32_t)rd32(c, ti + 4);
    if (d) gcall(c, IB() + d, obj, 0, 0, 0);
}
static void abandon(cpu_t *c, catchrec *k, uint64_t prop_obj) {
    if (c->eh_catch != k) rt_trapf(c, "EH: urutan catch aktif rusak");
    c->eh_catch = k->next;
    if (k->obj != prop_obj) destroy_obj(c, k->obj, k->ti);
    free(k);
}

/* ---------- penelusuran frame ---------- */
typedef struct {
    ctx_t ctx;               /* konteks di titik call frame ini */
    uint64_t caller_rsp, est, fi, fstart;
    int kind, s_search, s_unwind, fh3_try;  /* fh3_try: frame = funclet catch FH3 milik try ini (-1 = bukan) */
    uint8_t uflags;
    catchrec *abandon;       /* catch yang ditinggalkan sebelum frame ini di-unwind (frame = induk catch) */
} frm_t;

/* Isi f dari konteks *x lalu majukan *x ke frame pemanggil. 0 = akhir stack guest. */
static int frame_next(cpu_t *c, ctx_t *x, frm_t *f, catchrec **K) {
    memset(f, 0, sizeof *f);
    f->fh3_try = -1;
    int ov = 0;
    if (x->rip == EH_RET_CATCH) {
        catchrec *k = *K;
        if (!k || k->sent_sp + 8 != x->r[4]) rt_trapf(c, "EH: frame funclet catch tanpa catatan catch aktif");
        *x = k->parent; f->abandon = k; ov = 1; *K = k->next;
    }
    if (x->rip == EH_RET_CALL) rt_trapf(c, "exception keluar dari destruktor/funclet saat unwind: std::terminate (fatal di Windows juga)");
    uint64_t B = IB();
    if (x->rip < B || x->rip >= B + rt_eh_image.size) return 0;
    f->ctx = *x;
    fr_t u;
    vunwind(c, x, &u);
    f->caller_rsp = x->r[4];
    f->est = u.establisher;
    f->fstart = B + u.begin;
    f->uflags = u.flags;
    f->kind = u.flags ? handler_kind(u.handler) : 0;
    int st = -1;
    if (f->kind == 4) {
        fi4_t fi; f->fi = B + (int32_t)rd32(c, u.hdata); fi4_read(c, f->fi, &fi);
        if (fi.hdr & 1) f->est = rd64(c, f->est + fi.disp_frame);          /* funclet catch: frame induk */
        st = fi4_state(c, &fi, f->fstart, f->ctx.rip);
    } else if (f->kind == 3) {
        fi3_t fi; f->fi = B + (int32_t)rd32(c, u.hdata); fi3_read(c, f->fi, &fi);
        st = fi3_state(c, &fi, f->ctx.rip);
        for (uint32_t t = 0; t < fi.ntry && f->fh3_try < 0; t++) {
            try_t tr; uint32_t nc; fi3_try(c, &fi, t, &tr, &nc);
            for (uint32_t j = 0; j < nc; j++) {
                hnd_t h; fi3_handler(c, &tr, j, &h);
                if (h.fun == f->fstart) { f->fh3_try = (int)t; f->est = rd64(c, f->est + h.disp_frame); break; }
            }
        }
    } else if (f->kind == 5) {
        f->fi = u.hdata;
    } else if (f->kind == 255) {
        rt_trapf(c, "EH: handler bahasa 0x%llx (frame 0x%llx) tidak dikenal", (unsigned long long)u.handler, (unsigned long long)f->ctx.rip);
    }
    f->s_search = f->s_unwind = st;
    if (ov) { f->s_search = f->abandon->try_ch; f->s_unwind = f->abandon->try_lo; }
    return 1;
}

typedef struct { int found, try_idx, seh_scope; try_t tr; hnd_t h; uint64_t ct; } match_t;

static int noexcept_frame(cpu_t *c, const frm_t *f) {
    if (f->kind == 4) { fi4_t fi; fi4_read(c, f->fi, &fi); return (fi.hdr & 64) != 0; }
    if (f->kind == 3) { fi3_t fi; fi3_read(c, f->fi, &fi); return (fi.flags & 4) != 0; }
    return 0;
}

static int search_frame(cpu_t *c, const frm_t *f, uint64_t ti, match_t *m) {
    memset(m, 0, sizeof *m);
    if (!(f->uflags & 1)) return 0;
    uint64_t B = IB();
    int s = f->s_search;
    uint64_t cta = B + (int32_t)rd32(c, ti + 12);
    int nct = (int32_t)rd32(c, cta);
    if (f->kind == 4 || f->kind == 3) {
        try_t tr[256]; int nt;
        fi4_t f4; fi3_t f3; try_t lim = { 0, 0, 0, 0 };
        if (f->kind == 4) { fi4_read(c, f->fi, &f4); nt = fi4_tries(c, &f4, tr, 256); }
        else {
            fi3_read(c, f->fi, &f3); nt = (int)f3.ntry;
            if (nt > 256) rt_trapf(c, "FH3: %d blok try", nt);
            for (int t = 0; t < nt; t++) { uint32_t nc; fi3_try(c, &f3, (uint32_t)t, &tr[t], &nc); }
            if (f->fh3_try >= 0) lim = tr[f->fh3_try];
        }
        for (int t = 0; t < nt; t++) {
            if ((int)tr[t].lo > s || s > (int)tr[t].hi) continue;
            if (f->kind == 3 && f->fh3_try >= 0 && !(tr[t].lo > lim.hi && tr[t].hi <= lim.ch)) continue;  /* hanya try di dalam catch */
            hnd_t hs[64]; int nh;
            if (f->kind == 4) nh = fi4_handlers(c, &tr[t], f->fstart, hs, 64);
            else { uint32_t nc; try_t tt; fi3_try(c, &f3, (uint32_t)t, &tt, &nc); nh = (int)nc; if (nh > 64) rt_trapf(c, "FH3: %d handler", nh);
                   for (int j = 0; j < nh; j++) fi3_handler(c, &tr[t], (uint32_t)j, &hs[j]); }
            for (int j = 0; j < nh; j++)
                for (int k = 0; k < nct; k++) {
                    uint64_t ct = B + (int32_t)rd32(c, cta + 4 + 4ull * k);
                    if (!type_match(c, &hs[j], ct, ti)) continue;
                    m->found = 1; m->try_idx = t; m->tr = tr[t]; m->h = hs[j]; m->ct = ct;
                    return 1;
                }
        }
    } else if (f->kind == 5) {
        uint32_t n = rd32(c, f->fi), pc = (uint32_t)(f->ctx.rip - B);
        for (uint32_t k = 0; k < n; k++) {
            uint64_t e = f->fi + 4 + 16ull * k;
            uint32_t b = rd32(c, e), en = rd32(c, e + 4), ha = rd32(c, e + 8), jt = rd32(c, e + 12);
            if (pc < b || pc >= en || !jt) continue;
            if (ha != 1) rt_trapf(c, "EH: filter __except 0x%llx belum didukung untuk exception C++", (unsigned long long)(B + ha));
            m->found = 1; m->seh_scope = (int)k; m->try_idx = -1;
            return 1;
        }
    }
    return 0;
}

/* Fase 2: jalankan aksi unwind frame. to_state: -1 = seluruh frame; seh_lim: jumlah scope SEH yang diperiksa. */
static void unwind_frame(cpu_t *c, const frm_t *f, int to_state, int seh_lim) {
    if (!(f->uflags & 2)) return;
    if (f->kind == 4) {
        fi4_t fi; fi4_read(c, f->fi, &fi);
        fi4_unwind(c, &fi, f->est, f->s_unwind, to_state);
    } else if (f->kind == 3) {
        fi3_t fi; fi3_read(c, f->fi, &fi);
        int to = to_state;
        if (f->fh3_try >= 0 && to < 0) {   /* funclet catch FH3: hanya state di dalam catch */
            try_t tr; uint32_t nc; fi3_try(c, &fi, (uint32_t)f->fh3_try, &tr, &nc); to = (int)tr.hi;
        }
        fi3_unwind(c, &fi, f->est, f->s_unwind, to);
    } else if (f->kind == 5) {
        uint64_t B = IB();
        uint32_t n = rd32(c, f->fi), pc = (uint32_t)(f->ctx.rip - B);
        if (seh_lim >= 0 && (uint32_t)seh_lim < n) n = (uint32_t)seh_lim;
        for (uint32_t k = 0; k < n; k++) {
            uint64_t e = f->fi + 4 + 16ull * k;
            uint32_t b = rd32(c, e), en = rd32(c, e + 4), ha = rd32(c, e + 8), jt = rd32(c, e + 12);
            if (pc >= b && pc < en && !jt) gcall(c, B + ha, 1, f->est, 0, 0);   /* __finally, abnormal */
        }
    }
}

static _Noreturn void land(cpu_t *c, const ctx_t *x, uint64_t func, uint64_t caller_rsp, uint64_t cont) {
    rt_ehrec *r = (rt_ehrec *)c->eh_top;
    while (r && !(r->func == func && r->entry_rsp == caller_rsp - 8)) r = r->next;
    if (!r) rt_trapf(c, "EH: titik pendaratan fungsi 0x%llx (rsp masuk 0x%llx) tidak aktif; lanjutan 0x%llx",
                     (unsigned long long)func, (unsigned long long)(caller_rsp - 8), (unsigned long long)cont);
    uint64_t rax = c->r[0];
    memcpy(c->r, x->r, sizeof c->r);
    memcpy(c->x, x->x, sizeof c->x);
    c->r[0] = rax;
    r->cont = cont;
    c->eh_top = r;
    c->csn = r->csn;
    siglongjmp(r->jb, 1);
}

uint64_t rt_eh_landed(rt_ehrec *r) { return r->cont; }

static frm_t *frames_grow(frm_t *fr, int n, int *cap) {
    if (n < *cap) return fr;
    if (*cap >= MAX_FRAMES) trap("EH: stack guest terlalu dalam");
    *cap = *cap ? *cap * 2 : 64;
    fr = realloc(fr, sizeof(frm_t) * (size_t)*cap);
    if (!fr) trap("EH: memori habis");
    return fr;
}

/* ---------- throw ---------- */
static _Noreturn void eh_throw(cpu_t *c, uint64_t obj, uint64_t ti) {
    ctx_t x;
    memcpy(x.r, c->r, sizeof x.r); memcpy(x.x, c->x, sizeof x.x);
    x.rip = rd64(c, c->r[4]); x.r[4] = c->r[4] + 8;
    uint64_t throw_rip = x.rip;
    catchrec *K = c->eh_catch;
    frm_t *fr = NULL;
    match_t m;
    int n = 0, cap = 0;
    for (;;) {
        fr = frames_grow(fr, n, &cap);
        if (!frame_next(c, &x, &fr[n], &K)) {
            char tn[160]; type_name(c, ti, tn, sizeof tn);
            rt_trapf(c, "exception C++ %s dari 0x%llx tidak tertangkap (std::terminate; fatal di Windows juga)", tn, (unsigned long long)throw_rip);
        }
        if (search_frame(c, &fr[n], ti, &m)) break;
        if (noexcept_frame(c, &fr[n]))
            rt_trapf(c, "exception melewati fungsi noexcept 0x%llx: std::terminate", (unsigned long long)fr[n].fstart);
        n++;
    }
    frm_t *T = &fr[n];
    /* fase 2 */
    if (T->kind != 5) build_catch_obj(c, T->est, &m.h, m.ct, obj);
    for (int i = 0; i < n; i++) {
        if (fr[i].abandon) abandon(c, fr[i].abandon, obj);
        unwind_frame(c, &fr[i], -1, -1);
    }
    if (T->abandon) abandon(c, T->abandon, obj);
    ctx_t tctx = T->ctx;
    uint64_t func = T->fstart, caller = T->caller_rsp, cont;
    if (T->kind == 5) {
        unwind_frame(c, T, -1, m.seh_scope);
        uint64_t e = T->fi + 4 + 16ull * (uint32_t)m.seh_scope;
        cont = IB() + rd32(c, e + 12);
        free(fr);
        c->r[0] = EH_EXC_CODE;
        land(c, &tctx, func, caller, cont);
    }
    unwind_frame(c, T, (int)m.tr.lo, -1);
    catchrec *k = calloc(1, sizeof *k);
    k->obj = obj; k->ti = ti; k->parent = tctx; k->try_lo = (int)m.tr.lo; k->try_ch = (int)m.tr.ch;
    k->er[0] = EH_EXC_CODE | (1ull << 32); k->er[1] = 0; k->er[2] = throw_rip; k->er[3] = 4;
    k->er[4] = 0x19930520; k->er[5] = obj; k->er[6] = ti;
    k->sent_sp = gsp(c);
    k->next = c->eh_catch; c->eh_catch = k;
    uint64_t est = T->est;
    int tkind = T->kind;
    free(fr);
    uint64_t rax = gcall_at(c, k->sent_sp, m.h.fun, m.h.fun, est, 0x100, 0, EH_RET_CATCH);
    if (c->eh_catch != k) rt_trapf(c, "EH: catch aktif berubah setelah funclet");
    c->eh_catch = k->next;
    cont = rax;
    if (tkind == 4 && m.h.ncont && rax < 2) cont = m.h.cont[rax];
    free(k);
    destroy_obj(c, obj, ti);
    land(c, &tctx, func, caller, cont);
}

void imp_VCRUNTIME140__CxxThrowException(cpu_t *c) {
    uint64_t obj = c->r[1], ti = c->r[2];
    if (!ti) {                                     /* throw; */
        catchrec *k = c->eh_catch;
        if (!k) rt_trapf(c, "throw; tanpa exception aktif: std::terminate");
        obj = k->obj; ti = k->ti;
    }
    eh_throw(c, obj, ti);
}

/* ---------- setjmp / longjmp (_JUMP_BUFFER x64) ---------- */
void imp_VCRUNTIME140___intrinsic_setjmp(cpu_t *c) {
    uint64_t jb = c->r[1], sp = c->r[4];
    static const int R[9] = { 3, 4, 5, 6, 7, 12, 13, 14, 15 };
    wr64(c, jb, c->r[2]);
    for (int k = 0; k < 9; k++) wr64(c, jb + 8 + 8 * k, R[k] == 4 ? sp + 8 : c->r[R[k]]);
    wr64(c, jb + 80, rd64(c, sp));
    wr32(c, jb + 88, 0x1F80); wr16(c, jb + 92, 0x27F); wr16(c, jb + 94, 0);
    for (int k = 0; k < 10; k++) { wr64(c, jb + 96 + 16 * k, c->x[6 + k][0]); wr64(c, jb + 104 + 16 * k, c->x[6 + k][1]); }
    c->r[0] = 0;
}

void imp_VCRUNTIME140_longjmp(cpu_t *c) {
    uint64_t jb = c->r[1];
    uint32_t val = (uint32_t)c->r[2];
    if (!val) val = 1;
    uint64_t jrsp = rd64(c, jb + 16), jrip = rd64(c, jb + 80);
    ctx_t x;
    memcpy(x.r, c->r, sizeof x.r); memcpy(x.x, c->x, sizeof x.x);
    x.rip = rd64(c, c->r[4]); x.r[4] = c->r[4] + 8;
    catchrec *K = c->eh_catch;
    frm_t *fr = NULL;
    int n = 0, cap = 0;
    uint32_t ji;
    uint64_t jfunc = lookup_rf(c, jrip, &ji) ? IB() + rd32(c, rt_eh_image.pdata + 12ull * ji) : 0;
    for (;;) {
        fr = frames_grow(fr, n, &cap);
        if (!frame_next(c, &x, &fr[n], &K))
            rt_trapf(c, "longjmp: frame setjmp (rsp 0x%llx, rip 0x%llx) tidak ditemukan", (unsigned long long)jrsp, (unsigned long long)jrip);
        if (fr[n].fstart == jfunc && fr[n].ctx.r[4] == jrsp) break;
        n++;
    }
    frm_t *T = &fr[n];
    if (rd64(c, jb)) {                             /* Frame != 0: unwind seperti RtlUnwind(STATUS_LONGJUMP) */
        for (int i = 0; i < n; i++) { if (fr[i].abandon) abandon(c, fr[i].abandon, 0); unwind_frame(c, &fr[i], -1, -1); }
        if (T->abandon) abandon(c, T->abandon, 0);
        int ts = -1;
        if (T->kind == 4) { fi4_t fi; fi4_read(c, T->fi, &fi); ts = fi4_state(c, &fi, T->fstart, jrip); }
        else if (T->kind == 3) { fi3_t fi; fi3_read(c, T->fi, &fi); ts = fi3_state(c, &fi, jrip); }
        if (T->kind == 3 || T->kind == 4) unwind_frame(c, T, ts, -1);
    }
    ctx_t t = T->ctx;
    static const int R[9] = { 3, 4, 5, 6, 7, 12, 13, 14, 15 };
    for (int k = 0; k < 9; k++) t.r[R[k]] = rd64(c, jb + 8 + 8 * k);
    for (int k = 0; k < 10; k++) { t.x[6 + k][0] = rd64(c, jb + 96 + 16 * k); t.x[6 + k][1] = rd64(c, jb + 104 + 16 * k); }
    uint64_t func = T->fstart, caller = T->caller_rsp;
    free(fr);
    c->r[0] = val;
    land(c, &t, func, caller, jrip);
}

/* ---------- lain-lain VCRUNTIME ---------- */
void imp_VCRUNTIME140___std_terminate(cpu_t *c) { rt_trapf(c, "std::terminate dipanggil (fatal di Windows juga)"); }
static _Thread_local uint64_t g_cur_exc, g_cur_ctx;
void imp_VCRUNTIME140___current_exception(cpu_t *c) {
    catchrec *k = c->eh_catch;
    g_cur_exc = k ? (uint64_t)(uintptr_t)k->er : 0;
    c->r[0] = (uint64_t)(uintptr_t)&g_cur_exc;
}
void imp_VCRUNTIME140___current_exception_context(cpu_t *c) { g_cur_ctx = 0; c->r[0] = (uint64_t)(uintptr_t)&g_cur_ctx; }

/* ---------- KERNEL32: API unwind (CONTEXT x64: Rax di 0x78, Rip 0xF8, Xmm0 di 0x1A0) ---------- */
static void ctx_load(cpu_t *c, uint64_t p, ctx_t *x) {
    for (int k = 0; k < 16; k++) x->r[k] = rd64(c, p + 0x78 + 8 * k);
    for (int k = 0; k < 16; k++) { x->x[k][0] = rd64(c, p + 0x1A0 + 16 * k); x->x[k][1] = rd64(c, p + 0x1A8 + 16 * k); }
    x->rip = rd64(c, p + 0xF8);
}
static void ctx_store(cpu_t *c, uint64_t p, const ctx_t *x) {
    for (int k = 0; k < 16; k++) wr64(c, p + 0x78 + 8 * k, x->r[k]);
    for (int k = 0; k < 16; k++) { wr64(c, p + 0x1A0 + 16 * k, x->x[k][0]); wr64(c, p + 0x1A8 + 16 * k, x->x[k][1]); }
    wr64(c, p + 0xF8, x->rip);
}
void imp_KERNEL32_RtlCaptureContext(cpu_t *c) {
    uint64_t p = c->r[1];
    for (uint64_t k = 0; k < 0x4D0; k += 8) wr64(c, p + k, 0);
    ctx_t x;
    memcpy(x.r, c->r, sizeof x.r); memcpy(x.x, c->x, sizeof x.x);
    x.rip = rd64(c, c->r[4]); x.r[4] = c->r[4] + 8;
    ctx_store(c, p, &x);
    wr32(c, p + 0x30, 0x10000F);                   /* CONTEXT_CONTROL|INTEGER|SEGMENTS|FLOATING_POINT */
    wr32(c, p + 0x34, 0x1F80);
    wr16(c, p + 0x38, 0x33); wr16(c, p + 0x3A, 0x2B); wr16(c, p + 0x3C, 0x2B); wr16(c, p + 0x3E, 0x53);
    wr16(c, p + 0x40, 0x2B); wr16(c, p + 0x42, 0x2B);
    wr32(c, p + 0x44, 0x202 | (c->cf ? 1 : 0) | (c->pf ? 4 : 0) | (c->zf ? 0x40 : 0) | (c->sf ? 0x80 : 0) | (c->of ? 0x800 : 0));
    wr16(c, p + 0x100, 0x27F); wr32(c, p + 0x100 + 24, 0x1F80); wr32(c, p + 0x100 + 28, 0xFFFF);
}
void imp_KERNEL32_RtlLookupFunctionEntry(cpu_t *c) {
    uint32_t k;
    if (lookup_rf(c, c->r[1], &k)) { wr64(c, c->r[2], IB()); c->r[0] = rt_eh_image.pdata + 12ull * k; }
    else { c->r[0] = 0; }
}
void imp_KERNEL32_RtlVirtualUnwind(cpu_t *c) {
    uint32_t type = (uint32_t)rt_arg(c, 0);
    uint64_t pc = rt_arg(c, 2), cp = rt_arg(c, 4), hd = rt_arg(c, 5), ef = rt_arg(c, 6);
    ctx_t x;
    ctx_load(c, cp, &x);
    x.rip = pc;
    fr_t f;
    vunwind(c, &x, &f);
    ctx_store(c, cp, &x);
    if (ef) wr64(c, ef, f.establisher);
    if (hd) wr64(c, hd, f.hdata);
    c->r[0] = (f.flags & type) ? f.handler : 0;
}
void imp_KERNEL32_UnhandledExceptionFilter(cpu_t *c) {
    uint64_t ep = c->r[1], er = ep ? rd64(c, ep) : 0;
    rt_trapf(c, "UnhandledExceptionFilter: exception 0x%08x di 0x%llx (proses berakhir di Windows juga)",
             er ? rd32(c, er) : 0, er ? (unsigned long long)rd64(c, er + 16) : 0ull);
}
