#!/usr/bin/env python3
"""Pembangkit wrapper impor satu sumber.

Setiap impor ditulis SEKALI di w32/api_*.c sebagai fungsi C biasa bertipe nyata, diawali penanda:

    /*@ KERNEL32 GetTickCount64 */
    API u64 k_GetTickCount64(void) { ... }

Skrip ini menghasilkan w32/api_gen.c berisi:
  - sisi rekompilasi: void imp_<DLL>_<nama>(cpu_t *c) yang membaca argumen ABI Windows x64 dari cpu_t
    (posisi 0..3: rcx/rdx/r8/r9 atau xmm0..3 untuk float/double; sisanya stack) lalu memanggil fungsi itu;
  - sisi referensi x86 (-DW32_REF): tabel W32_API_BIND {dll, nama, fungsi} untuk IAT (fungsi API bertanda ms_abi).
Memori guest = memori host di kedua sisi (mode identity dan referensi x86), jadi pointer dipakai langsung.
"""
import glob, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = re.compile(r'/\*@\s+(\S+)\s+(\S+)\s*\*/\s*API\s+([^;{]*?)\b(\w+)\s*\(([^)]*)\)\s*\{', re.S)


def cls(t):
    t = t.strip()
    if '*' in t:
        return 'p'
    base = t.replace('const', '').split()
    if base and base[-1] in ('f32', 'float'):
        return 'f'
    if base and base[-1] in ('f64', 'double'):
        return 'd'
    return 'i'


def ptype(p):
    p = p.strip()
    if p in ('', 'void'):
        return None
    m = re.match(r'(.*?)(\w+)\s*$', p)
    return m.group(1).strip() if m and m.group(1).strip() else p


def vt(t):
    # pointer apa pun -> void * di prototipe hasil (ABI sama; tipe struct tidak perlu terlihat di sini)
    return 'void *' if cls(t) == 'p' else t


def proto(ret, fn, ps):
    return f'API {vt(ret)} {fn}({", ".join(vt(p) for p in ps) if ps else "void"});'


def mangle(dll, name):
    d = re.sub(r'[^A-Za-z0-9_]', '_', dll)
    n = name
    if not re.fullmatch(r'[A-Za-z_]\w*', n):  # nama MSVCP ber-mangling: sama dengan x64recomp.py
        import hashlib
        n = 'm' + hashlib.sha1(name.encode()).hexdigest()[:10]
    return f'imp_{d}_{n}'


def main():
    out = []
    seen = {}
    for f in sorted(glob.glob(os.path.join(HERE, 'api_*.c'))):
        if f.endswith('api_gen.c'):
            continue
        src = open(f).read()
        n_marks = len(re.findall(r'/\*@\s+\S+\s+\S+\s*\*/', src))
        found = list(MARK.finditer(src))
        if n_marks != len(found):   # penanda yang tidak langsung diikuti definisi API = kesalahan
            sys.exit(f'{os.path.basename(f)}: {n_marks} penanda tetapi {len(found)} definisi API cocok')
        for m in found:
            dll, name, ret, fn, params = m.groups()
            key = (dll.lower(), name)
            if key in seen:
                sys.exit(f'{os.path.basename(f)}: {dll}!{name} ganda (juga di {seen[key]})')
            seen[key] = os.path.basename(f)
            ps = [ptype(p) for p in params.split(',')] if params.strip() not in ('', 'void') else []
            ps = [p for p in ps if p is not None]
            out.append((dll, name, ret.strip(), fn, ps))
    g = ['/* DIHASILKAN oleh gen_api.py dari w32/api_*.c -- jangan disunting. */',
         '#include "api.h"', '#ifdef W32_REF',
         '#define P(f) (void *)(f)']
    for dll, name, ret, fn, ps in out:
        g.append(proto(ret, fn, ps))
    g.append('const w32_api_bind_t W32_API_BIND[] = {')
    for dll, name, ret, fn, ps in out:
        g.append(f'    {{ "{dll}", "{name}", P({fn}) }},')
    g += ['    { 0, 0, 0 } };', '#else', '#include "recomp_rt.h"',
          'static inline f32 xf(uint64_t b) { f32 v; uint32_t u = (uint32_t)b; memcpy(&v, &u, 4); return v; }',
          'static inline f64 xd(uint64_t b) { f64 v; memcpy(&v, &b, 8); return v; }',
          'static inline uint64_t bf(f32 v) { uint32_t u; memcpy(&u, &v, 4); return u; }',
          'static inline uint64_t bd(f64 v) { uint64_t u; memcpy(&u, &v, 8); return u; }']
    for dll, name, ret, fn, ps in out:
        args = []
        for i, t in enumerate(ps):
            k = cls(t)
            src = f'c->x[{i}][0]' if (k in 'fd' and i < 4) else f'rt_arg(c, {i})'
            if k == 'p':
                args.append(f'(void *)(uintptr_t)rt_arg(c, {i})')
            elif k == 'f':
                args.append(f'xf({src})')
            elif k == 'd':
                args.append(f'xd({src})')
            else:
                args.append(f'({t})rt_arg(c, {i})')
        call = f'{fn}({", ".join(args)})'
        rk = cls(ret)
        sym = mangle(dll, name)
        g.append(proto(ret, fn, ps))
        if ret == 'void':
            body = f'{call};'
        elif rk == 'f':
            body = f'c->x[0][0] = bf({call}); c->x[0][1] = 0;'
        elif rk == 'd':
            body = f'c->x[0][0] = bd({call}); c->x[0][1] = 0;'
        elif rk == 'p':
            body = f'c->r[0] = (uint64_t)(uintptr_t){call};'
        elif re.search(r'\b(u8|u16|u32|i8|i16|i32|int|BOOL|char)\b', ret):
            body = f'c->r[0] = (uint64_t)(uint32_t){call};'
        else:
            body = f'c->r[0] = (uint64_t){call};'
        g.append(f'void {sym}(cpu_t *c) {{ {body} }}')
    g += ['#endif', '']
    open(os.path.join(HERE, 'api_gen.c'), 'w').write('\n'.join(g))
    print(f'{len(out)} impor dari {len(set(s for s in seen.values()))} file')


if __name__ == '__main__':
    main()
