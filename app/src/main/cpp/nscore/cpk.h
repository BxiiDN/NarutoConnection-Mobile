// SPDX-License-Identifier: MIT
// CRI Middleware container formats used by STORM CONNECTIONS PC data (data_win32/*.cpk):
//   - @UTF tables (big-endian column store, optionally XOR-masked)
//   - CPK archives (TOC / ITOC)
//   - CRILAYLA compression
// Implemented from public format documentation; no CRI SDK code is used.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "io.h"

namespace nscore {

struct UtfValue {
    enum Kind { None, U, I, F, Str, Data } kind = None;
    uint64_t u = 0;
    int64_t i = 0;
    double f = 0;
    std::string s;
    uint64_t dataOff = 0, dataSize = 0;  // relative to the table buffer
    uint64_t asU64() const { return kind == U ? u : kind == I ? uint64_t(i) : kind == F ? uint64_t(f) : 0; }
};

struct UtfTable {
    std::string name;
    std::vector<std::string> columns;
    std::vector<std::vector<UtfValue>> rows;
    std::vector<uint8_t> buffer;  // decrypted bytes of the table (for Data columns)
    bool wasMasked = false;
    int col(const std::string &n) const;
    const UtfValue *get(size_t row, const std::string &n) const;
};

// Parses a @UTF table stored in buf (masked tables are unmasked in place).
bool parseUtf(std::vector<uint8_t> buf, UtfTable &out, std::string &err);
// Reads a CPK chunk ("CPK ", "TOC ", "ITOC", "ETOC", "GTOC") at off and parses its table.
bool readChunkUtf(const Reader &r, uint64_t off, const char magic[4], UtfTable &out, std::string &err);

struct CpkEntry {
    std::string dir, name;
    uint32_t id = 0;
    uint64_t offset = 0;      // absolute in file
    uint64_t fileSize = 0;    // stored size
    uint64_t extractSize = 0; // size after decompression
    bool compressed() const { return extractSize != 0 && extractSize != fileSize; }
    std::string path() const { return dir.empty() ? name : dir + "/" + name; }
};

struct CpkInfo {
    bool valid = false;
    std::string error;
    bool headerMasked = false, tocMasked = false;
    uint64_t tocOffset = 0, contentOffset = 0, itocOffset = 0, etocOffset = 0, gtocOffset = 0;
    uint32_t files = 0, align = 0, version = 0, revision = 0;
    std::string tool;  // "Tvers"
    std::vector<CpkEntry> entries;
    uint32_t outOfRange = 0;
};

CpkInfo openCpk(const Reader &r);

// CRILAYLA ------------------------------------------------------------------
bool isCrilayla(const uint8_t *p, size_t n);
// Full decompression. Output = 0x100-byte stored header + uncompressed body.
bool crilaylaDecompress(const std::vector<uint8_t> &in, std::vector<uint8_t> &out, std::string &err,
                        uint64_t maxOut = 512ull << 20);
// Returns the first min(0x100,..) bytes of the decompressed file without decompressing
// (CRILAYLA stores the first 0x100 bytes raw at the end of the stream).
bool crilaylaPeekHeader(const Reader &entry, std::vector<uint8_t> &header);

// XFBIN (CyberConnect2 NUCC container) ---------------------------------------
struct XfbinInfo {
    bool magicOk = false;
    uint32_t version = 0;
    bool tableParsed = false;
    std::vector<std::string> chunkTypes;
    std::vector<std::string> filePaths;  // bounded
    std::string note;
};
XfbinInfo inspectXfbin(const Reader &r);

// JSON helpers for the JNI layer
std::string cpkSummaryJson(const CpkInfo &c, size_t maxEntries);

}  // namespace nscore
