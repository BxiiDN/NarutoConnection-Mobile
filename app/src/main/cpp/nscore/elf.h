// SPDX-License-Identifier: MIT
// ELF validator for imported GPU drivers (Turnip) and for the future ARM64 game module.
#pragma once

#include <string>
#include <vector>

#include "io.h"

namespace nscore {

struct ElfInfo {
    bool valid = false;
    std::string error;
    bool is64 = false, littleEndian = false;
    uint16_t type = 0, machine = 0;
    std::string machineName;
    std::string soname;
    std::vector<std::string> needed;
    std::vector<std::string> foundExports;    // subset of the requested names that are exported
    std::vector<std::string> missingExports;  // requested names not found
    uint32_t exportedSymbolCount = 0;
    bool hasDynsym = false;
};

// wantExports: names that must be exported (e.g. "vk_icdGetInstanceProcAddr").
ElfInfo auditElf(const Reader &r, const std::vector<std::string> &wantExports);
std::string elfInfoToJson(const ElfInfo &e);

// Scans up to maxBytes of a file for ASCII markers (middleware/engine fingerprints).
std::vector<std::pair<std::string, uint32_t>> scanMarkers(const Reader &r, const std::vector<std::string> &markers,
                                                          uint64_t maxBytes);

}  // namespace nscore
