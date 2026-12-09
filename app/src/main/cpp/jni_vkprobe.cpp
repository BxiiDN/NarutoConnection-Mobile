// SPDX-License-Identifier: MIT
// JNI surface of libnscvkprobe.so. Only ever called inside the isolated ":gpuprobe"
// process, so a crashing third-party driver cannot take the launcher down.
#include <jni.h>

#include <string>

#include "vkprobe/vk_probe.h"

namespace {
std::string str(JNIEnv *env, jstring s) {
    if (!s) return {};
    const char *c = env->GetStringUTFChars(s, nullptr);
    std::string r = c ? c : "";
    env->ReleaseStringUTFChars(s, c);
    return r;
}
}  // namespace

extern "C" JNIEXPORT jstring JNICALL Java_com_bxiidn_narutoconnection_nativebridge_VkProbe_run(
    JNIEnv *env, jclass, jboolean custom, jstring nativeLibDir, jstring driverDir, jstring driverName, jstring tmpDir,
    jint workloadMiB, jint iterations) {
    vkprobe::Request r;
    r.custom = custom == JNI_TRUE;
    r.nativeLibDir = str(env, nativeLibDir);
    r.driverDir = str(env, driverDir);
    r.driverName = str(env, driverName);
    r.tmpDir = str(env, tmpDir);
    r.workloadMiB = unsigned(workloadMiB > 0 ? workloadMiB : 32);
    r.iterations = unsigned(iterations > 0 ? iterations : 20);
    return env->NewStringUTF(vkprobe::run(r).c_str());
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_bxiidn_narutoconnection_nativebridge_VkProbe_hasAdrenotools(JNIEnv *, jclass) {
#if defined(__ANDROID__) && defined(__aarch64__) && defined(NSC_HAVE_ADRENOTOOLS)
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}
