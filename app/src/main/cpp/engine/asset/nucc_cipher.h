// SPDX-License-Identifier: MIT
// In-place cipher that STORM CONNECTIONS applies to plain (non-CRILAYLA) CPK entries.
// The four xorshift-128 seeds are NOT stored in this repository: they are read at runtime from the
// user's own NSUNSC.exe (immediate operands of the game's CRI FS decryption callback).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "nscore/io.h"

namespace nsc {

struct NuccCipherKey {
    bool valid = false;
    uint32_t x = 0, y = 0, z = 0, w = 0;
    uint64_t foundAtFileOffset = 0;
    std::string error;
};

// Scans the executable for the decryption callback and extracts its seeds.
NuccCipherKey findCipherKey(const nscore::Reader &exe);

// True when the game would leave the buffer untouched ("CRI..." or "NUCC" prefix).
bool cipherSkips(const uint8_t *p, size_t n);

// Applies the keystream (XOR, symmetric). Mirrors the game's behaviour including the skip rule.
void cipherApply(const NuccCipherKey &k, uint8_t *p, size_t n);

}  // namespace nsc
