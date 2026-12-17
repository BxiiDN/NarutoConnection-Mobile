// SPDX-License-Identifier: MIT
#include "savestate.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nsc {

uint32_t crc32(const void *data, size_t n, uint32_t crc) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    crc = ~crc;
    const uint8_t *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

void SaveState::setNum(const std::string &k, double v) {
    char b[64]; snprintf(b, sizeof b, "%.17g", v);
    setStr(k, b);
}
void SaveState::setStr(const std::string &k, const std::string &v) {
    if (k.empty() || k.find_first_of("=\n\r") != std::string::npos || v.find_first_of("\n\r") != std::string::npos || k == "crc") return;
    kv_[k] = v;
}
double SaveState::num(const std::string &k, double def) const {
    auto it = kv_.find(k);
    if (it == kv_.end()) return def;
    char *end = nullptr;
    double v = strtod(it->second.c_str(), &end);
    return end && *end == 0 ? v : def;
}
std::string SaveState::str(const std::string &k, const std::string &def) const {
    auto it = kv_.find(k);
    return it == kv_.end() ? def : it->second;
}

static bool mkdirs(const std::string &dir) {
    if (dir.empty()) return true;
    std::string cur;
    for (size_t i = 0; i <= dir.size(); ++i) {
        if (i == dir.size() || dir[i] == '/') {
            if (!cur.empty() && mkdir(cur.c_str(), 0700) != 0 && errno != EEXIST) return false;
        }
        if (i < dir.size()) cur += dir[i];
    }
    return true;
}

bool SaveState::save(const std::string &path, std::string &err) const {
    std::string body = "nsc-save 1\n";
    for (auto &kv : kv_) body += kv.first + "=" + kv.second + "\n";
    char c[32]; snprintf(c, sizeof c, "crc=%08x\n", crc32(body.data(), body.size()));
    body += c;
    size_t slash = path.rfind('/');
    if (slash != std::string::npos && !mkdirs(path.substr(0, slash))) { err = "mkdir gagal: " + std::string(strerror(errno)); return false; }
    std::string tmp = path + ".tmp";
    int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) { err = "open: " + std::string(strerror(errno)); return false; }
    bool ok = write(fd, body.data(), body.size()) == ssize_t(body.size()) && fsync(fd) == 0;
    close(fd);
    if (!ok) { unlink(tmp.c_str()); err = "tulis gagal"; return false; }
    // Keep the current file as the backup only if it is itself valid.
    SaveState probe; std::string e2;
    if (probe.load(path, e2, nullptr)) rename(path.c_str(), (path + ".bak").c_str());
    if (rename(tmp.c_str(), path.c_str()) != 0) { err = "rename: " + std::string(strerror(errno)); return false; }
    return true;
}

bool SaveState::parse(const std::string &text, std::string &err) {
    if (text.compare(0, 11, "nsc-save 1\n") != 0) { err = "header bukan nsc-save 1"; return false; }
    size_t crcAt = text.rfind("crc=");
    if (crcAt == std::string::npos || crcAt == 0 || text[crcAt - 1] != '\n' || text.back() != '\n') { err = "crc tidak ada"; return false; }
    uint32_t want = uint32_t(strtoul(text.c_str() + crcAt + 4, nullptr, 16));
    if (crc32(text.data(), crcAt) != want) { err = "crc tidak cocok (file rusak/terpotong)"; return false; }
    std::map<std::string, std::string> kv;
    size_t pos = 11;
    while (pos < crcAt) {
        size_t nl = text.find('\n', pos);
        std::string line = text.substr(pos, nl - pos);
        size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) { err = "baris tidak valid"; return false; }
        kv[line.substr(0, eq)] = line.substr(eq + 1);
        pos = nl + 1;
    }
    kv_.swap(kv);
    return true;
}

static bool readAll(const std::string &path, std::string &out) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[4096]; size_t n;
    out.clear();
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) { out.append(buf, n); if (out.size() > (1u << 20)) break; }
    fclose(f);
    return out.size() <= (1u << 20);
}

bool SaveState::load(const std::string &path, std::string &err, bool *fromBackup) {
    if (fromBackup) *fromBackup = false;
    std::string text, e1;
    if (readAll(path, text) && parse(text, e1)) return true;
    if (e1.empty()) e1 = "tidak ada";
    if (fromBackup && readAll(path + ".bak", text) && parse(text, err)) { *fromBackup = true; return true; }
    err = "save utama: " + e1;
    return false;
}

}  // namespace nsc
