// SPDX-License-Identifier: MIT
// Read-only virtual file system over the user's original CPK archives. Archives are opened in place
// (file descriptors from SAF on Android, paths on the host); nothing is copied or extracted to disk.
#pragma once
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "nscore/cpk.h"
#include "nucc_cipher.h"

namespace nsc {

struct VfsArchive {
    std::string relPath;                  // e.g. data/launch/dataRegion.cpk
    std::unique_ptr<nscore::FdReader> rd;
    int fd = -1;
    bool ownsFd = false;
    nscore::CpkInfo info;
};

struct VfsRef { uint32_t archive; uint32_t entry; };

class Vfs {
public:
    ~Vfs();
    void setKey(const NuccCipherKey &k) { key_ = k; }
    const NuccCipherKey &key() const { return key_; }
    // Mounts an archive. Takes ownership of fd if own==true. Later mounts override earlier paths.
    bool mount(int fd, bool own, const std::string &relPath, std::string &err);
    bool mountPath(const std::string &absPath, const std::string &relPath, std::string &err);
    size_t archiveCount() const { return arcs_.size(); }
    const VfsArchive &archive(size_t i) const { return *arcs_[i]; }
    size_t fileCount() const { return index_.size(); }
    const VfsRef *find(const std::string &path) const;
    const nscore::CpkEntry &entry(const VfsRef &r) const { return arcs_[r.archive]->info.entries[r.entry]; }
    // Reads, decrypts and decompresses an entry. maxOut bounds memory.
    bool read(const VfsRef &r, std::vector<uint8_t> &out, std::string &err, uint64_t maxOut = 512ull << 20) const;
    bool read(const std::string &path, std::vector<uint8_t> &out, std::string &err) const;
    // All indexed paths (lower-case, '/' separators).
    std::vector<std::string> list(const std::string &contains = "") const;
    static std::string norm(std::string p);

private:
    std::vector<std::unique_ptr<VfsArchive>> arcs_;
    std::unordered_map<std::string, VfsRef> index_;
    NuccCipherKey key_;
};

}  // namespace nsc
