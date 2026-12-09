// SPDX-License-Identifier: MIT
// JNI surface of libnscore.so. Every function takes a file descriptor that Kotlin
// obtained through the Storage Access Framework, so no raw path access is needed.
#include <jni.h>

#include <string>
#include <vector>

#include "nscore/assets.h"
#include "nscore/cpk.h"
#include "nscore/elf.h"
#include "nscore/pe.h"

using namespace nscore;

namespace {
jstring js(JNIEnv *env, const std::string &s) { return env->NewStringUTF(s.c_str()); }

std::vector<std::string> strings(JNIEnv *env, jobjectArray arr) {
    std::vector<std::string> v;
    if (!arr) return v;
    jsize n = env->GetArrayLength(arr);
    for (jsize i = 0; i < n; ++i) {
        auto s = static_cast<jstring>(env->GetObjectArrayElement(arr, i));
        const char *c = env->GetStringUTFChars(s, nullptr);
        v.emplace_back(c ? c : "");
        env->ReleaseStringUTFChars(s, c);
        env->DeleteLocalRef(s);
    }
    return v;
}

std::string badFd() { return R"({"valid":false,"error":"Deskriptor file tidak valid."})"; }
}  // namespace

#define NC(name) Java_com_bxiidn_narutoconnection_nativebridge_NativeCore_##name

extern "C" {

JNIEXPORT jstring JNICALL NC(abiInfo)(JNIEnv *env, jclass) {
    Json j;
    j.beginObject();
#if defined(__aarch64__)
    j.kv("abi", "arm64-v8a").kvb("aarch64", true);
#elif defined(__x86_64__)
    j.kv("abi", "x86_64").kvb("aarch64", false);
#else
    j.kv("abi", "lain").kvb("aarch64", false);
#endif
#ifdef __ANDROID_API__
    j.kvi("ndkApiLevel", __ANDROID_API__);
#endif
    j.kv("compiler", __VERSION__).kv("library", "libnscore.so").endObject();
    return js(env, j.out());
}

JNIEXPORT jstring JNICALL NC(auditPe)(JNIEnv *env, jclass, jint fd) {
    FdReader r(fd);
    if (!r.ok()) return js(env, badFd());
    return js(env, peInfoToJson(auditPe(r)));
}

JNIEXPORT jstring JNICALL NC(auditElf)(JNIEnv *env, jclass, jint fd, jobjectArray want) {
    FdReader r(fd);
    if (!r.ok()) return js(env, badFd());
    return js(env, elfInfoToJson(auditElf(r, strings(env, want))));
}

JNIEXPORT jstring JNICALL NC(scanMarkers)(JNIEnv *env, jclass, jint fd, jobjectArray markers, jlong maxBytes) {
    FdReader r(fd);
    if (!r.ok()) return js(env, badFd());
    auto res = scanMarkers(r, strings(env, markers), uint64_t(maxBytes));
    Json j;
    j.beginObject();
    for (auto &kv : res) j.kvu(kv.first.c_str(), kv.second);
    j.endObject();
    return js(env, j.out());
}

JNIEXPORT jstring JNICALL NC(cpkSummary)(JNIEnv *env, jclass, jint fd, jint maxEntries) {
    FdReader r(fd);
    if (!r.ok()) return js(env, badFd());
    return js(env, cpkSummaryJson(openCpk(r), size_t(maxEntries < 0 ? 0 : maxEntries)));
}

JNIEXPORT jstring JNICALL NC(assetProbe)(JNIEnv *env, jclass, jint fd, jint perExt, jboolean deep) {
    FdReader r(fd);
    if (!r.ok()) return js(env, badFd());
    return js(env, assetProbeJson(r, unsigned(perExt < 1 ? 1 : perExt), deep == JNI_TRUE));
}

JNIEXPORT jstring JNICALL NC(inspectXfbin)(JNIEnv *env, jclass, jint fd) {
    FdReader r(fd);
    if (!r.ok()) return js(env, badFd());
    XfbinInfo x = inspectXfbin(r);
    Json j;
    j.beginObject().kvb("magicOk", x.magicOk).kvu("version", x.version).kvb("tableParsed", x.tableParsed).kv("note", x.note);
    j.key("chunkTypes").beginArray();
    for (auto &t : x.chunkTypes) j.str(t);
    j.endArray().key("filePaths").beginArray();
    for (auto &p : x.filePaths) j.str(p);
    j.endArray().endObject();
    return js(env, j.out());
}

JNIEXPORT jstring JNICALL NC(identifyMagic)(JNIEnv *env, jclass, jbyteArray bytes) {
    jsize n = env->GetArrayLength(bytes);
    std::vector<uint8_t> b(static_cast<size_t>(n));
    env->GetByteArrayRegion(bytes, 0, n, reinterpret_cast<jbyte *>(b.data()));
    return js(env, identifyMagic(b.data(), b.size()));
}

}  // extern "C"
