// SPDX-License-Identifier: MIT
// Windows PE/COFF auditor. Reads only headers, tables and bounded samples;
// it never executes, patches or unpacks anything.
#pragma once

#include <string>
#include <vector>

#include "io.h"

namespace nscore {

struct PeSection {
    std::string name;
    uint32_t virtualAddress = 0, virtualSize = 0, rawOffset = 0, rawSize = 0, characteristics = 0;
    double entropySample = -1;  // Shannon entropy of up to 4 MiB sampled from the section
};

struct PeImport {
    std::string dll;
    bool delayLoaded = false;
    uint32_t functionCount = 0;
    std::vector<std::string> functions;  // kept for the "interesting" DLLs only (bounded)
};

struct PeInfo {
    bool valid = false;
    std::string error;
    uint16_t machine = 0;
    std::string machineName;
    bool pe32plus = false;
    uint32_t timeDateStamp = 0;
    uint16_t characteristics = 0;
    uint16_t subsystem = 0;
    uint16_t dllCharacteristics = 0;
    uint64_t imageBase = 0;
    uint32_t entryPointRva = 0;
    uint32_t sizeOfImage = 0;
    bool hasTls = false, hasClr = false, hasExceptionDir = false, hasSecurityDir = false;
    uint32_t tlsCallbackCount = 0;
    std::vector<PeSection> sections;
    std::vector<PeImport> imports;
    // VS_FIXEDFILEINFO
    bool hasVersion = false;
    std::string fileVersion, productVersion;
    std::vector<std::pair<std::string, std::string>> versionStrings;  // CompanyName, ProductName, ...
    std::vector<std::string> findings;                                // human readable (Indonesian)
};

PeInfo auditPe(const Reader &r);
std::string peInfoToJson(const PeInfo &pe);

}  // namespace nscore
