// SPDX-License-Identifier: MIT
// Skeleton from nuccChunkClump (bone parents + page-relative coord ids) and nuccChunkCoord (TRS).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "xfbin.h"

namespace nsc {

enum class EulerOrder { XYZ, XZY, YXZ, YZX, ZXY, ZYX };
const char *eulerName(EulerOrder o);

struct Bone {
    std::string name;
    int16_t parent = -1;
    float pos[3] = {0, 0, 0}, rotDeg[3] = {0, 0, 0}, scale[3] = {1, 1, 1};
};

struct Skeleton {
    std::string clumpName;
    std::vector<Bone> bones;
    std::vector<uint32_t> modelIds;  // page-relative ids from the clump's model groups (unverified layout)
    // Column-major 4x4 world matrix per bone, computed with the given rotation order.
    // Default ZYX (Z applied first: M = T * Rx * Ry * Rz * S): best fit of skinned vertices to their bones on real
    // data (median vertex-to-bone distance 158 vs >= 320 for every other order).
    std::vector<std::array<float, 16>> world(EulerOrder order = EulerOrder::ZYX) const;
};

bool parseCoord(const uint8_t *p, uint32_t n, Bone &out, std::string &err);
bool parseClump(const Xfbin &x, const std::vector<uint8_t> &file, const XfbinChunk &clump, Skeleton &out, std::string &err);

void transformPoint(const std::array<float, 16> &m, const float in[3], float out[3]);

}  // namespace nsc
