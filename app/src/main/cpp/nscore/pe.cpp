// SPDX-License-Identifier: MIT
#include "pe.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace nscore {
namespace {

constexpr uint32_t kMaxSections = 96;
constexpr uint32_t kMaxImportDlls = 512;
constexpr uint32_t kMaxThunks = 20000;
constexpr size_t kEntropySample = 4u << 20;

std::string lower(std::string s) {
    for (auto &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char *machineName(uint16_t m) {
    switch (m) {
        case 0x8664: return "AMD64 (x86-64)";
        case 0x014C: return "I386 (x86 32-bit)";
        case 0xAA64: return "ARM64";
        case 0x01C4: return "ARMNT (ARM 32-bit)";
        case 0xA641: return "ARM64EC";
        default: return "tidak dikenal";
    }
}

struct Ctx {
    const Reader &r;
    PeInfo &pe;
    bool rvaToOff(uint32_t rva, uint64_t &off, uint32_t *avail = nullptr) const {
        for (const auto &s : pe.sections) {
            uint32_t span = std::max(s.virtualSize, s.rawSize);
            if (rva >= s.virtualAddress && rva - s.virtualAddress < span) {
                uint32_t delta = rva - s.virtualAddress;
                if (delta >= s.rawSize) return false;  // in BSS-like tail, not in file
                off = uint64_t(s.rawOffset) + delta;
                if (avail) *avail = s.rawSize - delta;
                return off < r.size();
            }
        }
        return false;
    }
    bool rvaCstr(uint32_t rva, std::string &out, size_t max = 256) const {
        uint64_t off;
        if (!rvaToOff(rva, off)) return false;
        return r.cstr(off, out, max);
    }
};

bool interestingDll(const std::string &l) {
    static const char *k[] = {"d3d11.dll", "d3d12.dll", "dxgi.dll", "d3dcompiler_47.dll", "xinput1_3.dll",
                               "xinput1_4.dll", "xinput9_1_0.dll", "dinput8.dll", "steam_api64.dll", "dsound.dll",
                               "xaudio2_9.dll", "xaudio2_8.dll", "mfplat.dll", "mfreadwrite.dll", "bink2w64.dll",
                               "ws2_32.dll", "winhttp.dll", "eossdk-win64-shipping.dll", "gameinput.dll"};
    for (auto *s : k)
        if (l == s) return true;
    return false;
}

void parseThunks(Ctx &c, uint32_t thunkRva, PeImport &imp) {
    uint64_t off;
    if (!thunkRva || !c.rvaToOff(thunkRva, off)) return;
    const bool keep = interestingDll(lower(imp.dll));
    const uint32_t stride = c.pe.pe32plus ? 8 : 4;
    for (uint32_t i = 0; i < kMaxThunks; ++i) {
        uint64_t v = 0;
        if (c.pe.pe32plus) {
            if (!c.r.le64(off + uint64_t(i) * stride, v)) break;
        } else {
            uint32_t v32;
            if (!c.r.le32(off + uint64_t(i) * stride, v32)) break;
            v = v32;
        }
        if (v == 0) break;
        imp.functionCount++;
        if (!keep || imp.functions.size() >= 256) continue;
        const bool byOrdinal = c.pe.pe32plus ? (v >> 63) != 0 : (v >> 31) != 0;
        if (byOrdinal) {
            imp.functions.push_back("#" + std::to_string(v & 0xFFFF));
        } else {
            std::string name;
            if (c.rvaCstr(uint32_t(v & 0x7FFFFFFF) + 2, name, 128)) imp.functions.push_back(name);
        }
    }
}

void parseImports(Ctx &c, uint32_t dirRva, uint32_t dirSize) {
    uint64_t off;
    if (!dirRva || !dirSize || !c.rvaToOff(dirRva, off)) return;
    for (uint32_t i = 0; i < kMaxImportDlls; ++i) {
        uint32_t oft, tds, fwd, nameRva, ft;
        uint64_t e = off + uint64_t(i) * 20;
        if (!c.r.le32(e, oft) || !c.r.le32(e + 4, tds) || !c.r.le32(e + 8, fwd) || !c.r.le32(e + 12, nameRva) ||
            !c.r.le32(e + 16, ft))
            break;
        if (!oft && !nameRva && !ft) break;
        PeImport imp;
        if (!c.rvaCstr(nameRva, imp.dll, 128)) imp.dll = "<nama tidak terbaca>";
        parseThunks(c, oft ? oft : ft, imp);
        c.pe.imports.push_back(std::move(imp));
    }
}

void parseDelayImports(Ctx &c, uint32_t dirRva, uint32_t dirSize) {
    uint64_t off;
    if (!dirRva || !dirSize || !c.rvaToOff(dirRva, off)) return;
    for (uint32_t i = 0; i < kMaxImportDlls; ++i) {
        uint32_t attrs, nameRva, modRva, iatRva, intRva;
        uint64_t e = off + uint64_t(i) * 32;
        if (!c.r.le32(e, attrs) || !c.r.le32(e + 4, nameRva) || !c.r.le32(e + 8, modRva) ||
            !c.r.le32(e + 12, iatRva) || !c.r.le32(e + 16, intRva))
            break;
        if (!nameRva && !intRva) break;
        PeImport imp;
        imp.delayLoaded = true;
        uint32_t base = (attrs & 1) ? 0 : uint32_t(c.pe.imageBase);  // old VA-based descriptors
        if (!c.rvaCstr(nameRva - base, imp.dll, 128)) imp.dll = "<nama tidak terbaca>";
        parseThunks(c, intRva ? intRva - base : 0, imp);
        c.pe.imports.push_back(std::move(imp));
    }
}

void parseTls(Ctx &c, uint32_t dirRva) {
    uint64_t off;
    if (!dirRva || !c.rvaToOff(dirRva, off)) return;
    c.pe.hasTls = true;
    uint64_t cbVa = 0;
    if (c.pe.pe32plus) {
        if (!c.r.le64(off + 24, cbVa)) return;
    } else {
        uint32_t v;
        if (!c.r.le32(off + 12, v)) return;
        cbVa = v;
    }
    if (!cbVa || cbVa < c.pe.imageBase) return;
    uint64_t cbOff;
    if (!c.rvaToOff(uint32_t(cbVa - c.pe.imageBase), cbOff)) return;
    for (uint32_t i = 0; i < 64; ++i) {
        uint64_t v = 0;
        bool ok = c.pe.pe32plus ? c.r.le64(cbOff + i * 8ull, v) : [&] {
            uint32_t v32;
            bool k = c.r.le32(cbOff + i * 4ull, v32);
            v = v32;
            return k;
        }();
        if (!ok || v == 0) break;
        c.pe.tlsCallbackCount++;
    }
}

// UTF-16LE (BMP) -> UTF-8
std::string u16ToUtf8(const std::vector<uint16_t> &w) {
    std::string out;
    for (uint16_t ch : w) {
        if (ch < 0x80) out.push_back(char(ch));
        else if (ch < 0x800) {
            out.push_back(char(0xC0 | (ch >> 6)));
            out.push_back(char(0x80 | (ch & 0x3F)));
        } else {
            out.push_back(char(0xE0 | (ch >> 12)));
            out.push_back(char(0x80 | ((ch >> 6) & 0x3F)));
            out.push_back(char(0x80 | (ch & 0x3F)));
        }
    }
    return out;
}

bool resourceFirstChild(Ctx &c, uint64_t resBase, uint32_t dirOff, uint32_t wantId, bool anyId, uint32_t &childOff,
                        bool &isDir) {
    uint16_t named, ids;
    if (!c.r.le16(resBase + dirOff + 12, named) || !c.r.le16(resBase + dirOff + 14, ids)) return false;
    uint32_t total = uint32_t(named) + ids;
    if (total > 4096) return false;
    for (uint32_t i = 0; i < total; ++i) {
        uint32_t nameId, data;
        uint64_t e = resBase + dirOff + 16 + uint64_t(i) * 8;
        if (!c.r.le32(e, nameId) || !c.r.le32(e + 4, data)) return false;
        bool idEntry = (nameId & 0x80000000u) == 0;
        if (anyId || (idEntry && nameId == wantId)) {
            isDir = (data & 0x80000000u) != 0;
            childOff = data & 0x7FFFFFFFu;
            return true;
        }
    }
    return false;
}

void parseVersion(Ctx &c, uint32_t dirRva) {
    uint64_t resBase;
    if (!dirRva || !c.rvaToOff(dirRva, resBase)) return;
    uint32_t off;
    bool isDir;
    if (!resourceFirstChild(c, resBase, 0, 16 /*RT_VERSION*/, false, off, isDir) || !isDir) return;
    if (!resourceFirstChild(c, resBase, off, 0, true, off, isDir) || !isDir) return;   // name
    if (!resourceFirstChild(c, resBase, off, 0, true, off, isDir) || isDir) return;    // language -> data entry
    uint32_t dataRva, dataSize;
    if (!c.r.le32(resBase + off, dataRva) || !c.r.le32(resBase + off + 4, dataSize)) return;
    if (dataSize < 64 || dataSize > (1u << 20)) return;
    uint64_t dataOff;
    if (!c.rvaToOff(dataRva, dataOff)) return;
    std::vector<uint8_t> blob(dataSize);
    if (!c.r.read(dataOff, blob.data(), blob.size())) return;
    MemReader m(blob);
    for (uint32_t p = 0; p + 52 <= blob.size() && p < 256; p += 4) {
        uint32_t sig;
        m.le32(p, sig);
        if (sig == 0xFEEF04BDu) {
            uint32_t fms, fls, pms, pls;
            m.le32(p + 8, fms); m.le32(p + 12, fls); m.le32(p + 16, pms); m.le32(p + 20, pls);
            char b[64];
            std::snprintf(b, sizeof b, "%u.%u.%u.%u", fms >> 16, fms & 0xFFFF, fls >> 16, fls & 0xFFFF);
            c.pe.fileVersion = b;
            std::snprintf(b, sizeof b, "%u.%u.%u.%u", pms >> 16, pms & 0xFFFF, pls >> 16, pls & 0xFFFF);
            c.pe.productVersion = b;
            c.pe.hasVersion = true;
            break;
        }
    }
    static const char *keys[] = {"CompanyName", "FileDescription", "FileVersion",  "InternalName",
                                 "OriginalFilename", "ProductName", "ProductVersion", "LegalCopyright"};
    for (const char *k : keys) {
        std::vector<uint8_t> pat;
        for (const char *q = k; *q; ++q) { pat.push_back(uint8_t(*q)); pat.push_back(0); }
        pat.push_back(0); pat.push_back(0);
        auto it = std::search(blob.begin(), blob.end(), pat.begin(), pat.end());
        if (it == blob.end()) continue;
        size_t pos = size_t(it - blob.begin()) + pat.size();
        pos = (pos + 3) & ~size_t(3);
        std::vector<uint16_t> w;
        while (pos + 1 < blob.size() && w.size() < 256) {
            uint16_t ch = uint16_t(blob[pos] | (blob[pos + 1] << 8));
            if (!ch) break;
            w.push_back(ch);
            pos += 2;
        }
        if (!w.empty()) c.pe.versionStrings.emplace_back(k, u16ToUtf8(w));
    }
}

void addFindings(PeInfo &pe) {
    auto has = [&](const char *dll) {
        for (auto &i : pe.imports)
            if (lower(i.dll) == dll) return true;
        return false;
    };
    if (pe.machine == 0x8664)
        pe.findings.push_back("Executable Windows x86-64 (AMD64). CPU ARM64 tidak dapat mengeksekusi instruksi ini secara langsung.");
    else if (pe.machine == 0xAA64)
        pe.findings.push_back("Executable Windows ARM64 — instruksi ARM64, tetapi tetap memerlukan API Windows.");
    if (has("d3d12.dll")) pe.findings.push_back("Mengimpor Direct3D 12 (d3d12.dll).");
    if (has("d3d11.dll")) pe.findings.push_back("Mengimpor Direct3D 11 (d3d11.dll).");
    if (has("dxgi.dll")) pe.findings.push_back("Mengimpor DXGI (swapchain Windows).");
    if (has("d3dcompiler_47.dll")) pe.findings.push_back("Mengimpor d3dcompiler_47.dll (kompilasi/refleksi HLSL saat runtime).");
    if (has("xinput1_4.dll") || has("xinput1_3.dll") || has("xinput9_1_0.dll")) pe.findings.push_back("Input gamepad lewat XInput.");
    if (has("dinput8.dll")) pe.findings.push_back("Input lewat DirectInput 8.");
    if (has("steam_api64.dll")) pe.findings.push_back("Bergantung pada Steamworks (steam_api64.dll): lisensi, cloud save, achievement, online.");
    if (has("dsound.dll")) pe.findings.push_back("Audio lewat DirectSound.");
    if (has("xaudio2_9.dll") || has("xaudio2_8.dll")) pe.findings.push_back("Audio lewat XAudio2.");
    if (has("mfplat.dll")) pe.findings.push_back("Memakai Media Foundation (dekode video Windows).");
    if (has("ws2_32.dll") || has("winhttp.dll")) pe.findings.push_back("Memakai jaringan Windows (Winsock/WinHTTP).");
    for (auto &s : pe.sections) {
        if (s.name == ".bind")
            pe.findings.push_back("Section .bind ditemukan: ciri pembungkus SteamStub (DRM Steam). Kode asli terenkripsi sampai dibuka "
                                  "oleh stub di Windows. Proyek ini TIDAK membuka atau menghapus DRM.");
        if ((s.characteristics & 0x20000000u) && s.entropySample > 7.6)
            pe.findings.push_back("Section kode " + s.name + " berentropi sangat tinggi (" + std::to_string(s.entropySample).substr(0, 4) +
                                  "): kemungkinan terenkripsi/terkompresi, tidak dapat didisassembly secara statis apa adanya.");
    }
    {
        bool bind = false, packedText = false;
        for (auto &s : pe.sections) {
            if (s.name == ".bind") bind = true;
            if ((s.characteristics & 0x20000000u) && s.entropySample > 7.6) packedText = true;
        }
        if (!bind && !packedText)
            pe.findings.push_back("Tidak ada tanda pembungkus DRM pada executable (tanpa section .bind, entropi section kode normal). "
                                  "Kode dapat dibaca secara statis apa adanya.");
        for (auto &s : pe.sections)
            if (s.name == ".msvcjmc") pe.findings.push_back("Dibangun dengan MSVC (/JMC, section .msvcjmc).");
    }
    if (has("vcomp140.dll")) pe.findings.push_back("Memakai OpenMP (vcomp140.dll) untuk multithreading.");
    if (has("wldap32.dll") && has("normaliz.dll") && has("crypt32.dll"))
        pe.findings.push_back("Pola impor libcurl tertaut statis (WLDAP32 + Normaliz + CRYPT32) untuk HTTP/online.");
    if (pe.tlsCallbackCount)
        pe.findings.push_back("Ada " + std::to_string(pe.tlsCallbackCount) + " TLS callback (kode yang berjalan sebelum entry point).");
}

}  // namespace

PeInfo auditPe(const Reader &r) {
    PeInfo pe;
    Ctx c{r, pe};
    uint16_t mz;
    if (!r.le16(0, mz) || mz != 0x5A4D) { pe.error = "Bukan file PE (tanda MZ tidak ada)."; return pe; }
    uint32_t lfanew;
    if (!r.le32(0x3C, lfanew) || lfanew > r.size() - 24) { pe.error = "Offset header PE tidak valid."; return pe; }
    uint32_t sig;
    if (!r.le32(lfanew, sig) || sig != 0x00004550u) { pe.error = "Tanda 'PE\\0\\0' tidak ditemukan."; return pe; }
    uint64_t coff = lfanew + 4;
    uint16_t nsec, optSize;
    r.le16(coff, pe.machine);
    r.le16(coff + 2, nsec);
    r.le32(coff + 4, pe.timeDateStamp);
    r.le16(coff + 16, optSize);
    r.le16(coff + 18, pe.characteristics);
    pe.machineName = machineName(pe.machine);
    uint64_t opt = coff + 20;
    uint16_t magic = 0;
    if (!r.le16(opt, magic) || (magic != 0x10B && magic != 0x20B)) { pe.error = "Optional header tidak dikenal."; return pe; }
    pe.pe32plus = magic == 0x20B;
    r.le32(opt + 16, pe.entryPointRva);
    if (pe.pe32plus) {
        r.le64(opt + 24, pe.imageBase);
    } else {
        uint32_t ib;
        r.le32(opt + 28, ib);
        pe.imageBase = ib;
    }
    r.le32(opt + 56, pe.sizeOfImage);
    r.le16(opt + 68, pe.subsystem);
    r.le16(opt + 70, pe.dllCharacteristics);
    uint32_t nDirs = 0;
    uint64_t dirs = opt + (pe.pe32plus ? 112 : 96);
    r.le32(opt + (pe.pe32plus ? 108 : 92), nDirs);
    nDirs = std::min<uint32_t>(nDirs, 16);
    uint32_t dirRva[16] = {0}, dirSz[16] = {0};
    for (uint32_t i = 0; i < nDirs; ++i) {
        r.le32(dirs + i * 8ull, dirRva[i]);
        r.le32(dirs + i * 8ull + 4, dirSz[i]);
    }
    if (nsec > kMaxSections) { pe.error = "Jumlah section tidak wajar."; return pe; }
    uint64_t sec = opt + optSize;
    for (uint16_t i = 0; i < nsec; ++i) {
        uint64_t e = sec + i * 40ull;
        char name[9] = {0};
        PeSection s;
        if (!r.read(e, name, 8)) { pe.error = "Tabel section terpotong."; return pe; }
        s.name = name;
        r.le32(e + 8, s.virtualSize);
        r.le32(e + 12, s.virtualAddress);
        r.le32(e + 16, s.rawSize);
        r.le32(e + 20, s.rawOffset);
        r.le32(e + 36, s.characteristics);
        if (s.rawSize && s.rawOffset < r.size()) {
            size_t n = size_t(std::min<uint64_t>({uint64_t(s.rawSize), kEntropySample, r.size() - s.rawOffset}));
            std::vector<uint8_t> buf(n);
            if (n && r.read(s.rawOffset, buf.data(), n)) s.entropySample = shannonEntropy(buf.data(), n);
        }
        pe.sections.push_back(s);
    }
    pe.hasExceptionDir = dirRva[3] != 0;
    pe.hasSecurityDir = dirRva[4] != 0;   // file offset, Authenticode
    pe.hasClr = dirRva[14] != 0;
    parseImports(c, dirRva[1], dirSz[1]);
    parseDelayImports(c, dirRva[13], dirSz[13]);
    parseTls(c, dirRva[9]);
    parseVersion(c, dirRva[2]);
    addFindings(pe);
    pe.valid = true;
    return pe;
}

std::string peInfoToJson(const PeInfo &pe) {
    Json j;
    j.beginObject();
    j.kvb("valid", pe.valid);
    if (!pe.valid) {
        j.kv("error", pe.error);
        j.endObject();
        return j.out();
    }
    j.kv("format", pe.pe32plus ? "PE32+" : "PE32");
    j.kv("machine", hex32(pe.machine)).kv("machineName", pe.machineName);
    j.kvb("isArm64", pe.machine == 0xAA64);
    j.kvu("timeDateStamp", pe.timeDateStamp);
    j.kvu("subsystem", pe.subsystem).kv("characteristics", hex32(pe.characteristics));
    j.kv("dllCharacteristics", hex32(pe.dllCharacteristics));
    j.kv("imageBase", hex64(pe.imageBase)).kv("entryPointRva", hex32(pe.entryPointRva));
    j.kvu("sizeOfImage", pe.sizeOfImage);
    j.kvb("hasTls", pe.hasTls).kvu("tlsCallbacks", pe.tlsCallbackCount);
    j.kvb("hasClr", pe.hasClr).kvb("hasAuthenticode", pe.hasSecurityDir);
    j.kvb("hasVersion", pe.hasVersion).kv("fileVersion", pe.fileVersion).kv("productVersion", pe.productVersion);
    j.key("versionStrings").beginObject();
    for (auto &kv : pe.versionStrings) j.kv(kv.first.c_str(), kv.second);
    j.endObject();
    j.key("sections").beginArray();
    for (auto &s : pe.sections) {
        j.beginObject().kv("name", s.name).kv("va", hex32(s.virtualAddress)).kvu("vsize", s.virtualSize);
        j.kvu("rawOffset", s.rawOffset).kvu("rawSize", s.rawSize).kv("flags", hex32(s.characteristics));
        j.kvd("entropy", s.entropySample).endObject();
    }
    j.endArray();
    j.key("imports").beginArray();
    for (auto &i : pe.imports) {
        j.beginObject().kv("dll", i.dll).kvb("delay", i.delayLoaded).kvu("functions", i.functionCount);
        if (!i.functions.empty()) {
            j.key("names").beginArray();
            for (auto &f : i.functions) j.str(f);
            j.endArray();
        }
        j.endObject();
    }
    j.endArray();
    j.key("findings").beginArray();
    for (auto &f : pe.findings) j.str(f);
    j.endArray();
    j.endObject();
    return j.out();
}

}  // namespace nscore
