// SPDX-License-Identifier: MIT
// JNI: verifies the engine asset layer on the user's own files, opened through SAF file
// descriptors (no copy). Decrypt (seeds read from the user's NSUNSC.exe), CRILAYLA, XFBIN, NTP3, NUD.
#include <jni.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <map>

#include "engine/asset/ntp3.h"
#include "engine/asset/nud.h"
#include "engine/asset/skeleton.h"
#include "engine/asset/vfs.h"
#include "engine/asset/xfbin.h"

using namespace nsc;

extern "C" JNIEXPORT jstring JNICALL Java_com_bxiidn_narutoconnection_nativebridge_NativeCore_engineVerifyAssets(
    JNIEnv *env, jclass, jint exeFd, jintArray cpkFds, jobjectArray relPaths, jint maxEntriesPerArchive) {
    nscore::Json j;
    j.beginObject();
    auto t0 = std::chrono::steady_clock::now();
    nscore::FdReader exe(exeFd);
    NuccCipherKey key = findCipherKey(exe);
    j.kvb("keyFound", key.valid).kv("keyError", key.error);
    Vfs vfs;
    vfs.setKey(key);
    jsize n = env->GetArrayLength(cpkFds);
    jint *fds = env->GetIntArrayElements(cpkFds, nullptr);
    j.key("archives").beginArray();
    for (jsize i = 0; i < n; ++i) {
        auto js = static_cast<jstring>(env->GetObjectArrayElement(relPaths, i));
        const char *c = env->GetStringUTFChars(js, nullptr);
        std::string rel = c ? c : "";
        env->ReleaseStringUTFChars(js, c);
        std::string err;
        int fd = dup(fds[i]);
        bool ok = fd >= 0 && vfs.mount(fd, true, rel, err);
        j.beginObject().kv("path", rel).kvb("mounted", ok).kv("error", err).endObject();
    }
    j.endArray();
    env->ReleaseIntArrayElements(cpkFds, fds, JNI_ABORT);
    j.kvu("files", vfs.fileCount());
    uint64_t clumps = 0, clumpsOk = 0, bones = 0;
    uint64_t read = 0, readFail = 0, bytesOut = 0, xfbins = 0, xfbinFail = 0, tex = 0, texOk = 0, models = 0, modelsOk = 0;
    std::map<std::string, uint64_t> fails;
    NudStats st;
    for (size_t a = 0; a < vfs.archiveCount(); ++a) {
        const auto &arc = vfs.archive(a);
        uint32_t limit = maxEntriesPerArchive > 0 ? uint32_t(maxEntriesPerArchive) : UINT32_MAX;
        uint32_t count = uint32_t(std::min<size_t>(limit, arc.info.entries.size()));
        // Spread samples across the archive instead of only the first entries.
        for (uint32_t k = 0; k < count; ++k) {
            uint32_t e = uint32_t(uint64_t(k) * arc.info.entries.size() / count);
            const auto &ent = arc.info.entries[e];
            std::string name = ent.name;
            bool isXfbin = name.size() > 6 && name.compare(name.size() - 6, 6, ".xfbin") == 0;
            if (!isXfbin || ent.extractSize > (256u << 20)) continue;
            std::vector<uint8_t> out; std::string err;
            if (!vfs.read(VfsRef{uint32_t(a), e}, out, err)) { ++readFail; fails[err]++; continue; }
            ++read; bytesOut += out.size();
            Xfbin x;
            ++xfbins;
            if (!parseXfbin(out, x, err)) { ++xfbinFail; fails[err]++; continue; }
            for (auto *ch : x.ofType("nuccChunkTexture")) {
                std::vector<NutTexture> ts;
                if (!parseTextureChunk(out.data(), out.size(), ch->dataOffset, ch->dataSize, ts, err)) { fails[err]++; continue; }
                for (auto &t : ts) { ++tex; if (t.format != TexFormat::Unknown && texLevelSize(t.format, t.width, t.height) == t.mipSizes[0]) ++texOk; }
            }
            for (auto *ch : x.ofType("nuccChunkClump")) {
                ++clumps;
                Skeleton sk;
                if (parseClump(x, out, *ch, sk, err)) { ++clumpsOk; bones += sk.bones.size(); } else fails[err]++;
            }
            for (auto *ch : x.ofType("nuccChunkModel")) {
                ++models;
                const uint8_t *d = out.data() + ch->dataOffset, *nd = nullptr;
                for (uint32_t i = 0; i + 4 <= ch->dataSize && i < 0x200; ++i) if (!std::memcmp(d + i, "NDP3", 4)) { nd = d + i; break; }
                NudMesh m;
                if (nd && parseNud(nd, ch->dataSize - uint64_t(nd - d), m, err, &st)) ++modelsOk; else fails[nd ? err : "tanpa NDP3"]++;
            }
        }
    }
    j.kvu("xfbinRead", read).kvu("readFailed", readFail).kvu("bytesDecoded", bytesOut).kvu("xfbinParsed", xfbins - xfbinFail);
    j.kvu("xfbinParseFailed", xfbinFail).kvu("textures", tex).kvu("texturesKnownFormat", texOk);
    j.kvu("models", models).kvu("modelsDecoded", modelsOk).kvu("vertices", st.verts).kvu("triangles", st.tris);
    j.kvu("clumps", clumps).kvu("clumpsDecoded", clumpsOk).kvu("bones", bones);
    j.key("failures").beginObject();
    for (auto &f : fails) j.kvu(f.first.c_str(), f.second);
    j.endObject();
    j.kvd("ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    j.endObject();
    return env->NewStringUTF(j.out().c_str());
}
