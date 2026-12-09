// SPDX-License-Identifier: MIT
// NDP3 ("NUD") mesh container stored inside nuccChunkModel. Layout follows the publicly documented
// NUD format; every decoded field is validated (offsets in range, stride x count == clump use,
// indices < vertex count, positions inside the declared bounding sphere). Unsupported vertex
// layouts are reported, never guessed.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nsc {

struct NudVertex {
    float pos[3];
    float normal[3];
    float uv[2];
    uint8_t color[4];
    uint8_t boneIds[4];
    float weights[4];
};

struct NudPolygon {
    uint8_t vertType = 0, boneType = 0, uvCount = 0, colorType = 0;
    uint32_t materialOffset = 0;
    std::vector<NudVertex> vertices;
    std::vector<uint32_t> triangles;  // triangle list (strips converted, restarts handled)
};

struct NudMesh {
    float sphere[4] = {};
    std::vector<int16_t> singleBind;              // per polyset
    std::vector<std::vector<NudPolygon>> polysets;
};

struct NudStats { uint64_t polys = 0, verts = 0, tris = 0, outsideSphere = 0; };

bool parseNud(const uint8_t *p, uint64_t n, NudMesh &out, std::string &err, NudStats *st = nullptr);

}  // namespace nsc
