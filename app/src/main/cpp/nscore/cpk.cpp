// SPDX-License-Identifier: MIT
#include "cpk.h"

#include <algorithm>
#include <cstring>

namespace nscore {

// ---------------------------------------------------------------- @UTF
int UtfTable::col(const std::string &n) const {
    for (size_t i = 0; i < columns.size(); ++i)
        if (columns[i] == n) return int(i);
    return -1;
}
const UtfValue *UtfTable::get(size_t row, const std::string &n) const {
    int c = col(n);
    if (c < 0 || row >= rows.size()) return nullptr;
    return &rows[row][size_t(c)];
}

namespace {

void unmask(std::vector<uint8_t> &b) {
    uint32_t m = 0x655F;
    const uint32_t t = 0x4115;
    for (auto &x : b) {
        x = uint8_t(x ^ (m & 0xFF));
        m *= t;
    }
}

bool readTyped(const MemReader &r, uint64_t &p, uint8_t type, uint64_t strBase, uint64_t dataBase, UtfValue &v) {
    switch (type) {
        case 0: { uint8_t x; if (!r.u8(p, x)) return false; v.kind = UtfValue::U; v.u = x; p += 1; return true; }
        case 1: { uint8_t x; if (!r.u8(p, x)) return false; v.kind = UtfValue::I; v.i = int8_t(x); p += 1; return true; }
        case 2: { uint16_t x; if (!r.be16(p, x)) return false; v.kind = UtfValue::U; v.u = x; p += 2; return true; }
        case 3: { uint16_t x; if (!r.be16(p, x)) return false; v.kind = UtfValue::I; v.i = int16_t(x); p += 2; return true; }
        case 4: { uint32_t x; if (!r.be32(p, x)) return false; v.kind = UtfValue::U; v.u = x; p += 4; return true; }
        case 5: { uint32_t x; if (!r.be32(p, x)) return false; v.kind = UtfValue::I; v.i = int32_t(x); p += 4; return true; }
        case 6: { uint64_t x; if (!r.be64(p, x)) return false; v.kind = UtfValue::U; v.u = x; p += 8; return true; }
        case 7: { uint64_t x; if (!r.be64(p, x)) return false; v.kind = UtfValue::I; v.i = int64_t(x); p += 8; return true; }
        case 8: {
            uint32_t x; if (!r.be32(p, x)) return false;
            float f; std::memcpy(&f, &x, 4); v.kind = UtfValue::F; v.f = f; p += 4; return true;
        }
        case 9: {
            uint64_t x; if (!r.be64(p, x)) return false;
            double d; std::memcpy(&d, &x, 8); v.kind = UtfValue::F; v.f = d; p += 8; return true;
        }
        case 0xA: {
            uint32_t o; if (!r.be32(p, o)) return false;
            v.kind = UtfValue::Str; p += 4;
            r.cstr(strBase + o, v.s, 1024);
            return true;
        }
        case 0xB: {
            uint32_t o, s; if (!r.be32(p, o) || !r.be32(p + 4, s)) return false;
            v.kind = UtfValue::Data; v.dataOff = dataBase + o; v.dataSize = s; p += 8; return true;
        }
        default: return false;
    }
}

}  // namespace

bool parseUtf(std::vector<uint8_t> buf, UtfTable &out, std::string &err) {
    if (buf.size() < 32) { err = "Tabel @UTF terlalu kecil."; return false; }
    if (std::memcmp(buf.data(), "@UTF", 4) != 0) {
        unmask(buf);
        if (std::memcmp(buf.data(), "@UTF", 4) != 0) { err = "Tanda @UTF tidak ditemukan (juga setelah unmask)."; return false; }
        out.wasMasked = true;
    }
    out.buffer = std::move(buf);
    MemReader r(out.buffer);
    uint32_t tableSize, strOff, dataOff, nameOff, nRows;
    uint16_t version, rowsOff, nCols, rowLen;
    r.be32(4, tableSize);
    r.be16(8, version);
    r.be16(10, rowsOff);
    r.be32(12, strOff);
    r.be32(16, dataOff);
    r.be32(20, nameOff);
    r.be16(24, nCols);
    r.be16(26, rowLen);
    r.be32(28, nRows);
    (void)version;
    const uint64_t base = 8;
    if (uint64_t(tableSize) + 8 > out.buffer.size()) { err = "Ukuran tabel @UTF melebihi data."; return false; }
    if (nCols > 1024 || nRows > 2000000) { err = "Jumlah kolom/baris @UTF tidak wajar."; return false; }
    const uint64_t strBase = base + strOff, dataBase = base + dataOff, rowsBase = base + rowsOff;
    r.cstr(strBase + nameOff, out.name, 256);
    struct Col { uint8_t flags, type; UtfValue def; };
    std::vector<Col> cols;
    uint64_t p = 32;
    for (uint16_t i = 0; i < nCols; ++i) {
        uint8_t f;
        if (!r.u8(p, f)) { err = "Skema @UTF terpotong."; return false; }
        p += 1;
        Col c{uint8_t(f & 0xF0), uint8_t(f & 0x0F), {}};
        std::string name;
        if (c.flags & 0x10) {
            uint32_t no;
            if (!r.be32(p, no)) { err = "Nama kolom terpotong."; return false; }
            p += 4;
            r.cstr(strBase + no, name, 256);
        }
        if (c.flags & 0x20) {
            if (!readTyped(r, p, c.type, strBase, dataBase, c.def)) { err = "Nilai default kolom tidak valid."; return false; }
        }
        out.columns.push_back(name);
        cols.push_back(c);
    }
    out.rows.reserve(nRows);
    for (uint32_t row = 0; row < nRows; ++row) {
        uint64_t rp = rowsBase + uint64_t(row) * rowLen;
        std::vector<UtfValue> vals;
        vals.reserve(cols.size());
        for (auto &c : cols) {
            UtfValue v;
            if (c.flags & 0x40) {
                if (!readTyped(r, rp, c.type, strBase, dataBase, v)) { err = "Baris @UTF terpotong."; return false; }
            } else if (c.flags & 0x20) {
                v = c.def;
            }
            vals.push_back(std::move(v));
        }
        out.rows.push_back(std::move(vals));
    }
    return true;
}

bool readChunkUtf(const Reader &r, uint64_t off, const char magic[4], UtfTable &out, std::string &err) {
    char m[4];
    if (!r.read(off, m, 4) || std::memcmp(m, magic, 4) != 0) {
        err = std::string("Tanda chunk '") + std::string(magic, 4) + "' tidak ditemukan.";
        return false;
    }
    uint64_t sz;
    if (!r.le64(off + 8, sz) || sz < 32 || sz > (256ull << 20)) { err = "Ukuran chunk tidak valid."; return false; }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    if (!r.read(off + 16, buf.data(), buf.size())) { err = "Chunk terpotong."; return false; }
    return parseUtf(std::move(buf), out, err);
}

// ---------------------------------------------------------------- CPK
namespace {
uint64_t u64Of(const UtfTable &t, size_t row, const char *n) {
    auto *v = t.get(row, n);
    return v ? v->asU64() : 0;
}
std::string strOf(const UtfTable &t, size_t row, const char *n) {
    auto *v = t.get(row, n);
    return (v && v->kind == UtfValue::Str) ? v->s : std::string();
}
}  // namespace

CpkInfo openCpk(const Reader &r) {
    CpkInfo c;
    UtfTable hdr;
    std::string err;
    if (!readChunkUtf(r, 0, "CPK ", hdr, err)) { c.error = err; return c; }
    if (hdr.rows.empty()) { c.error = "Header CPK kosong."; return c; }
    c.headerMasked = hdr.wasMasked;
    c.tocOffset = u64Of(hdr, 0, "TocOffset");
    c.contentOffset = u64Of(hdr, 0, "ContentOffset");
    c.itocOffset = u64Of(hdr, 0, "ItocOffset");
    c.etocOffset = u64Of(hdr, 0, "EtocOffset");
    c.gtocOffset = u64Of(hdr, 0, "GtocOffset");
    c.files = uint32_t(u64Of(hdr, 0, "Files"));
    c.align = uint32_t(u64Of(hdr, 0, "Align"));
    c.version = uint32_t(u64Of(hdr, 0, "Version"));
    c.revision = uint32_t(u64Of(hdr, 0, "Revision"));
    c.tool = strOf(hdr, 0, "Tvers");

    if (c.tocOffset) {
        UtfTable toc;
        if (!readChunkUtf(r, c.tocOffset, "TOC ", toc, err)) { c.error = "TOC: " + err; return c; }
        c.tocMasked = toc.wasMasked;
        uint64_t base = c.tocOffset;
        if (c.contentOffset && c.contentOffset < c.tocOffset) base = c.contentOffset;
        c.entries.reserve(toc.rows.size());
        for (size_t i = 0; i < toc.rows.size(); ++i) {
            CpkEntry e;
            e.dir = strOf(toc, i, "DirName");
            e.name = strOf(toc, i, "FileName");
            e.fileSize = u64Of(toc, i, "FileSize");
            e.extractSize = u64Of(toc, i, "ExtractSize");
            e.offset = base + u64Of(toc, i, "FileOffset");
            e.id = uint32_t(u64Of(toc, i, "ID"));
            if (e.offset > r.size() || e.fileSize > r.size() - e.offset) c.outOfRange++;
            c.entries.push_back(std::move(e));
        }
    } else if (c.itocOffset) {
        // ID-only archive: DataL (u16 sizes) / DataH (u32 sizes) nested tables, data laid out by ascending ID.
        UtfTable itoc;
        if (!readChunkUtf(r, c.itocOffset, "ITOC", itoc, err)) { c.error = "ITOC: " + err; return c; }
        c.tocMasked = itoc.wasMasked;
        std::map<uint32_t, CpkEntry> byId;
        for (const char *part : {"DataL", "DataH"}) {
            auto *v = itoc.get(0, part);
            if (!v || v->kind != UtfValue::Data || !v->dataSize) continue;
            if (v->dataOff + v->dataSize > itoc.buffer.size()) continue;
            std::vector<uint8_t> sub(itoc.buffer.begin() + std::ptrdiff_t(v->dataOff),
                                     itoc.buffer.begin() + std::ptrdiff_t(v->dataOff + v->dataSize));
            UtfTable t;
            std::string e2;
            if (!parseUtf(std::move(sub), t, e2)) continue;
            for (size_t i = 0; i < t.rows.size(); ++i) {
                CpkEntry e;
                e.id = uint32_t(u64Of(t, i, "ID"));
                e.fileSize = u64Of(t, i, "FileSize");
                e.extractSize = u64Of(t, i, "ExtractSize");
                e.name = "id_" + std::to_string(e.id);
                byId[e.id] = e;
            }
        }
        uint64_t off = c.contentOffset;
        const uint64_t al = c.align ? c.align : 1;
        for (auto &kv : byId) {
            CpkEntry e = kv.second;
            e.offset = off;
            off += e.fileSize;
            off = (off + al - 1) / al * al;
            if (e.offset > r.size() || e.fileSize > r.size() - e.offset) c.outOfRange++;
            c.entries.push_back(e);
        }
    } else {
        c.error = "CPK tanpa TOC maupun ITOC.";
        return c;
    }
    c.valid = true;
    return c;
}

// ---------------------------------------------------------------- CRILAYLA
bool isCrilayla(const uint8_t *p, size_t n) { return n >= 8 && std::memcmp(p, "CRILAYLA", 8) == 0; }

bool crilaylaDecompress(const std::vector<uint8_t> &in, std::vector<uint8_t> &out, std::string &err, uint64_t maxOut) {
    if (in.size() < 0x110 || !isCrilayla(in.data(), in.size())) { err = "Bukan aliran CRILAYLA."; return false; }
    MemReader r(in);
    uint32_t usize, hoff;
    r.le32(8, usize);
    r.le32(12, hoff);
    if (uint64_t(hoff) + 0x10 + 0x100 > in.size()) { err = "Offset header CRILAYLA tidak valid."; return false; }
    if (uint64_t(usize) + 0x100 > maxOut) { err = "Ukuran hasil CRILAYLA melebihi batas."; return false; }
    out.assign(size_t(usize) + 0x100, 0);
    std::memcpy(out.data(), in.data() + hoff + 0x10, 0x100);
    int64_t inOff = int64_t(hoff) + 0x10 - 1;  // last byte of the compressed region
    const int64_t outEnd = int64_t(usize) + 0x100 - 1;
    uint8_t pool = 0;
    int bitsLeft = 0;
    bool fail = false;
    auto bits = [&](int count) -> uint32_t {
        uint32_t v = 0;
        int produced = 0;
        while (produced < count) {
            if (bitsLeft == 0) {
                if (inOff < 0x10) { fail = true; return 0; }
                pool = in[size_t(inOff--)];
                bitsLeft = 8;
            }
            int take = std::min(bitsLeft, count - produced);
            v <<= take;
            v |= (uint32_t(pool) >> (bitsLeft - take)) & ((1u << take) - 1);
            bitsLeft -= take;
            produced += take;
        }
        return v;
    };
    static const int vle[4] = {2, 3, 5, 8};
    int64_t written = 0;
    while (written < int64_t(usize)) {
        if (bits(1)) {
            int64_t ref = outEnd - written + int64_t(bits(13)) + 3;
            int64_t len = 3;
            int lvl;
            uint32_t thisLevel = 0;
            for (lvl = 0; lvl < 4; ++lvl) {
                thisLevel = bits(vle[lvl]);
                len += thisLevel;
                if (thisLevel != (1u << vle[lvl]) - 1) break;
            }
            if (lvl == 4) {
                do {
                    thisLevel = bits(8);
                    len += thisLevel;
                } while (thisLevel == 255 && !fail);
            }
            for (int64_t i = 0; i < len && written < int64_t(usize); ++i) {
                if (ref > outEnd || ref < 0x100) { err = "Referensi balik CRILAYLA di luar batas."; return false; }
                out[size_t(outEnd - written)] = out[size_t(ref--)];
                written++;
            }
        } else {
            out[size_t(outEnd - written)] = uint8_t(bits(8));
            written++;
        }
        if (fail) { err = "Aliran CRILAYLA terpotong."; return false; }
    }
    return true;
}

bool crilaylaPeekHeader(const Reader &e, std::vector<uint8_t> &header) {
    uint8_t h[16];
    if (!e.read(0, h, 16) || !isCrilayla(h, 16)) return false;
    MemReader m(h, 16);
    uint32_t hoff;
    m.le32(12, hoff);
    header.assign(0x100, 0);
    return e.read(uint64_t(hoff) + 0x10, header.data(), 0x100);
}

// ---------------------------------------------------------------- XFBIN
XfbinInfo inspectXfbin(const Reader &r) {
    XfbinInfo x;
    char magic[4];
    if (!r.read(0, magic, 4) || std::memcmp(magic, "NUCC", 4) != 0) {
        x.note = "Tanda NUCC tidak ditemukan.";
        return x;
    }
    x.magicOk = true;
    r.be32(4, x.version);
    uint32_t typeCount, typeSize, pathCount, pathSize;
    if (!r.be32(28, typeCount) || !r.be32(32, typeSize) || !r.be32(36, pathCount) || !r.be32(40, pathSize)) {
        x.note = "Header NUCC valid; tabel chunk terpotong (hanya header yang tersedia).";
        return x;
    }
    if (typeCount == 0 || typeCount > 4096 || typeSize > (1u << 20) || 68ull + typeSize > r.size()) {
        x.note = "Header NUCC valid; tata letak tabel chunk tidak cocok dengan dugaan parser.";
        return x;
    }
    std::vector<char> buf(typeSize);
    if (!r.read(68, buf.data(), buf.size())) return x;
    std::string cur;
    for (char ch : buf) {
        if (ch == 0) {
            x.chunkTypes.push_back(cur);
            cur.clear();
            if (x.chunkTypes.size() >= typeCount) break;
        } else {
            cur.push_back(ch);
        }
    }
    bool plausible = !x.chunkTypes.empty();
    for (auto &t : x.chunkTypes)
        if (!t.empty() && t.rfind("nucc", 0) != 0) plausible = false;
    if (!plausible) {
        x.chunkTypes.clear();
        x.note = "Header NUCC valid; nama tipe chunk tidak berawalan 'nucc' — tabel tidak dipakai.";
        return x;
    }
    x.tableParsed = true;
    if (pathCount && pathCount < 4096 && pathSize < (1u << 20) && 68ull + typeSize + pathSize <= r.size()) {
        std::vector<char> pb(pathSize);
        if (r.read(68 + typeSize, pb.data(), pb.size())) {
            std::string p;
            for (char ch : pb) {
                if (ch == 0) {
                    if (!p.empty()) x.filePaths.push_back(p);
                    p.clear();
                    if (x.filePaths.size() >= 16) break;
                } else {
                    p.push_back(ch);
                }
            }
        }
    }
    return x;
}

std::string cpkSummaryJson(const CpkInfo &c, size_t maxEntries) {
    Json j;
    j.beginObject().kvb("valid", c.valid).kv("error", c.error);
    j.kvb("headerMasked", c.headerMasked).kvb("tocMasked", c.tocMasked);
    j.kvu("tocOffset", c.tocOffset).kvu("contentOffset", c.contentOffset).kvu("itocOffset", c.itocOffset);
    j.kvu("etocOffset", c.etocOffset).kvu("gtocOffset", c.gtocOffset);
    j.kvu("declaredFiles", c.files).kvu("entries", c.entries.size()).kvu("align", c.align);
    j.kvu("version", c.version).kvu("revision", c.revision).kv("tool", c.tool).kvu("outOfRange", c.outOfRange);
    uint64_t stored = 0, extracted = 0, compressed = 0;
    std::map<std::string, uint32_t> ext;
    for (auto &e : c.entries) {
        stored += e.fileSize;
        extracted += e.extractSize ? e.extractSize : e.fileSize;
        if (e.compressed()) compressed++;
        auto dot = e.name.rfind('.');
        ext[dot == std::string::npos ? "(tanpa ekstensi)" : e.name.substr(dot)]++;
    }
    j.kvu("storedBytes", stored).kvu("extractedBytes", extracted).kvu("compressedEntries", compressed);
    j.key("extensions").beginObject();
    for (auto &kv : ext) j.kvu(kv.first.c_str(), kv.second);
    j.endObject();
    j.key("sample").beginArray();
    for (size_t i = 0; i < c.entries.size() && i < maxEntries; ++i) {
        auto &e = c.entries[i];
        j.beginObject().kv("path", e.path()).kvu("id", e.id).kvu("offset", e.offset).kvu("size", e.fileSize);
        j.kvu("extract", e.extractSize).endObject();
    }
    j.endArray().endObject();
    return j.out();
}

}  // namespace nscore
