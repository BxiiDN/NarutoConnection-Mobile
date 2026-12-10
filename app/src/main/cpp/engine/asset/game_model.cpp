// SPDX-License-Identifier: MIT
#include "game_model.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "nud.h"
#include "skeleton.h"

namespace nsc {

static void growBounds(GameModel &m, const float p[3]) {
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) return;
    if (!m.hasBounds) { std::memcpy(m.bmin, p, 12); std::memcpy(m.bmax, p, 12); m.hasBounds = true; return; }
    for (int k = 0; k < 3; ++k) { m.bmin[k] = std::min(m.bmin[k], p[k]); m.bmax[k] = std::max(m.bmax[k], p[k]); }
}

static void rotate(const std::array<float, 16> &m, const float in[3], float out[3]) {
    for (int r = 0; r < 3; ++r) out[r] = m[size_t(r)] * in[0] + m[size_t(4 + r)] * in[1] + m[size_t(8 + r)] * in[2];
    float l = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    if (l > 1e-8f) for (int k = 0; k < 3; ++k) out[k] /= l;
}

static void note(GameModel &m, const std::string &e) { if (m.errors.size() < 8) m.errors.push_back(e); }

bool appendNud(const uint8_t *nd, uint64_t n, const std::vector<std::array<float, 16>> *bones,
               const std::unordered_map<uint32_t, int> &texByHash, GameModel &out, std::string &err) {
    NudMesh mesh;
    if (!parseNud(nd, n, mesh, err)) return false;
    uint32_t fileSize = be32(nd + 4);
    for (size_t ps = 0; ps < mesh.polysets.size(); ++ps) {
        int bind = mesh.singleBind[ps];
        for (const NudPolygon &P : mesh.polysets[ps]) {
            if (P.vertices.empty() || P.triangles.empty()) continue;
            GamePart part;
            const std::array<float, 16> *M = nullptr;
            if (!P.boneType) {
                part.rigid = true;
                if (bind >= 0 && bones && size_t(bind) < bones->size()) { M = &(*bones)[size_t(bind)]; ++out.st.rigidPlaced; }
                else if (bind >= 0) ++out.st.rigidNoBone;
            } else {
                ++out.st.skinnedParts;   // skinned vertices are stored in model space (bind pose)
            }
            part.verts.resize(P.vertices.size());
            for (size_t i = 0; i < P.vertices.size(); ++i) {
                const NudVertex &V = P.vertices[i];
                GmVertex &G = part.verts[i];
                if (M) { transformPoint(*M, V.pos, G.pos); rotate(*M, V.normal, G.normal); }
                else { std::memcpy(G.pos, V.pos, 12); std::memcpy(G.normal, V.normal, 12); }
                G.uv[0] = V.uv[0]; G.uv[1] = V.uv[1];
                growBounds(out, G.pos);
            }
            part.idx = P.triangles;
            // Documented NUD material: 0x20-byte header (texture count at +6), then 0x18-byte texture
            // records whose first field is the texture hash. Read only when it lies inside the NDP3.
            uint64_t mo = P.materialOffset;
            if (mo >= 0x30 && mo + 0x20 + 0x18 <= fileSize) {
                uint16_t texCount = be16(nd + mo + 6);
                if (texCount >= 1 && texCount <= 16 && mo + 0x20 + 0x18ull * texCount <= fileSize) {
                    part.hasMaterial = true;
                    part.materialHash = be32(nd + mo + 0x20);
                    ++out.st.materialsRead;
                    if (out.sampleMaterialHashes.size() < 6 &&
                        std::find(out.sampleMaterialHashes.begin(), out.sampleMaterialHashes.end(), part.materialHash) == out.sampleMaterialHashes.end())
                        out.sampleMaterialHashes.push_back(part.materialHash);
                    auto it = texByHash.find(part.materialHash);
                    if (it != texByHash.end()) { part.texture = it->second; ++out.st.partsTextured; }
                }
            }
            ++out.st.polygons;
            out.st.verts += uint32_t(part.verts.size());
            out.st.tris += uint32_t(part.idx.size() / 3);
            out.parts.push_back(std::move(part));
        }
    }
    return true;
}

bool buildGameModel(const Xfbin &x, const std::vector<uint8_t> &file, GameModel &out, std::string &err) {
    // Textures of this file, indexed by their GIDX hash (first wins on duplicates).
    std::unordered_map<uint32_t, int> byHash;
    for (const XfbinChunk *c : x.ofType("nuccChunkTexture")) {
        std::vector<NutTexture> ts; std::string e;
        if (!parseTextureChunk(file.data(), file.size(), c->dataOffset, c->dataSize, ts, e)) { note(out, "tekstur: " + e); continue; }
        for (NutTexture &t : ts) {
            ++out.st.textures;
            uint64_t chain = 0;
            for (uint32_t s : t.mipSizes) chain += s;
            bool usable = t.format != TexFormat::Unknown && !t.cubemap && !t.mipSizes.empty() && t.width && t.height &&
                          texLevelSize(t.format, t.width, t.height) == t.mipSizes[0] && chain <= t.dataSize &&
                          t.dataOffset + chain <= file.size();
            if (usable) ++out.st.texturesUsable;
            if (t.hasGidx) {
                ++out.st.texturesWithGidx;
                if (out.sampleTextureHashes.size() < 6) out.sampleTextureHashes.push_back(t.gidx);
            }
            int idx = int(out.textures.size());
            out.textures.push_back(t);
            if (usable && t.hasGidx) byHash.emplace(t.gidx, idx);
        }
    }
    // One skeleton per page: the first clump of the page (models of a clump live in its page).
    std::map<uint32_t, std::vector<std::array<float, 16>>> bonesByPage;
    for (const XfbinChunk *c : x.ofType("nuccChunkClump")) {
        ++out.st.clumps;
        if (bonesByPage.count(c->page)) continue;
        Skeleton sk; std::string e;
        if (!parseClump(x, file, *c, sk, e)) { note(out, "clump: " + e); continue; }
        out.st.bones += uint32_t(sk.bones.size());
        bonesByPage[c->page] = sk.world(EulerOrder::ZYX);
    }
    for (const XfbinChunk *c : x.ofType("nuccChunkModel")) {
        ++out.st.models;
        const uint8_t *d = file.data() + c->dataOffset, *nd = nullptr;
        for (uint32_t i = 0; i + 4 <= c->dataSize && i < 0x200; ++i) if (!std::memcmp(d + i, "NDP3", 4)) { nd = d + i; break; }
        std::string e;
        if (!nd) { ++out.st.modelsFailed; note(out, "model tanpa NDP3"); continue; }
        auto it = bonesByPage.find(c->page);
        if (!appendNud(nd, c->dataSize - uint64_t(nd - d), it == bonesByPage.end() ? nullptr : &it->second, byHash, out, e)) {
            ++out.st.modelsFailed; note(out, "model: " + e);
        }
    }
    if (out.parts.empty() || !out.hasBounds) { err = out.st.models ? "tidak ada mesh yang dapat ditampilkan" : "file tanpa nuccChunkModel"; return false; }
    return true;
}

}  // namespace nsc
