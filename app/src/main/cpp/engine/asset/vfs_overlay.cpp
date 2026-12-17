// SPDX-License-Identifier: MIT
#include "vfs_overlay.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace nsc {

namespace {
// Minimal JSON reader for the overlay structure (objects, strings with escapes, numbers, literals, arrays).
struct Reader {
    const std::string &s; size_t i = 0; std::string err;
    explicit Reader(const std::string &t) : s(t) {}
    void ws() { while (i < s.size() && isspace(uint8_t(s[i]))) ++i; }
    bool eat(char c) { ws(); if (i < s.size() && s[i] == c) { ++i; return true; } return false; }
    bool str(std::string &out) {
        ws(); if (i >= s.size() || s[i] != '"') { err = "string diharapkan"; return false; }
        ++i; out.clear();
        while (i < s.size() && s[i] != '"') {
            char c = s[i++];
            if (c == '\\') {
                if (i >= s.size()) break;
                char e = s[i++];
                switch (e) {
                    case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break; case 'f': out += '\f'; break;
                    case 'u': {
                        if (i + 4 > s.size()) { err = "escape \\u terpotong"; return false; }
                        unsigned cp = unsigned(strtoul(s.substr(i, 4).c_str(), nullptr, 16)); i += 4;
                        if (cp < 0x80) out += char(cp);
                        else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 63)); }
                        else { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 63)); out += char(0x80 | (cp & 63)); }
                        break;
                    }
                    default: out += e;
                }
            } else out += c;
        }
        if (i >= s.size()) { err = "string tidak ditutup"; return false; }
        ++i; return true;
    }
    bool skip() {   // any value
        ws(); if (i >= s.size()) { err = "nilai diharapkan"; return false; }
        char c = s[i];
        if (c == '"') { std::string t; return str(t); }
        if (c == '{' || c == '[') {
            char close = c == '{' ? '}' : ']'; ++i;
            if (eat(close)) return true;
            do {
                if (c == '{') { std::string k; if (!str(k) || !eat(':')) { if (err.empty()) err = "':' diharapkan"; return false; } }
                if (!skip()) return false;
            } while (eat(','));
            if (!eat(close)) { err = "penutup diharapkan"; return false; }
            return true;
        }
        size_t st = i;
        while (i < s.size() && (isalnum(uint8_t(s[i])) || s[i] == '-' || s[i] == '+' || s[i] == '.')) ++i;
        if (st == i) { err = "nilai tidak valid"; return false; }
        return true;
    }
    bool number(double &v) { ws(); size_t st = i; if (!skip()) return false; v = strtod(s.substr(st, i - st).c_str(), nullptr); return true; }
};
}  // namespace

std::string VfsOverlay::normalise(const std::string &p) {
    std::string o;
    for (char c : p) o += c == '\\' ? '/' : char(tolower(uint8_t(c)));
    while (!o.empty() && o[0] == '/') o.erase(0, 1);
    return o;
}

bool VfsOverlay::parse(const std::string &json, std::string &err) {
    Reader r(json);
    std::map<std::string, OverlayEntry> m;
    std::string format; double version = 0;
    if (!r.eat('{')) { err = "objek JSON diharapkan"; return false; }
    if (!r.eat('}')) {
        do {
            std::string key;
            if (!r.str(key) || !r.eat(':')) { err = r.err.empty() ? "':' diharapkan" : r.err; return false; }
            if (key == "format") { if (!r.str(format)) { err = r.err; return false; } }
            else if (key == "version") { if (!r.number(version)) { err = r.err; return false; } }
            else if (key == "entries") {
                if (!r.eat('{')) { err = "entries harus objek"; return false; }
                if (!r.eat('}')) {
                    do {
                        std::string path; OverlayEntry e;
                        if (!r.str(path) || !r.eat(':') || !r.eat('{')) { err = "entri tidak valid"; return false; }
                        if (!r.eat('}')) {
                            do {
                                std::string f;
                                if (!r.str(f) || !r.eat(':')) { err = "field entri tidak valid"; return false; }
                                if (f == "file") { if (!r.str(e.file)) { err = r.err; return false; } }
                                else if (f == "mod") { if (!r.str(e.mod)) { err = r.err; return false; } }
                                else if (f == "size") { double v; if (!r.number(v)) { err = r.err; return false; } e.size = (long long)v; }
                                else if (!r.skip()) { err = r.err; return false; }
                            } while (r.eat(','));
                            if (!r.eat('}')) { err = "entri tidak ditutup"; return false; }
                        }
                        if (!e.file.empty()) m[normalise(path)] = e;
                    } while (r.eat(','));
                    if (!r.eat('}')) { err = "entries tidak ditutup"; return false; }
                }
            } else if (!r.skip()) { err = r.err; return false; }
        } while (r.eat(','));
        if (!r.eat('}')) { err = "objek tidak ditutup"; return false; }
    }
    if (format != "nsc-vfs-overlay" || version != 1) { err = "format overlay tidak dikenal"; return false; }
    map_.swap(m);
    return true;
}

bool VfsOverlay::loadFile(const std::string &path, std::string &err) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) { map_.clear(); err = "tidak ada overlay"; return false; }
    std::string t; char b[4096]; size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) { t.append(b, n); if (t.size() > (64u << 20)) break; }
    fclose(f);
    return parse(t, err);
}

const OverlayEntry *VfsOverlay::find(const std::string &p) const {
    auto it = map_.find(normalise(p));
    return it == map_.end() ? nullptr : &it->second;
}

}  // namespace nsc
