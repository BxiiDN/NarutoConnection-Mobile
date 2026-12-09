// SPDX-License-Identifier: MIT
#include "io.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

namespace nscore {

bool Reader::le16(uint64_t off, uint16_t &v) const {
    uint8_t b[2];
    if (!read(off, b, 2)) return false;
    v = uint16_t(b[0] | (b[1] << 8));
    return true;
}
bool Reader::le32(uint64_t off, uint32_t &v) const {
    uint8_t b[4];
    if (!read(off, b, 4)) return false;
    v = uint32_t(b[0]) | (uint32_t(b[1]) << 8) | (uint32_t(b[2]) << 16) | (uint32_t(b[3]) << 24);
    return true;
}
bool Reader::le64(uint64_t off, uint64_t &v) const {
    uint32_t lo, hi;
    if (!le32(off, lo) || !le32(off + 4, hi)) return false;
    v = (uint64_t(hi) << 32) | lo;
    return true;
}
bool Reader::be16(uint64_t off, uint16_t &v) const {
    uint8_t b[2];
    if (!read(off, b, 2)) return false;
    v = uint16_t((b[0] << 8) | b[1]);
    return true;
}
bool Reader::be32(uint64_t off, uint32_t &v) const {
    uint8_t b[4];
    if (!read(off, b, 4)) return false;
    v = (uint32_t(b[0]) << 24) | (uint32_t(b[1]) << 16) | (uint32_t(b[2]) << 8) | uint32_t(b[3]);
    return true;
}
bool Reader::be64(uint64_t off, uint64_t &v) const {
    uint32_t hi, lo;
    if (!be32(off, hi) || !be32(off + 4, lo)) return false;
    v = (uint64_t(hi) << 32) | lo;
    return true;
}
bool Reader::cstr(uint64_t off, std::string &out, size_t maxLen) const {
    out.clear();
    if (off >= size()) return false;
    char buf[64];
    while (out.size() < maxLen) {
        size_t chunk = sizeof(buf);
        if (off + chunk > size()) chunk = size_t(size() - off);
        if (chunk == 0) return !out.empty();
        if (!read(off, buf, chunk)) return false;
        for (size_t i = 0; i < chunk; ++i) {
            if (buf[i] == 0) return true;
            out.push_back(buf[i]);
            if (out.size() >= maxLen) return true;
        }
        off += chunk;
    }
    return true;
}

FdReader::FdReader(int fd) : fd_(fd) {
    struct stat st {};
    if (fd >= 0 && fstat(fd, &st) == 0) {
        size_ = uint64_t(st.st_size);
        ok_ = true;
    }
}

bool FdReader::read(uint64_t off, void *dst, size_t n) const {
    if (!ok_ || off > size_ || n > size_ - off) return false;
    auto *p = static_cast<uint8_t *>(dst);
    size_t done = 0;
    while (done < n) {
        ssize_t r = pread(fd_, p + done, n - done, off_t(off + done));
        if (r < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (r == 0) return false;
        done += size_t(r);
    }
    return true;
}

bool MemReader::read(uint64_t off, void *dst, size_t n) const {
    if (off > len_ || n > len_ - off) return false;
    std::memcpy(dst, data_ + off, n);
    return true;
}

bool SubReader::read(uint64_t off, void *dst, size_t n) const {
    if (off > len_ || n > len_ - off) return false;
    return p_.read(base_ + off, dst, n);
}

// ---------------------------------------------------------------- JSON
void Json::sep() {
    if (afterKey_) {
        afterKey_ = false;
        return;
    }
    if (!first_.empty()) {
        if (!first_.back()) s_.push_back(',');
        first_.back() = false;
    }
}
Json &Json::beginObject() { sep(); s_.push_back('{'); first_.push_back(true); return *this; }
Json &Json::endObject() { s_.push_back('}'); first_.pop_back(); return *this; }
Json &Json::beginArray() { sep(); s_.push_back('['); first_.push_back(true); return *this; }
Json &Json::endArray() { s_.push_back(']'); first_.pop_back(); return *this; }
static void writeQuoted(std::string &s_, const std::string &v) {
    s_.push_back('"');
    for (unsigned char c : v) {
        switch (c) {
            case '"': s_ += "\\\""; break;
            case '\\': s_ += "\\\\"; break;
            case '\n': s_ += "\\n"; break;
            case '\r': s_ += "\\r"; break;
            case '\t': s_ += "\\t"; break;
            default:
                if (c < 0x20) {
                    char b[8];
                    std::snprintf(b, sizeof b, "\\u%04x", c);
                    s_ += b;
                } else {
                    s_.push_back(char(c));
                }
        }
    }
    s_.push_back('"');
}
Json &Json::key(const char *k) {
    sep();
    writeQuoted(s_, k ? k : "");
    s_.push_back(':');
    afterKey_ = true;
    return *this;
}
Json &Json::str(const std::string &v) {
    sep();
    writeQuoted(s_, v);
    return *this;
}
Json &Json::num(int64_t v) { sep(); s_ += std::to_string(v); return *this; }
Json &Json::unum(uint64_t v) { sep(); s_ += std::to_string(v); return *this; }
Json &Json::dbl(double v) {
    sep();
    if (!std::isfinite(v)) { s_ += "null"; return *this; }
    char b[48];
    std::snprintf(b, sizeof b, "%.6g", v);
    s_ += b;
    return *this;
}
Json &Json::boolean(bool b) { sep(); s_ += b ? "true" : "false"; return *this; }
Json &Json::null() { sep(); s_ += "null"; return *this; }
Json &Json::raw(const std::string &json) { sep(); s_ += json; return *this; }

std::string hex32(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%08X", v);
    return b;
}
std::string hex64(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "0x%016llX", static_cast<unsigned long long>(v));
    return b;
}

double shannonEntropy(const uint8_t *data, size_t n) {
    if (n == 0) return 0.0;
    size_t counts[256] = {0};
    for (size_t i = 0; i < n; ++i) counts[data[i]]++;
    double h = 0;
    for (size_t c : counts) {
        if (!c) continue;
        double p = double(c) / double(n);
        h -= p * std::log2(p);
    }
    return h;
}

}  // namespace nscore
