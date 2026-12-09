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
    fprintf(stderr, "perintah tidak dikenal\n");
    return 2;
}
