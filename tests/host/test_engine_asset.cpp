// SPDX-License-Identifier: MIT
// Unit tests for the engine asset layer using hand-built vectors (no game data needed).
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

#include "engine/asset/nucc_cipher.h"
#include "engine/asset/ntp3.h"
#include "engine/asset/texdecode.h"
#include "engine/asset/xfbin.h"
#include "engine/asset/skeleton.h"
#include <cmath>

using namespace nsc;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("GAGAL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void testBC1() {
    // c0 = pure red 0xF800, c1 = pure blue 0x001F, c0 > c1 -> 4-colour mode.
    uint8_t b[8] = {0x00, 0xF8, 0x1F, 0x00, 0, 0, 0, 0};
    b[4] = 0b11100100;  // texels 0..3 use indices 0,1,2,3
    uint8_t o[64];
    decodeBC1Block(b, o);
    CHECK(o[0] == 255 && o[1] == 0 && o[2] == 0 && o[3] == 255);           // index 0: red
    CHECK(o[4] == 0 && o[5] == 0 && o[6] == 255);                          // index 1: blue
    CHECK(o[8] == 170 && o[10] == 85);                                     // index 2: 2/3 red + 1/3 blue
    CHECK(o[12] == 85 && o[14] == 170);                                    // index 3
    CHECK(o[16] == 255 && o[18] == 0);                                     // texel 4 index 0
    // c0 <= c1 -> 3-colour + transparent black
    uint8_t t[8] = {0x1F, 0x00, 0x00, 0xF8, 0xFF, 0, 0, 0};
    decodeBC1Block(t, o);
    CHECK(o[3] == 0 && o[0] == 0 && o[2] == 0);                            // index 3 transparent
}

static void testBC3Alpha() {
    uint8_t b[8] = {255, 0, 0, 0, 0, 0, 0, 0};
    // texel0 idx0 (255), texel1 idx1 (0), texel2 idx2 (6/7*255 + ... ) => (6*255+0)/7 = 218
    uint64_t bits = 0 | (1ull << 3) | (2ull << 6) | (7ull << 9);
    for (int i = 0; i < 6; ++i) b[2 + i] = uint8_t(bits >> (8 * i));
    uint8_t o[16];
    decodeBC3AlphaBlock(b, o);
    CHECK(o[0] == 255 && o[1] == 0 && o[2] == 218 && o[3] == 36);
    uint8_t c[8] = {0, 255, 0, 0, 0, 0, 0, 0};                             // a0<=a1: 6-step + 0/255
    bits = 6ull | (7ull << 3);
    for (int i = 0; i < 6; ++i) c[2 + i] = uint8_t(bits >> (8 * i));
    decodeBC3AlphaBlock(c, o);
    CHECK(o[0] == 0 && o[1] == 255);
}

static void testLevelSizes() {
    CHECK(texLevelSize(TexFormat::BC3, 512, 512) == 0x40000);
    CHECK(texLevelSize(TexFormat::BC1, 1, 1) == 8);
    CHECK(texLevelSize(TexFormat::BC3, 2, 2) == 16);
    CHECK(texLevelSize(TexFormat::RGB565, 4, 2) == 16);
}

static void testCipher() {
    // Known xorshift128 (Marsaglia, seeds 123456789,362436069,521288629,88675123): first output 3701687786.
    NuccCipherKey k; k.valid = true; k.x = 123456789; k.y = 362436069; k.z = 521288629; k.w = 88675123;
    std::vector<uint8_t> d(8, 0);
    d[0] = 1;  // not a skip prefix
    cipherApply(k, d.data(), d.size());
    uint32_t first = uint32_t(d[0] ^ 1) | uint32_t(d[1]) << 8 | uint32_t(d[2]) << 16 | uint32_t(d[3]) << 24;
    CHECK(first == 3701687786u);
    cipherApply(k, d.data(), d.size());                                    // symmetric
    CHECK(d[0] == 1 && d[1] == 0 && d[7] == 0);
    uint8_t n[6] = {'N', 'U', 'C', 'C', 9, 9};
    cipherApply(k, n, 6);
    CHECK(n[4] == 9);                                                      // NUCC prefix skipped
    // Key finder on a synthetic code buffer.
    std::vector<uint8_t> code(64, 0x90);
    const uint8_t pat[] = {0xBD, 1, 0, 0, 0, 0x48, 0x89, 0x74, 0x24, 0x40, 0xBE, 2, 0, 0, 0, 0x48, 0x89, 0x7C, 0x24, 0x38, 0xBF, 3, 0, 0, 0, 0x41, 0xBB, 4, 0, 0, 0};
    std::memcpy(code.data() + 10, pat, sizeof pat);
    nscore::MemReader r(code);
    auto f = findCipherKey(r);
    CHECK(f.valid && f.x == 2 && f.y == 1 && f.z == 3 && f.w == 4 && f.foundAtFileOffset == 10);
}

static void put32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back(uint8_t(x >> (8 * i))); }

static void testXfbin() {
    // Minimal synthetic NUCC: types {Null, Page, Binary}, one page holding one binary chunk.
    std::vector<uint8_t> f = {'N', 'U', 'C', 'C'};
    put32(f, 0x79); put32(f, 0); put32(f, 0);
    std::vector<uint8_t> types, paths, names;
    for (const char *s : {"nuccChunkNull", "nuccChunkPage", "nuccChunkBinary"}) { types.insert(types.end(), s, s + strlen(s) + 1); }
    for (const char *s : {"", "p/x.bin"}) paths.insert(paths.end(), s, s + strlen(s) + 1);
    for (const char *s : {"", "Page0", "blob"}) names.insert(names.end(), s, s + strlen(s) + 1);
    put32(f, 0); put32(f, 1); put32(f, 0x00790000);
    put32(f, 3); put32(f, uint32_t(types.size())); put32(f, 2); put32(f, uint32_t(paths.size()));
    put32(f, 3); put32(f, uint32_t(names.size())); put32(f, 3); put32(f, 36);
    put32(f, 3); put32(f, 0);
    f.insert(f.end(), types.begin(), types.end()); f.insert(f.end(), paths.begin(), paths.end()); f.insert(f.end(), names.begin(), names.end());
    while (f.size() % 4) f.push_back(0);
    put32(f, 0); put32(f, 0); put32(f, 0);   // map0 Null
    put32(f, 2); put32(f, 1); put32(f, 2);   // map1 Binary
    put32(f, 1); put32(f, 0); put32(f, 1);   // map2 Page
    put32(f, 0); put32(f, 1); put32(f, 2);   // map indices
    put32(f, 0); put32(f, 0); put32(f, 0x00790000);                       // Null chunk
    put32(f, 4); put32(f, 1); put32(f, 0x00790000); put32(f, 0xCAFEBABE);  // Binary chunk
    put32(f, 8); put32(f, 2); put32(f, 0x00790000); put32(f, 3); put32(f, 0); // Page chunk
    Xfbin x; std::string err;
    bool ok = parseXfbin(f, x, err);
    CHECK(ok);
    CHECK(x.chunks.size() == 1);
    if (!x.chunks.empty()) {
        CHECK(x.typeName(x.chunks[0]) == "nuccChunkBinary" && x.name(x.chunks[0]) == "blob" && x.path(x.chunks[0]) == "p/x.bin");
        CHECK(be32(f.data() + x.chunks[0].dataOffset) == 0xCAFEBABE);
    }
    f.resize(f.size() - 6);
    Xfbin y;
    CHECK(!parseXfbin(f, y, err));                                         // truncated -> rejected
}

static void testSkeleton() {
    // Coord bytes: pos (1,2,3), rot (0,0,90 deg), scale (1,1,1), big-endian floats.
    std::vector<uint8_t> c;
    for (float f : {1.f, 2.f, 3.f, 0.f, 0.f, 90.f, 1.f, 1.f, 1.f, 1.f}) { uint32_t u; memcpy(&u, &f, 4); put32(c, u); }
    c.push_back(0); c.push_back(0);
    Bone b; std::string err;
    CHECK(parseCoord(c.data(), uint32_t(c.size()), b, err));
    CHECK(b.pos[1] == 2.f && b.rotDeg[2] == 90.f && b.scale[0] == 1.f);
    // Chain: root at (1,2,3) rotated 90 deg about Z; child translated (1,0,0) in root space.
    Skeleton sk;
    sk.bones.push_back(b);
    Bone ch; ch.parent = 0; ch.pos[0] = 1; sk.bones.push_back(ch);
    auto w = sk.world(EulerOrder::XYZ);
    float o[3], zero[3] = {0, 0, 0}, ux[3] = {1, 0, 0};
    transformPoint(w[1], zero, o);           // child origin: root + Rz(90)*(1,0,0) = (1,3,3)
    CHECK(std::fabs(o[0] - 1) < 1e-5f && std::fabs(o[1] - 3) < 1e-5f && std::fabs(o[2] - 3) < 1e-5f);
    transformPoint(w[0], ux, o);             // root maps x axis to y
    CHECK(std::fabs(o[0] - 1) < 1e-5f && std::fabs(o[1] - 3) < 1e-5f);
    // Rotation order matters for two non-zero angles.
    Skeleton s2; Bone r; r.rotDeg[0] = 90; r.rotDeg[2] = 90; s2.bones.push_back(r);
    float a[3], d[3], v[3] = {0, 1, 0};
    transformPoint(s2.world(EulerOrder::XYZ)[0], v, a);
    transformPoint(s2.world(EulerOrder::ZYX)[0], v, d);
    CHECK(std::fabs(a[0] - d[0]) + std::fabs(a[1] - d[1]) + std::fabs(a[2] - d[2]) > 0.5f);
    // NaN in a coord is rejected.
    std::vector<uint8_t> bad = c; bad[0] = 0x7F; bad[1] = 0xC0; bad[2] = 0; bad[3] = 0;
    Bone bb; CHECK(!parseCoord(bad.data(), uint32_t(bad.size()), bb, err));
}

int main() {
    testBC1(); testBC3Alpha(); testLevelSizes(); testCipher(); testXfbin(); testSkeleton();
    printf("engine asset tests: %s (%d gagal)\n", fails ? "GAGAL" : "LULUS", fails);
    return fails ? 1 : 0;
}
