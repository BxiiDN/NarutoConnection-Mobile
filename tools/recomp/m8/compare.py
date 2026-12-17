#!/usr/bin/env python3
"""Bandingkan keluaran M8: acuan (Windows asli) vs hasil rekompilasi. Tag 'u:' = bit float/double, dilaporkan
dalam ULP; lainnya harus sama persis. Keluar 1 bila ada nilai eksak berbeda."""
import struct, sys

def load(p):
    d = {}
    for ln in open(p):
        ln = ln.strip()
        if ln:
            t, v = ln.split(); d[t] = int(v, 16)
    return d

def ulp(a, b, is_f32):
    if is_f32:
        fa, fb = struct.unpack('<f', struct.pack('<I', a))[0], struct.unpack('<f', struct.pack('<I', b))[0]
    else:
        fa, fb = struct.unpack('<d', struct.pack('<Q', a))[0], struct.unpack('<d', struct.pack('<Q', b))[0]
    if a == b: return 0
    if fa != fa or fb != fb: return 0 if (fa != fa) == (fb != fb) else float('inf')
    def ordered(x, bits):
        sign = 1 << (bits - 1)
        return (sign - (x & (sign - 1))) if x & sign else sign + x
    bits = 32 if is_f32 else 64
    return abs(ordered(a, bits) - ordered(b, bits))

ref, got = load(sys.argv[1]), load(sys.argv[2])
bad = [t for t in ref if not t.startswith('u:') and ref.get(t) != got.get(t)]
missing = [t for t in ref if t not in got]
us = [(ulp(ref[t], got[t], (ref[t] >> 32) == 0 and t.startswith('u:f')), t) for t in ref if t.startswith('u:') and t in got]
exact_n = sum(1 for t in ref if not t.startswith('u:'))
print(f"eksak: {exact_n - len(bad)}/{exact_n} sama" + (f"; BERBEDA ({len(bad)}): {', '.join(bad[:25])}{' ...' if len(bad) > 25 else ''}" if bad else ""))
if missing: print(f"hilang: {', '.join(missing)}")
if us:
    zero = sum(1 for u, _ in us if u == 0); mx = max(us)
    print(f"transenden: {len(us)} nilai, {zero} identik bit, maks {mx[0]} ULP ({mx[1]})")
sys.exit(1 if bad or missing else 0)
