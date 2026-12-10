// SPDX-License-Identifier: MIT
// On-device viewer for the user's own STORM CONNECTIONS files: mounts the CPK archives in place (SAF file
// descriptors), reads one XFBIN (decrypt -> CRILAYLA -> NUCC), builds the bind-pose model and uploads it.
// Nothing is copied to storage; nothing from the game is in the APK.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "engine/asset/vfs.h"
#include "engine/render/renderer.h"

namespace nsc {

struct GameLibrary {
    std::shared_ptr<Vfs> vfs;
    std::vector<std::string> lists[2];   // 0 = character bodies (data/spc/*bod1.xfbin), 1 = stages (data/stage/*.xfbin)
    std::string json;                    // mount summary
};

// Mounts exe + archives (fds are dup'ed; the caller keeps ownership of its own) and builds the file lists.
std::shared_ptr<GameLibrary> mountGameLibrary(int exeFd, const std::vector<int> &cpkFds, const std::vector<std::string> &relPaths);

class GameViewer {
public:
    bool load(Renderer &r, const Vfs &vfs, const std::string &path, std::string &err);
    void unload(Renderer &r);
    bool loaded() const { return !draws_.empty(); }
    // Adds the model (one draw per texture group). fallback: texture for parts without a verified binding.
    void addItems(std::vector<DrawItem> &items, const GpuTexture *fallback, const Material *mat) const;
    const float *center() const { return center_; }
    float radius() const { return radius_; }
    const std::string &path() const { return path_; }
    std::string json() const { return json_; }

private:
    struct Draw { GpuMesh mesh; int tex = -1; };
    std::vector<Draw> draws_;
    std::vector<GpuTexture> texs_;
    std::vector<bool> texOk_;
    float center_[3] = {0, 0, 0}, radius_ = 1;
    std::string path_, json_ = "{}";
};

}  // namespace nsc
