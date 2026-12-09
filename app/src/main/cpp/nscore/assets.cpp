// SPDX-License-Identifier: MIT
#include "assets.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>

#include "cpk.h"

namespace nscore {

std::string identifyMagic(const uint8_t *p, size_t n) {
    auto is = [&](const char *m) { size_t l = std::strlen(m); return n >= l && std::memcmp(p, m, l) == 0; };
    if (is("NUCC")) return "XFBIN(NUCC)";
    if (is("NUS3")) return "NUS3BANK";
    if (is("CRID")) return "USM(CRID)";
    if (is("@UTF")) return "@UTF(ACB/tabel)";
    if (is("AFS2")) return "AWB(AFS2)";
    if (is("DDS ")) return "DDS";
    if (is("CRILAYLA")) return "CRILAYLA";
    if (is("CPK ")) return "CPK";
    if (is("RIFF")) return "RIFF";
    if (is("OggS")) return "Ogg";
    if (is("BNSF")) return "BNSF";
    if (is("NTP3")) return "NTP3";
    if (is("\x89PNG")) return "PNG";
    if (is("PK\x03\x04")) return "ZIP";
    if (n >= 2 && p[0] == 0x80 && p[1] == 0x00) return "ADX/HCA(0x8000)";
    if (n >= 4 && (p[0] & 0x7F) == 'H' && (p[1] & 0x7F) == 'C' && (p[2] & 0x7F) == 'A') return "HCA";
    return "tidak-dikenal";
}

std::string assetProbeJson(const Reader &r, unsigned samplePerExt, bool deepXfbin) {
    auto t0 = std::chrono::steady_clock::now();
    CpkInfo c = openCpk(r);
    Json j;
    j.beginObject().kvb("valid", c.valid).kv("error", c.error).kvu("entries", c.entries.size());
    if (!c.valid) {
        j.endObject();
        return j.out();
    }
    struct Stat { uint32_t sampled = 0; std::map<std::string, uint32_t> magic; };
    std::map<std::string, Stat> perExt;
    std::map<std::string, uint32_t> chunkTypes;
    std::map<std::string, uint32_t> unknownPerExt;
    Json unk;  // samples of unrecognised entries (first bytes + entropy) for format analysis
    unk.beginArray();
    uint32_t xfbinTables = 0, readErrors = 0, bytesRead = 0;
    for (auto &e : c.entries) {
        auto dot = e.name.rfind('.');
        std::string ext = dot == std::string::npos ? "(tanpa ekstensi)" : e.name.substr(dot);
        Stat &s = perExt[ext];
        if (s.sampled >= samplePerExt) continue;
        s.sampled++;
        if (e.offset > r.size() || e.fileSize > r.size() - e.offset || e.fileSize == 0) {
            s.magic["di-luar-file"]++;
            continue;
        }
        SubReader sub(r, e.offset, e.fileSize);
        uint8_t head[4096] = {0};
        size_t hn = size_t(std::min<uint64_t>(sizeof(head), e.fileSize));
        if (!sub.read(0, head, hn)) { readErrors++; continue; }
        bytesRead += uint32_t(hn);
        std::string tag = identifyMagic(head, hn);
        if (tag == "tidak-dikenal") {
            double h = shannonEntropy(head, hn);
            tag = h > 7.2 ? "tidak-dikenal-entropi-tinggi" : "tidak-dikenal";
            if (unknownPerExt[ext]++ < 3) {
                char hex[64] = {0};
                for (size_t k = 0; k < 16 && k < hn; ++k) std::snprintf(hex + k * 3, 4, "%02X ", head[k]);
                unk.beginObject().kv("path", e.path()).kv("head16", hex).kvd("entropy4k", h).kvu("size", e.fileSize)
                    .kvu("extract", e.extractSize).kvb("compressedFlag", e.compressed()).endObject();
            }
        }
        std::vector<uint8_t> inner;
        if (tag == "CRILAYLA" && crilaylaPeekHeader(sub, inner)) {
            tag = "CRILAYLA>" + identifyMagic(inner.data(), inner.size());
            if (deepXfbin && inner.size() >= 4 && std::memcmp(inner.data(), "NUCC", 4) == 0 && e.fileSize <= (32u << 20)) {
                std::vector<uint8_t> comp(size_t(e.fileSize)), out;
                std::string err;
                if (sub.read(0, comp.data(), comp.size()) && crilaylaDecompress(comp, out, err, 128u << 20)) {
                    MemReader m(out);
                    XfbinInfo x = inspectXfbin(m);
                    if (x.tableParsed) { xfbinTables++; for (auto &t : x.chunkTypes) chunkTypes[t]++; }
                }
            }
        } else if (tag == "XFBIN(NUCC)" && deepXfbin) {
            XfbinInfo x = inspectXfbin(sub);
            if (x.tableParsed) { xfbinTables++; for (auto &t : x.chunkTypes) chunkTypes[t]++; }
        }
        s.magic[tag]++;
    }
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    j.kvi("elapsedMs", ms).kvu("readErrors", readErrors).kvu("xfbinTablesParsed", xfbinTables);
    j.key("perExtension").beginObject();
    for (auto &kv : perExt) {
        j.key(kv.first.c_str()).beginObject().kvu("sampled", kv.second.sampled);
        j.key("magic").beginObject();
        for (auto &m : kv.second.magic) j.kvu(m.first.c_str(), m.second);
        j.endObject().endObject();
    }
    j.endObject();
    unk.endArray();
    j.key("unknownSamples");
    j.raw(unk.out());
    j.key("xfbinChunkTypes").beginObject();
    for (auto &kv : chunkTypes) j.kvu(kv.first.c_str(), kv.second);
    j.endObject().endObject();
    return j.out();
}

}  // namespace nscore
