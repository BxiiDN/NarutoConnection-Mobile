// SPDX-License-Identifier: MIT
#include "vfs.h"

#include <algorithm>
#include <fcntl.h>
#include <unistd.h>

namespace nsc {

Vfs::~Vfs() {
    for (auto &a : arcs_)
        if (a->ownsFd && a->fd >= 0) ::close(a->fd);
}

std::string Vfs::norm(std::string p) {
    for (auto &c : p) {
        if (c == '\\') c = '/';
        else if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    }
    while (!p.empty() && p[0] == '/') p.erase(0, 1);
    return p;
}

bool Vfs::mount(int fd, bool own, const std::string &relPath, std::string &err) {
    auto a = std::make_unique<VfsArchive>();
    a->relPath = relPath; a->fd = fd; a->ownsFd = own;
    a->rd = std::make_unique<nscore::FdReader>(fd);
    if (!a->rd->ok()) { err = "tidak dapat membaca " + relPath; if (own) ::close(fd); return false; }
    a->info = nscore::openCpk(*a->rd);
    if (!a->info.valid) { err = relPath + ": " + a->info.error; if (own) ::close(fd); return false; }
    uint32_t ai = uint32_t(arcs_.size());
    for (uint32_t i = 0; i < a->info.entries.size(); ++i) index_[norm(a->info.entries[i].path())] = {ai, i};
    arcs_.push_back(std::move(a));
    return true;
}

bool Vfs::mountPath(const std::string &absPath, const std::string &relPath, std::string &err) {
    int fd = ::open(absPath.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) { err = "open gagal: " + absPath; return false; }
    return mount(fd, true, relPath, err);
}

const VfsRef *Vfs::find(const std::string &path) const {
    auto it = index_.find(norm(path));
    return it == index_.end() ? nullptr : &it->second;
}

bool Vfs::read(const VfsRef &r, std::vector<uint8_t> &out, std::string &err, uint64_t maxOut) const {
    const auto &a = *arcs_[r.archive];
    const auto &e = a.info.entries[r.entry];
    if (e.fileSize > maxOut) { err = "entri terlalu besar"; return false; }
    std::vector<uint8_t> raw(size_t(e.fileSize));
    if (!a.rd->read(e.offset, raw.data(), raw.size())) { err = "baca entri gagal"; return false; }
    cipherApply(key_, raw.data(), raw.size());
    if (e.compressed()) {
        if (!nscore::isCrilayla(raw.data(), raw.size())) { err = "entri terkompresi tanpa tanda CRILAYLA"; return false; }
        if (!nscore::crilaylaDecompress(raw, out, err, maxOut)) return false;
        if (out.size() != e.extractSize) { err = "ukuran hasil dekompresi tidak sama dengan TOC"; return false; }
    } else {
        out.swap(raw);
    }
    return true;
}

bool Vfs::read(const std::string &path, std::vector<uint8_t> &out, std::string &err) const {
    auto r = find(path);
    if (!r) { err = "tidak ada di VFS: " + path; return false; }
    return read(*r, out, err);
}

std::vector<std::string> Vfs::list(const std::string &contains) const {
    std::vector<std::string> v;
    std::string c = norm(contains);
    for (auto &kv : index_)
        if (c.empty() || kv.first.find(c) != std::string::npos) v.push_back(kv.first);
    std::sort(v.begin(), v.end());
    return v;
}

}  // namespace nsc
