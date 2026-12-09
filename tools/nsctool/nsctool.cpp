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
    fprintf(stderr, "perintah tidak dikenal\n");
    return 2;
}
