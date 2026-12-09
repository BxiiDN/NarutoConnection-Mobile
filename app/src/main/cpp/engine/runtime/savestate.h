// SPDX-License-Identifier: MIT
// Engine save state: flat key -> value text file ("nsc-save 1", one "key=value" per line, final "crc=<hex>"
// over everything before it). Written atomically (tmp + fsync + rename) with the previous good file kept as
// <path>.bak; a damaged or truncated file is rejected and the backup is used instead.
#pragma once
#include <cstdint>
#include <map>
#include <string>

namespace nsc {

class SaveState {
public:
    void setNum(const std::string &k, double v);
    void setStr(const std::string &k, const std::string &v);   // newlines / '=' in keys are rejected
    double num(const std::string &k, double def) const;
    std::string str(const std::string &k, const std::string &def = {}) const;
    bool has(const std::string &k) const { return kv_.count(k) != 0; }
    size_t size() const { return kv_.size(); }
    void clear() { kv_.clear(); }

    bool save(const std::string &path, std::string &err) const;
    // fromBackup: set when the main file was bad and <path>.bak was loaded.
    bool load(const std::string &path, std::string &err, bool *fromBackup = nullptr);

private:
    bool parse(const std::string &text, std::string &err);
    std::map<std::string, std::string> kv_;
};

uint32_t crc32(const void *data, size_t n, uint32_t crc = 0);

}  // namespace nsc
