// SPDX-License-Identifier: MIT
#include "nucc_cipher.h"

#include <cstring>
#include <vector>

namespace nsc {

// Byte shape of the seed setup inside the callback (registers fixed by the compiler):
//   BD imm32            mov ebp, y
//   48 89 74 24 40      mov [rsp+40h], rsi
//   BE imm32            mov esi, x
//   48 89 7C 24 38      mov [rsp+38h], rdi
//   BF imm32            mov edi, z
//   41 BB imm32         mov r11d, w
static bool matchAt(const uint8_t *p, NuccCipherKey &k) {
    static const uint8_t s1[] = {0x48, 0x89, 0x74, 0x24, 0x40, 0xBE};
    static const uint8_t s2[] = {0x48, 0x89, 0x7C, 0x24, 0x38, 0xBF};
    if (p[0] != 0xBD) return false;
    if (std::memcmp(p + 5, s1, sizeof s1) != 0) return false;
    if (std::memcmp(p + 15, s2, sizeof s2) != 0) return false;
    if (p[25] != 0x41 || p[26] != 0xBB) return false;
    auto rd = [](const uint8_t *q) { return uint32_t(q[0]) | uint32_t(q[1]) << 8 | uint32_t(q[2]) << 16 | uint32_t(q[3]) << 24; };
    k.y = rd(p + 1);
    k.x = rd(p + 11);
    k.z = rd(p + 21);
    k.w = rd(p + 27);
    return true;
}

NuccCipherKey findCipherKey(const nscore::Reader &exe) {
    NuccCipherKey k;
    const uint64_t n = exe.size();
    const size_t chunk = 4 << 20, need = 31;
    std::vector<uint8_t> buf(chunk + need);
    int hits = 0;
    for (uint64_t off = 0; off < n; off += chunk) {
        size_t len = size_t(std::min<uint64_t>(chunk + need, n - off));
        if (!exe.read(off, buf.data(), len)) break;
        for (size_t i = 0; i + need <= len && i < chunk; ++i) {
            NuccCipherKey t;
            if (buf[i] == 0xBD && matchAt(&buf[i], t)) {
                if (++hits == 1) { k = t; k.foundAtFileOffset = off + i; }
            }
        }
    }
    if (hits == 1) k.valid = true;
    else k.error = hits == 0 ? "Pola callback dekripsi tidak ditemukan di executable." : "Pola callback dekripsi tidak unik.";
    return k;
}

bool cipherSkips(const uint8_t *p, size_t n) {
    if (n >= 3 && p[0] == 'C' && p[1] == 'R' && p[2] == 'I') return true;
    if (n >= 4 && std::memcmp(p, "NUCC", 4) == 0) return true;
    return false;
}

void cipherApply(const NuccCipherKey &k, uint8_t *p, size_t n) {
    if (!k.valid || cipherSkips(p, n)) return;
    uint32_t x = k.x, y = k.y, z = k.z, w = k.w;
    for (size_t i = 0; i < n; i += 4) {
        uint32_t t = x ^ (x << 11);
        x = y; y = z; z = w;
        w = w ^ (w >> 19) ^ t ^ (t >> 8);
        size_t m = n - i < 4 ? n - i : 4;
        for (size_t b = 0; b < m; ++b) p[i + b] ^= uint8_t(w >> (8 * b));
    }
}

}  // namespace nsc
