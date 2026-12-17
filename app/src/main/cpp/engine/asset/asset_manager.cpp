// SPDX-License-Identifier: MIT
#include "asset_manager.h"

#include <algorithm>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>

namespace nsc {

AssetManager::AssetManager(std::string root, AssetCache *cache, JobPool *pool, int audioRate)
    : root_(std::move(root)), cache_(cache), pool_(pool), audioRate_(audioRate) {
    while (root_.size() > 1 && root_.back() == '/') root_.pop_back();
}

bool AssetManager::resolve(const std::string &rel, std::string &abs, std::string &err) const {
    if (rel.empty() || rel[0] == '/' || rel.find('\\') != std::string::npos) { err = "path relatif diharapkan: " + rel; return false; }
    size_t s = 0;
    while (s <= rel.size()) {
        size_t e = rel.find('/', s);
        std::string part = rel.substr(s, e == std::string::npos ? std::string::npos : e - s);
        if (part.empty() || part == "." || part == "..") { err = "komponen path tidak valid: " + rel; return false; }
        if (e == std::string::npos) break;
        s = e + 1;
    }
    {
        std::lock_guard<std::mutex> l(m_);
        if (overlay_) if (const OverlayEntry *o = overlay_->find(rel)) { abs = o->file; st_.overlayHits++; return true; }
    }
    abs = root_ + "/" + rel;
    return true;
}

bool AssetManager::readFile(const std::string &rel, Blob &out, std::string &err) {
    std::string abs;
    if (!resolve(rel, abs, err)) return false;
    if (cache_ && (out = cache_->get(abs))) return true;
    FILE *f = fopen(abs.c_str(), "rb");
    if (!f) { err = "tidak bisa membuka " + rel; return false; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 0 || n > (512L << 20)) { fclose(f); err = "ukuran file tidak didukung: " + rel; return false; }
    auto v = std::make_shared<std::vector<uint8_t>>(size_t(n));
    bool ok = n == 0 || fread(v->data(), 1, size_t(n), f) == size_t(n);
    fclose(f);
    if (!ok) { err = "baca gagal: " + rel; return false; }
    out = v;
    if (cache_) cache_->put(abs, out);
    return true;
}

template <class T, class F>
std::shared_ptr<const T> AssetManager::decoded(const std::string &key, std::string &err, F decode) {
    {
        std::lock_guard<std::mutex> l(m_);
        auto it = live_.find(key);
        if (it != live_.end())
            if (auto sp = it->second.lock()) { st_.decodeShared++; return std::static_pointer_cast<const T>(sp); }
    }
    auto obj = std::make_shared<T>();
    bool ok = decode(*obj);
    std::lock_guard<std::mutex> l(m_);
    if (!ok) { st_.failures++; return nullptr; }
    st_.loads++;
    live_[key] = std::static_pointer_cast<const void>(std::shared_ptr<const T>(obj));
    (void)err;
    return obj;
}

std::shared_ptr<const MeshData> AssetManager::mesh(const std::string &rel, std::string &err) {
    return decoded<MeshData>("mesh:" + rel, err, [&](MeshData &m) {
        Blob b;
        if (!readFile(rel, b, err)) return false;
        std::string text(b->begin(), b->end());
        return parseObj(text, m, err);
    });
}
std::shared_ptr<const ImageData> AssetManager::image(const std::string &rel, std::string &err) {
    return decoded<ImageData>("image:" + rel, err, [&](ImageData &im) {
        Blob b;
        return readFile(rel, b, err) && parseTga(b->data(), b->size(), im, err);
    });
}
std::shared_ptr<const AudioData> AssetManager::audio(const std::string &rel, std::string &err) {
    return decoded<AudioData>("audio:" + rel, err, [&](AudioData &a) {
        Blob b; AudioData raw;
        if (!readFile(rel, b, err) || !parseWav(b->data(), b->size(), raw, err)) return false;
        resampleStereo(raw, audioRate_, a);
        return true;
    });
}

void AssetManager::request(AssetKind kind, const std::string &rel, std::function<void(bool, const std::string &)> cb) {
    ++pending_;
    auto job = [this, kind, rel, cb]() {
        std::string err;
        bool ok = kind == AssetKind::Mesh ? mesh(rel, err) != nullptr : kind == AssetKind::Image ? image(rel, err) != nullptr
                                                                                                 : audio(rel, err) != nullptr;
        std::lock_guard<std::mutex> l(m_);
        done_.push_back({cb, ok, err});
        --pending_;
    };
    if (pool_) pool_->submit(job); else job();
}

size_t AssetManager::poll() {
    std::vector<Done> d;
    { std::lock_guard<std::mutex> l(m_); d.swap(done_); }
    for (auto &x : d) if (x.cb) x.cb(x.ok, x.err);
    return d.size();
}

std::vector<std::string> AssetManager::list(const std::vector<std::string> &exts) const {
    std::vector<std::string> out;
    std::vector<std::string> stack{""};
    while (!stack.empty() && out.size() < 10000) {
        std::string rel = stack.back(); stack.pop_back();
        DIR *dir = opendir((root_ + "/" + rel).c_str());
        if (!dir) continue;
        while (dirent *e = readdir(dir)) {
            std::string name = e->d_name;
            if (name == "." || name == ".." || name[0] == '.') continue;
            std::string r = rel.empty() ? name : rel + "/" + name;
            struct stat st;
            if (stat((root_ + "/" + r).c_str(), &st) != 0) continue;
            if (S_ISDIR(st.st_mode)) { stack.push_back(r); continue; }
            std::string low = name;
            std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return char(tolower(c)); });
            for (auto &x : exts) if (low.size() > x.size() && low.compare(low.size() - x.size(), x.size(), x) == 0) { out.push_back(r); break; }
        }
        closedir(dir);
    }
    std::sort(out.begin(), out.end());
    return out;
}

}  // namespace nsc
