// SPDX-License-Identifier: MIT
// CPU decoders to RGBA8 for drivers without BC support (Qualcomm stock driver on Adreno 6xx).
// Implemented from the public BCn / S3TC specifications.
#pragma once
#include <cstdint>
#include <vector>

#include "ntp3.h"

namespace nsc {

// Decodes one mip level. src must hold texLevelSize(f,w,h) bytes. Returns false for unknown formats.
bool decodeToRgba8(TexFormat f, const uint8_t *src, uint32_t w, uint32_t h, std::vector<uint8_t> &rgba);

// Block decoders (16 RGBA texels, row-major), exposed for tests.
void decodeBC1Block(const uint8_t *b, uint8_t out[64], bool bc1Alpha = true);
void decodeBC3AlphaBlock(const uint8_t *b, uint8_t out[16]);  // also BC4 channel

}  // namespace nsc
