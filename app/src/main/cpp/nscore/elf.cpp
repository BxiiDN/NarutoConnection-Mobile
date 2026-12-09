// SPDX-License-Identifier: MIT
#include "elf.h"

#include <algorithm>
#include <set>

namespace nscore {
namespace {

const char *elfMachine(uint16_t m) {
    switch (m) {
        case 183: return "AArch64 (ARM64)";
        case 40: return "ARM (32-bit)";
        case 62: return "x86-64";
        case 3: return "x86";
        case 243: return "RISC-V";
        default: return "tidak dikenal";
    }
}

}  // namespace

ElfInfo auditElf(const Reader &r, const std::vector<std::string> &want) {
    ElfInfo e;
    uint8_t ident[16];
    if (!r.read(0, ident, 16) || ident[0] != 0x7F || ident[1] != 'E' || ident[2] != 'L' || ident[3] != 'F') {
        e.error = "Bukan file ELF.";
        return e;
    }
    e.is64 = ident[4] == 2;
    e.littleEndian = ident[5] == 1;
    if (!e.is64 || !e.littleEndian) {
        e.error = "ELF bukan 64-bit little-endian (ABI arm64-v8a mewajibkan ELF64 LE).";
        r.le16(18, e.machine);
        e.machineName = elfMachine(e.machine);
        return e;
    }
    r.le16(16, e.type);
    r.le16(18, e.machine);
    e.machineName = elfMachine(e.machine);
    uint64_t shoff;
    uint16_t shentsize, shnum;
    r.le64(0x28, shoff);
    r.le16(0x3A, shentsize);
    r.le16(0x3C, shnum);
    // Section-header based symbol and dynamic parsing.
    struct Sh { uint32_t type, link; uint64_t off, size, entsize; };
    std::vector<Sh> sh;
    if (shoff && shentsize == 64 && shnum < 4096) {
        for (uint16_t i = 0; i < shnum; ++i) {
            uint64_t b = shoff + i * 64ull;
            Sh s{};
            if (!r.le32(b + 4, s.type) || !r.le64(b + 0x18, s.off) || !r.le64(b + 0x20, s.size) ||
                !r.le32(b + 0x28, s.link) || !r.le64(b + 0x38, s.entsize))
                break;
            sh.push_back(s);
        }
    }
    std::set<std::string> wantSet(want.begin(), want.end());
    std::set<std::string> found;
    for (const auto &s : sh) {
        if (s.type == 6 /*SHT_DYNAMIC*/ && s.link < sh.size()) {
            const Sh &str = sh[s.link];
            for (uint64_t o = 0; o + 16 <= s.size && o < (1u << 20); o += 16) {
                uint64_t tag, val;
                if (!r.le64(s.off + o, tag) || !r.le64(s.off + o + 8, val) || tag == 0) break;
                if (tag == 1 || tag == 14) {
                    std::string name;
                    if (val < str.size && r.cstr(str.off + val, name, 256)) {
                        if (tag == 1) e.needed.push_back(name);
                        else e.soname = name;
                    }
                }
            }
        }
        if (s.type == 11 /*SHT_DYNSYM*/ && s.link < sh.size() && s.entsize == 24) {
            e.hasDynsym = true;
            const Sh &str = sh[s.link];
            uint64_t n = std::min<uint64_t>(s.size / 24, 500000);
            for (uint64_t i = 1; i < n; ++i) {
                uint64_t b = s.off + i * 24;
                uint32_t nameOff;
                uint8_t info;
                uint16_t shndx;
                if (!r.le32(b, nameOff) || !r.u8(b + 4, info) || !r.le16(b + 6, shndx)) break;
                uint8_t bind = info >> 4;
                if (shndx == 0 || (bind != 1 && bind != 2)) continue;
                e.exportedSymbolCount++;
                if (wantSet.empty() || nameOff >= str.size) continue;
                std::string name;
                if (r.cstr(str.off + nameOff, name, 256) && wantSet.count(name)) found.insert(name);
            }
        }
    }
    for (auto &w : want) (found.count(w) ? e.foundExports : e.missingExports).push_back(w);
    if (e.machine != 183) e.error = std::string("Arsitektur ") + e.machineName + ", bukan AArch64.";
    else if (e.type != 3) e.error = "Bukan shared object (ET_DYN).";
    else if (!e.hasDynsym) e.error = "Tabel simbol dinamis tidak ditemukan.";
    else e.valid = true;
    return e;
}

std::string elfInfoToJson(const ElfInfo &e) {
    Json j;
    j.beginObject().kvb("valid", e.valid).kv("error", e.error).kvb("is64", e.is64).kvb("littleEndian", e.littleEndian);
    j.kvu("type", e.type).kvu("machine", e.machine).kv("machineName", e.machineName).kv("soname", e.soname);
    j.kvu("exportedSymbols", e.exportedSymbolCount);
    j.key("needed").beginArray();
    for (auto &n : e.needed) j.str(n);
    j.endArray().key("foundExports").beginArray();
    for (auto &n : e.foundExports) j.str(n);
    j.endArray().key("missingExports").beginArray();
    for (auto &n : e.missingExports) j.str(n);
    j.endArray().endObject();
    return j.out();
}

std::vector<std::pair<std::string, uint32_t>> scanMarkers(const Reader &r, const std::vector<std::string> &markers,
                                                          uint64_t maxBytes) {
    std::vector<std::pair<std::string, uint32_t>> res;
    for (auto &m : markers) res.emplace_back(m, 0);
    size_t longest = 0;
    for (auto &m : markers) longest = std::max(longest, m.size());
    if (!longest) return res;
    const size_t chunk = 1u << 20;
    std::vector<char> buf(chunk + longest);
    uint64_t end = std::min(r.size(), maxBytes);
    for (uint64_t off = 0; off < end; off += chunk) {
        size_t n = size_t(std::min<uint64_t>(chunk + longest - 1, r.size() - off));
        if (!r.read(off, buf.data(), n)) break;
        for (size_t k = 0; k < markers.size(); ++k) {
            const std::string &m = markers[k];
            auto it = buf.begin();
            auto last = buf.begin() + std::ptrdiff_t(n);
            while (true) {
                it = std::search(it, last, m.begin(), m.end());
                if (it == last) break;
                size_t pos = size_t(it - buf.begin());
                if (pos < chunk) res[k].second++;  // count each hit once (overlap region belongs to next chunk)
                ++it;
            }
        }
    }
    return res;
}

}  // namespace nscore
