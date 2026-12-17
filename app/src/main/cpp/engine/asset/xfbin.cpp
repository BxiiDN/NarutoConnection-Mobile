// SPDX-License-Identifier: MIT
#include "xfbin.h"

#include <cstring>

namespace nsc {

std::vector<const XfbinChunk *> Xfbin::ofType(const std::string &t) const {
    std::vector<const XfbinChunk *> v;
    for (auto &c : chunks)
        if (types[c.typeIndex] == t) v.push_back(&c);
    return v;
}

const XfbinChunk *Xfbin::chunkFor(const Map *m, const XfbinChunk &from) const {
    if (!m) return nullptr;
    const XfbinChunk *any = nullptr;
    for (auto &c : chunks) {
        if (c.typeIndex != m->type || c.nameIndex != m->name || c.pathIndex != m->path) continue;
        if (c.page == from.page) return &c;
        if (!any) any = &c;
    }
    return any;
}

static bool strtab(const uint8_t *p, size_t size, uint32_t count, std::vector<std::string> &out) {
    size_t o = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const void *z = memchr(p + o, 0, size - o);
        if (!z) return false;
        size_t e = size_t(static_cast<const uint8_t *>(z) - p);
        out.emplace_back(reinterpret_cast<const char *>(p + o), e - o);
        o = e + 1;
        if (o > size) return false;
    }
    return true;
}

bool parseXfbin(const std::vector<uint8_t> &b, Xfbin &x, std::string &err) {
    const size_t n = b.size();
    if (n < 68 || memcmp(b.data(), "NUCC", 4) != 0) { err = "bukan NUCC"; return false; }
    const uint8_t *p = b.data();
    x.version = be32(p + 4);
    uint32_t tableSize = be32(p + 16);
    uint32_t tc = be32(p + 28), ts = be32(p + 32), pc = be32(p + 36), ps = be32(p + 40);
    uint32_t nc = be32(p + 44), ns = be32(p + 48), mc = be32(p + 52), ms = be32(p + 56);
    uint32_t mic = be32(p + 60), xic = be32(p + 64);
    size_t o = 68;
    auto need = [&](size_t len) { return o + len <= n; };
    if (!need(ts) || !strtab(p + o, ts, tc, x.types)) { err = "tabel tipe rusak"; return false; }
    o += ts;
    if (!need(ps) || !strtab(p + o, ps, pc, x.paths)) { err = "tabel path rusak"; return false; }
    o += ps;
    if (!need(ns) || !strtab(p + o, ns, nc, x.names)) { err = "tabel nama rusak"; return false; }
    o += ns;
    o = (o + 3) & ~size_t(3);
    if (ms != mc * 12 || !need(ms)) { err = "chunk map rusak"; return false; }
    for (uint32_t i = 0; i < mc; ++i) {
        Xfbin::Map m{be32(p + o), be32(p + o + 4), be32(p + o + 8)};
        if (m.type >= tc || m.path >= pc || m.name >= nc) { err = "indeks chunk map di luar tabel"; return false; }
        x.maps.push_back(m);
        o += 12;
    }
    if (!need(size_t(xic) * 8)) { err = "extra indices terpotong"; return false; }
    for (uint32_t i = 0; i < xic; ++i, o += 8) x.extraIndices.emplace_back(be32(p + o), be32(p + o + 4));
    if (!need(size_t(mic) * 4)) { err = "map indices terpotong"; return false; }
    for (uint32_t i = 0; i < mic; ++i, o += 4) x.mapIndices.push_back(be32(p + o));
    (void)tableSize;  // header table size excludes the extra-index pairs; chunks follow the map indices
    uint32_t pageBase = 0;
    uint32_t page = 0, pageMaps = 0;
    while (o + 12 <= n) {
        uint32_t size = be32(p + o), mi = be32(p + o + 4);
        uint16_t ver = be16(p + o + 8);
        size_t data = o + 12;
        if (data + size > n) { err = "chunk melewati akhir file"; return false; }
        uint32_t gi = pageBase + mi;
        if (gi >= x.mapIndices.size() || x.mapIndices[gi] >= x.maps.size()) { err = "indeks chunk di luar map"; return false; }
        const auto &m = x.maps[x.mapIndices[gi]];
        const std::string &t = x.types[m.type];
        if (t == "nuccChunkPage") {
            if (size < 8) { err = "chunk page terlalu kecil"; return false; }
            pageMaps = be32(p + data);       // number of map indices used by this page
            pageBase += pageMaps;
            ++page;
        } else if (t != "nuccChunkNull" && t != "nuccChunkIndex") {
            XfbinChunk c;
            c.typeIndex = m.type; c.pathIndex = m.path; c.nameIndex = m.name;
            c.version = ver; c.dataOffset = data; c.dataSize = size; c.page = page; c.mapIndex = x.mapIndices[gi]; c.pageBase = pageBase;
            x.chunks.push_back(c);
        }
        o = data + size;
    }
    return true;
}

}  // namespace nsc
