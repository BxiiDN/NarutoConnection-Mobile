// SPDX-License-Identifier: MIT
#include "nud.h"

#include <cmath>
#include <cstring>

#include "xfbin.h"

namespace nsc {

static float half(uint16_t h) {
    uint32_t s = uint32_t(h >> 15) << 31, e = (h >> 10) & 31, m = h & 1023, u;
    if (e == 0) {
        if (!m) u = s;
        else { e = 127 - 15 + 1; while (!(m & 1024)) { m <<= 1; --e; } m &= 1023; u = s | e << 23 | m << 13; }
    } else if (e == 31) u = s | 0x7F800000u | m << 13;
    else u = s | (e + 112) << 23 | m << 13;
    float f; std::memcpy(&f, &u, 4); return f;
}
static inline uint16_t be16p(const uint8_t *p) { return uint16_t(p[0] << 8 | p[1]); }

// Bytes of the position/normal block for each documented vertex type (no-bone layout).
static int geomSize(uint8_t t) {
    switch (t) {
        case 0: return 16;           // pos(3f) + pad(1f)
        case 1: return 32;           // pos(3f)+pad(1f) + normal(3f)+pad(1f)
        case 3: return 12 + 4 + 48;  // pos + pad + normal/bitan/tan (4f each)
        case 6: return 12 + 8;       // pos + normal(4h)
        case 7: return 12 + 24;      // pos + normal/bitan/tan (4h each)
        default: return -1;
    }
}
static int colorSize(uint8_t c) { return c == 0 ? 0 : c == 2 ? 4 : c == 4 ? 8 : -1; }
static int boneSize(uint8_t b) { return b == 0 ? 0 : b == 0x10 ? 32 : b == 0x20 ? 16 : b == 0x40 ? 8 : -1; }

static void readGeom(const uint8_t *v, uint8_t t, NudVertex &o) {
    for (int k = 0; k < 3; ++k) o.pos[k] = bef(v + 4 * k);
    o.normal[0] = o.normal[1] = 0; o.normal[2] = 1;
    if (t == 1) for (int k = 0; k < 3; ++k) o.normal[k] = bef(v + 16 + 4 * k);
    if (t == 3) for (int k = 0; k < 3; ++k) o.normal[k] = bef(v + 16 + 4 * k);
    if (t == 6 || t == 7) for (int k = 0; k < 3; ++k) o.normal[k] = half(be16p(v + 12 + 2 * k));
}

bool parseNud(const uint8_t *p, uint64_t n, NudMesh &m, std::string &err, NudStats *st) {
    if (n < 48 || std::memcmp(p, "NDP3", 4) != 0) { err = "bukan NDP3"; return false; }
    uint32_t fileSize = be32(p + 4);
    if (fileSize > n) { err = "ukuran NDP3 melebihi chunk"; return false; }
    uint16_t polysets = be16p(p + 10);
    uint64_t polyClump = uint64_t(be32(p + 16)) + 0x30, polySize = be32(p + 20);
    uint64_t vertClump = polyClump + polySize, vertSize = be32(p + 24);
    uint64_t addClump = vertClump + vertSize, addSize = be32(p + 28);
    if (addClump + addSize > fileSize) { err = "clump di luar file"; return false; }
    for (int k = 0; k < 4; ++k) m.sphere[k] = bef(p + 32 + 4 * k);
    uint64_t o = 48;
    for (uint16_t s = 0; s < polysets; ++s, o += 0x30) {
        if (o + 0x30 > fileSize) { err = "polyset terpotong"; return false; }
        int16_t bind = int16_t(be16p(p + o + 40));
        uint16_t pc = be16p(p + o + 42);
        uint64_t po = be32(p + o + 44);
        m.singleBind.push_back(bind);
        std::vector<NudPolygon> polys;
        for (uint16_t k = 0; k < pc; ++k) {
            uint64_t r = po + uint64_t(k) * 0x30;
            if (r + 0x30 > fileSize) { err = "rekaman poligon terpotong"; return false; }
            uint64_t iStart = be32(p + r), vStart = be32(p + r + 4), aStart = be32(p + r + 8);
            uint16_t vc = be16p(p + r + 12);
            uint8_t vs = p[r + 14], us = p[r + 15];
            uint16_t ic = be16p(p + r + 32);
            uint8_t polsize = p[r + 34];
            NudPolygon P;
            P.vertType = vs & 15; P.boneType = vs & 0xF0; P.uvCount = us >> 4; P.colorType = us & 15;
            P.materialOffset = be32(p + r + 16);
            int g = geomSize(P.vertType), c = colorSize(P.colorType), b = boneSize(P.boneType);
            if (g < 0 || c < 0 || b < 0) { err = "tata letak verteks belum didukung (type " + std::to_string(vs) + ", uv " + std::to_string(us) + ")"; return false; }
            int uvBytes = 4 * P.uvCount;
            // No bones: everything interleaved in the vertex clump. With bones: colour+UV in the vertex
            // clump, geometry+bone ids/weights in the "add" clump.
            uint64_t strideMain = P.boneType ? uint64_t(c + uvBytes) : uint64_t(g + c + uvBytes);
            uint64_t strideAdd = P.boneType ? uint64_t(g + b) : 0;
            if (vertClump + vStart + strideMain * vc > addClump) { err = "verteks melewati clump"; return false; }
            if (P.boneType && addClump + aStart + strideAdd * vc > addClump + addSize) { err = "verteks tambahan melewati clump"; return false; }
            P.vertices.resize(vc);
            for (uint32_t i = 0; i < vc; ++i) {
                NudVertex &V = P.vertices[i];
                std::memset(&V, 0, sizeof V);
                const uint8_t *mv = p + vertClump + vStart + strideMain * i;
                const uint8_t *cu = mv;
                if (!P.boneType) { readGeom(mv, P.vertType, V); cu = mv + g; }
                else {
                    const uint8_t *av = p + addClump + aStart + strideAdd * i;
                    readGeom(av, P.vertType, V);
                    const uint8_t *bw = av + g;
                    for (int k = 0; k < 4; ++k) {
                        if (P.boneType == 0x10) { V.boneIds[k] = uint8_t(be32(bw + 4 * k)); V.weights[k] = bef(bw + 16 + 4 * k); }
                        else if (P.boneType == 0x20) { V.boneIds[k] = uint8_t(be16p(bw + 2 * k)); V.weights[k] = half(be16p(bw + 8 + 2 * k)); }
                        else { V.boneIds[k] = bw[k]; V.weights[k] = bw[4 + k] / 255.0f; }
                    }
                }
                V.color[0] = V.color[1] = V.color[2] = V.color[3] = 255;
                if (P.colorType == 2) std::memcpy(V.color, cu, 4);
                else if (P.colorType == 4) for (int k = 0; k < 4; ++k) V.color[k] = uint8_t(std::fmin(255.f, std::fmax(0.f, half(be16p(cu + 2 * k)) * 255.f)));
                if (P.uvCount) { V.uv[0] = half(be16p(cu + c)); V.uv[1] = half(be16p(cu + c + 2)); }
                if (st) {
                    float dx = V.pos[0] - m.sphere[0], dy = V.pos[1] - m.sphere[1], dz = V.pos[2] - m.sphere[2];
                    if (std::sqrt(dx * dx + dy * dy + dz * dz) > m.sphere[3] * 1.01f + 0.01f) st->outsideSphere++;
                }
            }
            if (polyClump + iStart + uint64_t(ic) * 2 > vertClump) { err = "indeks melewati clump"; return false; }
            const uint8_t *ix = p + polyClump + iStart;
            if (polsize & 0x40) {  // triangle list
                for (uint32_t i = 0; i + 2 < ic; i += 3)
                    for (int k = 0; k < 3; ++k) P.triangles.push_back(be16p(ix + 2 * (i + k)));
            } else {               // triangle strips, 0xFFFF = restart
                uint32_t run = 0; uint16_t a = 0, b2 = 0;
                for (uint32_t i = 0; i < ic; ++i) {
                    uint16_t v = be16p(ix + 2 * i);
                    if (v == 0xFFFF) { run = 0; continue; }
                    if (run >= 2 && a != b2 && b2 != v && a != v) {
                        if (run & 1) { P.triangles.push_back(b2); P.triangles.push_back(a); P.triangles.push_back(v); }
                        else { P.triangles.push_back(a); P.triangles.push_back(b2); P.triangles.push_back(v); }
                    }
                    a = b2; b2 = v; ++run;
                }
            }
            for (auto t : P.triangles) if (t >= vc) { err = "indeks >= jumlah verteks"; return false; }
            if (st) { st->polys++; st->verts += vc; st->tris += P.triangles.size() / 3; }
            polys.push_back(std::move(P));
        }
        m.polysets.push_back(std::move(polys));
    }
    return true;
}

}  // namespace nsc
