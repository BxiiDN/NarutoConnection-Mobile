// SPDX-License-Identifier: MIT
// Builds a displayable model (bind pose) from one of the user's own XFBIN files: every NDP3 mesh in
// nuccChunkModel, rigid polysets placed by their single-bind bone (nuccChunkClump/Coord, ZYX), and
// textures from nuccChunkTexture. CPU only (no Vulkan), so it is host-testable.
//
// Texture binding uses the documented NUD material layout (first texture hash at material + 0x20) matched
// against the NUT "GIDX" hash of the textures in the same file. That link has NOT been confirmed on this
// game's data: parts without a match are reported and drawn untextured, never bound by guess.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "ntp3.h"
#include "xfbin.h"

namespace nsc {

struct GmVertex { float pos[3]; float normal[3]; float uv[2]; };

struct GamePart {
    std::vector<GmVertex> verts;
    std::vector<uint32_t> idx;
    int texture = -1;            // index into GameModel::textures, -1 = no verified binding
    bool hasMaterial = false;
    uint32_t materialHash = 0;   // first texture hash of the NUD material (if the material was readable)
    bool rigid = false;          // single-bind polyset
};

struct GameModelStats {
    uint32_t models = 0, modelsFailed = 0, polygons = 0, verts = 0, tris = 0;
    uint32_t rigidPlaced = 0, rigidNoBone = 0, skinnedParts = 0;
    uint32_t clumps = 0, bones = 0;
    uint32_t textures = 0, texturesWithGidx = 0, texturesUsable = 0;
    uint32_t materialsRead = 0, partsTextured = 0;
};

struct GameModel {
    std::vector<GamePart> parts;
    std::vector<NutTexture> textures;   // dataOffset points into the file buffer given to buildGameModel
    float bmin[3] = {0, 0, 0}, bmax[3] = {0, 0, 0};
    bool hasBounds = false;
    GameModelStats st;
    std::vector<std::string> errors;    // first few parse errors (for the diagnostic overlay)
    std::vector<uint32_t> sampleMaterialHashes, sampleTextureHashes;  // first few, for verification on device
};

// Appends the polygons of one NDP3 mesh. bones: world matrices of the skeleton the mesh belongs to (may be
// null). texByHash: GIDX hash -> texture index.
bool appendNud(const uint8_t *nd, uint64_t n, const std::vector<std::array<float, 16>> *bones,
               const std::unordered_map<uint32_t, int> &texByHash, GameModel &out, std::string &err);

// Whole file. Fails only when nothing displayable was found; partial errors go to out.errors.
bool buildGameModel(const Xfbin &x, const std::vector<uint8_t> &file, GameModel &out, std::string &err);

}  // namespace nsc
