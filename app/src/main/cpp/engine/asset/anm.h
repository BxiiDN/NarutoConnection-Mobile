// SPDX-License-Identifier: MIT
// nuccChunkAnm decoder. Layout (big-endian), verified structurally on the game data:
//   +0 u32 length (frames x 100), +4 u32 ticks per frame (100), +8 u16 entry count, +10 u16 loop,
//   +12 u16 clump count, +14 u16 other count, +16 u32 coord-pair count;
//   per clump: u32 clump index, u16 bone count, u16 model count, then (bones + models) x u32 page-relative ids;
//   coord pairs: count x (u32 parent, u32 child); other objects: count x u32 reference;
//   entries: u16 clump index, u16 coord index, u16 type (1 = coord), u16 track count, track headers (u16 index,
//   u16 format, u16 keys, u16 size), then the track data in order, each track padded to 4 bytes.
// Track index on a coord: 0 position, 1 rotation, 2 scale, 3 opacity.
// Formats: 5 vec3 constant, 6 vec3 keyed (u32 frame + 3f), 8 Euler degrees constant (3f), 10 quaternion keyed
// (u32 frame + xyzw f), 11 float constant, 12 float keyed (u32 frame + f), 15 s16 per frame (opacity slot),
// 16 vec3 per frame (3 x s16 Q12, scale slot), 17 quaternion per frame (4 x s16 Q14), 20 RGB u8 per frame,
// 22 float per frame, 24 float per frame without interpolation (sprite-sheet UV offsets), 26 vec3 float per frame,
// 27 quaternion Q14 per frame, 29 s16 per frame (opacity, tentative). 21 (12 B/key, scale slot) and other formats:
// stepped over by their size, no keys.
// Entry types seen: 1 coord (bone), 2 camera (0 position, 1 rotation, 2 field of view; clump 0xFFFF = other
// object), 4 material parameters (18-23 float slots), 5 light (0 colour, 1 intensity, 2 direction). The names for
// types 2/4/5 follow from the track formats; their effect in the original renderer is not verified.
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
    bool stepped = false;                      // hold each key (no interpolation)
    uint16_t keyCount = 0;                     // key count from the track header
    uint32_t byteSize = 0;                     // bytes consumed (before padding)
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
    std::vector<uint32_t> otherRefs;            // raw references of non-clump objects (camera, light, ...)
    std::vector<uint32_t> extraRefs;            // second reference list (header +16), rare; meaning not known
    std::vector<AnmEntry> entries;
    uint32_t unknownTracks = 0;                 // tracks of formats not decoded (skipped by their size field)
    bool complete = true;                       // false: stopped inside a non-coord entry (camera/light/material
    std::string stopReason;                     //   layouts are not decoded); coord entries before it are valid
};

bool parseAnm(const Xfbin &x, const std::vector<uint8_t> &file, const XfbinChunk &c, AnmClip &out, std::string &err);

// Converts coord entries to an engine Clip on `sk` (bones matched by name). fps: playback frame rate.
// Returns the number of entries that matched a bone.
size_t anmToClip(const AnmClip &a, const Skeleton &sk, float fps, Clip &out);

// Non-bone entries (camera, material parameters, lights, ...) as generic property tracks for the engine.
struct PropertyTrack {
    uint16_t slot = 0, format = 0;
    uint8_t components = 1;                     // 1 float, 3 vec3/colour, 4 quaternion
    bool stepped = false, rotation = false;
    std::vector<float> times;                   // seconds, strictly ascending
    std::vector<std::array<float, 4>> values;
};
struct PropertyObject {
    uint16_t type = 0, clump = 0, coord = 0;    // clump 0xFFFF: index into AnmClip::otherRefs
    std::vector<PropertyTrack> tracks;
    const PropertyTrack *slot(uint16_t s) const {
        for (auto &t : tracks) if (t.slot == s) return &t;
        return nullptr;
    }
};
struct PropertyClip { float duration = 0; bool loop = false; std::vector<PropertyObject> objects; };

void anmToProperties(const AnmClip &a, float fps, PropertyClip &out);
// Samples a property track at time t (clamped; looped by the caller). Quaternions are slerped, stepped tracks hold.
std::array<float, 4> sampleProperty(const PropertyTrack &t, float time);

}  // namespace nsc
