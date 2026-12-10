// SPDX-License-Identifier: MIT
// Host CLI for the engine asset layer. Works on the user's own install; writes nothing into it.
//   nsctool key   <game_root>
//   nsctool list  <game_root> [substring]
//   nsctool cat   <game_root> <path> <out_file>
//   nsctool verify <game_root> <cpk_rel> [max]     decrypt+decompress, check sizes/magic
//   nsctool chunks <game_root> [substring] [max]   NUCC chunk-type census
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "engine/asset/vfs.h"
#include "engine/asset/xfbin.h"
#include "engine/asset/ntp3.h"
#include "engine/asset/nud.h"
#include "engine/asset/skeleton.h"
#include "engine/asset/anm.h"
#include "engine/asset/texdecode.h"
#include "engine/asset/game_model.h"
#include "engine/anim/animation.h"
#include <cmath>
#include "nscore/assets.h"

using namespace nsc;

static void walk(const std::string &root, const std::string &rel, std::vector<std::string> &cpks) {
    DIR *d = opendir((root + "/" + rel).c_str());
    if (!d) return;
    while (auto *e = readdir(d)) {
        std::string n = e->d_name;
        if (n == "." || n == "..") continue;
        std::string r = rel.empty() ? n : rel + "/" + n;
        struct stat st{};
        if (stat((root + "/" + r).c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) walk(root, r, cpks);
        else if (n.size() > 4 && strcasecmp(n.c_str() + n.size() - 4, ".cpk") == 0) cpks.push_back(r);
    }
    closedir(d);
}

static bool openKey(const std::string &root, NuccCipherKey &k) {
    int fd = open((root + "/NSUNSC.exe").c_str(), O_RDONLY);
    if (fd < 0) { fprintf(stderr, "NSUNSC.exe tidak ada\n"); return false; }
    nscore::FdReader r(fd);
    k = findCipherKey(r);
    close(fd);
    if (!k.valid) fprintf(stderr, "kunci: %s\n", k.error.c_str());
    return k.valid;
}

static bool mountAll(const std::string &root, Vfs &v, const std::string &only = "") {
    NuccCipherKey k;
    if (!openKey(root, k)) return false;
    v.setKey(k);
    std::vector<std::string> cpks;
    walk(root, "", cpks);
    std::sort(cpks.begin(), cpks.end());
    for (auto &c : cpks) {
        if (!only.empty() && c != only) continue;
        std::string err;
        if (!v.mountPath(root + "/" + c, c, err)) fprintf(stderr, "lewati %s: %s\n", c.c_str(), err.c_str());
    }
    return true;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "lihat komentar di nsctool.cpp\n"); return 2; }
    std::string cmd = argv[1], root = argv[2];
    if (cmd == "key") {
        NuccCipherKey k;
        if (!openKey(root, k)) return 1;
        // Do not print the seeds; only where they were found and a fingerprint.
        printf("kunci ditemukan di offset file 0x%llx, sidik=%08x\n", (unsigned long long)k.foundAtFileOffset, k.x ^ k.y * 3 ^ k.z * 5 ^ k.w * 7);
        return 0;
    }
    if (cmd == "list") {
        Vfs v; if (!mountAll(root, v)) return 1;
        for (auto &p : v.list(argc > 3 ? argv[3] : "")) {
            auto r = v.find(p); auto &e = v.entry(*r);
            printf("%s\t%s\t%llu\t%llu\n", v.archive(r->archive).relPath.c_str(), p.c_str(), (unsigned long long)e.fileSize, (unsigned long long)e.extractSize);
        }
        fprintf(stderr, "%zu arsip, %zu file\n", v.archiveCount(), v.fileCount());
        return 0;
    }
    if (cmd == "cat" && argc > 4) {
        Vfs v; if (!mountAll(root, v)) return 1;
        std::vector<uint8_t> out; std::string err;
        if (!v.read(argv[3], out, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
        FILE *f = fopen(argv[4], "wb"); fwrite(out.data(), 1, out.size(), f); fclose(f);
        printf("%zu byte, %s\n", out.size(), nscore::identifyMagic(out.data(), out.size()).c_str());
        return 0;
    }
    if (cmd == "verify" && argc > 3) {
        Vfs v; if (!mountAll(root, v, argv[3])) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : ~size_t(0);
        size_t ok = 0, bad = 0, n = 0; std::map<std::string, size_t> magic;
        for (auto &p : v.list()) {
            if (n++ >= max) break;
            std::vector<uint8_t> out; std::string err;
            auto r = v.find(p);
            if (!v.read(*r, out, err)) { if (bad++ < 10) fprintf(stderr, "GAGAL %s: %s\n", p.c_str(), err.c_str()); continue; }
            ++ok; magic[nscore::identifyMagic(out.data(), out.size())]++;
        }
        printf("entri %zu: ok %zu, gagal %zu\n", n > max ? max : n, ok, bad);
        for (auto &m : magic) printf("  %-24s %zu\n", m.first.c_str(), m.second);
        return bad ? 1 : 0;
    }
    if (cmd == "chunks") {
        Vfs v; if (!mountAll(root, v)) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : 200;
        std::map<std::string, size_t> types; size_t files = 0, parsed = 0;
        for (auto &p : v.list(argc > 3 ? argv[3] : ".xfbin")) {
            if (files >= max) break;
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            ++files;
            std::vector<uint8_t> out; std::string err;
            if (!v.read(p, out, err)) continue;
            Xfbin x; if (!parseXfbin(out, x, err)) { fprintf(stderr, "%s: %s\n", p.c_str(), err.c_str()); continue; }
            ++parsed;
            for (auto &c : x.chunks) types[x.typeName(c)]++;
        }
        printf("xfbin %zu, terurai %zu\n", files, parsed);
        for (auto &t : types) printf("  %-40s %zu\n", t.first.c_str(), t.second);
        return 0;
    }
    if (cmd == "textures") {
        // Verifies every texture's size arithmetic: mip sizes vs format formula and declared data size.
        Vfs v; if (!mountAll(root, v)) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : ~size_t(0), files = 0;
        std::map<int, std::array<size_t, 3>> fmt;  // raw format -> {count, mip0 match, chain match}
        size_t tex = 0, errs = 0;
        for (auto &p : v.list(argc > 3 ? argv[3] : ".xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            if (files++ >= max) break;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            for (auto *c : x.ofType("nuccChunkTexture")) {
                std::vector<NutTexture> ts;
                if (!parseTextureChunk(out.data(), out.size(), c->dataOffset, c->dataSize, ts, err)) { if (errs++ < 5) fprintf(stderr, "%s: %s\n", p.c_str(), err.c_str()); continue; }
                for (auto &t : ts) {
                    ++tex; auto &f = fmt[t.rawFormat]; f[0]++;
                    uint64_t l0 = texLevelSize(t.format, t.width, t.height);
                    if (l0 && l0 == t.mipSizes[0]) f[1]++;
                    uint64_t chain = 0; for (auto s : t.mipSizes) chain += s;
                    if (chain == t.dataSize || chain * 6 == t.dataSize) f[2]++;
                }
            }
        }
        printf("xfbin %zu, tekstur %zu, gagal urai %zu\n", files, tex, errs);
        printf("  raw  nama      jumlah  mip0=rumus  rantai=data\n");
        for (auto &f : fmt) printf("  %3d  %-8s %7zu  %10zu  %11zu\n", f.first, texFormatName(nutFormat(uint8_t(f.first))), f.second[0], f.second[1], f.second[2]);
        return 0;
    }
    if (cmd == "viewcheck") {
        // Runs the on-device viewer's model builder over character bodies and stages (no rendering) and reports
        // how many parts get a texture through the material-hash -> GIDX link. Settles whether that link holds.
        Vfs v; if (!mountAll(root, v)) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : ~size_t(0), files = 0, ok = 0;
        uint64_t parts = 0, textured = 0, mats = 0, tex = 0, gidx = 0, usable = 0, rigid = 0, rigidNoBone = 0, skinned = 0;
        std::map<std::string, size_t> why;
        for (auto &p : v.list(argc > 3 ? argv[3] : ".xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            bool body = p.find("spc/") != std::string::npos && p.size() > 10 && p.compare(p.size() - 10, 10, "bod1.xfbin") == 0;
            if (!body && p.find("stage/") == std::string::npos) continue;
            if (files++ >= max) break;
            std::vector<uint8_t> out; std::string err; Xfbin x; GameModel gm;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) { why[err]++; continue; }
            if (!buildGameModel(x, out, gm, err)) { why[err]++; continue; }
            ++ok;
            parts += gm.parts.size(); textured += gm.st.partsTextured; mats += gm.st.materialsRead;
            tex += gm.st.textures; gidx += gm.st.texturesWithGidx; usable += gm.st.texturesUsable;
            rigid += gm.st.rigidPlaced; rigidNoBone += gm.st.rigidNoBone; skinned += gm.st.skinnedParts;
            if (ok <= 3) {
                printf("%s: material", p.c_str()); for (auto h : gm.sampleMaterialHashes) printf(" %08x", h);
                printf(" | GIDX"); for (auto h : gm.sampleTextureHashes) printf(" %08x", h); printf("\n");
            }
        }
        printf("file %zu, model terbangun %zu\n", files, ok);
        printf("bagian %llu: bertekstur %llu (%.2f%%), material terbaca %llu\n", (unsigned long long)parts, (unsigned long long)textured,
               parts ? 100.0 * double(textured) / double(parts) : 0.0, (unsigned long long)mats);
        printf("tekstur %llu: ber-GIDX %llu, dapat diunggah %llu\n", (unsigned long long)tex, (unsigned long long)gidx, (unsigned long long)usable);
        printf("bagian kaku ditempatkan %llu, kaku tanpa tulang %llu, skinned %llu\n", (unsigned long long)rigid, (unsigned long long)rigidNoBone, (unsigned long long)skinned);
        for (auto &w : why) printf("  gagal: %-60s %zu\n", w.first.c_str(), w.second);
        return 0;
    }
    if (cmd == "models") {
        // Decodes every NDP3 mesh in nuccChunkModel and validates it structurally (no rendering).
        Vfs v; if (!mountAll(root, v)) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : ~size_t(0), files = 0, models = 0, ok = 0;
        std::map<std::string, size_t> why; NudStats st;
        for (auto &p : v.list(argc > 3 ? argv[3] : ".xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            if (files++ >= max) break;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            for (auto *c : x.ofType("nuccChunkModel")) {
                ++models;
                const uint8_t *d = out.data() + c->dataOffset;
                const uint8_t *nd = nullptr;
                for (uint32_t i = 0; i + 4 <= c->dataSize && i < 0x200; ++i) if (!memcmp(d + i, "NDP3", 4)) { nd = d + i; break; }
                if (!nd) { why["tanpa NDP3"]++; continue; }
                NudMesh m;
                if (!parseNud(nd, c->dataSize - uint64_t(nd - d), m, err, &st)) { why[err]++; continue; }
                ++ok;
            }
        }
        printf("xfbin %zu, model %zu, terurai %zu (%.2f%%)\n", files, models, ok, models ? 100.0 * ok / models : 0.0);
        printf("poligon %llu, verteks %llu, segitiga %llu, verteks di luar bola batas %llu\n", (unsigned long long)st.polys,
               (unsigned long long)st.verts, (unsigned long long)st.tris, (unsigned long long)st.outsideSphere);
        for (auto &w : why) printf("  gagal: %-60s %zu\n", w.first.c_str(), w.second);
        return 0;
    }
    if (cmd == "texfmt" && argc > 3) {
        // For one raw NUT format id: histogram of mip0 bytes per texel (identifies unknown formats by size).
        Vfs v; if (!mountAll(root, v)) return 1;
        int want = atoi(argv[3]); size_t files = 0;
        std::map<std::string, size_t> bpp; std::map<std::string, size_t> dims;
        for (auto &p : v.list(".xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            for (auto *c : x.ofType("nuccChunkTexture")) {
                std::vector<NutTexture> ts;
                if (!parseTextureChunk(out.data(), out.size(), c->dataOffset, c->dataSize, ts, err)) continue;
                for (auto &t : ts) if (t.rawFormat == want) {
                    char b[64]; snprintf(b, sizeof b, "%.3f", double(t.mipSizes[0]) / (double(t.width) * t.height)); bpp[b]++;
                    snprintf(b, sizeof b, "%ux%u mips=%zu cube=%d", t.width, t.height, t.mipSizes.size(), t.cubemap); dims[b]++;
                    if (files++ < 3) fprintf(stderr, "contoh: %s\n", p.c_str());
                }
            }
        }
        printf("format %d: %zu tekstur\n  byte/texel mip0:\n", want, files);
        for (auto &b : bpp) printf("    %s  %zu\n", b.first.c_str(), b.second);
        printf("  dimensi teratas:\n"); size_t k = 0;
        for (auto &d : dims) if (k++ < 12) printf("    %s  %zu\n", d.first.c_str(), d.second);
        return 0;
    }
    if (cmd == "skeleton") {
        // Numeric skeleton validation: single-bind mesh vertices outside the declared bounding sphere,
        // raw vs transformed by the bound bone's world matrix, for each Euler order. No rendering.
        Vfs v; if (!mountAll(root, v)) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : ~size_t(0), files = 0, clumps = 0, bones = 0, clumpFail = 0;
        uint64_t verts = 0, rawOut = 0, outBy[6] = {0}, badBind = 0, skinned = 0, skinnedOut = 0;
        std::map<std::string, size_t> why;
        std::vector<float> dDirect, dShift, dRev, dOrd[6], dRad;
        for (auto &p : v.list(argc > 3 ? argv[3] : "bod1.xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            if (files++ >= max) break;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            for (auto *cl : x.ofType("nuccChunkClump")) {
                Skeleton sk;
                if (!parseClump(x, out, *cl, sk, err)) { ++clumpFail; why[err]++; continue; }
                ++clumps; bones += sk.bones.size();
                std::vector<std::array<float, 16>> W[6];
                for (int o = 0; o < 6; ++o) W[o] = sk.world(EulerOrder(o));
                Skeleton skr = sk; for (auto &bn : skr.bones) for (float &r : bn.rotDeg) r = r * 180.0f / float(M_PI);
                auto Wr = skr.world(EulerOrder::XYZ);  // control: rotations stored in radians
                for (auto *mc : x.ofType("nuccChunkModel")) {
                    if (mc->page != cl->page) continue;  // models of this clump live in the same page
                    const uint8_t *d = out.data() + mc->dataOffset, *nd = nullptr;
                    for (uint32_t i = 0; i + 4 <= mc->dataSize && i < 0x200; ++i) if (!memcmp(d + i, "NDP3", 4)) { nd = d + i; break; }
                    NudMesh m;
                    if (!nd || !parseNud(nd, mc->dataSize - uint64_t(nd - d), m, err)) continue;
                    auto outside = [&](const float q[3]) {
                        float dx = q[0] - m.sphere[0], dy = q[1] - m.sphere[1], dz = q[2] - m.sphere[2];
                        return std::sqrt(dx * dx + dy * dy + dz * dz) > m.sphere[3] * 1.01f + 0.01f;
                    };
                    for (size_t ps = 0; ps < m.polysets.size(); ++ps) {
                        int bind = m.singleBind[ps];
                        for (auto &P : m.polysets[ps]) {
                            if (P.boneType) {
                                for (auto &V : P.vertices) {
                                    ++skinned; skinnedOut += outside(V.pos);
                                    int k = 0; for (int j = 1; j < 4; ++j) if (V.weights[j] > V.weights[k]) k = j;
                                    size_t bi = V.boneIds[k], nb = sk.bones.size();
                                    if (bi >= nb) { ++badBind; continue; }
                                    for (int o = 0; o < 6; ++o) { const auto &M = W[o][bi]; float dx = V.pos[0] - M[12], dy = V.pos[1] - M[13], dz = V.pos[2] - M[14]; dOrd[o].push_back(std::sqrt(dx * dx + dy * dy + dz * dz)); }
                                    { const auto &M = Wr[bi]; float dx = V.pos[0] - M[12], dy = V.pos[1] - M[13], dz = V.pos[2] - M[14]; dRad.push_back(std::sqrt(dx * dx + dy * dy + dz * dz)); }
                                    auto dist = [&](size_t b) { const auto &M = W[0][b]; float dx = V.pos[0] - M[12], dy = V.pos[1] - M[13], dz = V.pos[2] - M[14]; return std::sqrt(dx * dx + dy * dy + dz * dz); };
                                    dDirect.push_back(dist(bi)); dShift.push_back(dist((bi + 7) % nb)); dRev.push_back(dist(nb - 1 - bi));
                                }
                                continue;
                            }
                            if (bind < 0) continue;
                            if (size_t(bind) >= sk.bones.size()) { badBind += P.vertices.size(); continue; }
                            for (auto &V : P.vertices) {
                                ++verts; rawOut += outside(V.pos);
                                for (int o = 0; o < 6; ++o) { float q[3]; transformPoint(W[o][size_t(bind)], V.pos, q); outBy[o] += outside(q); }
                            }
                        }
                    }
                }
            }
        }
        printf("file %zu, clump %zu (gagal %zu), tulang %zu\n", files, clumps, clumpFail, bones);
        printf("verteks single-bind %llu: di luar bola mentah %llu (%.2f%%)\n", (unsigned long long)verts, (unsigned long long)rawOut, verts ? 100.0 * rawOut / verts : 0.0);
        for (int o = 0; o < 6; ++o) printf("  setelah transform %s: %llu (%.2f%%)\n", eulerName(EulerOrder(o)), (unsigned long long)outBy[o], verts ? 100.0 * outBy[o] / verts : 0.0);
        printf("verteks skinned %llu: di luar bola %llu; bind di luar rentang tulang %llu\n", (unsigned long long)skinned, (unsigned long long)skinnedOut, (unsigned long long)badBind);
        for (auto &w : why) printf("  gagal clump: %s %zu\n", w.first.c_str(), w.second);
        auto med = [](std::vector<float> &v) { if (v.empty()) return 0.0f; std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end()); return v[v.size() / 2]; };
        printf("jarak verteks skinned ke posisi tulang berbobot terbesar (median): indeks langsung %.3f | kontrol geser+7 %.3f | kontrol dibalik %.3f\n",
               double(med(dDirect)), double(med(dShift)), double(med(dRev)));
        for (int o = 0; o < 6; ++o) printf("  urutan %s: median %.3f\n", eulerName(EulerOrder(o)), double(med(dOrd[o])));
        printf("  rotasi sebagai radian (XYZ): median %.3f\n", double(med(dRad)));
        return 0;
    }
    if (cmd == "bitprofile") {
        // Per-bit flip rate between horizontally adjacent 16-bit texels of one raw NUT format, for both byte
        // orders. Within a colour channel the MSB flips least and the LSB most, so a channel boundary is a drop
        // in flip rate from bit k to bit k+1 (reading from LSB upward the rate falls inside a channel).
        Vfs v; if (!mountAll(root, v)) return 1;
        int want = atoi(argv[3]); size_t texN = 0;
        uint64_t flips[2][16] = {{0}}, pairs = 0, ones[2][16] = {{0}}, px = 0;
        for (auto &p : v.list(".xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            for (auto *c : x.ofType("nuccChunkTexture")) {
                std::vector<NutTexture> ts;
                if (!parseTextureChunk(out.data(), out.size(), c->dataOffset, c->dataSize, ts, err)) continue;
                for (auto &t : ts) {
                    if (t.rawFormat != want || t.mipSizes.empty() || t.mipSizes[0] < uint64_t(t.width) * t.height * 2) continue;
                    if (t.dataOffset + uint64_t(t.width) * t.height * 2 > out.size()) continue;
                    ++texN;
                    const uint8_t *d = out.data() + t.dataOffset;
                    for (uint32_t y = 0; y < t.height; ++y)
                        for (uint32_t xx = 0; xx < t.width; ++xx) {
                            const uint8_t *q = d + (uint64_t(y) * t.width + xx) * 2;
                            uint16_t w[2] = {uint16_t(q[0] << 8 | q[1]), uint16_t(q[1] << 8 | q[0])};  // BE, LE
                            ++px;
                            for (int o = 0; o < 2; ++o) for (int b = 0; b < 16; ++b) ones[o][b] += (w[o] >> b) & 1;
                            if (xx + 1 < t.width) {
                                const uint8_t *r = q + 2;
                                uint16_t u[2] = {uint16_t(r[0] << 8 | r[1]), uint16_t(r[1] << 8 | r[0])};
                                ++pairs;
                                for (int o = 0; o < 2; ++o) for (int b = 0; b < 16; ++b) flips[o][b] += ((w[o] ^ u[o]) >> b) & 1;
                            }
                        }
                }
            }
        }
        printf("format %d: %zu tekstur, %llu piksel\n", want, texN, (unsigned long long)px);
        for (int o = 0; o < 2; ++o) {
            printf("%s  bit: laju flip / proporsi 1\n", o ? "LE" : "BE");
            for (int b = 15; b >= 0; --b)
                printf("  %2d  %.4f  %.3f\n", b, pairs ? double(flips[o][b]) / pairs : 0.0, px ? double(ones[o][b]) / px : 0.0);
        }
        return 0;
    }
    if (cmd == "anm") {
        // Structural validation of nuccChunkAnm over the data: exact chunk consumption, unit quaternions,
        // ascending frames, and bone-name match against the character's own skeleton (data/spc/<id>bod1.xfbin).
        Vfs v; if (!mountAll(root, v)) return 1;
        size_t max = argc > 4 ? strtoul(argv[4], nullptr, 0) : ~size_t(0), files = 0;
        uint64_t chunks = 0, ok = 0, partial = 0, entries = 0, coordEntries = 0, matched = 0, withSkel = 0, rotKeys = 0, badNorm = 0, unordered = 0, unknown = 0;
        double worst = 0;
        std::map<std::string, size_t> unknownFmt; std::map<int, uint64_t> fKeys, fOdd; std::map<std::string, size_t> why, typeCount; std::map<int, uint64_t> fmts;
        std::map<std::string, Skeleton> skelCache;
        struct NewFmt { uint64_t n = 0, odd = 0, unit = 0; double sum = 0, lo = 1e30, hi = 0; };
        std::map<int, NewFmt> newFmt;
        for (auto &p : v.list(argc > 3 ? argv[3] : "data/spc/")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            auto anms = x.ofType("nuccChunkAnm");
            if (anms.empty()) continue;
            if (files++ >= max) break;
            // Character skeleton: data/spc/<4 chars>bod1.xfbin
            std::string base = p.substr(p.rfind('/') + 1), key = base.substr(0, 4);
            Skeleton *sk = nullptr;
            if (!skelCache.count(key)) {
                Skeleton s2; std::vector<uint8_t> mo; Xfbin mx; std::string e2;
                if (v.read("data/spc/" + key + "bod1.xfbin", mo, e2) && parseXfbin(mo, mx, e2))
                    for (auto *cl : mx.ofType("nuccChunkClump")) { if (parseClump(mx, mo, *cl, s2, e2)) break; }
                skelCache[key] = s2;
            }
            if (!skelCache[key].bones.empty()) sk = &skelCache[key];
            for (auto *c : anms) {
                ++chunks; AnmClip a;
                if (!parseAnm(x, out, *c, a, err)) {
                    why[err.substr(0, 40)]++;
                    if (getenv("NSC_ANM_SHOW")) fprintf(stderr, "GAGAL %s %s (%u byte): %s\n", p.c_str(), x.name(*c).c_str(), c->dataSize, err.c_str());
                    continue;
                }
                ++ok; if (!a.complete && getenv("NSC_ANM_SHOW") && partial < 12) fprintf(stderr, "PARSIAL %s %s: %s\n", p.c_str(), x.name(*c).c_str(), a.stopReason.c_str());
                if (!a.complete) { ++partial; why["(parsial) " + a.stopReason.substr(0, 30)]++; } unknown += a.unknownTracks;
                for (auto &e : a.entries) {
                    ++entries;
                    for (auto &t : e.tracks) if (t.keys.empty() && t.keyCount) {
                        char k[96]; snprintf(k, sizeof k, "tipe %u fmt %u slot %u: byte/key %.2f", e.type, t.format, t.index, double(t.byteSize) / t.keyCount);
                        unknownFmt[k]++;
                    }
                    for (auto &t : e.tracks) if (t.format == 21 || t.format == 26 || t.format == 27 || t.format == 29 || t.format == 5 || t.format == 6 || t.format == 16)
                        for (auto &k : t.keys) {
                            auto &st = newFmt[t.format * 100 + t.index];
                            ++st.n;
                            double nrm = 0; bool fin = true;
                            for (int j = 0; j < 4; ++j) { fin &= std::isfinite(k.v[size_t(j)]); nrm += double(k.v[size_t(j)]) * k.v[size_t(j)]; }
                            nrm = std::sqrt(nrm);
                            if (!fin || nrm > 1e6) { ++st.odd; continue; }
                            st.sum += nrm; st.lo = std::min(st.lo, nrm); st.hi = std::max(st.hi, nrm);
                            if (std::fabs(nrm - 1) < 1e-2) ++st.unit;
                        }
                    for (auto &t : e.tracks) if (t.format == 22 || t.format == 11 || t.format == 12)
                        for (auto &k : t.keys) { float f = k.v[0]; ++fKeys[t.format]; if (!std::isfinite(f) || std::fabs(f) > 1e6f || (f != 0 && std::fabs(f) < 1e-20f)) ++fOdd[t.format]; }
                    if (e.type != 1) { std::string k = "tipe " + std::to_string(e.type); for (auto &t : e.tracks) k += " " + std::to_string(t.index) + ":" + std::to_string(t.format); typeCount[k.substr(0, 60)]++; continue; }
                    ++coordEntries;
                    for (auto &t : e.tracks) {
                        fmts[t.format] += t.keys.size();
                        for (size_t k = 0; k < t.keys.size(); ++k) {
                            if (k && t.keys[k].frame < t.keys[k - 1].frame) ++unordered;
                            if (!t.rotation) continue;
                            auto &q = t.keys[k].v;
                            double nrm = std::sqrt(double(q[0]) * q[0] + double(q[1]) * q[1] + double(q[2]) * q[2] + double(q[3]) * q[3]);
                            ++rotKeys; worst = std::max(worst, std::fabs(nrm - 1)); if (std::fabs(nrm - 1) > 1e-3) ++badNorm;
                        }
                    }
                }
                if (sk) { ++withSkel; Clip clip; matched += anmToClip(a, *sk, 30.0f, clip); }
            }
        }
        printf("file %zu, chunk anm %llu, terurai %llu (lengkap %llu, parsial: berhenti di entri non-coord %llu), gagal %llu\n", files,
               (unsigned long long)chunks, (unsigned long long)ok, (unsigned long long)(ok - partial), (unsigned long long)partial, (unsigned long long)(chunks - ok));
        for (auto &w : why) printf("  gagal: %s  %zu\n", w.first.c_str(), w.second);
        printf("entri %llu (coord %llu), track format tak dikenal %llu\n", (unsigned long long)entries, (unsigned long long)coordEntries, (unsigned long long)unknown);
        printf("key rotasi %llu, |q|-1 > 1e-3: %llu, terburuk %.2e; frame tidak urut %llu\n", (unsigned long long)rotKeys, (unsigned long long)badNorm, worst, (unsigned long long)unordered);
        printf("chunk dengan skeleton karakter %llu, entri coord cocok nama tulang %llu\n", (unsigned long long)withSkel, (unsigned long long)matched);
        std::vector<std::pair<size_t, std::string>> tc; for (auto &t : typeCount) tc.push_back({t.second, t.first});
        std::sort(tc.rbegin(), tc.rend()); for (size_t i = 0; i < tc.size() && i < 15; ++i) printf("  entri %s: %zu\n", tc[i].second.c_str(), tc[i].first);
        for (auto &f : fKeys) printf("format %d: %llu key float, tidak wajar (NaN/inf/>1e6/denormal) %llu\n", f.first, (unsigned long long)f.second, (unsigned long long)fOdd[f.first]);
        for (auto &u : unknownFmt) printf("  format tak dikenal %s: %zu track\n", u.first.c_str(), u.second);
        for (auto &f : newFmt)
            printf("format %d slot %d: %llu key, tidak wajar %llu, |v| rata-rata %.4f (min %.4f maks %.4f), |v|~1 %.1f%%\n", f.first / 100, f.first % 100,
                   (unsigned long long)f.second.n, (unsigned long long)f.second.odd, f.second.n ? f.second.sum / double(f.second.n - f.second.odd) : 0.0,
                   f.second.lo, f.second.hi, f.second.n ? 100.0 * double(f.second.unit) / double(f.second.n) : 0.0);
        printf("key per format:"); for (auto &f : fmts) printf(" %d:%llu", f.first, (unsigned long long)f.second); puts("");
        return 0;
    }
    if (cmd == "chanverify") {
        // Channel order of NUT formats 6/7 from textures that share a name with a texture in a verified format
        // (BC1/BC2/BC3/RGBA8/BGRA8). Raw 16-bit fields are averaged (normalised to 0..1) and matched to the
        // reference's R,G,B,A means; the best permutation per texture pair is counted. Numbers only.
        Vfs v; if (!mountAll(root, v)) return 1;
        struct Stat { int fmt; uint32_t w, h; double m[4]; };
        std::map<std::string, std::vector<Stat>> byName;
        size_t files = 0;
        for (auto &p : v.list(".xfbin")) {
            if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
            std::vector<uint8_t> out; std::string err; Xfbin x;
            if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
            ++files;
            for (auto *c : x.ofType("nuccChunkTexture")) {
                std::vector<NutTexture> ts;
                if (!parseTextureChunk(out.data(), out.size(), c->dataOffset, c->dataSize, ts, err) || ts.empty()) continue;
                const NutTexture &t = ts[0];
                if (t.width > 1024 || t.height > 1024 || t.mipSizes.empty() || t.dataOffset + t.mipSizes[0] > out.size()) continue;
                Stat st{t.rawFormat, t.width, t.height, {0, 0, 0, 0}};
                const uint8_t *d = out.data() + t.dataOffset;
                size_t px = size_t(t.width) * t.height;
                if (t.rawFormat == 6 || t.rawFormat == 7) {
                    if (t.mipSizes[0] < px * 2) continue;
                    for (size_t i = 0; i < px; ++i) {
                        uint16_t w = uint16_t(d[2 * i] << 8 | d[2 * i + 1]);
                        if (t.rawFormat == 6) { st.m[0] += (w >> 15) & 1; st.m[1] += ((w >> 10) & 31) / 31.0; st.m[2] += ((w >> 5) & 31) / 31.0; st.m[3] += (w & 31) / 31.0; }
                        else for (int k = 0; k < 4; ++k) st.m[k] += ((w >> (12 - 4 * k)) & 15) / 15.0;
                    }
                } else if (t.format == TexFormat::BC1 || t.format == TexFormat::BC2 || t.format == TexFormat::BC3 ||
                           t.format == TexFormat::RGBA8 || t.format == TexFormat::BGRA8) {
                    std::vector<uint8_t> rgba;
                    if (!decodeToRgba8(t.format, d, t.width, t.height, rgba)) continue;
                    for (size_t i = 0; i < px; ++i) for (int k = 0; k < 4; ++k) st.m[k] += rgba[i * 4 + size_t(k)] / 255.0;
                } else continue;
                for (double &m : st.m) m /= double(px);
                byName[x.name(*c)].push_back(st);
            }
        }
        // Match: for each name with a 6/7 texture and a reference, try all 24 field->channel permutations.
        std::map<std::string, size_t> best6, best7; size_t pairs6 = 0, pairs7 = 0; double margin6 = 0, margin7 = 0;
        for (auto &kv : byName) {
            const Stat *ref = nullptr;
            for (auto &s2 : kv.second) if (s2.fmt != 6 && s2.fmt != 7) { ref = &s2; break; }
            if (!ref) continue;
            for (auto &s2 : kv.second) {
                if (s2.fmt != 6 && s2.fmt != 7) continue;
                int perm[4] = {0, 1, 2, 3}; double bestErr = 1e9, second = 1e9; std::string bestName;
                do {
                    double e = 0; for (int k = 0; k < 4; ++k) e += std::fabs(s2.m[k] - ref->m[perm[k]]);
                    std::string nm; for (int k = 0; k < 4; ++k) nm += "RGBA"[perm[k]];
                    if (e < bestErr) { second = bestErr; bestErr = e; bestName = nm; } else if (e < second) second = e;
                } while (std::next_permutation(perm, perm + 4));
                if (s2.fmt == 6) { best6[bestName]++; ++pairs6; margin6 += second - bestErr; }
                else { best7[bestName]++; ++pairs7; margin7 += second - bestErr; }
            }
        }
        printf("file %zu, nama tekstur %zu\n", files, byName.size());
        printf("format 6 (field bit15 | 14-10 | 9-5 | 4-0): %zu pasangan dengan referensi\n", pairs6);
        for (auto &b : best6) printf("  %s  %zu\n", b.first.c_str(), b.second);
        if (pairs6) printf("  rata-rata selisih error terbaik vs kedua: %.4f\n", margin6 / double(pairs6));
        printf("format 7 (nibble 15-12 | 11-8 | 7-4 | 3-0): %zu pasangan dengan referensi\n", pairs7);
        for (auto &b : best7) printf("  %s  %zu\n", b.first.c_str(), b.second);
        if (pairs7) printf("  rata-rata selisih error terbaik vs kedua: %.4f\n", margin7 / double(pairs7));
        return 0;
    }
    if (cmd == "anmdump" && argc > 4) {
        // Hex dump of the start of one nuccChunkAnm: anmdump <root> <xfbin path> <chunk name>
        Vfs v; if (!mountAll(root, v)) return 1;
        std::vector<uint8_t> out; std::string err; Xfbin x;
        if (!v.read(argv[3], out, err) || !parseXfbin(out, x, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
        for (auto *c : x.ofType("nuccChunkAnm")) {
            if (x.name(*c) != argv[4]) continue;
            printf("%s: %u byte\n", argv[4], c->dataSize);
            for (uint32_t i = 0; i < c->dataSize && i < 320; ++i)
                printf("%02x%s", out[c->dataOffset + i], (i % 16 == 15) ? "\n" : (i % 4 == 3 ? " " : ""));
            puts("");
        }
        return 0;
    }
    if (cmd == "nibblestats") {
        // Format 6/7 field statistics without a reference texture: for each 16-bit field, the share of pixels at the
        // field's maximum and at 0, the number of distinct values, and the mean |correlation| with the other fields.
        // An alpha field is mostly saturated (opaque) or binary and weakly correlated with the colour fields.
        Vfs v; if (!mountAll(root, v)) return 1;
        for (int fmt : {6, 7}) {
            const int shifts6[4] = {15, 10, 5, 0}, bits6[4] = {1, 5, 5, 5}, shifts7[4] = {12, 8, 4, 0}, bits7[4] = {4, 4, 4, 4};
            const int *sh = fmt == 6 ? shifts6 : shifts7, *bt = fmt == 6 ? bits6 : bits7;
            double atMax[4] = {}, atZero[4] = {}, s1[4] = {}, s2[4] = {}, sx[4][4] = {};
            uint64_t n = 0, textures = 0, opaqueLike[4] = {};
            std::vector<uint64_t> distinct[4];
            for (int k = 0; k < 4; ++k) distinct[k].assign(32, 0);
            for (auto &p : v.list(".xfbin")) {
                if (p.size() < 6 || p.compare(p.size() - 6, 6, ".xfbin") != 0) continue;
                std::vector<uint8_t> out; std::string err; Xfbin x;
                if (!v.read(p, out, err) || !parseXfbin(out, x, err)) continue;
                for (auto *c : x.ofType("nuccChunkTexture")) {
                    std::vector<NutTexture> ts;
                    if (!parseTextureChunk(out.data(), out.size(), c->dataOffset, c->dataSize, ts, err) || ts.empty()) continue;
                    const NutTexture &t = ts[0];
                    if (t.rawFormat != fmt || t.mipSizes.empty() || t.dataOffset + t.mipSizes[0] > out.size()) continue;
                    size_t px = std::min<size_t>(size_t(t.width) * t.height, t.mipSizes[0] / 2);
                    const uint8_t *d = out.data() + t.dataOffset;
                    ++textures;
                    uint64_t texMax[4] = {};
                    for (size_t i = 0; i < px; ++i) {
                        uint16_t w = uint16_t(d[2 * i] << 8 | d[2 * i + 1]);
                        double f[4];
                        for (int k = 0; k < 4; ++k) {
                            int mx = (1 << bt[k]) - 1, val = (w >> sh[k]) & mx;
                            f[k] = double(val) / mx;
                            atMax[k] += val == mx; atZero[k] += val == 0; texMax[k] += val == mx; distinct[k][size_t(val)]++;
                            s1[k] += f[k]; s2[k] += f[k] * f[k];
                        }
                        for (int a = 0; a < 4; ++a) for (int b = 0; b < 4; ++b) sx[a][b] += f[a] * f[b];
                        ++n;
                    }
                    for (int k = 0; k < 4; ++k) opaqueLike[k] += px && texMax[k] == px;
                }
            }
            printf("format %d: %llu tekstur, %llu piksel\n", fmt, (unsigned long long)textures, (unsigned long long)n);
            if (!n) continue;
            for (int k = 0; k < 4; ++k) {
                double mean = s1[k] / n, var = s2[k] / n - mean * mean, corr = 0;
                for (int o = 0; o < 4; ++o) if (o != k) {
                    double mo = s1[o] / n, vo = s2[o] / n - mo * mo, cov = sx[k][o] / n - mean * mo;
                    corr += (var > 1e-12 && vo > 1e-12) ? std::fabs(cov / std::sqrt(var * vo)) / 3 : 0;
                }
                int nd = 0; for (auto c : distinct[k]) nd += c > 0;
                printf("  field %d (bit %d..%d): maks %.1f%%  nol %.1f%%  nilai berbeda %d  |korelasi| rata-rata %.2f  tekstur seluruhnya maks %llu\n",
                       k, sh[k] + bt[k] - 1, sh[k], 100 * atMax[k] / n, 100 * atZero[k] / n, nd, corr, (unsigned long long)opaqueLike[k]);
            }
        }
        return 0;
    }
    fprintf(stderr, "perintah tidak dikenal\n");
    return 2;
}
