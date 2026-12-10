// SPDX-License-Identifier: MIT
#include "ntp3.h"

#include <cstring>

#include "xfbin.h"

namespace nsc {

const char *texFormatName(TexFormat f) {
    switch (f) {
        case TexFormat::BC1: return "BC1"; case TexFormat::BC2: return "BC2"; case TexFormat::BC3: return "BC3";
        case TexFormat::BC4: return "BC4"; case TexFormat::BC5: return "BC5"; case TexFormat::RGB565: return "RGB565";
        case TexFormat::ARGB4444: return "ARGB4444"; case TexFormat::A1RGB5: return "A1RGB5"; case TexFormat::RGBA8: return "RGBA8"; case TexFormat::BGRA8: return "BGRA8";
        default: return "?";
    }
}
bool texFormatCompressed(TexFormat f) {
    return f == TexFormat::BC1 || f == TexFormat::BC2 || f == TexFormat::BC3 || f == TexFormat::BC4 || f == TexFormat::BC5;
}
uint64_t texLevelSize(TexFormat f, uint32_t w, uint32_t h) {
    uint64_t bw = (w + 3) / 4, bh = (h + 3) / 4;
    switch (f) {
        case TexFormat::BC1: case TexFormat::BC4: return bw * bh * 8;
        case TexFormat::BC2: case TexFormat::BC3: case TexFormat::BC5: return bw * bh * 16;
        case TexFormat::RGB565: case TexFormat::ARGB4444: case TexFormat::A1RGB5: return uint64_t(w) * h * 2;
        case TexFormat::RGBA8: case TexFormat::BGRA8: return uint64_t(w) * h * 4;
        default: return 0;
    }
}
// Raw NUT format ids. Only ids whose size arithmetic was verified against the user's data are mapped
// (see tools/nsctool "textures"); anything else stays Unknown and is reported, never guessed.
TexFormat nutFormat(uint8_t r) {
    switch (r) {
        case 0: return TexFormat::BC1;
        case 1: return TexFormat::BC2;
        case 2: return TexFormat::BC3;
        // 6 and 7: 16 bit per texel, big-endian. Field widths measured on all 160/124 textures of the game data
        // (per-bit flip rate between neighbouring texels drops at each channel boundary):
        //   6 -> fields 1|5|5|5 (bit 15 alone, then 14-10, 9-5, 4-0); 7 -> 4|4|4|4.
        // Which field is R/B (6) and which nibble is alpha (7) follows the RGB565 convention; NOT yet verified.
        case 6: return TexFormat::A1RGB5;
        case 7: return TexFormat::ARGB4444;
        case 8: return TexFormat::RGB565;
        case 14: return TexFormat::RGBA8;
        case 17: return TexFormat::BGRA8;
        case 21: return TexFormat::BC4;
        case 22: return TexFormat::BC5;
        default: return TexFormat::Unknown;
    }
}

bool parseTextureChunk(const uint8_t *b, uint64_t n, uint64_t co, uint32_t cs, std::vector<NutTexture> &out, std::string &err) {
    if (cs < 12 + 16) { err = "chunk tekstur terlalu kecil"; return false; }
    uint64_t nut = co + 12, end = co + cs;
    if (end > n) { err = "chunk tekstur di luar buffer"; return false; }
    if (std::memcmp(b + nut, "NTP3", 4) != 0) { err = "tanpa tanda NTP3"; return false; }
    uint16_t count = be16(b + nut + 6);
    uint64_t h = nut + 16;
    for (uint16_t i = 0; i < count; ++i) {
        if (h + 0x30 > end) { err = "header tekstur terpotong"; return false; }
        uint32_t total = be32(b + h), dataSize = be32(b + h + 8);
        uint16_t hdrSize = be16(b + h + 12);
        uint8_t mips = b[h + 17], fmt = b[h + 19];
        NutTexture t;
        t.width = be16(b + h + 20); t.height = be16(b + h + 22);
        t.rawFormat = fmt; t.format = nutFormat(fmt);
        t.dataOffset = h + hdrSize; t.dataSize = dataSize;
        if (t.dataOffset + dataSize > end || hdrSize < 0x30) { err = "data tekstur di luar chunk"; return false; }
        if (mips > 1) {
            if (h + 0x30 + mips * 4ull > t.dataOffset) { err = "daftar mip terpotong"; return false; }
            for (uint8_t m = 0; m < mips; ++m) t.mipSizes.push_back(be32(b + h + 0x30 + m * 4));
        } else {
            t.mipSizes.push_back(dataSize);
        }
        // Cube maps carry 6 faces; detect by data being 6x the mip chain.
        uint64_t chain = 0;
        for (auto s : t.mipSizes) chain += s;
        t.cubemap = chain * 6 == dataSize;
        for (uint64_t g = h + 0x30; g + 12 <= t.dataOffset; g += 4)
            if (std::memcmp(b + g, "GIDX", 4) == 0) { t.hasGidx = true; t.gidx = be32(b + g + 8); break; }
        out.push_back(t);
        if (total == 0) break;
        h += total;
    }
    return true;
}

}  // namespace nsc
