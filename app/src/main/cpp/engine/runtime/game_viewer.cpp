// SPDX-License-Identifier: MIT
#include "game_viewer.h"

#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

#include "engine/asset/game_model.h"
#include "engine/asset/xfbin.h"
#include "nscore/io.h"

namespace nsc {

static bool endsWith(const std::string &s, const char *suf) {
    size_t n = std::strlen(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

std::shared_ptr<GameLibrary> mountGameLibrary(int exeFd, const std::vector<int> &cpkFds, const std::vector<std::string> &relPaths) {
    auto lib = std::make_shared<GameLibrary>();
    lib->vfs = std::make_shared<Vfs>();
    nscore::Json j;
    j.beginObject();
    nscore::FdReader exe(exeFd);
    NuccCipherKey key = findCipherKey(exe);
    lib->vfs->setKey(key);
    j.kvb("keyFound", key.valid).kv("keyError", key.error);
    uint32_t mounted = 0;
    j.key("failed").beginArray();
    for (size_t i = 0; i < cpkFds.size() && i < relPaths.size(); ++i) {
        std::string err;
        int fd = ::dup(cpkFds[i]);
        if (fd >= 0 && lib->vfs->mount(fd, true, relPaths[i], err)) ++mounted;
        else j.str(relPaths[i] + ": " + (fd < 0 ? std::string("dup gagal") : err));
    }
    j.endArray();
    for (const std::string &p : lib->vfs->list(".xfbin")) {
        if (!endsWith(p, ".xfbin")) continue;
        if (p.find("spc/") != std::string::npos && endsWith(p, "bod1.xfbin")) lib->lists[0].push_back(p);
        else if (p.find("stage/") != std::string::npos) lib->lists[1].push_back(p);
    }
    j.kvu("archives", mounted).kvu("files", lib->vfs->fileCount());
    j.kvu("characters", lib->lists[0].size()).kvu("stages", lib->lists[1].size());
    j.endObject();
    lib->json = j.out();
    return lib;
}

void GameViewer::unload(Renderer &r) {
    for (auto &d : draws_) r.destroy(d.mesh);
    for (size_t i = 0; i < texs_.size(); ++i) if (texOk_[i]) r.destroy(texs_[i]);
    draws_.clear(); texs_.clear(); texOk_.clear();
}

bool GameViewer::load(Renderer &r, const Vfs &vfs, const std::string &path, std::string &err) {
    unload(r);
    path_ = path;
    auto t0 = std::chrono::steady_clock::now();
    nscore::Json j;
    j.beginObject().kv("path", path);
    auto fail = [&](const std::string &e) {
        err = e;
        j.kv("error", e).endObject();
        json_ = j.out();
        return false;
    };
    std::vector<uint8_t> file;
    const VfsRef *ref = vfs.find(path);
    if (!ref) return fail("tidak ada di arsip");
    if (vfs.entry(*ref).extractSize > (384ull << 20)) return fail("file terlalu besar untuk penampil");
    if (!vfs.read(*ref, file, err)) return fail("baca: " + err);
    Xfbin x;
    if (!parseXfbin(file, x, err)) return fail("XFBIN: " + err);
    GameModel gm;
    bool ok = buildGameModel(x, file, gm, err);
    const auto &s = gm.st;
    j.kvu("models", s.models).kvu("modelsFailed", s.modelsFailed).kvu("polygons", s.polygons).kvu("vertices", s.verts)
     .kvu("triangles", s.tris).kvu("rigidPlaced", s.rigidPlaced).kvu("rigidNoBone", s.rigidNoBone).kvu("skinnedParts", s.skinnedParts)
     .kvu("clumps", s.clumps).kvu("bones", s.bones).kvu("textures", s.textures).kvu("texturesWithGidx", s.texturesWithGidx)
     .kvu("texturesUsable", s.texturesUsable).kvu("materialsRead", s.materialsRead).kvu("partsTextured", s.partsTextured);
    auto hex = [](uint32_t v) { char b[12]; snprintf(b, sizeof b, "%08x", v); return std::string(b); };
    j.key("materialHashes").beginArray(); for (uint32_t h : gm.sampleMaterialHashes) j.str(hex(h)); j.endArray();
    j.key("textureHashes").beginArray(); for (uint32_t h : gm.sampleTextureHashes) j.str(hex(h)); j.endArray();
    j.key("parseErrors").beginArray(); for (auto &e : gm.errors) j.str(e); j.endArray();
    if (!ok) return fail(err);

    // Upload only textures that parts actually reference.
    texs_.assign(gm.textures.size(), GpuTexture{});
    texOk_.assign(gm.textures.size(), false);
    uint32_t texUploaded = 0, texFailed = 0;
    std::string texErr;
    for (const GamePart &p : gm.parts) {
        if (p.texture < 0 || texOk_[size_t(p.texture)]) continue;
        std::string e;
        if (r.uploadTexture(gm.textures[size_t(p.texture)], file.data(), texs_[size_t(p.texture)], e)) { texOk_[size_t(p.texture)] = true; ++texUploaded; }
        else { ++texFailed; if (texErr.empty()) texErr = e; texs_[size_t(p.texture)] = GpuTexture{}; }
    }
    // Merge parts per texture: one vertex/index buffer each (keeps the allocation count low on big stages).
    std::map<int, std::pair<std::vector<Vertex>, std::vector<uint32_t>>> groups;
    for (const GamePart &p : gm.parts) {
        int t = (p.texture >= 0 && texOk_[size_t(p.texture)]) ? p.texture : -1;
        auto &g = groups[t];
        uint32_t base = uint32_t(g.first.size());
        for (const GmVertex &v : p.verts) {
            Vertex q{};
            std::memcpy(q.pos, v.pos, 12); std::memcpy(q.normal, v.normal, 12); std::memcpy(q.uv, v.uv, 8);
            g.first.push_back(q);
        }
        for (uint32_t i : p.idx) g.second.push_back(base + i);
    }
    for (auto &kv : groups) {
        Draw d; d.tex = kv.first;
        if (!r.uploadMesh(kv.second.first, kv.second.second, d.mesh, err)) { unload(r); return fail("unggah mesh: " + err); }
        draws_.push_back(d);
    }
    for (int k = 0; k < 3; ++k) center_[k] = 0.5f * (gm.bmin[k] + gm.bmax[k]);
    float dx = gm.bmax[0] - gm.bmin[0], dy = gm.bmax[1] - gm.bmin[1], dz = gm.bmax[2] - gm.bmin[2];
    radius_ = std::max(1e-3f, 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz));
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    j.kvu("texturesUploaded", texUploaded).kvu("texturesFailed", texFailed).kv("textureError", texErr)
     .kvu("draws", draws_.size()).kvd("radius", radius_).kvd("ms", ms).kv("error", "").endObject();
    json_ = j.out();
    return true;
}

void GameViewer::addItems(std::vector<DrawItem> &items, const GpuTexture *fallback, const Material *mat) const {
    for (const Draw &d : draws_) {
        DrawItem it{&d.mesh, d.tex >= 0 ? &texs_[size_t(d.tex)] : fallback, {}, {1, 1, 1, 1}, -1, mat};
        if (d.tex < 0) { it.tint[0] = 0.75f; it.tint[1] = 0.72f; it.tint[2] = 0.68f; }
        mat4Identity(it.model);
        items.push_back(it);
    }
}

}  // namespace nsc
