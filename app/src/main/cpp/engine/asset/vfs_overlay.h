// SPDX-License-Identifier: MIT
// Mod overlay table written by the launcher (ModManager.rebuildOverlay -> prepared/vfs_overlay.json):
// {"format":"nsc-vfs-overlay","version":1,"entries":{"<game path>":{"file":"<absolute path>","mod":"<id>","size":N},...}}
// Lookups are case-insensitive with '/' separators. The original files are never modified.
#pragma once
#include <map>
#include <string>

namespace nsc {

struct OverlayEntry { std::string file, mod; long long size = -1; };

class VfsOverlay {
public:
    bool loadFile(const std::string &path, std::string &err);
    bool parse(const std::string &json, std::string &err);
    // Replacement file for a game path, or null.
    const OverlayEntry *find(const std::string &gamePath) const;
    size_t size() const { return map_.size(); }
    static std::string normalise(const std::string &p);

private:
    std::map<std::string, OverlayEntry> map_;
};

}  // namespace nsc
