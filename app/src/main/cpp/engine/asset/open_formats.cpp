// SPDX-License-Identifier: MIT
#include "open_formats.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <tuple>

namespace nsc {

// ---------------------------------------------------------------------------------- OBJ
bool parseObj(const std::string &text, MeshData &out, std::string &err) {
    out = MeshData{};
    std::vector<float> P, T, N;
    std::map<std::tuple<int, int, int>, uint32_t> remap;
    bool anyNormal = false;
    size_t lineNo = 0, pos = 0;
    auto fail = [&](const std::string &w) { err = "OBJ baris " + std::to_string(lineNo) + ": " + w; return false; };
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = nl == std::string::npos ? text.size() : nl + 1;
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t h = line.find('#');
        if (h != std::string::npos) line.resize(h);
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag)) continue;
        if (tag == "v" || tag == "vn") {
            float a, b, c;
            if (!(ss >> a >> b >> c) || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) return fail("vektor tidak valid");
            auto &dst = tag == "v" ? P : N;
            dst.insert(dst.end(), {a, b, c});
        } else if (tag == "vt") {
            float a, b = 0;
            if (!(ss >> a)) return fail("vt tidak valid");
            ss >> b;
            T.insert(T.end(), {a, b});
        } else if (tag == "f") {
            std::vector<uint32_t> poly;
            std::string tok;
            while (ss >> tok) {
                int ix[3] = {0, 0, 0};
                size_t s0 = 0;
                for (int k = 0; k < 3 && s0 <= tok.size(); ++k) {
                    size_t sl = tok.find('/', s0);
                    std::string part = tok.substr(s0, sl == std::string::npos ? std::string::npos : sl - s0);
                    if (!part.empty()) ix[k] = atoi(part.c_str());
                    if (sl == std::string::npos) break;
                    s0 = sl + 1;
                }
                // Negative indices count from the end; 0 = absent (for vt/vn).
                int np = int(P.size() / 3), nt = int(T.size() / 2), nn = int(N.size() / 3);
                int v = ix[0] < 0 ? np + ix[0] : ix[0] - 1;
                int t = ix[1] < 0 ? nt + ix[1] : ix[1] - 1;
                int n = ix[2] < 0 ? nn + ix[2] : ix[2] - 1;
                if (ix[0] == 0 || v < 0 || v >= np) return fail("indeks posisi di luar rentang");
                if (ix[1] != 0 && (t < 0 || t >= nt)) return fail("indeks vt di luar rentang");
                if (ix[2] != 0 && (n < 0 || n >= nn)) return fail("indeks vn di luar rentang");
                if (ix[1] == 0) t = -1;
                if (ix[2] == 0) n = -1; else anyNormal = true;
                auto key = std::make_tuple(v, t, n);
                auto it = remap.find(key);
                uint32_t id;
                if (it != remap.end()) id = it->second;
                else {
                    id = uint32_t(out.pos.size() / 3);
                    out.pos.insert(out.pos.end(), {P[size_t(v) * 3], P[size_t(v) * 3 + 1], P[size_t(v) * 3 + 2]});
                    if (t >= 0) out.uv.insert(out.uv.end(), {T[size_t(t) * 2], 1.0f - T[size_t(t) * 2 + 1]});   // OBJ v up -> image v down
                    else out.uv.insert(out.uv.end(), {0, 0});
                    if (n >= 0) out.normal.insert(out.normal.end(), {N[size_t(n) * 3], N[size_t(n) * 3 + 1], N[size_t(n) * 3 + 2]});
                    else out.normal.insert(out.normal.end(), {0, 0, 0});
                    remap.emplace(key, id);
                }
                poly.push_back(id);
            }
            if (poly.size() < 3) return fail("face kurang dari 3 titik");
            for (size_t k = 1; k + 1 < poly.size(); ++k) out.idx.insert(out.idx.end(), {poly[0], poly[k], poly[k + 1]});   // fan
        }
        // o, g, s, usemtl, mtllib: ignored.
    }
    if (out.idx.empty()) { err = "OBJ tanpa face"; return false; }
    // Vertices without a normal (none in the file, or a face without vn): area-weighted face normals.
    (void)anyNormal;
    std::vector<float> acc(out.pos.size(), 0.0f);
    bool needed = false;
    for (size_t v = 0; v < out.vertexCount(); ++v)
        if (out.normal[v * 3] == 0 && out.normal[v * 3 + 1] == 0 && out.normal[v * 3 + 2] == 0) { needed = true; break; }
    if (needed) {
        for (size_t f = 0; f + 2 < out.idx.size(); f += 3) {
            const float *a = &out.pos[out.idx[f] * 3], *b = &out.pos[out.idx[f + 1] * 3], *c = &out.pos[out.idx[f + 2] * 3];
            float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            for (int k = 0; k < 3; ++k) for (int j = 0; j < 3; ++j) acc[out.idx[f + size_t(k)] * 3 + size_t(j)] += n[j];
        }
        for (size_t v = 0; v < out.vertexCount(); ++v) {
            float *n = &out.normal[v * 3];
            if (n[0] != 0 || n[1] != 0 || n[2] != 0) continue;
            float *a = &acc[v * 3], l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
            if (l > 0) for (int k = 0; k < 3; ++k) n[k] = a[k] / l; else n[1] = 1;
        }
    }
    for (int k = 0; k < 3; ++k) { out.bmin[k] = 1e30f; out.bmax[k] = -1e30f; }
    for (size_t v = 0; v < out.vertexCount(); ++v)
        for (int k = 0; k < 3; ++k) { out.bmin[k] = std::min(out.bmin[k], out.pos[v * 3 + size_t(k)]); out.bmax[k] = std::max(out.bmax[k], out.pos[v * 3 + size_t(k)]); }
    return true;
}

// ---------------------------------------------------------------------------------- WAV
static uint32_t le32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
static uint16_t le16(const uint8_t *p) { return uint16_t(p[0] | p[1] << 8); }

bool parseWav(const uint8_t *d, size_t n, AudioData &out, std::string &err) {
    out = AudioData{};
    if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) { err = "bukan RIFF/WAVE"; return false; }
    uint16_t fmt = 0, ch = 0, bits = 0; uint32_t rate = 0;
    const uint8_t *data = nullptr; size_t dataLen = 0;
    size_t p = 12;
    while (p + 8 <= n) {
        uint32_t len = le32(d + p + 4);
        const uint8_t *body = d + p + 8;
        size_t avail = n - p - 8;
        if (!memcmp(d + p, "fmt ", 4)) {
            if (len < 16 || len > avail) { err = "chunk fmt rusak"; return false; }
            fmt = le16(body); ch = le16(body + 2); rate = le32(body + 4); bits = le16(body + 14);
            if (fmt == 0xFFFE && len >= 26) fmt = le16(body + 24);   // WAVE_FORMAT_EXTENSIBLE: subformat GUID starts with the tag
        } else if (!memcmp(d + p, "data", 4)) {
            data = body; dataLen = std::min<size_t>(len, avail);   // tolerate a data length past EOF (streamed writers)
            break;
        }
        p += 8 + size_t(len) + (len & 1);
    }
    if (!fmt || !data) { err = "chunk fmt/data tidak ada"; return false; }
    if (ch < 1 || ch > 2) { err = "hanya mono/stereo"; return false; }
    if (rate < 8000 || rate > 192000) { err = "sample rate tidak wajar"; return false; }
    bool pcm = fmt == 1, flt = fmt == 3;
    if (!(pcm && (bits == 16 || bits == 24 || bits == 32)) && !(flt && bits == 32)) { err = "format WAV tidak didukung (tag " + std::to_string(fmt) + ", " + std::to_string(bits) + " bit)"; return false; }
    size_t bps = bits / 8, frames = dataLen / (bps * ch);
    out.sampleRate = int(rate);
    out.stereo.resize(frames * 2);
    for (size_t f = 0; f < frames; ++f) {
        float s[2] = {0, 0};
        for (int c = 0; c < ch; ++c) {
            const uint8_t *q = data + (f * ch + size_t(c)) * bps;
            float v;
            if (flt) { uint32_t u = le32(q); memcpy(&v, &u, 4); if (!std::isfinite(v)) v = 0; }
            else if (bits == 16) v = float(int16_t(le16(q))) / 32768.0f;
            else if (bits == 24) v = float(int32_t(uint32_t(q[0]) << 8 | uint32_t(q[1]) << 16 | uint32_t(q[2]) << 24) >> 8) / 8388608.0f;
            else v = float(double(int32_t(le32(q))) / 2147483648.0);
            s[c] = std::clamp(v, -1.0f, 1.0f);
        }
        if (ch == 1) s[1] = s[0];
        out.stereo[f * 2] = s[0]; out.stereo[f * 2 + 1] = s[1];
    }
    return true;
}

void resampleStereo(const AudioData &in, int rate, AudioData &out) {
    if (in.sampleRate == rate || in.stereo.empty()) { out = in; out.sampleRate = rate; return; }
    size_t inFrames = in.stereo.size() / 2;
    size_t outFrames = size_t(double(inFrames) * rate / in.sampleRate);
    AudioData r; r.sampleRate = rate; r.stereo.resize(outFrames * 2);
    double step = double(in.sampleRate) / rate;
    for (size_t i = 0; i < outFrames; ++i) {
        double x = i * step;
        size_t a = size_t(x), b = std::min(a + 1, inFrames - 1);
        float u = float(x - double(a));
        for (int c = 0; c < 2; ++c) r.stereo[i * 2 + size_t(c)] = in.stereo[a * 2 + size_t(c)] * (1 - u) + in.stereo[b * 2 + size_t(c)] * u;
    }
    out = std::move(r);
}

// ---------------------------------------------------------------------------------- TGA
bool parseTga(const uint8_t *d, size_t n, ImageData &out, std::string &err) {
    out = ImageData{};
    if (n < 18) { err = "TGA terlalu pendek"; return false; }
    uint8_t idLen = d[0], cmapType = d[1], type = d[2], bpp = d[16], desc = d[17];
    uint32_t w = le16(d + 12), h = le16(d + 14);
    if (cmapType != 0 || (type != 2 && type != 10)) { err = "hanya TGA truecolour (tipe 2/10) tanpa palet"; return false; }
    if (bpp != 24 && bpp != 32) { err = "hanya 24/32 bit"; return false; }
    if (!w || !h || w > 16384 || h > 16384) { err = "dimensi tidak wajar"; return false; }
    size_t px = size_t(w) * h, bytesPer = bpp / 8, p = 18 + idLen;
    std::vector<uint8_t> bgra(px * 4);
    auto put = [&](size_t i, const uint8_t *s) { bgra[i * 4] = s[0]; bgra[i * 4 + 1] = s[1]; bgra[i * 4 + 2] = s[2]; bgra[i * 4 + 3] = bytesPer == 4 ? s[3] : 255; };
    if (type == 2) {
        if (p + px * bytesPer > n) { err = "data TGA terpotong"; return false; }
        for (size_t i = 0; i < px; ++i) put(i, d + p + i * bytesPer);
    } else {
        size_t i = 0;
        while (i < px) {
            if (p >= n) { err = "RLE TGA terpotong"; return false; }
            uint8_t hdr = d[p++];
            size_t cnt = size_t(hdr & 0x7F) + 1;
            if (i + cnt > px) { err = "RLE TGA melewati gambar"; return false; }
            if (hdr & 0x80) {
                if (p + bytesPer > n) { err = "RLE TGA terpotong"; return false; }
                for (size_t k = 0; k < cnt; ++k) put(i + k, d + p);
                p += bytesPer;
            } else {
                if (p + cnt * bytesPer > n) { err = "RLE TGA terpotong"; return false; }
                for (size_t k = 0; k < cnt; ++k) put(i + k, d + p + k * bytesPer);
                p += cnt * bytesPer;
            }
            i += cnt;
        }
    }
    out.width = w; out.height = h; out.rgba.resize(px * 4);
    bool topDown = desc & 0x20;
    for (uint32_t y = 0; y < h; ++y) {
        uint32_t sy = topDown ? y : h - 1 - y;
        for (uint32_t x = 0; x < w; ++x) {
            const uint8_t *s = &bgra[(size_t(sy) * w + x) * 4];
            uint8_t *o = &out.rgba[(size_t(y) * w + x) * 4];
            o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; o[3] = s[3];
        }
    }
    return true;
}

}  // namespace nsc
