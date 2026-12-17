// SPDX-License-Identifier: MIT
// Generic asset manager for the engine's open formats (OBJ meshes, TGA images, WAV audio) from a local folder
// the user controls. Resolution order: mod overlay replacement (launcher's vfs_overlay.json) -> <root>/<path>.
// Raw file bytes go through the byte-budgeted LRU AssetCache; decoded objects are shared while referenced
// (weak cache, no duplicate decode). Requests can run on the JobPool; results are polled from the game thread.
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "open_formats.h"
#include "vfs_overlay.h"
#include "../runtime/jobs.h"

namespace nsc {

enum class AssetKind : uint8_t { Mesh, Image, Audio };

struct AssetStats { uint64_t loads = 0, failures = 0, decodeShared = 0, overlayHits = 0; };

class AssetManager {
public:
    AssetManager(std::string root, AssetCache *cache, JobPool *pool = nullptr, int audioRate = 48000);
    void setOverlay(std::shared_ptr<const VfsOverlay> o) { std::lock_guard<std::mutex> l(m_); overlay_ = std::move(o); }

    // Relative path -> file on disk. Absolute paths, "..", and empty names are rejected.
    bool resolve(const std::string &rel, std::string &abs, std::string &err) const;
    bool readFile(const std::string &rel, Blob &out, std::string &err);
    std::shared_ptr<const MeshData> mesh(const std::string &rel, std::string &err);
    std::shared_ptr<const ImageData> image(const std::string &rel, std::string &err);
    std::shared_ptr<const AudioData> audio(const std::string &rel, std::string &err);   // resampled to audioRate

    // Asynchronous load on the pool (synchronous without one). poll() hands finished results to their callbacks
    // on the calling thread; returns the number delivered.
    void request(AssetKind kind, const std::string &rel, std::function<void(bool ok, const std::string &err)> done);
    size_t poll();
    size_t pending() const { return pending_.load(); }

    // Files under root with the given extensions (lowercase, with dot), relative paths sorted.
    std::vector<std::string> list(const std::vector<std::string> &exts) const;
    AssetStats stats() const { std::lock_guard<std::mutex> l(m_); return st_; }
    const std::string &root() const { return root_; }

private:
    template <class T, class F> std::shared_ptr<const T> decoded(const std::string &key, std::string &err, F decode);
    std::string root_;
    AssetCache *cache_;
    JobPool *pool_;
    int audioRate_;
    mutable std::mutex m_;
    std::shared_ptr<const VfsOverlay> overlay_;
    std::map<std::string, std::weak_ptr<const void>> live_;
    struct Done { std::function<void(bool, const std::string &)> cb; bool ok; std::string err; };
    std::vector<Done> done_;
    std::atomic<size_t> pending_{0};
    mutable AssetStats st_;
};

}  // namespace nsc
