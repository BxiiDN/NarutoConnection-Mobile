// SPDX-License-Identifier: MIT
#include "texdecode.h"

#include <cstring>

namespace nsc {

static inline void rgb565(uint16_t c, uint8_t &r, uint8_t &g, uint8_t &b) {
    r = uint8_t(((c >> 11) & 31) * 255 / 31);
    g = uint8_t(((c >> 5) & 63) * 255 / 63);
    b = uint8_t((c & 31) * 255 / 31);
}

void decodeBC1Block(const uint8_t *s, uint8_t out[64], bool bc1Alpha) {
    uint16_t c0 = uint16_t(s[0] | s[1] << 8), c1 = uint16_t(s[2] | s[3] << 8);
    uint8_t pal[4][4];
    rgb565(c0, pal[0][0], pal[0][1], pal[0][2]);
    rgb565(c1, pal[1][0], pal[1][1], pal[1][2]);
    pal[0][3] = pal[1][3] = 255;
    if (c0 > c1 || !bc1Alpha) {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = uint8_t((2 * pal[0][k] + pal[1][k]) / 3);
            pal[3][k] = uint8_t((pal[0][k] + 2 * pal[1][k]) / 3);
        }
        pal[2][3] = pal[3][3] = 255;
    } else {
        for (int k = 0; k < 3; ++k) { pal[2][k] = uint8_t((pal[0][k] + pal[1][k]) / 2); pal[3][k] = 0; }
        pal[2][3] = 255; pal[3][3] = 0;
    }
    uint32_t idx = uint32_t(s[4] | s[5] << 8 | s[6] << 16 | uint32_t(s[7]) << 24);
    for (int i = 0; i < 16; ++i) std::memcpy(out + i * 4, pal[(idx >> (2 * i)) & 3], 4);
}

void decodeBC3AlphaBlock(const uint8_t *s, uint8_t out[16]) {
    uint8_t a[8];
    a[0] = s[0]; a[1] = s[1];
    if (a[0] > a[1]) {
        for (int i = 1; i < 7; ++i) a[i + 1] = uint8_t(((7 - i) * a[0] + i * a[1]) / 7);
    } else {
        for (int i = 1; i < 5; ++i) a[i + 1] = uint8_t(((5 - i) * a[0] + i * a[1]) / 5);
        a[6] = 0; a[7] = 255;
    }
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= uint64_t(s[2 + i]) << (8 * i);
    for (int i = 0; i < 16; ++i) out[i] = a[(bits >> (3 * i)) & 7];
}

bool decodeToRgba8(TexFormat f, const uint8_t *src, uint32_t w, uint32_t h, std::vector<uint8_t> &rgba) {
    rgba.assign(size_t(w) * h * 4, 0);
    auto put = [&](uint32_t bx, uint32_t by, const uint8_t blk[64]) {
        for (uint32_t y = 0; y < 4; ++y)
            for (uint32_t x = 0; x < 4; ++x) {
                uint32_t px = bx * 4 + x, py = by * 4 + y;
                if (px < w && py < h) std::memcpy(&rgba[(size_t(py) * w + px) * 4], blk + (y * 4 + x) * 4, 4);
            }
    };
    uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4;
    uint8_t blk[64], al[16], al2[16];
    switch (f) {
        case TexFormat::BC1:
            for (uint32_t by = 0; by < bh; ++by)
                for (uint32_t bx = 0; bx < bw; ++bx) { decodeBC1Block(src, blk); put(bx, by, blk); src += 8; }
            return true;
        case TexFormat::BC2:
            for (uint32_t by = 0; by < bh; ++by)
                for (uint32_t bx = 0; bx < bw; ++bx) {
                    decodeBC1Block(src + 8, blk, false);
                    for (int i = 0; i < 16; ++i) { uint8_t n = (src[i / 2] >> (4 * (i & 1))) & 15; blk[i * 4 + 3] = uint8_t(n * 17); }
                    put(bx, by, blk); src += 16;
                }
            return true;
        case TexFormat::BC3:
            for (uint32_t by = 0; by < bh; ++by)
                for (uint32_t bx = 0; bx < bw; ++bx) {
                    decodeBC3AlphaBlock(src, al); decodeBC1Block(src + 8, blk, false);
                    for (int i = 0; i < 16; ++i) blk[i * 4 + 3] = al[i];
                    put(bx, by, blk); src += 16;
                }
            return true;
        case TexFormat::BC4:
            for (uint32_t by = 0; by < bh; ++by)
                for (uint32_t bx = 0; bx < bw; ++bx) {
                    decodeBC3AlphaBlock(src, al);
                    for (int i = 0; i < 16; ++i) { blk[i * 4] = blk[i * 4 + 1] = blk[i * 4 + 2] = al[i]; blk[i * 4 + 3] = 255; }
                    put(bx, by, blk); src += 8;
                }
            return true;
        case TexFormat::BC5:
            for (uint32_t by = 0; by < bh; ++by)
                for (uint32_t bx = 0; bx < bw; ++bx) {
                    decodeBC3AlphaBlock(src, al); decodeBC3AlphaBlock(src + 8, al2);
                    for (int i = 0; i < 16; ++i) { blk[i * 4] = al[i]; blk[i * 4 + 1] = al2[i]; blk[i * 4 + 2] = 0; blk[i * 4 + 3] = 255; }
                    put(bx, by, blk); src += 16;
                }
            return true;
        case TexFormat::RGB565:
            for (size_t i = 0; i < size_t(w) * h; ++i) {
                // Byte order: big-endian like the rest of NUT. Only the size is verified against real data; the
                // channel/byte order is NOT yet confirmed (docs/ENGINE.md lists it as open).
                uint16_t c = uint16_t(src[2 * i] << 8 | src[2 * i + 1]);
                rgb565(c, rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]); rgba[i * 4 + 3] = 255;
            }
            return true;
        case TexFormat::A1RGB5:
            for (size_t i = 0; i < size_t(w) * h; ++i) {
                uint16_t c = uint16_t(src[2 * i] << 8 | src[2 * i + 1]);
                auto x5 = [](uint32_t v) { return uint8_t((v << 3) | (v >> 2)); };
                rgba[i * 4] = x5((c >> 10) & 31); rgba[i * 4 + 1] = x5((c >> 5) & 31); rgba[i * 4 + 2] = x5(c & 31);
                rgba[i * 4 + 3] = (c & 0x8000) ? 255 : 0;
            }
            return true;
        case TexFormat::ARGB4444:
            for (size_t i = 0; i < size_t(w) * h; ++i) {
                uint16_t c = uint16_t(src[2 * i] << 8 | src[2 * i + 1]);
                // Alpha in the top nibble: across all 113 format-7 textures it is the field weakly correlated with
                // the others (0.21 vs ~0.7) and is 0 or 15 for 91% of texels.
                rgba[i * 4] = uint8_t(((c >> 8) & 15) * 17); rgba[i * 4 + 1] = uint8_t(((c >> 4) & 15) * 17);
                rgba[i * 4 + 2] = uint8_t((c & 15) * 17); rgba[i * 4 + 3] = uint8_t((c >> 12) * 17);
            }
            return true;
        case TexFormat::RGBA8:
            std::memcpy(rgba.data(), src, rgba.size());
            return true;
        case TexFormat::BGRA8:
            for (size_t i = 0; i < size_t(w) * h; ++i) {
                rgba[i * 4] = src[i * 4 + 2]; rgba[i * 4 + 1] = src[i * 4 + 1]; rgba[i * 4 + 2] = src[i * 4]; rgba[i * 4 + 3] = src[i * 4 + 3];
            }
            return true;
        default:
            return false;
    }
}

}  // namespace nsc
