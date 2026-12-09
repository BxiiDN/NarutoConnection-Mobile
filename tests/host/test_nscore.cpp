// SPDX-License-Identifier: MIT
// Host test runner for nscore. Usage:
//   test_nscore <fixtures-dir> [real.exe] [real.so ...]
// Fixture checks are asserted; real files are audited and printed as JSON.
#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "assets.h"
#include "cpk.h"
#include "elf.h"
#include "pe.h"

using namespace nscore;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                          \
        }                                                                        \
    } while (0)

static std::vector<uint8_t> slurp(const std::string &p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

static void testCpk(const std::string &path, bool expectMasked) {
    int fd = open(path.c_str(), O_RDONLY);
    CHECK(fd >= 0);
    FdReader r(fd);
    CpkInfo c = openCpk(r);
    if (!c.valid) std::fprintf(stderr, "cpk error: %s\n", c.error.c_str());
    CHECK(c.valid);
    CHECK(c.headerMasked == expectMasked);
    CHECK(c.tocMasked == expectMasked);
    CHECK(c.entries.size() == 4);
    CHECK(c.files == 4);
    CHECK(c.align == 0x800);
    CHECK(c.version == 7 && c.revision == 14);
    CHECK(c.tool == "nscore-fixture");
    CHECK(c.outOfRange == 0);
    if (c.entries.size() == 4) {
        CHECK(c.entries[0].path() == "data/chr/1nrt.xfbin");
        CHECK(c.entries[1].compressed());
        CHECK(c.entries[2].name == "bgm.nus3bank");
        char m[4];
        CHECK(r.read(c.entries[0].offset, m, 4) && std::memcmp(m, "NUCC", 4) == 0);
        CHECK(r.read(c.entries[2].offset, m, 4) && std::memcmp(m, "NUS3", 4) == 0);
        SubReader sub(r, c.entries[1].offset, c.entries[1].fileSize);
        std::vector<uint8_t> h;
        CHECK(crilaylaPeekHeader(sub, h) && std::memcmp(h.data(), "NUCC", 4) == 0);
    }
    std::string probe = assetProbeJson(r, 8, true);
    std::printf("probe(%s): %s\n", path.c_str(), probe.c_str());
    CHECK(probe.find("\"CRILAYLA>XFBIN(NUCC)\":1") != std::string::npos);
    CHECK(probe.find("\"NUS3BANK\":1") != std::string::npos);
    CHECK(probe.find("\"nuccChunkTexture\":2") != std::string::npos);
    CHECK(probe.find("\"tidak-dikenal-entropi-tinggi\":1") != std::string::npos);
    CHECK(probe.find("\"unknownSamples\":[{\"path\":\"data/launch/enc.xfbin\"") != std::string::npos);
    std::printf("summary: %s\n", cpkSummaryJson(c, 5).c_str());
    close(fd);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <fixtures> [files...]\n", argv[0]);
        return 2;
    }
    std::string fx = argv[1];
    // CRILAYLA round trip against the independent Python encoder
    {
        auto in = slurp(fx + "/crilayla.bin");
        auto expect = slurp(fx + "/crilayla.expected");
        std::vector<uint8_t> out;
        std::string err;
        bool ok = crilaylaDecompress(in, out, err);
        if (!ok) std::fprintf(stderr, "crilayla: %s\n", err.c_str());
        CHECK(ok);
        CHECK(out == expect);
    }
    // XFBIN header
    {
        auto b = slurp(fx + "/sample.xfbin");
        MemReader m(b);
        XfbinInfo x = inspectXfbin(m);
        CHECK(x.magicOk);
        CHECK(x.version == 0x79);
        CHECK(x.tableParsed);
        CHECK(x.chunkTypes.size() == 4);
        CHECK(x.filePaths.size() == 1);
    }
    testCpk(fx + "/fixture.cpk", false);
    testCpk(fx + "/fixture_masked.cpk", true);
    // Negative: random bytes must not parse
    {
        std::vector<uint8_t> junk(4096, 0xAB);
        MemReader m(junk);
        CHECK(!openCpk(m).valid);
        CHECK(!auditPe(m).valid);
        CHECK(!auditElf(m, {}).valid);
    }
    for (int i = 2; i < argc; ++i) {
        int fd = open(argv[i], O_RDONLY);
        if (fd < 0) continue;
        FdReader r(fd);
        uint8_t h[4] = {0};
        r.read(0, h, 4);
        if (h[0] == 'M' && h[1] == 'Z') {
            PeInfo pe = auditPe(r);
            CHECK(pe.valid);
            std::printf("PE %s: %s\n", argv[i], peInfoToJson(pe).c_str());
        } else if (h[0] == 0x7F && h[1] == 'E') {
            ElfInfo e = auditElf(r, {"vk_icdGetInstanceProcAddr", "vkGetInstanceProcAddr", "nsc_game_entry"});
            std::printf("ELF %s: %s\n", argv[i], elfInfoToJson(e).c_str());
        }
        close(fd);
    }
    std::printf(failures ? "\nFAILED: %d\n" : "\nALL HOST TESTS PASSED\n", failures);
    return failures ? 1 : 0;
}
