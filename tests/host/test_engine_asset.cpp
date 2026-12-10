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
#include "engine/asset/nud.h"
#include "engine/anim/animation.h"
#include "engine/asset/anm.h"
#include "engine/asset/game_model.h"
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

static void testNudSkinnedType1() {
    // Synthetic NDP3: one polyset, one triangle-list polygon, vertType 1 (pos+pad, normal+pad = 32 bytes)
    // with boneType 0x10 (4 x u32 ids + 4 x f32 weights) in the add clump.
    std::vector<uint8_t> b(344, 0);
    auto w32 = [&](size_t o, uint32_t v) { b[o] = uint8_t(v >> 24); b[o + 1] = uint8_t(v >> 16); b[o + 2] = uint8_t(v >> 8); b[o + 3] = uint8_t(v); };
    auto wf = [&](size_t o, float f) { uint32_t u; memcpy(&u, &f, 4); w32(o, u); };
    memcpy(b.data(), "NDP3", 4); w32(4, 344); b[10] = 0; b[11] = 1;           // fileSize, 1 polyset
    w32(16, 96); w32(20, 8); w32(24, 0); w32(28, 192);                      // poly clump @144 (6 idx bytes + pad), add clump 3 x 64
    wf(32, 0); wf(36, 0); wf(40, 0); wf(44, 100);                           // bounding sphere
    b[48 + 40] = 0xFF; b[48 + 41] = 0xFF; b[48 + 43] = 1; w32(48 + 44, 96);   // bind -1, 1 polygon @96
    b[96 + 13] = 3; b[96 + 14] = 0x11; b[96 + 33] = 3; b[96 + 34] = 0x40;     // vc 3, type 1|0x10, ic 3, list
    b[145] = 0; b[147] = 1; b[149] = 2;                                      // indices 0 1 2
    for (int i = 0; i < 3; ++i) {
        size_t v = 152 + 64 * size_t(i);
        wf(v, float(i)); wf(v + 4, float(2 * i)); wf(v + 8, float(3 * i)); wf(v + 12, 1.f);
        wf(v + 16, 0); wf(v + 20, 1); wf(v + 24, 0); wf(v + 28, 0);
        for (int k = 0; k < 4; ++k) w32(v + 32 + 4 * size_t(k), uint32_t(5 + k + i));
        wf(v + 48, 0.5f); wf(v + 52, 0.25f); wf(v + 56, 0.25f); wf(v + 60, 0);
    }
    NudMesh m; std::string err;
    CHECK(parseNud(b.data(), b.size(), m, err));
    CHECK(m.polysets.size() == 1 && m.polysets[0].size() == 1);
    if (m.polysets.empty() || m.polysets[0].empty()) return;
    auto &P = m.polysets[0][0];
    CHECK(P.vertices.size() == 3 && P.triangles.size() == 3);
    auto &V = P.vertices[2];
    CHECK(V.pos[0] == 2 && V.pos[1] == 4 && V.pos[2] == 6);
    CHECK(V.normal[1] == 1 && V.normal[0] == 0);
    CHECK(V.boneIds[0] == 7 && V.boneIds[3] == 10);
    CHECK(V.weights[0] == 0.5f && V.weights[2] == 0.25f);
}

static bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
static bool nearM(const Mat4 &a, const Mat4 &b, float e = 1e-4f) { for (size_t i = 0; i < 16; ++i) if (!near(a[i], b[i], e)) return false; return true; }

static void testAnimation() {
    // ZYX Euler -> quaternion must equal Skeleton::world(ZYX) for a single bone.
    Skeleton sk; Bone b; b.pos[0] = 1; b.pos[1] = -2; b.pos[2] = 3;
    b.rotDeg[0] = 30; b.rotDeg[1] = -75; b.rotDeg[2] = 120; b.scale[0] = 1; b.scale[1] = 2; b.scale[2] = 0.5f;
    sk.bones.push_back(b);
    Bone c; c.parent = 0; c.pos[1] = 4; c.rotDeg[2] = 45; sk.bones.push_back(c);
    auto W = sk.world(EulerOrder::ZYX);
    std::vector<BoneTRS> bind; std::vector<int16_t> par; std::vector<Mat4> inv;
    CHECK(bindFromSkeleton(sk, bind, par, inv));
    std::vector<Mat4> world; worldFromLocal(par, bind, world);
    CHECK(nearM(world[0], W[0]) && nearM(world[1], W[1]));
    // Bind pose: skin palette is identity.
    std::vector<float> pal; skinPalette(world, inv, pal);
    Mat4 I{}; I[0] = I[5] = I[10] = I[15] = 1;
    for (size_t k = 0; k < 2; ++k) { Mat4 m; std::copy(pal.begin() + long(16 * k), pal.begin() + long(16 * k + 16), m.begin()); CHECK(nearM(m, I)); }
    // invertAffine(m) * m = I
    CHECK(nearM(mul(inv[1], world[1]), I));
    // Slerp half way between 0 and 90 deg about Z = 45 deg.
    float z0[3] = {0, 0, 0}, z90[3] = {0, 0, 90}, z45[3] = {0, 0, 45};
    Quat h = slerp(quatFromEulerZYXDeg(z0), quatFromEulerZYXDeg(z90), 0.5f), e = quatFromEulerZYXDeg(z45);
    CHECK(near(std::fabs(h.x * e.x + h.y * e.y + h.z * e.z + h.w * e.w), 1.f));
    // Clip sampling: linear translation, step scale, looping.
    Clip clip; clip.duration = 2; clip.loop = true;
    Track t; t.bone = 1; t.channel = Channel::Translation; t.times = {0, 1}; t.values = {{0, 0, 0, 0}, {10, 0, 0, 0}}; clip.tracks.push_back(t);
    Track s; s.bone = 1; s.channel = Channel::Scale; s.interp = Interp::Step; s.times = {0, 1}; s.values = {{1, 1, 1, 0}, {3, 3, 3, 0}}; clip.tracks.push_back(s);
    std::vector<BoneTRS> pose;
    sampleClip(clip, 0.25f, bind, pose); CHECK(near(pose[1].t[0], 2.5f) && near(pose[1].s[0], 1));
    sampleClip(clip, 1.5f, bind, pose);  CHECK(near(pose[1].t[0], 10) && near(pose[1].s[0], 3));
    sampleClip(clip, 2.25f, bind, pose); CHECK(near(pose[1].t[0], 2.5f));   // wrapped
    CHECK(near(pose[0].t[1], -2));                                          // untouched bone keeps bind pose
}

static void test16bit() {
    CHECK(nutFormat(6) == TexFormat::A1RGB5 && nutFormat(7) == TexFormat::ARGB4444);
    CHECK(texLevelSize(TexFormat::A1RGB5, 4, 2) == 16 && texLevelSize(TexFormat::ARGB4444, 4, 2) == 16);
    // A1RGB5, big-endian: 0xFC00 = alpha 1, ch0 31; 0x03E0 = alpha 0, ch1 31; 0x801F = alpha 1, ch2 31.
    uint8_t a[6] = {0xFC, 0x00, 0x03, 0xE0, 0x80, 0x1F};
    std::vector<uint8_t> o;
    NutTexture t; t.width = 3; t.height = 1; t.format = TexFormat::A1RGB5; t.mipSizes = {6}; t.dataSize = 6;
    CHECK(decodeToRgba8(TexFormat::A1RGB5, a, 3, 1, o) && o.size() == 12);
    if (o.size() == 12) {
        CHECK(o[0] == 255 && o[1] == 0 && o[2] == 0 && o[3] == 255);
        CHECK(o[4] == 0 && o[5] == 255 && o[6] == 0 && o[7] == 0);
        CHECK(o[8] == 0 && o[9] == 0 && o[10] == 255 && o[11] == 255);
    }
    // ARGB4444 (format 7), big-endian 0x1234 -> R 0x22, G 0x33, B 0x44, A 0x11.
    uint8_t b[2] = {0x12, 0x34};
    NutTexture u; u.width = 1; u.height = 1; u.format = TexFormat::ARGB4444; u.mipSizes = {2}; u.dataSize = 2;
    CHECK(decodeToRgba8(TexFormat::ARGB4444, b, 1, 1, o) && o.size() == 4);
    if (o.size() == 4) CHECK(o[0] == 0x22 && o[1] == 0x33 && o[2] == 0x44 && o[3] == 0x11);
}

static void testAnmToClip() {
    Skeleton sk; Bone a; a.name = "root"; sk.bones.push_back(a); Bone b; b.name = "arm"; b.parent = 0; sk.bones.push_back(b);
    AnmClip ac; ac.frames = 30; ac.loop = true;
    AnmEntry e; e.type = 1; e.boneName = "arm";
    AnmTrack pos; pos.index = 0; pos.format = 6;
    pos.keys = {{0, {0, 0, 0, 0}}, {15, {3, 0, 0, 0}}, {30, {6, 0, 0, 0}}};
    AnmTrack rot; rot.index = 1; rot.format = 17; rot.rotation = true;
    float z90[3] = {0, 0, 90}; Quat q = quatFromEulerZYXDeg(z90);
    rot.keys = {{0, {0, 0, 0, 1}}, {30, {q.x, q.y, q.z, q.w}}};
    AnmTrack op; op.index = 3; op.format = 15; op.keys = {{0, {1, 0, 0, 0}}};
    e.tracks = {pos, rot, op};
    AnmEntry unknownBone; unknownBone.type = 1; unknownBone.boneName = "not-in-skeleton"; unknownBone.tracks = {pos};
    AnmEntry light; light.type = 4; light.tracks = {op};
    ac.entries = {e, unknownBone, light};
    Clip c;
    CHECK(anmToClip(ac, sk, 30.0f, c) == 1);
    CHECK(near(c.duration, 1.0f) && c.loop && c.tracks.size() == 2);   // opacity dropped
    std::vector<BoneTRS> bind(2), pose;
    sampleClip(c, 0.25f, bind, pose);
    CHECK(near(pose[1].t[0], 1.5f));                                   // frame 7.5 of 0->15 = 3 * 0.5
    sampleClip(c, 0.5f, bind, pose);
    float z45[3] = {0, 0, 45}; Quat h = quatFromEulerZYXDeg(z45);
    CHECK(near(std::fabs(pose[1].r.x * h.x + pose[1].r.y * h.y + pose[1].r.z * h.z + pose[1].r.w * h.w), 1.f));
    CHECK(near(pose[0].t[0], 0));                                      // root untouched
}

static void testAnmProperties() {
    // Camera (type 2) with keyed position and FOV; material (type 4) with a stepped UV track (format 24).
    AnmClip ac; ac.frames = 10;
    AnmEntry cam; cam.type = 2; cam.clump = 0xFFFF;
    AnmTrack pos; pos.index = 0; pos.format = 6; pos.keys = {{0, {0, 0, 0, 0}}, {10, {10, 20, 0, 0}}};
    AnmTrack fov; fov.index = 2; fov.format = 12; fov.keys = {{0, {40, 0, 0, 0}}, {10, {60, 0, 0, 0}}};
    cam.tracks = {pos, fov};
    AnmEntry mat; mat.type = 4;
    AnmTrack uv; uv.index = 0; uv.format = 24; uv.stepped = true; uv.keys = {{0, {0, 0, 0, 0}}, {1, {0.2f, 0, 0, 0}}, {2, {0.4f, 0, 0, 0}}};
    mat.tracks = {uv};
    AnmEntry bone; bone.type = 1; bone.tracks = {pos};
    ac.entries = {bone, cam, mat};
    PropertyClip pc;
    anmToProperties(ac, 10.0f, pc);
    CHECK(pc.objects.size() == 2 && pc.objects[0].type == 2 && pc.objects[1].type == 4);
    const PropertyTrack *p = pc.objects[0].slot(0), *f = pc.objects[0].slot(2), *u = pc.objects[1].slot(0);
    CHECK(p && f && u && p->components == 3 && f->components == 1);
    auto v = sampleProperty(*p, 0.5f);
    CHECK(near(v[0], 5) && near(v[1], 10));
    CHECK(near(sampleProperty(*f, 0.25f)[0], 45));
    CHECK(near(sampleProperty(*u, 0.15f)[0], 0.2f));      // stepped: holds key 1 until key 2
    CHECK(near(sampleProperty(*u, 5.0f)[0], 0.4f));       // clamped past the end
}

static void testGameModel() {
    // NUT texture header with a GIDX record -> hash read; RGBA8 2x2.
    std::vector<uint8_t> t(12 + 16 + 0x60 + 16, 0);
    auto tw32 = [&](size_t o, uint32_t v) { t[o] = uint8_t(v >> 24); t[o + 1] = uint8_t(v >> 16); t[o + 2] = uint8_t(v >> 8); t[o + 3] = uint8_t(v); };
    memcpy(t.data() + 12, "NTP3", 4); t[12 + 7] = 1;
    size_t h = 12 + 16;
    tw32(h, 0x60 + 16); tw32(h + 8, 16); t[h + 12] = 0; t[h + 13] = 0x60; t[h + 17] = 1; t[h + 19] = 14; t[h + 21] = 2; t[h + 23] = 2;
    memcpy(t.data() + h + 0x40, "GIDX", 4); tw32(h + 0x44, 0x10); tw32(h + 0x48, 0xABCD1234);
    std::vector<NutTexture> ts; std::string err;
    CHECK(parseTextureChunk(t.data(), t.size(), 0, uint32_t(t.size()), ts, err));
    CHECK(ts.size() == 1 && ts[0].hasGidx && ts[0].gidx == 0xABCD1234 && ts[0].format == TexFormat::RGBA8);

    // Rigid NDP3 polygon (vertType 1, 1 UV, no colour) bound to bone 1, material hash 0xABCD1234.
    std::vector<uint8_t> b(316, 0);
    auto w32 = [&](size_t o, uint32_t v) { b[o] = uint8_t(v >> 24); b[o + 1] = uint8_t(v >> 16); b[o + 2] = uint8_t(v >> 8); b[o + 3] = uint8_t(v); };
    auto wf = [&](size_t o, float f) { uint32_t u; memcpy(&u, &f, 4); w32(o, u); };
    memcpy(b.data(), "NDP3", 4); w32(4, 316); b[11] = 1;
    w32(16, 152); w32(20, 8); w32(24, 108); w32(28, 0);                   // poly clump @200, vertex clump @208, add @316
    wf(44, 100);
    b[48 + 41] = 1; b[48 + 43] = 1; w32(48 + 44, 96);                     // single bind 1, 1 polygon @96
    b[96 + 13] = 3; b[96 + 14] = 0x01; b[96 + 15] = 0x10; w32(96 + 16, 144); b[96 + 33] = 3; b[96 + 34] = 0x40;
    b[144 + 7] = 1; w32(144 + 0x20, 0xABCD1234);                         // material: 1 texture, hash
    b[201] = 0; b[203] = 1; b[205] = 2;
    for (int i = 0; i < 3; ++i) {
        size_t v = 208 + 36 * size_t(i);
        wf(v, float(i)); wf(v + 20, 1.0f); b[v + 32] = 0x3C; b[v + 33] = 0x00;   // pos (i,0,0), normal +Y, u = 1.0
    }
    std::vector<std::array<float, 16>> bones(2);
    for (auto &m : bones) { m.fill(0); m[0] = m[5] = m[10] = m[15] = 1; }
    bones[1][12] = 10; bones[1][13] = 20; bones[1][14] = 30;
    std::unordered_map<uint32_t, int> byHash{{0xABCD1234u, 0}};
    GameModel gm;
    CHECK(appendNud(b.data(), b.size(), &bones, byHash, gm, err));
    CHECK(gm.parts.size() == 1 && gm.st.rigidPlaced == 1 && gm.st.partsTextured == 1);
    if (gm.parts.size() == 1) {
        const auto &P = gm.parts[0];
        CHECK(P.texture == 0 && P.rigid && P.idx.size() == 3);
        CHECK(P.verts[2].pos[0] == 12 && P.verts[2].pos[1] == 20 && P.verts[2].pos[2] == 30);
        CHECK(P.verts[1].normal[1] == 1 && P.verts[0].uv[0] == 1.0f);
    }
    CHECK(gm.hasBounds && gm.bmin[0] == 10 && gm.bmax[0] == 12);
    // Unknown hash -> untextured, still drawn. Bone out of range -> unplaced, counted.
    GameModel g2; std::unordered_map<uint32_t, int> none; std::vector<std::array<float, 16>> one(1, bones[0]);
    CHECK(appendNud(b.data(), b.size(), &one, none, g2, err));
    CHECK(g2.parts.size() == 1 && g2.parts[0].texture == -1 && g2.parts[0].hasMaterial && g2.st.rigidNoBone == 1);
    // Material offset outside the mesh -> no material read.
    w32(96 + 16, 400);
    GameModel g3;
    CHECK(appendNud(b.data(), b.size(), &bones, byHash, g3, err) && !g3.parts[0].hasMaterial && g3.st.materialsRead == 0);
}

int main() {
    testBC1(); testBC3Alpha(); testLevelSizes(); testCipher(); testXfbin(); testSkeleton(); testNudSkinnedType1(); testAnimation(); test16bit(); testAnmToClip(); testAnmProperties(); testGameModel();
    printf("engine asset tests: %s (%d gagal)\n", fails ? "GAGAL" : "LULUS", fails);
    return fails ? 1 : 0;
}
