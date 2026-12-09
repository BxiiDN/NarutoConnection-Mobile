// SPDX-License-Identifier: MIT
#include "skeleton.h"

#include <cmath>

namespace nsc {

const char *eulerName(EulerOrder o) {
    static const char *n[] = {"XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX"};
    return n[int(o)];
}

bool parseCoord(const uint8_t *p, uint32_t n, Bone &b, std::string &err) {
    if (n < 40) { err = "coord terlalu kecil"; return false; }
    for (int k = 0; k < 3; ++k) {
        b.pos[k] = bef(p + 4 * k);
        b.rotDeg[k] = bef(p + 12 + 4 * k);
        b.scale[k] = bef(p + 24 + 4 * k);
    }
    for (int k = 0; k < 9; ++k) {
        float v = bef(p + 4 * k);
        if (!std::isfinite(v)) { err = "coord berisi nilai tak hingga/NaN"; return false; }
    }
    return true;
}

bool parseClump(const Xfbin &x, const std::vector<uint8_t> &file, const XfbinChunk &c, Skeleton &s, std::string &err) {
    const uint8_t *p = file.data() + c.dataOffset;
    uint32_t n = c.dataSize;
    if (n < 8) { err = "clump terlalu kecil"; return false; }
    uint16_t cnt = be16(p + 4);
    uint32_t idx = 8 + uint32_t(cnt) * 2;
    if (idx + uint32_t(cnt) * 4 > n) { err = "tabel tulang clump terpotong"; return false; }
    s.clumpName = x.name(c);
    s.bones.resize(cnt);
    for (uint16_t i = 0; i < cnt; ++i) {
        Bone &b = s.bones[i];
        b.parent = int16_t(be16(p + 8 + 2 * i));
        if (b.parent >= int(i) || b.parent < -1) { err = "induk tulang tidak sebelum anaknya"; return false; }
        const Xfbin::Map *m = x.resolve(c, be32(p + idx + 4 * i));
        if (!m || x.types[m->type] != "nuccChunkCoord") { err = "id tulang tidak menunjuk nuccChunkCoord"; return false; }
        b.name = x.names[m->name];
        const XfbinChunk *cc = x.chunkFor(m, c);
        if (!cc) { err = "chunk coord tidak ditemukan: " + b.name; return false; }
        if (!parseCoord(file.data() + cc->dataOffset, cc->dataSize, b, err)) return false;
    }
    return true;
}

static void mul(const float a[16], const float b[16], float o[16]) {
    float r[16];
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float v = 0;
            for (int k = 0; k < 4; ++k) v += a[k * 4 + row] * b[col * 4 + k];
            r[col * 4 + row] = v;
        }
    for (int i = 0; i < 16; ++i) o[i] = r[i];
}

static void rotAxis(int axis, float deg, float m[16]) {
    float r = deg * float(M_PI) / 180.0f, c = std::cos(r), s = std::sin(r);
    for (int i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.f : 0.f;
    int a = (axis + 1) % 3, b = (axis + 2) % 3;  // rotation in the (a,b) plane
    m[a * 4 + a] = c; m[b * 4 + a] = -s;
    m[a * 4 + b] = s; m[b * 4 + b] = c;
}

std::vector<std::array<float, 16>> Skeleton::world(EulerOrder order) const {
    static const int seq[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    std::vector<std::array<float, 16>> w(bones.size());
    for (size_t i = 0; i < bones.size(); ++i) {
        const Bone &b = bones[i];
        float local[16], r[16], t[16];
        for (int k = 0; k < 16; ++k) local[k] = (k % 5 == 0) ? 1.f : 0.f;
        // R = R_first applied first: M = T * R_last * ... * R_first * S
        const int *q = seq[int(order)];
        for (int k = 0; k < 3; ++k) { rotAxis(q[k], b.rotDeg[q[k]], r); mul(r, local, local); }
        for (int col = 0; col < 3; ++col)
            for (int row = 0; row < 3; ++row) local[col * 4 + row] *= b.scale[col];
        for (int k = 0; k < 16; ++k) t[k] = local[k];
        t[12] = b.pos[0]; t[13] = b.pos[1]; t[14] = b.pos[2];
        if (b.parent >= 0) mul(w[size_t(b.parent)].data(), t, w[i].data());
        else for (int k = 0; k < 16; ++k) w[i][size_t(k)] = t[k];
    }
    return w;
}

void transformPoint(const std::array<float, 16> &m, const float in[3], float out[3]) {
    for (int r = 0; r < 3; ++r) out[r] = m[size_t(r)] * in[0] + m[size_t(4 + r)] * in[1] + m[size_t(8 + r)] * in[2] + m[size_t(12 + r)];
}

}  // namespace nsc
