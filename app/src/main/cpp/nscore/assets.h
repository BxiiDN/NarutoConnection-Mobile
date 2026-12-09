// SPDX-License-Identifier: MIT
#pragma once

#include <string>

#include "io.h"

namespace nscore {

// Opens a CPK and samples entries per extension, identifying their real container type
// by magic bytes (NUCC/XFBIN, NUS3, CRID/USM, @UTF/ACB, AFS2/AWB, DDS, CRILAYLA...).
// samplePerExt bounds the work; deepXfbin enables chunk-type extraction from XFBINs.
std::string assetProbeJson(const Reader &cpk, unsigned samplePerExt, bool deepXfbin);

// Identifies a buffer's container by its first bytes. Returns a short tag.
std::string identifyMagic(const uint8_t *p, size_t n);

}  // namespace nscore
