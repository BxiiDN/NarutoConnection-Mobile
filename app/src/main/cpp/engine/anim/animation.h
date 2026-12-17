// SPDX-License-Identifier: MIT
// Format-independent skeletal animation: keyframe tracks (translation / rotation quaternion / scale),
// sampling with linear, spherical-linear or step interpolation, local -> world bone matrices,
// inverse bind matrices and the GPU skin palette (world * inverseBind).
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace nsc {

struct Skeleton;
using Mat4 = std::array<float, 16>;  // column-major
struct Quat { float x = 0, y = 0, z = 0, w = 1; };

struct BoneTRS { float t[3] = {0, 0, 0}; Quat r; float s[3] = {1, 1, 1}; };

enum class Interp : uint8_t { Linear, Step };
enum class Channel : uint8_t { Translation, Rotation, Scale };

struct Track {
    uint16_t bone = 0;
    Channel channel = Channel::Translation;
    Interp interp = Interp::Linear;
    std::vector<float> times;                 // ascending, seconds
    std::vector<std::array<float, 4>> values; // xyz(_) or quaternion xyzw
};

struct Clip {
    float duration = 0;
    bool loop = true;
    std::vector<Track> tracks;
};

Quat quatFromEulerZYXDeg(const float deg[3]);  // same rotation as Skeleton::world(EulerOrder::ZYX)
Quat slerp(Quat a, Quat b, float t);
Mat4 composeTRS(const BoneTRS &p);
Mat4 mul(const Mat4 &a, const Mat4 &b);
bool invertAffine(const Mat4 &m, Mat4 &out);

// Samples clip at time (wrapped when looping, clamped otherwise) on top of the bind pose.
void sampleClip(const Clip &c, float time, const std::vector<BoneTRS> &bind, std::vector<BoneTRS> &pose);
// parents[i] < i (or -1). Writes world matrices.
void worldFromLocal(const std::vector<int16_t> &parents, const std::vector<BoneTRS> &pose, std::vector<Mat4> &world);
// palette[i] = world[i] * inverseBind[i], appended as 16 floats each.
void skinPalette(const std::vector<Mat4> &world, const std::vector<Mat4> &inverseBind, std::vector<float> &palette);

// Bind pose of a decoded skeleton: local TRS per bone (ZYX Euler -> quaternion), parent indices, and
// inverse bind matrices (inverse of each bone's bind-pose world matrix).
bool bindFromSkeleton(const Skeleton &sk, std::vector<BoneTRS> &bind, std::vector<int16_t> &parents,
                      std::vector<Mat4> &inverseBind);

}  // namespace nsc
