// SPDX-License-Identifier: MIT
// Portable, bounds-checked file access used by every parser in nscore.
// Works on Android (fd from ParcelFileDescriptor) and on the host test runner.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace nscore {

class Reader {
public:
    virtual ~Reader() = default;
    virtual uint64_t size() const = 0;
    // Returns false on short read or out-of-range access. Never reads past size().
    virtual bool read(uint64_t off, void *dst, size_t n) const = 0;

    template <typename T> bool get(uint64_t off, T &out) const { return read(off, &out, sizeof(T)); }
    bool u8(uint64_t off, uint8_t &v) const { return get(off, v); }
    bool le16(uint64_t off, uint16_t &v) const;
    bool le32(uint64_t off, uint32_t &v) const;
    bool le64(uint64_t off, uint64_t &v) const;
    bool be16(uint64_t off, uint16_t &v) const;
    bool be32(uint64_t off, uint32_t &v) const;
    bool be64(uint64_t off, uint64_t &v) const;
    // Reads a NUL-terminated string of at most maxLen bytes.
    bool cstr(uint64_t off, std::string &out, size_t maxLen = 512) const;
};

class FdReader final : public Reader {
public:
    explicit FdReader(int fd);  // does not take ownership
    uint64_t size() const override { return size_; }
    bool read(uint64_t off, void *dst, size_t n) const override;
    bool ok() const { return ok_; }

private:
    int fd_;
    uint64_t size_ = 0;
    bool ok_ = false;
};

class MemReader final : public Reader {
public:
    MemReader(const uint8_t *data, size_t len) : data_(data), len_(len) {}
    explicit MemReader(const std::vector<uint8_t> &v) : data_(v.data()), len_(v.size()) {}
    uint64_t size() const override { return len_; }
    bool read(uint64_t off, void *dst, size_t n) const override;

private:
    const uint8_t *data_;
    size_t len_;
};

// Reader over a sub-range [base, base+len) of another reader.
class SubReader final : public Reader {
public:
    SubReader(const Reader &parent, uint64_t base, uint64_t len) : p_(parent), base_(base), len_(len) {}
    uint64_t size() const override { return len_; }
    bool read(uint64_t off, void *dst, size_t n) const override;

private:
    const Reader &p_;
    uint64_t base_, len_;
};

// Minimal JSON writer (no external dependencies, used for the JNI boundary).
class Json {
public:
    Json &beginObject();
    Json &endObject();
    Json &beginArray();
    Json &endArray();
    Json &key(const char *k);
    Json &str(const std::string &s);
    Json &num(int64_t v);
    Json &unum(uint64_t v);
    Json &dbl(double v);
    Json &boolean(bool b);
    Json &null();
    // Inserts an already-serialised JSON value.
    Json &raw(const std::string &json);
    // Convenience: key + value
    Json &kv(const char *k, const std::string &v) { return key(k).str(v); }
    Json &kv(const char *k, const char *v) { return key(k).str(v ? v : ""); }
    Json &kvi(const char *k, int64_t v) { return key(k).num(v); }
    Json &kvu(const char *k, uint64_t v) { return key(k).unum(v); }
    Json &kvb(const char *k, bool v) { return key(k).boolean(v); }
    Json &kvd(const char *k, double v) { return key(k).dbl(v); }
    const std::string &out() const { return s_; }

private:
    void sep();
    std::string s_;
    std::vector<bool> first_;  // per nesting level: true if no element yet
    bool afterKey_ = false;
};

std::string hex32(uint32_t v);
std::string hex64(uint64_t v);
double shannonEntropy(const uint8_t *data, size_t n);

}  // namespace nscore
