// SPDX-License-Identifier: MIT
// Android runtime: render thread on an ANativeWindow, surface lifecycle, input, AAudio, diagnostics,
// thermal governor. The scene is procedural engine test content (checker ground, box pillars, an abstract
// two-bone figure) used to exercise skinning, camera, collision and pacing on the device. No game assets.
#include <android/log.h>
#include <android/native_window_jni.h>
#include <dlfcn.h>
#include <jni.h>

#include <algorithm>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/anim/animation.h"
#include "engine/render/renderer.h"
#include "engine/runtime/audio.h"
#include "engine/runtime/collision.h"
#include "engine/runtime/diagnostics.h"
#include "engine/runtime/input.h"
#include "engine/runtime/jobs.h"
#include "engine/runtime/thermal.h"
#include "vkprobe/vk_probe.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "nsc-runtime", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "nsc-runtime", __VA_ARGS__)

static std::string str(JNIEnv *env, jstring s) {
    if (!s) return {};
    const char *c = env->GetStringUTFChars(s, nullptr);
    std::string r = c ? c : "";
    env->ReleaseStringUTFChars(s, c);
    return r;
}

namespace nsc {
namespace {

double nowS() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Scene {
    GpuMesh ground, box, figure;
    GpuTexture checker, grey, accent;
    std::vector<Aabb> pillars;
    std::vector<BoneTRS> bind;
    std::vector<int16_t> parents;
    std::vector<Mat4> inverseBind;
    Clip sway;
    float pos[3] = {0, 0.6f, 4};   // figure collision sphere centre
    float yaw = 0.6f, pitch = 0.35f, dist = 9;
    bool ready = false;
};

void addBox(std::vector<Vertex> &v, std::vector<uint32_t> &idx) {
    static const float n[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int f = 0; f < 6; ++f) {
        int a = f / 2, b = (a + 1) % 3, c = (a + 2) % 3;
        uint32_t base = uint32_t(v.size());
        for (int k = 0; k < 4; ++k) {
            Vertex q{}; q.pos[a] = n[f][a]; q.pos[b] = (k == 1 || k == 2) ? 1.f : -1.f; q.pos[c] = (k >= 2) ? 1.f : -1.f;
            for (int j = 0; j < 3; ++j) { q.pos[j] *= 0.5f; q.normal[j] = n[f][j]; }
            q.uv[0] = (k == 1 || k == 2) ? 1.f : 0.f; q.uv[1] = k >= 2 ? 1.f : 0.f;
            v.push_back(q);
        }
        for (uint32_t t : {0u, 1u, 2u, 0u, 2u, 3u}) idx.push_back(base + t);
    }
}

bool buildScene(Renderer &r, Scene &s, std::string &err) {
    // Checker texture 64x64.
    std::vector<uint8_t> tex(64 * 64 * 4);
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
        bool on = ((x / 8) ^ (y / 8)) & 1; uint8_t c = on ? 200 : 90;
        uint8_t *p = &tex[size_t(y * 64 + x) * 4]; p[0] = c; p[1] = c; p[2] = uint8_t(c + 20); p[3] = 255;
    }
    uint8_t grey[16] = {150, 150, 160, 255, 150, 150, 160, 255, 150, 150, 160, 255, 150, 150, 160, 255};
    uint8_t acc[16] = {230, 120, 40, 255, 230, 120, 40, 255, 230, 120, 40, 255, 230, 120, 40, 255};
    if (!r.uploadRgba(tex.data(), 64, 64, s.checker, err) || !r.uploadRgba(grey, 2, 2, s.grey, err) ||
        !r.uploadRgba(acc, 2, 2, s.accent, err)) return false;
    std::vector<Vertex> v; std::vector<uint32_t> i;
    for (int k = 0; k < 4; ++k) {
        float x = (k == 1 || k == 2) ? 20.f : -20.f, z = k >= 2 ? 20.f : -20.f;
        Vertex q{{x, 0, z}, {0, 1, 0}, {x / 4, z / 4}}; v.push_back(q);
    }
    for (uint32_t t : {0u, 2u, 1u, 0u, 3u, 2u}) i.push_back(t);
    if (!r.uploadMesh(v, i, s.ground, err)) return false;
    v.clear(); i.clear(); addBox(v, i);
    if (!r.uploadMesh(v, i, s.box, err)) return false;
    // Figure: two-bone column (lower 0..1, upper 1..2 in y), 4 sides, skinned.
    v.clear(); i.clear();
    const int seg = 8;
    for (int k = 0; k <= seg; ++k) {
        float y = 2.0f * float(k) / seg;
        for (int side = 0; side < 4; ++side) {
            float a = float(side) * float(M_PI) / 2;
            Vertex q{{0.3f * std::cos(a), y, 0.3f * std::sin(a)}, {std::cos(a), 0, std::sin(a)}, {0.5f, 0.5f}};
            q.bones[0] = y < 1.0f ? 0 : 1; q.weights[0] = 1;
            v.push_back(q);
        }
    }
    for (uint32_t k = 0; k < uint32_t(seg); ++k)
        for (uint32_t side = 0; side < 4; ++side) {
            uint32_t a = k * 4 + side, b = k * 4 + (side + 1) % 4, c = a + 4, d = b + 4;
            for (uint32_t t : {a, b, d, a, d, c}) i.push_back(t);
        }
    if (!r.uploadMesh(v, i, s.figure, err)) return false;
    s.bind.assign(2, BoneTRS{}); s.bind[1].t[1] = 1;
    s.parents = {-1, 0};
    std::vector<Mat4> w; worldFromLocal(s.parents, s.bind, w);
    s.inverseBind.resize(2);
    for (int k = 0; k < 2; ++k) invertAffine(w[size_t(k)], s.inverseBind[size_t(k)]);
    s.sway.duration = 2; s.sway.loop = true;
    Track t; t.bone = 1; t.channel = Channel::Rotation; t.times = {0, 1, 2};
    float a0[3] = {0, 0, -25}, a1[3] = {0, 0, 25};
    Quat q0 = quatFromEulerZYXDeg(a0), q1 = quatFromEulerZYXDeg(a1);
    t.values = {{q0.x, q0.y, q0.z, q0.w}, {q1.x, q1.y, q1.z, q1.w}, {q0.x, q0.y, q0.z, q0.w}};
    s.sway.tracks.push_back(t);
    s.pillars = {{{-4, 0, -4}, {-2, 3, -2}}, {{3, 0, -1}, {4, 2, 3}}, {{-1, 0, 6}, {1, 1.5f, 7}}};
    s.ready = true;
    return true;
}

void destroyScene(Renderer &r, Scene &s) {
    if (!s.ready) return;
    for (GpuMesh *m : {&s.ground, &s.box, &s.figure}) r.destroy(*m);
    for (GpuTexture *t : {&s.checker, &s.grey, &s.accent}) r.destroy(*t);
    s.ready = false;
}

struct Runtime {
    std::mutex m;
    std::condition_variable cv;
    std::thread th;
    std::atomic<bool> quit{false}, paused{false};
    ANativeWindow *window = nullptr;      // owned (acquired) while set
    uint32_t winW = 0, winH = 0;
    bool windowDirty = false;
    PFN_vkGetInstanceProcAddr gipa = nullptr;
    void *driverLib = nullptr;
    RenderSettings user;
    bool thermalAuto = true;
    std::string cachePath, status = "menunggu surface", diag = "{}";
    InputState input;
    Mixer mixer{48000};
    AudioOutput audio;
    std::string audioErr;
    std::unique_ptr<JobPool> pool;
    std::unique_ptr<AssetCache> cache;
};
Runtime *g_rt = nullptr;

void renderLoop(Runtime *rt) {
    Renderer r; Scene sc; ANativeWindow *cur = nullptr;
    FrameStats fs(240); SystemSampler sampler; SystemSample sys; ThermalGovernor gov; AndroidThermal athermal;
    double lastHeadroom = -1; int lastStatus = -1;
    double last = nowS(), lastDiag = 0, animT = 0; int appliedLevel = 0;
    RenderSettings active = rt->user;
    std::string err;
    while (!rt->quit) {
        {
            std::unique_lock<std::mutex> l(rt->m);
            rt->cv.wait(l, [&] { return rt->quit || rt->windowDirty || (!rt->paused && rt->window); });
            if (rt->quit) break;
            if (rt->windowDirty) {
                rt->windowDirty = false;
                if (cur != rt->window || !rt->window) {
                    destroyScene(r, sc); r.savePipelineCache(); r.shutdown(); cur = nullptr;
                    if (rt->window) {
                        if (r.init(rt->gipa, rt->window, rt->winW, rt->winH, active, rt->cachePath, err) && buildScene(r, sc, err)) {
                            cur = rt->window; rt->status = "berjalan: " + r.device().name + " / " + r.device().driver;
                            LOGI("renderer siap %ux%u internal %ux%u", rt->winW, rt->winH, r.internalWidth(), r.internalHeight());
                        } else { rt->status = "renderer gagal: " + err; LOGE("%s", rt->status.c_str()); destroyScene(r, sc); r.shutdown(); }
                    }
                } else if (!r.resize(rt->winW, rt->winH, err)) rt->status = "resize gagal: " + err;
                last = nowS();
                continue;
            }
        }
        if (!cur || !sc.ready) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); continue; }
        double t = nowS(), dt = std::min(0.1, t - last); last = t;
        fs.add(dt * 1000.0);
        animT += dt;
        // Input -> camera + movement.
        InputSnapshot in = rt->input.take();
        sc.yaw -= in.dragDx * 0.005f + in.axes[2] * float(dt) * 2.0f;
        sc.pitch = std::clamp(sc.pitch + in.dragDy * 0.004f + in.axes[3] * float(dt) * 1.5f, 0.05f, 1.4f);
        sc.dist = std::clamp(sc.dist - in.pinch * 0.02f + (in.axes[5] - in.axes[4]) * float(dt) * 6.0f, 3.0f, 25.0f);
        float fx = -std::sin(sc.yaw), fz = -std::cos(sc.yaw), rxv = -fz, rzv = fx;
        float mv[3] = {(rxv * in.axes[0] - fx * in.axes[1]) * 4.0f * float(dt), -0.2f * float(dt),
                       (rzv * in.axes[0] - fz * in.axes[1]) * 4.0f * float(dt)};
        moveSphere(sc.pos, 0.6f, mv, sc.pillars, 0.0f);
        sc.pos[0] = std::clamp(sc.pos[0], -19.f, 19.f); sc.pos[2] = std::clamp(sc.pos[2], -19.f, 19.f);
        // Camera.
        float at[3] = {sc.pos[0], sc.pos[1] + 0.8f, sc.pos[2]};
        float eye[3] = {at[0] + sc.dist * std::cos(sc.pitch) * std::sin(sc.yaw), at[1] + sc.dist * std::sin(sc.pitch),
                        at[2] + sc.dist * std::cos(sc.pitch) * std::cos(sc.yaw)};
        float up[3] = {0, 1, 0}, proj[16], view[16], vp[16];
        uint32_t iw = r.internalWidth(), ih = r.internalHeight();
        mat4Perspective(1.0f, ih ? float(iw) / float(ih) : 1.6f, 0.1f, 200.f, proj);
        mat4LookAt(eye, at, up, view); mat4Mul(proj, view, vp);
        // Animation.
        std::vector<BoneTRS> pose; std::vector<Mat4> w; std::vector<float> pal;
        sampleClip(sc.sway, float(animT), sc.bind, pose);
        worldFromLocal(sc.parents, pose, w); skinPalette(w, sc.inverseBind, pal);
        std::vector<DrawItem> items;
        DrawItem g{&sc.ground, &sc.checker, {}, {1, 1, 1, 1}}; mat4Identity(g.model); items.push_back(g);
        for (auto &b : sc.pillars) {
            DrawItem d{&sc.box, &sc.grey, {}, {1, 1, 1, 1}}; mat4Identity(d.model);
            for (int k = 0; k < 3; ++k) { d.model[k * 5] = b.max[k] - b.min[k]; d.model[12 + k] = 0.5f * (b.max[k] + b.min[k]); }
            items.push_back(d);
        }
        DrawItem f{&sc.figure, &sc.accent, {}, {1, 1, 1, 1}, 0}; mat4Identity(f.model);
        f.model[12] = sc.pos[0]; f.model[13] = sc.pos[1] - 0.6f; f.model[14] = sc.pos[2];
        items.push_back(f);
        float clear[4] = {0.10f, 0.12f, 0.16f, 1}, light[4] = {-0.4f, -1.0f, -0.3f, 1};
        if (!r.drawFrame(vp, items, clear, light, err, &pal)) {
            if (err.find("usang") != std::string::npos && r.resize(rt->winW, rt->winH, err)) continue;
            rt->status = "frame gagal: " + err; LOGE("%s", rt->status.c_str());
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        // Diagnostics + thermal governor (2 Hz).
        if (t - lastDiag >= 0.5) {
            lastDiag = t;
            sampler.sample(sys, t);
            ThermalInputs ti;
            ti.cpuC = sys.cpuMaxC; ti.gpuC = sys.gpuMaxC; ti.skinC = sys.skinMaxC; ti.batteryC = sys.batteryC;
            ti.status = athermal.status();
            ti.headroom = athermal.headroom(10);   // 10 s forecast; NaN (-1) if polled faster than the platform allows
            if (ti.headroom >= 0) lastHeadroom = ti.headroom;
            lastStatus = ti.status;
            int level = rt->thermalAuto ? gov.update(ti, t) : 0;
            if (level != appliedLevel) {
                RenderSettings ns = rt->user;
                ns.fpsCap = gov.fpsCap(rt->user.fpsCap); ns.renderScale = gov.renderScale(rt->user.renderScale);
                if (r.applySettings(ns, err)) { active = ns; appliedLevel = level; LOGI("termal level %d: %d FPS, skala %.2f", level, ns.fpsCap, double(ns.renderScale)); }
            }
            std::string j = toJson(sys, fs, active.fpsCap, active.renderScale, appliedLevel);
            char extra[512];
            snprintf(extra, sizeof extra, ",\"internalW\":%u,\"internalH\":%u,\"frames\":%llu,\"audio\":%s,\"audioFrames\":%llu,"
                     "\"cacheBudgetMiB\":%llu,\"workers\":%u,\"thermalReason\":\"%s\",\"thermalStatus\":%d,\"headroom\":%.2f}", iw, ih, (unsigned long long)r.framesRendered(),
                     rt->audio.running() ? "true" : "false", (unsigned long long)rt->mixer.framesRendered(),
                     (unsigned long long)(rt->cache ? assetBudgetForRam(sys.memTotalBytes) >> 20 : 0), rt->pool ? rt->pool->workers() : 0u, gov.reason(), lastStatus, lastHeadroom);
            j.pop_back(); j += extra;
            std::lock_guard<std::mutex> l(rt->m);
            rt->diag = j;
        }
    }
    destroyScene(r, sc);
    r.savePipelineCache();
    r.shutdown();
}

}  // namespace
}  // namespace nsc

using namespace nsc;

#define JFN(name) extern "C" JNIEXPORT
#define JCLS(name) Java_com_bxiidn_narutoconnection_nativebridge_EngineRuntime_##name

JFN() jstring JNICALL JCLS(nativeStart)(JNIEnv *env, jclass, jboolean custom, jstring nativeLibDir, jstring driverDir,
                                        jstring driverName, jstring tmpDir, jstring cachePath, jfloat renderScale,
                                        jint fpsCap, jint mipSkip, jboolean aspect, jboolean thermalAuto) {
    if (g_rt) return env->NewStringUTF("");
    vkprobe::Request q;
    q.custom = custom == JNI_TRUE; q.nativeLibDir = str(env, nativeLibDir); q.driverDir = str(env, driverDir);
    q.driverName = str(env, driverName); q.tmpDir = str(env, tmpDir);
    std::string err;
    void *lib = vkprobe::openDriver(q, err);
    if (!lib) return env->NewStringUTF(("driver: " + err).c_str());
    auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
    if (!gipa) return env->NewStringUTF("vkGetInstanceProcAddr tidak diekspor");
    auto *rt = new Runtime();
    rt->gipa = gipa; rt->driverLib = lib; rt->cachePath = str(env, cachePath);
    rt->user.renderScale = renderScale; rt->user.fpsCap = fpsCap; rt->user.textureMipSkip = mipSkip;
    rt->user.keepAspect16x10 = aspect == JNI_TRUE; rt->thermalAuto = thermalAuto == JNI_TRUE;
    unsigned hw = std::thread::hardware_concurrency();
    rt->pool.reset(new JobPool(hw > 2 ? std::min(4u, hw - 2) : 1));   // leave cores for render + audio threads
    SystemSample s0; SystemSampler().sample(s0, 0);
    rt->cache.reset(new AssetCache(assetBudgetForRam(s0.memTotalBytes)));
    if (!rt->audio.start(rt->mixer, rt->audioErr)) LOGE("audio: %s", rt->audioErr.c_str());
    g_rt = rt;
    rt->th = std::thread(renderLoop, rt);
    return env->NewStringUTF("");
}

JFN() void JNICALL JCLS(nativeSurface)(JNIEnv *env, jclass, jobject surface, jint w, jint h) {
    if (!g_rt) return;
    ANativeWindow *nw = surface ? ANativeWindow_fromSurface(env, surface) : nullptr;
    std::unique_lock<std::mutex> l(g_rt->m);
    if (nw && nw == g_rt->window) ANativeWindow_release(nw);   // same window: only the size changed
    else {
        if (g_rt->window) {
            // Surface replaced or destroyed: the render thread must drop it before we release it.
            ANativeWindow *old = g_rt->window;
            g_rt->window = nullptr; g_rt->windowDirty = true; g_rt->cv.notify_all();
            l.unlock();
            for (int k = 0; k < 400; ++k) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); std::lock_guard<std::mutex> g(g_rt->m); if (!g_rt->windowDirty) break; }
            l.lock();
            ANativeWindow_release(old);
        }
        g_rt->window = nw;
    }
    g_rt->winW = uint32_t(w); g_rt->winH = uint32_t(h); g_rt->windowDirty = true;
    g_rt->cv.notify_all();
}

JFN() void JNICALL JCLS(nativePause)(JNIEnv *, jclass, jboolean p) {
    if (!g_rt) return;
    g_rt->paused = p == JNI_TRUE;
    g_rt->mixer.setMasterGain(p ? 0.0f : 1.0f);
    g_rt->cv.notify_all();
}

JFN() void JNICALL JCLS(nativeTouches)(JNIEnv *env, jclass, jintArray ids, jfloatArray xy, jint n) {
    if (!g_rt || n < 0) return;
    jint idb[InputSnapshot::kMaxTouches]; jfloat xyb[InputSnapshot::kMaxTouches * 2];
    n = std::min<jint>(n, InputSnapshot::kMaxTouches);
    if (n) { env->GetIntArrayRegion(ids, 0, n, idb); env->GetFloatArrayRegion(xy, 0, n * 2, xyb); }
    g_rt->input.touches(reinterpret_cast<int32_t *>(idb), xyb, n);
}
JFN() void JNICALL JCLS(nativeAxis)(JNIEnv *, jclass, jint i, jfloat v) { if (g_rt) g_rt->input.axis(i, v); }
JFN() void JNICALL JCLS(nativeButton)(JNIEnv *, jclass, jint bit, jboolean down) { if (g_rt) g_rt->input.button(bit, down == JNI_TRUE); }

JFN() void JNICALL JCLS(nativeTone)(JNIEnv *, jclass, jfloat hz) {
    if (!g_rt) return;
    g_rt->mixer.play(std::make_shared<const std::vector<float>>(makeTone(48000, hz, 0.15f, 0.25f)), 1.0f, false);
}

JFN() jstring JNICALL JCLS(nativeDiagnostics)(JNIEnv *env, jclass) {
    if (!g_rt) return env->NewStringUTF("{}");
    std::lock_guard<std::mutex> l(g_rt->m);
    std::string j = g_rt->diag;
    std::string esc; for (char c : g_rt->status + (g_rt->audioErr.empty() ? "" : " | audio: " + g_rt->audioErr)) { if (c == '"' || c == '\\') esc += '\\'; esc += c; }
    if (j.size() > 2) { j.pop_back(); j += ",\"status\":\"" + esc + "\"}"; }
    else j = "{\"status\":\"" + esc + "\"}";
    return env->NewStringUTF(j.c_str());
}

JFN() void JNICALL JCLS(nativeStop)(JNIEnv *, jclass) {
    Runtime *rt = g_rt;
    if (!rt) return;
    { std::lock_guard<std::mutex> l(rt->m); rt->quit = true; }
    rt->cv.notify_all();
    rt->th.join();
    rt->audio.stop();
    if (rt->window) ANativeWindow_release(rt->window);
    g_rt = nullptr;
    delete rt;
}
