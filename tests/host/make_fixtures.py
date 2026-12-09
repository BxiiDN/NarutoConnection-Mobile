#!/usr/bin/env python3
"""Builds synthetic CRI/NUCC fixtures for the nscore host tests.

These are NOT game files. They follow the public @UTF / CPK / CRILAYLA layouts
so the C++ parsers can be tested without shipping commercial data.
Writes into the directory given as argv[1].
"""
import os
import struct
import sys


def utf_table(name, columns, rows):
    """columns: list of (name, type, storage) storage in {'row','const','zero'};
    type codes: 0 u8,2 u16,4 u32,6 u64,0xA string,0xB data. const value given as 4th item."""
    strings = bytearray(b"<NULL>\x00")
    str_index = {}

    def s(v):
        if v not in str_index:
            str_index[v] = len(strings)
            strings.extend(v.encode() + b"\x00")
        return str_index[v]

    s(name)
    data = bytearray()
    sizes = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4, 5: 4, 6: 8, 7: 8, 8: 4, 0xA: 4, 0xB: 8}
    fmt = {0: ">B", 2: ">H", 4: ">I", 6: ">Q"}

    def enc(t, v):
        if t in fmt:
            return struct.pack(fmt[t], v)
        if t == 0xA:
            return struct.pack(">I", s(v))
        if t == 0xB:
            off = len(data)
            data.extend(v)
            return struct.pack(">II", off, len(v))
        raise ValueError(t)

    schema = bytearray()
    row_len = 0
    for col in columns:
        cname, t, storage = col[0], col[1], col[2]
        flag = {"row": 0x50, "const": 0x30, "zero": 0x10}[storage] | t
        schema += struct.pack(">BI", flag, s(cname))
        if storage == "const":
            schema += enc(t, col[3])
        if storage == "row":
            row_len += sizes[t]
    row_bytes = bytearray()
    for r in rows:
        for i, col in enumerate(columns):
            if col[2] == "row":
                row_bytes += enc(col[1], r[i])
    rows_off = 32 + len(schema)
    strings_off = rows_off + len(row_bytes)
    data_off = strings_off + len(strings)
    body = bytes(schema + row_bytes + strings + data)
    table_size = 24 + len(body)
    hdr = b"@UTF" + struct.pack(">IHHIIIHHI", table_size, 1, rows_off - 8, strings_off - 8,
                                 data_off - 8, s(name), len(columns), row_len, len(rows))
    # rebuild strings after name registration is complete (s(name) was first, stable)
    return hdr + body


def mask(b):
    m = 0x655F
    out = bytearray()
    for x in b:
        out.append(x ^ (m & 0xFF))
        m = (m * 0x4115) & 0xFFFFFFFF
    return bytes(out)


def chunk(magic, utf):
    return magic + struct.pack("<IQ", 0xFF, len(utf)) + utf


def crilayla_encode(payload, ops):
    """payload: full decompressed file bytes (>=0x100). ops: list describing body tokens
    in decode order (from the END of the body backwards): ('lit', byte) or ('ref', dist13, length).
    Returns compressed stream."""
    header = payload[:0x100]
    body = payload[0x100:]
    bits = []

    def put(v, n):
        for i in range(n - 1, -1, -1):
            bits.append((v >> i) & 1)

    for op in ops:
        if op[0] == "lit":
            put(0, 1)
            put(op[1], 8)
        else:
            _, dist, length = op
            put(1, 1)
            put(dist, 13)
            rem = length - 3
            for w in (2, 3, 5, 8):
                mx = (1 << w) - 1
                if rem >= mx:
                    put(mx, w)
                    rem -= mx
                else:
                    put(rem, w)
                    rem = -1
                    break
            if rem >= 0:
                while True:
                    v = min(rem, 255)
                    put(v, 8)
                    rem -= v
                    if v != 255:
                        break
    while len(bits) % 8:
        bits.append(0)
    stream = bytearray()
    for i in range(0, len(bits), 8):
        b = 0
        for k in range(8):
            b = (b << 1) | bits[i + k]
        stream.append(b)
    # reader consumes bytes from the end of the compressed region backwards
    comp = bytes(reversed(stream))
    return b"CRILAYLA" + struct.pack("<II", len(body), len(comp)) + comp + header


def prng_bytes(n, seed=0x1234567):
    """Deterministic high-entropy bytes (stands in for an encrypted entry)."""
    out = bytearray()
    x = seed
    for _ in range(n):
        x = (x * 6364136223846793005 + 1442695040888963407) & 0xFFFFFFFFFFFFFFFF
        out.append((x >> 56) & 0xFF)
    return bytes(out)


def nucc_file():
    types = [b"nuccChunkNull", b"nuccChunkPage", b"nuccChunkTexture", b"nuccChunkIndex"]
    tblock = b"".join(t + b"\x00" for t in types)
    paths = [b"", b"c\\1nrt\\tex\\1nrtbod1.nut"]
    pblock = b"".join(p + b"\x00" for p in paths)
    hdr = b"NUCC" + struct.pack(">I", 0x79) + b"\x00" * 8
    tbl = struct.pack(">IIHH", 0, 4, 0x79, 0)
    tbl += struct.pack(">IIIIIIIIII", len(types), len(tblock), len(paths), len(pblock), 0, 0, 0, 0, 0, 0)
    return hdr + tbl + tblock + pblock + b"\x00" * 64


def main(out):
    os.makedirs(out, exist_ok=True)
    # --- CRILAYLA: body decodes from its end: last 4 bytes literal "WXYZ", then a back-ref copying them twice
    header = bytes(range(256))
    # body (12 bytes) = "WXYZWXYZWXYZ" built backwards: lits Z,Y,X,W fill the end, then ref len 8 dist 0
    body = b"WXYZWXYZWXYZ"
    ops = [("lit", ord("Z")), ("lit", ord("Y")), ("lit", ord("X")), ("lit", ord("W")), ("ref", 1, 8)]
    # ref: offset = outEnd - written + dist + 3 ; with written=4 and dist=1 -> points 4 bytes above current pos
    comp = crilayla_encode(header + body, ops)
    open(os.path.join(out, "crilayla.bin"), "wb").write(comp)
    open(os.path.join(out, "crilayla.expected"), "wb").write(header + body)

    nucc = nucc_file()
    open(os.path.join(out, "sample.xfbin"), "wb").write(nucc)

    # NUCC wrapped in CRILAYLA (all literals) so the probe can peek and decompress it
    nucc_padded = nucc + b"\x00" * max(0, 0x110 - len(nucc))
    lit_ops = [("lit", b) for b in reversed(nucc_padded[0x100:])]
    nucc_comp = crilayla_encode(nucc_padded, lit_ops)

    files = [("data/chr", "1nrt.xfbin", nucc), ("data/chr", "2sik.xfbin", nucc_comp, len(nucc_padded)),
             ("sound", "bgm.nus3bank", b"NUS3" + b"\x00" * 60),
             ("data/launch", "enc.xfbin", prng_bytes(4096))]
    for masked in (False, True):
        content = bytearray()
        rows = []
        for i, f in enumerate(files):
            off_in_content = len(content)
            content += f[2]
            while len(content) % 0x800:
                content.append(0)
            extract = f[3] if len(f) > 3 else len(f[2])
            rows.append([f[0], f[1], len(f[2]), extract, off_in_content, i, "<NULL>"])
        toc_cols = [("DirName", 0xA, "row"), ("FileName", 0xA, "row"), ("FileSize", 4, "row"),
                    ("ExtractSize", 4, "row"), ("FileOffset", 6, "row"), ("ID", 4, "row"),
                    ("UserString", 0xA, "row")]
        toc_utf = utf_table("CpkTocInfo", toc_cols, rows)
        toc_off = 0x800
        toc_chunk = chunk(b"TOC ", mask(toc_utf) if masked else toc_utf)
        content_off = toc_off + ((len(toc_chunk) + 0x7FF) // 0x800) * 0x800
        # FileOffset is relative to TocOffset -> shift rows
        for r in rows:
            r[4] += content_off - toc_off
        toc_utf = utf_table("CpkTocInfo", toc_cols, rows)
        toc_chunk = chunk(b"TOC ", mask(toc_utf) if masked else toc_utf)
        hdr_cols = [("UpdateDateTime", 6, "const", 0), ("ContentOffset", 6, "row"), ("ContentSize", 6, "row"),
                    ("TocOffset", 6, "row"), ("TocSize", 6, "row"), ("EtocOffset", 6, "zero"),
                    ("ItocOffset", 6, "zero"), ("Files", 4, "row"), ("Align", 2, "row"),
                    ("Version", 2, "const", 7), ("Revision", 2, "const", 14), ("Tvers", 0xA, "row")]
        hdr_utf = utf_table("CpkHeader", hdr_cols, [[0, content_off, len(content), toc_off, len(toc_chunk), 0, 0,
                                                       len(files), 0x800, 7, 14, "nscore-fixture"]])
        cpk = bytearray(chunk(b"CPK ", mask(hdr_utf) if masked else hdr_utf))
        cpk += b"\x00" * (toc_off - len(cpk))
        cpk += toc_chunk
        cpk += b"\x00" * (content_off - len(cpk))
        cpk += content
        name = "fixture_masked.cpk" if masked else "fixture.cpk"
        open(os.path.join(out, name), "wb").write(cpk)
    print("fixtures written to", out)


if __name__ == "__main__":
    main(sys.argv[1])
