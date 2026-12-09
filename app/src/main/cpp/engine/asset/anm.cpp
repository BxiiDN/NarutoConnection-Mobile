// SPDX-License-Identifier: MIT
#include "anm.h"

#include <cmath>
#include <unordered_map>

#include "../anim/animation.h"
#include "skeleton.h"

namespace nsc {

static int16_t s16(const uint8_t *p) { return int16_t(be16(p)); }

bool parseAnm(const Xfbin &x, const std::vector<uint8_t> &file, const XfbinChunk &c, AnmClip &a, std::string &err) {
    const uint8_t *p = file.data() + c.dataOffset;
    const uint32_t n = c.dataSize;
    if (n < 20) { err = "anm terlalu kecil"; return false; }
    a = AnmClip{};
    a.name = x.name(c);
    a.ticksPerFrame = be32(p + 4) ? be32(p + 4) : 100;
    a.frames = float(be32(p)) / float(a.ticksPerFrame);
    a.loop = be16(p + 10) != 0;
    uint16_t entries = be16(p + 8), clumps = be16(p + 12);
    uint32_t o = 20;
    for (uint16_t k = 0; k < clumps; ++k) {
        if (o + 8 > n) { err = "tabel clump anm terpotong"; return false; }
        uint16_t bc = be16(p + o + 4), mc = be16(p + o + 6);
        if (o + 8 + 4ull * (bc + mc) > n) { err = "id clump anm terpotong"; return false; }
        a.clumpBones.emplace_back();
        for (uint16_t i = 0; i < bc; ++i) {
            const Xfbin::Map *m = x.resolve(c, be32(p + o + 8 + 4 * i));
            a.clumpBones.back().push_back(m ? x.names[m->name] : std::string());
        }
        o += 8 + 4 * (bc + mc);
    }
    uint64_t pairs = be32(p + 16);
    if (o + 8 * pairs > n) { err = "pasangan coord anm terpotong"; return false; }
    o += uint32_t(8 * pairs);
    // Partial chunk: only entries before the first non-coord entry are trusted (after a mis-sized non-coord entry
    // the following bytes could be misread as coord entries).
    auto stopPartial = [&](const std::string &why) {
        a.complete = false; a.stopReason = why;
        for (size_t i = 0; i < a.entries.size(); ++i)
            if (a.entries[i].type != 1) { a.entries.resize(i); break; }
        return true;
    };
    for (uint16_t e = 0; e < entries; ++e) {
        if (o + 8 > n) { err = "entri anm terpotong"; return a.entries.empty() ? false : stopPartial(err); }
        AnmEntry en;
        en.clump = be16(p + o); en.coord = be16(p + o + 2); en.type = be16(p + o + 4);
        uint16_t tc = be16(p + o + 6);
        uint32_t h = o + 8, d = h + 8u * tc;
        if (d > n) { err = "header track terpotong"; return en.type == 1 ? false : stopPartial(err); }
        if (en.type == 1 && en.clump < a.clumpBones.size() && en.coord < a.clumpBones[en.clump].size())
            en.boneName = a.clumpBones[en.clump][en.coord];
        for (uint16_t t = 0; t < tc; ++t) {
            AnmTrack tr;
            tr.index = be16(p + h + 8 * t); tr.format = be16(p + h + 8 * t + 2);
            uint32_t keys = be16(p + h + 8 * t + 4), field = be16(p + h + 8 * t + 6), size;
            switch (tr.format) {
                case 5: case 8: size = 12 * keys; break;
                case 6: size = 16 * keys; break;
                case 10: size = 20 * keys; break;
                case 11: size = 4 * keys; break;
                case 12: size = 8 * keys; break;
                case 15: size = 2 * keys; break;
                case 16: size = 6 * keys; break;
                case 17: size = 8 * keys; break;
                default: size = field; break;
            }
            if (d + uint64_t(size) > n) {
                err = "data track melewati chunk (format " + std::to_string(tr.format) + ")";
                return en.type == 1 ? false : stopPartial(err);
            }
            const uint8_t *q = p + d;
            const bool known = tr.format == 5 || tr.format == 6 || tr.format == 8 || tr.format == 10 || tr.format == 11 ||
                               tr.format == 12 || tr.format == 15 || tr.format == 16 || tr.format == 17;
            for (uint32_t k = 0; known && k < keys; ++k) {
                AnmKey key{0, {0, 0, 0, 0}};
                switch (tr.format) {
                    case 5: for (int j = 0; j < 3; ++j) key.v[size_t(j)] = bef(q + 12 * k + 4 * j); break;
                    case 8: {
                        float deg[3]; for (int j = 0; j < 3; ++j) deg[j] = bef(q + 12 * k + 4 * j);
                        Quat r = quatFromEulerZYXDeg(deg); key.v = {r.x, r.y, r.z, r.w}; tr.rotation = true; break;
                    }
                    case 6: key.frame = float(be32(q + 16 * k)); for (int j = 0; j < 3; ++j) key.v[size_t(j)] = bef(q + 16 * k + 4 + 4 * j); break;
                    case 10: key.frame = float(be32(q + 20 * k)); for (int j = 0; j < 4; ++j) key.v[size_t(j)] = bef(q + 20 * k + 4 + 4 * j); tr.rotation = true; break;
                    case 11: key.v[0] = bef(q + 4 * k); break;
                    case 12: key.frame = float(be32(q + 8 * k)); key.v[0] = bef(q + 8 * k + 4); break;
                    case 16: key.frame = float(k * a.ticksPerFrame); for (int j = 0; j < 3; ++j) key.v[size_t(j)] = float(s16(q + 6 * k + 2 * j)) / 4096.0f; break;
                    case 15: key.frame = float(k * a.ticksPerFrame); key.v[0] = float(s16(q + 2 * k)); break;
                    case 17: key.frame = float(k * a.ticksPerFrame); for (int j = 0; j < 4; ++j) key.v[size_t(j)] = float(s16(q + 8 * k + 2 * j)) / 16384.0f; tr.rotation = true; break;
                    default: break;
                }
                if (tr.format == 6 || tr.format == 10 || tr.format == 12) {
                    uint32_t raw = be32(q + (tr.format == 6 ? 16 : tr.format == 10 ? 20 : 8) * k);
                    if (raw == 0xFFFFFFFFu) continue;   // end marker (repeats the last value)
                }
                key.frame /= float(a.ticksPerFrame);
                tr.keys.push_back(key);
            }
            if (!known) ++a.unknownTracks;   // consumed by its size field, no keys emitted
            en.tracks.push_back(std::move(tr));
            d += (size + 3u) & ~3u;   // track data is padded to 4 bytes
        }
        a.entries.push_back(std::move(en));
        o = d;
    }
    if (o != n) {
        // Bytes left: an earlier non-coord entry was mis-sized. Valid only if every coord entry decoded with known
        // formats and the leftover comes after the last coord entry.
        err = "sisa " + std::to_string(int64_t(n) - int64_t(o)) + " byte setelah entri anm";
        bool anyOther = false;
        for (auto &en : a.entries) anyOther |= en.type != 1;
        if (!anyOther || o > n) return false;   // only coord entries and still wrong size: layout not understood
        return stopPartial(err);
    }
    return true;
}

size_t anmToClip(const AnmClip &a, const Skeleton &sk, float fps, Clip &out) {
    out = Clip{};
    out.duration = a.frames / fps;
    out.loop = a.loop;
    std::unordered_map<std::string, uint16_t> byName;
    for (size_t i = 0; i < sk.bones.size(); ++i) byName.emplace(sk.bones[i].name, uint16_t(i));
    size_t matched = 0;
    for (const AnmEntry &e : a.entries) {
        if (e.type != 1) continue;
        auto it = byName.find(e.boneName);
        if (it == byName.end()) continue;
        ++matched;
        for (const AnmTrack &t : e.tracks) {
            if (t.index > 2 || t.keys.empty()) continue;   // opacity not used by the skeleton
            Track tr;
            tr.bone = it->second;
            tr.channel = t.index == 0 ? Channel::Translation : t.index == 1 ? Channel::Rotation : Channel::Scale;
            if ((tr.channel == Channel::Rotation) != t.rotation) continue;   // unexpected encoding for this slot
            for (const AnmKey &k : t.keys) {
                if (!tr.times.empty() && k.frame / fps <= tr.times.back()) continue;
                std::array<float, 4> v = k.v;
                if (tr.channel == Channel::Rotation) {
                    float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
                    if (l < 0.5f) continue;                // degenerate key: not a rotation
                    for (float &c : v) c /= l;
                }
                tr.times.push_back(k.frame / fps);
                tr.values.push_back(v);
            }
            out.tracks.push_back(std::move(tr));
        }
    }
    return matched;
}

}  // namespace nsc
