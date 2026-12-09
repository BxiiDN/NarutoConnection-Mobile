// SPDX-License-Identifier: MIT
// nuccChunkAnm decoder. Layout (big-endian), verified structurally on the game data:
//   +0 u32 length (frames x 100), +4 u32 ticks per frame (100), +8 u16 entry count, +10 u16 loop,
//   +12 u16 clump count, +14 u16 other count, +16 u32 coord-pair count;
//   per clump: u32 clump index, u16 bone count, u16 model count, then (bones + models) x u32 page-relative ids;
//   coord pairs: count x (u32 parent, u32 child);
//   entries: u16 clump index, u16 coord index, u16 type (1 = coord), u16 track count, track headers (u16 index,
//   u16 format, u16 keys, u16 size), then the track data in order, each track padded to 4 bytes.
// Track index on a coord: 0 position, 1 rotation, 2 scale, 3 opacity.
// Formats: 5 vec3 constant, 6 vec3 keyed (u32 frame + 3f), 8 Euler degrees constant (3f), 10 quaternion keyed
// (u32 frame + xyzw f), 11 float constant, 12 float keyed (u32 frame + f), 15 s16 per frame (opacity slot),
// 16 vec3 per frame (3 x s16 Q12, scale slot), 17 quaternion per frame (4 x s16 Q14). Other formats: skipped.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "xfbin.h"

namespace nsc {

struct Clip;
struct Skeleton;

struct AnmKey { float frame; std::array<float, 4> v; };   // frame in animation frames (ticks / ticksPerFrame)

struct AnmTrack {
    uint16_t index = 0, format = 0;
    bool rotation = false;                     // v holds a quaternion xyzw (Euler converted)
    std::vector<AnmKey> keys;
};

struct AnmEntry {
    uint16_t clump = 0, coord = 0;              // clump of this animation, index into that clump's bone list
    uint16_t type = 0;
    std::string boneName;                       // resolved coord chunk name (type 1)
    std::vector<AnmTrack> tracks;
};

struct AnmClip {
    std::string name;
    float frames = 0;                           // length in frames
    uint32_t ticksPerFrame = 100;
    bool loop = false;
    std::vector<std::vector<std::string>> clumpBones;   // bone names per clump
    std::vector<AnmEntry> entries;
    uint32_t unknownTracks = 0;                 // tracks of formats not decoded (skipped by their size field)
    bool complete = true;                       // false: stopped inside a non-coord entry (camera/light/material
    std::string stopReason;                     //   layouts are not decoded); coord entries before it are valid
};

bool parseAnm(const Xfbin &x, const std::vector<uint8_t> &file, const XfbinChunk &c, AnmClip &out, std::string &err);

// Converts coord entries to an engine Clip on `sk` (bones matched by name). fps: playback frame rate.
// Returns the number of entries that matched a bone.
size_t anmToClip(const AnmClip &a, const Skeleton &sk, float fps, Clip &out);

}  // namespace nsc
