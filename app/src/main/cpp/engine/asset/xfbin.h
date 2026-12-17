// SPDX-License-Identifier: MIT
// NUCC / XFBIN container (CyberConnect2). Layout determined from the user's own files and public
// community documentation of the format; big-endian throughout.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nsc {

struct XfbinChunk {
    uint32_t typeIndex = 0, pathIndex = 0, nameIndex = 0;  // into Xfbin string tables
    uint16_t version = 0;
    uint64_t dataOffset = 0;  // into the file buffer
    uint32_t dataSize = 0;
    uint32_t page = 0;        // page ordinal
    uint32_t mapIndex = 0;    // global chunk-map index
    uint32_t pageBase = 0;    // offset into Xfbin::mapIndices of this chunk's page (for page-relative ids)
};

struct Xfbin {
    uint32_t version = 0;
    std::vector<std::string> types, paths, names;
    struct Map { uint32_t type, path, name; };
    std::vector<Map> maps;
    std::vector<uint32_t> mapIndices;
    std::vector<std::pair<uint32_t, uint32_t>> extraIndices;
    std::vector<XfbinChunk> chunks;  // excluding nuccChunkNull/Page/Index
    const std::string &typeName(const XfbinChunk &c) const { return types[c.typeIndex]; }
    const std::string &name(const XfbinChunk &c) const { return names[c.nameIndex]; }
    const std::string &path(const XfbinChunk &c) const { return paths[c.pathIndex]; }
    std::vector<const XfbinChunk *> ofType(const std::string &t) const;
    // Resolves a page-relative id stored inside chunk data (e.g. clump bone/model ids) to a chunk-map entry.
    const Map *resolve(const XfbinChunk &from, uint32_t id) const {
        uint32_t g = from.pageBase + id;
        return g < mapIndices.size() && mapIndices[g] < maps.size() ? &maps[mapIndices[g]] : nullptr;
    }
    // Finds the chunk whose map entry is m (first match in the same page as `from`, else anywhere).
    const XfbinChunk *chunkFor(const Map *m, const XfbinChunk &from) const;
};

bool parseXfbin(const std::vector<uint8_t> &buf, Xfbin &out, std::string &err);

inline uint32_t be32(const uint8_t *p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
inline uint16_t be16(const uint8_t *p) { return uint16_t(p[0] << 8 | p[1]); }
inline float bef(const uint8_t *p) { uint32_t u = be32(p); float f; __builtin_memcpy(&f, &u, 4); return f; }

}  // namespace nsc
