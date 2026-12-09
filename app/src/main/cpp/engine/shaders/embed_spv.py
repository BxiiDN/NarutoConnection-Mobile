#!/usr/bin/env python3
"""Embeds SPIR-V binaries as uint32 arrays: embed_spv.py out.h name=file.spv ..."""
import struct, sys
out = sys.argv[1]
with open(out, 'w') as f:
    f.write('// Generated from GLSL by glslc; do not edit.\n#pragma once\n#include <cstdint>\n#include <cstddef>\n')
    for a in sys.argv[2:]:
        name, path = a.split('=', 1)
        b = open(path, 'rb').read()
        words = struct.unpack(f'<{len(b)//4}I', b)
        f.write(f'static const uint32_t {name}[] = {{' + ','.join(hex(w) for w in words) + '};\n')
        f.write(f'static const size_t {name}_size = sizeof({name});\n')
