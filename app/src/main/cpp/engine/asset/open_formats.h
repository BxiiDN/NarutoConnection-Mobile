// SPDX-License-Identifier: MIT
// Loaders for open interchange formats the engine accepts from the user's own (licensed) files:
// Wavefront OBJ (triangulated meshes), WAV (PCM 16/24/32-bit, float32; mono/stereo) and TGA (truecolour,
// raw or RLE). Output types are plain data with no renderer dependency.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nsc {

struct MeshData {
    std::vector<float> pos, normal, uv;    // 3 / 3 / 2 floats per vertex
    std::vector<uint32_t> idx;
    float bmin[3] = {0, 0, 0}, bmax[3] = {0, 0, 0};
    size_t vertexCount() const { return pos.size() / 3; }
    size_t bytes() const { return (pos.size() + normal.size() + uv.size()) * 4 + idx.size() * 4; }
};
struct ImageData { uint32_t width = 0, height = 0; std::vector<uint8_t> rgba; size_t bytes() const { return rgba.size(); } };
struct AudioData { int sampleRate = 0; std::vector<float> stereo; size_t bytes() const { return stereo.size() * 4; } };  // interleaved L/R

bool parseObj(const std::string &text, MeshData &out, std::string &err);
bool parseWav(const uint8_t *d, size_t n, AudioData &out, std::string &err);
bool parseTga(const uint8_t *d, size_t n, ImageData &out, std::string &err);
// Linear resampling of interleaved stereo to `rate` (the mixer runs at 48 kHz).
void resampleStereo(const AudioData &in, int rate, AudioData &out);

}  // namespace nsc
