// SPDX-License-Identifier: MIT
// NTP3 (".nut") texture container stored inside nuccChunkTexture.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nsc {

enum class TexFormat { Unknown, BC1, BC2, BC3, BC4, BC5, RGB565, ARGB4444, A1RGB5, RGBA8, BGRA8 };
const char *texFormatName(TexFormat f);
bool texFormatCompressed(TexFormat f);
// Byte size of one mip level as the format defines it.
uint64_t texLevelSize(TexFormat f, uint32_t w, uint32_t h);
TexFormat nutFormat(uint8_t raw);

struct NutTexture {
    uint32_t width = 0, height = 0;
    uint8_t rawFormat = 0;
    TexFormat format = TexFormat::Unknown;
    bool cubemap = false;
    std::vector<uint32_t> mipSizes;
    uint64_t dataOffset = 0;  // into the buffer given to parseNut
    uint64_t dataSize = 0;
    // "GIDX" record inside the per-texture header (public NUT layout: "GIDX", 0x10, hash, 0). Models refer to
    // textures by this hash in the documented NUD material layout. hasGidx=false when the header has none.
    bool hasGidx = false;
    uint32_t gidx = 0;
};

// Parses the nuccChunkTexture payload (12-byte chunk prefix + NTP3). Offsets are into buf.
bool parseTextureChunk(const uint8_t *buf, uint64_t bufSize, uint64_t chunkOff, uint32_t chunkSize,
                       std::vector<NutTexture> &out, std::string &err);

}  // namespace nsc
