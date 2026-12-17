// SPDX-License-Identifier: MIT
// Android runtime: render thread on an ANativeWindow, surface lifecycle, input, AAudio, diagnostics,
// thermal governor, saves, mod overlay, asset manager, particles and the generic fight mode. The scene is
// procedural engine test content (checker ground, box pillars, abstract two-bone figures) plus the user's own
// OBJ/TGA/WAV files from the engine asset folder. Mode 2 shows models/stages from the user's own game files (game_viewer).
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
#include "engine/asset/asset_manager.h"
#include "engine/game/combat.h"
#include "engine/render/renderer.h"
#include "engine/runtime/audio.h"
#include "engine/runtime/collision.h"
#include "engine/runtime/diagnostics.h"
#include "engine/runtime/game_viewer.h"
#include "engine/runtime/input.h"
#include "engine/runtime/jobs.h"
#include "engine/runtime/particles.h"
#include "engine/runtime/savestate.h"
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
    GpuMesh ground, box, figure, quad;
    GpuTexture checker, grey, accent, blue, glow;
    std::vector<Aabb> pillars;
    std::vector<BoneTRS> bind;
    std::vector<int16_t> parents;
    std::vector<Mat4> inverseBind;
    Clip sway;
    float pos[3] = {0, 0.6f, 4};   // explore figure collision sphere centre
    float yaw = 0.6f, pitch = 0.35f, dist = 9;
    // User props from the engine asset folder (OBJ + optional TGA of the same name).
    struct Prop { GpuMesh mesh; GpuTexture tex; bool hasTex = false; float model[16]; std::string name; };
    std::vector<Prop> props;
    bool ready = false;
};

// Segment a->b against an axis-aligned box (slab test).
static bool segmentHitsBox(const float a[3], const float b[3], const float mn[3], const float mx[3]) {
    float t0 = 0, t1 = 1;
    for (int k = 0; k < 3; ++k) {
        float d = b[k] - a[k];
        if (std::fabs(d) < 1e-6f) { if (a[k] < mn[k] || a[k] > mx[k]) return false; continue; }
        float u = (mn[k] - a[k]) / d, v = (mx[k] - a[k]) / d;
        if (u > v) std::swap(u, v);
        t0 = std::max(t0, u); t1 = std::min(t1, v);
        if (t0 > t1) return false;
    }
    return true;
}

// Unit quad in the XY plane (normal +Z), centred, for bars and billboards.
void addQuad(std::vector<Vertex> &v, std::vector<uint32_t> &idx) {
    float p[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
    for (int k = 0; k < 4; ++k) v.push_back({{p[k][0], p[k][1], 0}, {0, 0, 1}, {p[k][0] + 0.5f, 0.5f - p[k][1]}});
    for (uint32_t t : {0u, 1u, 2u, 0u, 2u, 3u}) idx.push_back(t);
}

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

bool solid(Renderer &r, uint8_t R, uint8_t G, uint8_t B, GpuTexture &t, std::string &err) {
    uint8_t px[16];
    for (int k = 0; k < 4; ++k) { px[k * 4] = R; px[k * 4 + 1] = G; px[k * 4 + 2] = B; px[k * 4 + 3] = 255; }
    return r.uploadRgba(px, 2, 2, t, err);
}

bool buildScene(Renderer &r, Scene &s, std::string &err) {
    // Checker texture 64x64.
    std::vector<uint8_t> tex(64 * 64 * 4);
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
        bool on = ((x / 8) ^ (y / 8)) & 1; uint8_t c = on ? 200 : 90;
        uint8_t *p = &tex[size_t(y * 64 + x) * 4]; p[0] = c; p[1] = c; p[2] = uint8_t(c + 20); p[3] = 255;
    }
    if (!r.uploadRgba(tex.data(), 64, 64, s.checker, err) || !solid(r, 150, 150, 160, s.grey, err) ||
        !solid(r, 230, 120, 40, s.accent, err) || !solid(r, 60, 120, 230, s.blue, err) || !solid(r, 255, 230, 160, s.glow, err)) return false;
    std::vector<Vertex> v; std::vector<uint32_t> i;
    for (int k = 0; k < 4; ++k) {
        float x = (k == 1 || k == 2) ? 20.f : -20.f, z = k >= 2 ? 20.f : -20.f;
        Vertex q{{x, 0, z}, {0, 1, 0}, {x / 4, z / 4}}; v.push_back(q);
    }
    for (uint32_t t : {0u, 2u, 1u, 0u, 3u, 2u}) i.push_back(t);
    if (!r.uploadMesh(v, i, s.ground, err)) return false;
    v.clear(); i.clear(); addBox(v, i);
    if (!r.uploadMesh(v, i, s.box, err)) return false;
    v.clear(); i.clear(); addQuad(v, i);
    if (!r.uploadMesh(v, i, s.quad, err)) return false;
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
    for (GpuMesh *m : {&s.ground, &s.box, &s.figure, &s.quad}) r.destroy(*m);
    for (GpuTexture *t : {&s.checker, &s.grey, &s.accent, &s.blue, &s.glow}) r.destroy(*t);
    for (auto &p : s.props) { r.destroy(p.mesh); if (p.hasTex) r.destroy(p.tex); }
    s.props.clear();
    s.ready = false;
}

// Uploads a user OBJ (and same-name TGA) as a prop, scaled to fit 2 m and placed on the ground.
bool addProp(Renderer &r, Scene &s, AssetManager &am, const std::string &rel, float x, float z, std::string &err) {
    auto m = am.mesh(rel, err);
    if (!m) return false;
    std::vector<Vertex> v(m->vertexCount());
    for (size_t k = 0; k < v.size(); ++k) {
        for (int j = 0; j < 3; ++j) { v[k].pos[j] = m->pos[k * 3 + size_t(j)]; v[k].normal[j] = m->normal[k * 3 + size_t(j)]; }
        v[k].uv[0] = m->uv[k * 2]; v[k].uv[1] = m->uv[k * 2 + 1];
    }
    Scene::Prop p; p.name = rel;
    if (!r.uploadMesh(v, m->idx, p.mesh, err)) return false;
    std::string tga = rel.substr(0, rel.rfind('.')) + ".tga", e2;
    if (auto im = am.image(tga, e2)) p.hasTex = r.uploadRgba(im->rgba.data(), im->width, im->height, p.tex, e2);
    float ext = std::max({m->bmax[0] - m->bmin[0], m->bmax[1] - m->bmin[1], m->bmax[2] - m->bmin[2], 1e-3f});
    float sc = 2.0f / ext;
    mat4Identity(p.model);
    p.model[0] = p.model[5] = p.model[10] = sc;
    p.model[12] = x - (m->bmin[0] + m->bmax[0]) * 0.5f * sc;
    p.model[13] = -m->bmin[1] * sc;
    p.model[14] = z - (m->bmin[2] + m->bmax[2]) * 0.5f * sc;
    s.props.push_back(p);
    return true;
}

// Component checklist for the interactive runtime test (shown by the overlay; written to the report).
struct Checks {
    bool frames = false, shadows = false, bloom = false, fxaa = false, particles = false, transparency = false;
    bool touch = false, gamepad = false, audio = false, saveLoaded = false, saveWritten = false;
    bool modOverlay = false, userAssets = false, hit = false, block = false, skill = false, special = false, ko = false;
    bool camera = false, thermalApi = false, animation = false;
    std::string json() const {
        std::string j = "{";
        auto add = [&](const char *k, bool v) { if (j.size() > 1) j += ","; j += "\""; j += k; j += "\":"; j += v ? "true" : "false"; };
        add("frames", frames); add("shadows", shadows); add("bloom", bloom); add("fxaa", fxaa); add("particles", particles);
        add("transparency", transparency); add("animation", animation); add("camera", camera); add("touch", touch); add("gamepad", gamepad);
        add("audio", audio); add("saveLoaded", saveLoaded); add("saveWritten", saveWritten); add("modOverlay", modOverlay);
        add("userAssets", userAssets); add("hit", hit); add("block", block); add("skill", skill); add("special", special); add("ko", ko);
        add("thermalApi", thermalApi);
        return j + "}";
    }
};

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
    float effects = 0.7f;                 // particle density multiplier
    bool thermalAuto = true;
    std::string cachePath, savePath, overlayPath, assetDir, status = "menunggu surface", diag = "{}";
    InputState input;
    Mixer mixer{48000};
    AudioOutput audio;
    std::string audioErr;
    std::unique_ptr<JobPool> pool;
    std::unique_ptr<AssetCache> cache;
    std::unique_ptr<AssetManager> assets;
    std::shared_ptr<VfsOverlay> overlay;
    SaveState save;
    std::atomic<bool> saveRequest{false};
    int playerArch = 0, opponentArch = 1, aiLevel = 1, startMode = 0;
    bool saveLoaded = false;
    // Game file viewer (mode 2): library mounted from the user's files, selection requests from the UI.
    std::shared_ptr<GameLibrary> lib;     // guarded by m
    std::atomic<int> viewCat{0}, viewDelta{0};
    std::atomic<bool> viewReq{false};
};
Runtime *g_rt = nullptr;

std::shared_ptr<const std::vector<float>> tone(float hz, float sec, float amp) {
    return std::make_shared<const std::vector<float>>(makeTone(48000, hz, sec, amp));
}

void renderLoop(Runtime *rt) {
    Renderer r; Scene sc; ANativeWindow *cur = nullptr;
    FrameStats fs(240); SystemSampler sampler; SystemSample sys; ThermalGovernor gov; AndroidThermal athermal;
    double lastHeadroom = -1; int lastStatus = -1;
    double last = nowS(), lastDiag = 0, animT = 0, lastSave = nowS(); int appliedLevel = 0;
    RenderSettings active = rt->user;
    std::string err;
    Checks ck;
    ck.saveLoaded = rt->saveLoaded; ck.modOverlay = rt->overlay && rt->overlay->size() > 0;
    // Fight mode state.
    int mode = int(rt->save.num("mode", rt->startMode));   // 0 explore, 1 fight (UI choice overrides below)
    if (rt->startMode >= 0) mode = rt->startMode;
    if (mode == 2 && rt->startMode != 2) mode = 0;   // the viewer is only entered explicitly
    Arena arena; arena.radius = 12;
    arena.obstacles = {{{-4, 0, -4}, {-2, 3, -2}}, {{3, 0, -1}, {4, 2, 3}}};
    auto archetype = [](int k) { return k == 1 ? archetypeBrawler() : archetypeStriker(); };
    std::unique_ptr<Match> match(new Match(archetype(rt->playerArch), archetype(rt->opponentArch), arena));
    FighterAI ai(rt->aiLevel, 99);
    FightCamera fcam;
    double fightAcc = 0, matchOverAt = -1;
    int wins = int(rt->save.num("fight.wins", 0)), losses = int(rt->save.num("fight.losses", 0));
    uint32_t prevButtons = 0;
    GameViewer gv; int viewIdx[2] = {0, 0}, viewCat = 0; bool viewLoad = true; std::string viewStatus = "menunggu file game";
    float vyaw = 0.6f, vpitch = 0.2f, vdist = 0;
    Material viewMat; viewMat.specular = 0.15f; viewMat.shininess = 24;
    // Particles: ambient fire (explore), hit sparks, projectile trail, charge aura.
    ParticleSystem ps(kMaxParticleQuads, 4242);
    EmitterDesc fire; fire.rate = 60 * rt->effects; fire.colorStart[0] = 1; fire.colorStart[1] = 0.55f; fire.colorStart[2] = 0.15f; fire.colorStart[3] = 1;
    fire.spread = 0.35f; fire.speedMin = 0.8f; fire.speedMax = 1.6f; fire.gravity[1] = 1.0f; fire.sizeStart = 0.5f; fire.sizeEnd = 0.1f;
    float firePos[3] = {-3, 3.05f, -3};
    int eFire = ps.addEmitter(fire, firePos);
    EmitterDesc spark; spark.rate = 0; spark.spread = 1.4f; spark.speedMin = 3; spark.speedMax = 7; spark.lifeMin = 0.2f; spark.lifeMax = 0.45f;
    spark.gravity[1] = -9; spark.sizeStart = 0.18f; spark.sizeEnd = 0.02f; spark.colorStart[1] = 0.9f; spark.colorStart[2] = 0.5f;
    float origin[3] = {0, 0, 0};
    int eSpark = ps.addEmitter(spark, origin);
    EmitterDesc trail; trail.rate = 0; trail.spread = 3.14f; trail.speedMin = 0.1f; trail.speedMax = 0.6f; trail.lifeMin = 0.2f; trail.lifeMax = 0.35f;
    trail.gravity[1] = 0; trail.sizeStart = 0.4f; trail.sizeEnd = 0.05f;
    trail.colorStart[0] = 0.4f; trail.colorStart[1] = 0.8f; trail.colorStart[2] = 1.0f; trail.colorEnd[0] = 0.1f; trail.colorEnd[1] = 0.3f; trail.colorEnd[2] = 1;
    int eTrail = ps.addEmitter(trail, origin);
    EmitterDesc aura = trail; aura.rate = 0; aura.spread = 0.6f; aura.speedMin = 1; aura.speedMax = 2.5f; aura.gravity[1] = 0.5f;
    aura.colorStart[0] = 0.6f; aura.colorStart[1] = 0.9f; aura.colorStart[2] = 1.0f;
    int eAura = ps.addEmitter(aura, origin);
    std::vector<ParticleVertex> pverts;
    // Sounds: user WAVs from the asset folder if present (sfx/hit.wav, sfx/block.wav, sfx/skill.wav), else tones.
    auto sound = [&](const char *rel, float hz) -> std::shared_ptr<const std::vector<float>> {
        std::string e;
        if (rt->assets) if (auto a = rt->assets->audio(rel, e)) return std::make_shared<const std::vector<float>>(a->stereo);
        return tone(hz, 0.12f, 0.3f);
    };
    auto sHit = sound("sfx/hit.wav", 520), sBlock = sound("sfx/block.wav", 260), sSkill = sound("sfx/skill.wav", 880), sKo = sound("sfx/ko.wav", 180);
    Material glass; glass.blend = BlendMode::Blend; glass.specular = 0.8f; glass.shininess = 64;
    Material emissive; emissive.unlit = true; emissive.emissive = 2.5f; emissive.blend = BlendMode::Opaque; emissive.castShadow = false;
    Material bar; bar.unlit = true; bar.blend = BlendMode::Opaque; bar.castShadow = false; bar.receiveShadow = false;
    Material shiny; shiny.specular = 0.6f; shiny.shininess = 48;
    Material fade; fade.blend = BlendMode::Blend; fade.castShadow = true;   // obstacles between the fight camera and a fighter
    sc.pos[0] = float(rt->save.num("explore.x", sc.pos[0])); sc.pos[2] = float(rt->save.num("explore.z", sc.pos[2]));
    sc.yaw = float(rt->save.num("camera.yaw", sc.yaw)); sc.pitch = float(rt->save.num("camera.pitch", sc.pitch));
    sc.dist = float(rt->save.num("camera.dist", sc.dist));
    auto writeSave = [&]() {
        rt->save.setNum("explore.x", sc.pos[0]); rt->save.setNum("explore.z", sc.pos[2]);
        rt->save.setNum("camera.yaw", sc.yaw); rt->save.setNum("camera.pitch", sc.pitch); rt->save.setNum("camera.dist", sc.dist);
        rt->save.setNum("fight.wins", wins); rt->save.setNum("fight.losses", losses); if (mode != 2) rt->save.setNum("mode", mode);
        std::string e;
        if (rt->save.save(rt->savePath, e)) ck.saveWritten = true; else LOGE("save: %s", e.c_str());
    };

    while (!rt->quit) {
        {
            std::unique_lock<std::mutex> l(rt->m);
            rt->cv.wait(l, [&] { return rt->quit || rt->windowDirty || rt->saveRequest || (!rt->paused && rt->window); });
            if (rt->quit) break;
            if (rt->saveRequest.exchange(false)) { l.unlock(); writeSave(); continue; }
            if (rt->windowDirty) {
                rt->windowDirty = false;
                if (cur != rt->window || !rt->window) {
                    gv.unload(r); viewLoad = true;
                    destroyScene(r, sc); r.savePipelineCache(); r.shutdown(); cur = nullptr;
                    if (rt->window) {
                        if (r.init(rt->gipa, rt->window, rt->winW, rt->winH, active, rt->cachePath, err) && buildScene(r, sc, err)) {
                            cur = rt->window; rt->status = "berjalan: " + r.device().name + " / " + r.device().driver;
                            LOGI("renderer siap %ux%u internal %ux%u transform permukaan 0x%x", rt->winW, rt->winH, r.internalWidth(), r.internalHeight(), r.surfaceTransform());
                            // User props (own licensed files): up to 3 OBJ from <assets>/models.
                            if (rt->assets) {
                                auto objs = rt->assets->list({".obj"});
                                for (size_t k = 0; k < objs.size() && k < 3; ++k) {
                                    std::string e;
                                    if (addProp(r, sc, *rt->assets, objs[k], -8.0f + 4.0f * float(k), 8.0f, e)) ck.userAssets = true;
                                    else LOGE("aset %s: %s", objs[k].c_str(), e.c_str());
                                }
                            }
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
        InputSnapshot in = rt->input.take();
        if (in.touchCount > 0) ck.touch = true;
        for (float a : in.axes) if (std::fabs(a) > 0.2f) ck.gamepad = true;
        uint32_t pressed = in.buttons & ~prevButtons;
        prevButtons = in.buttons;
        if (in.buttons) ck.gamepad = true;
        if (mode != 2 && (pressed & (1u << 7))) {   // SELECT: switch explore <-> fight (viewer stays a viewer)
            mode = 1 - mode;
            match.reset(new Match(archetype(rt->playerArch), archetype(rt->opponentArch), arena));
            matchOverAt = -1;
        }
        float camYawForInput = sc.yaw;
        std::vector<DrawItem> items;
        DrawItem g{&sc.ground, &sc.checker, {}, {1, 1, 1, 1}}; mat4Identity(g.model);
        if (mode != 2) items.push_back(g);
        static const std::vector<Aabb> noBoxes;
        const auto &boxes = mode == 2 ? noBoxes : mode == 1 ? arena.obstacles : sc.pillars;
        for (auto &b : boxes) {
            // Fight camera: an obstacle that cuts the line from the camera to either fighter is drawn
            // translucent so it cannot hide the duel (uses the previous frame's camera, one frame late).
            bool occludes = false;
            if (mode == 1 && match)
                for (int k = 0; k < 2 && !occludes; ++k) {
                    const float *fp = match->fighter(k).pos;
                    float tgt[3] = {fp[0], fp[1] + 1.0f, fp[2]};
                    occludes = segmentHitsBox(fcam.eye, tgt, b.min, b.max);
                }
            DrawItem d{&sc.box, &sc.grey, {}, {1, 1, 1, occludes ? 0.3f : 1.0f}, -1, occludes ? &fade : nullptr}; mat4Identity(d.model);
            for (int k = 0; k < 3; ++k) { d.model[k * 5] = b.max[k] - b.min[k]; d.model[12 + k] = 0.5f * (b.max[k] + b.min[k]); }
            items.push_back(d);
        }
        std::vector<float> pal;
        std::vector<BoneTRS> pose; std::vector<Mat4> w;
        float eye[3], at[3];
        // Skinned figure with a pose: upper-bone bend (deg about X = forward lean, about Z = sway).
        auto figure = [&](const GpuTexture *tex, const float p[3], float yawRad, float leanDeg, float swayDeg, float layDeg, const Material *mat) {
            std::vector<BoneTRS> ps = sc.bind;
            float e[3] = {leanDeg, 0, swayDeg};
            Quat q = quatFromEulerZYXDeg(e);
            ps[1].r = q;
            worldFromLocal(sc.parents, ps, w);
            int32_t base = int32_t(pal.size() / 16);
            std::vector<float> one; skinPalette(w, sc.inverseBind, one);
            pal.insert(pal.end(), one.begin(), one.end());
            DrawItem f{&sc.figure, tex, {}, {1, 1, 1, 1}, base, mat};
            float c = std::cos(yawRad), s = std::sin(yawRad), lc = std::cos(layDeg * float(M_PI) / 180), ls = std::sin(layDeg * float(M_PI) / 180);
            // model = T * Ry(yaw) * Rx(lay)
            mat4Identity(f.model);
            f.model[0] = c; f.model[2] = -s; f.model[8] = s; f.model[10] = c;
            float rx[16]; mat4Identity(rx); rx[5] = lc; rx[6] = ls; rx[9] = -ls; rx[10] = lc;
            mat4Mul(f.model, rx, f.model);
            f.model[12] = p[0]; f.model[13] = p[1]; f.model[14] = p[2];
            items.push_back(f);
        };
        auto billboardBar = [&](const float p[3], float width, float frac, const GpuTexture *tex, float tint[4], const float right[3], const float upv[3]) {
            DrawItem bg{&sc.quad, &sc.grey, {}, {0.1f, 0.1f, 0.1f, 1}, -1, &bar}, fg{&sc.quad, tex, {}, {tint[0], tint[1], tint[2], 1}, -1, &bar};
            for (DrawItem *d : {&bg, &fg}) {
                bool isFg = d == &fg;
                float wdt = isFg ? width * std::clamp(frac, 0.0f, 1.0f) : width + 0.04f, h = isFg ? 0.08f : 0.12f;
                float off = isFg ? -(width - wdt) * 0.5f : 0;
                mat4Identity(d->model);
                for (int k = 0; k < 3; ++k) {
                    d->model[k] = right[k] * wdt; d->model[4 + k] = upv[k] * h;
                    float fwd = upv[(k + 1) % 3] * right[(k + 2) % 3] - upv[(k + 2) % 3] * right[(k + 1) % 3];
                    d->model[8 + k] = fwd;
                    d->model[12 + k] = p[k] + right[k] * off - (isFg ? fwd * 0.02f : 0);   // fwd = up x right points away from the camera: the fill goes in front
                }
                if (wdt > 0.001f) items.push_back(*d);
            }
        };
        float right[3], upv[3], view[16], proj[16];
        uint32_t iw = r.internalWidth(), ih = r.internalHeight();
        float aspect = ih ? float(iw) / float(ih) : 1.6f;
        SceneFrame f;
        f.time = float(animT);
        float zNear = 0.1f, zFar = 200.f;
        if (mode == 2) {
            // Viewer: user's own game files. A/next, B/previous, X/category; UI buttons send the same requests.
            ps.setEmitterActive(eFire, false);
            std::shared_ptr<GameLibrary> lib;
            { std::lock_guard<std::mutex> l(rt->m); lib = rt->lib; }
            int delta = 0;
            if (rt->viewReq.exchange(false)) { viewCat = std::clamp(rt->viewCat.load(), 0, 1); delta = rt->viewDelta.exchange(0); viewLoad = true; }
            if (pressed & 1u) { ++delta; viewLoad = true; }
            if (pressed & 2u) { --delta; viewLoad = true; }
            if (pressed & 4u) { viewCat = 1 - viewCat; viewLoad = true; }
            if (lib && viewLoad) {
                const auto &L = lib->lists[viewCat];
                if (L.empty()) { gv.unload(r); viewStatus = viewCat ? "tidak ada file arena (data/stage)" : "tidak ada file karakter (data/spc/*bod1.xfbin)"; }
                else {
                    int n = int(L.size());
                    viewIdx[viewCat] = ((viewIdx[viewCat] + delta) % n + n) % n;
                    std::string e;
                    if (gv.load(r, *lib->vfs, L[size_t(viewIdx[viewCat])], e)) { viewStatus = "dimuat"; vdist = gv.radius() * 2.4f; }
                    else viewStatus = "gagal: " + e;
                }
                viewLoad = false;
            }
            vyaw -= in.dragDx * 0.005f + in.axes[2] * float(dt) * 2.0f + in.axes[0] * float(dt) * 1.5f;
            vpitch = std::clamp(vpitch + in.dragDy * 0.004f + (in.axes[3] + in.axes[1]) * float(dt) * 1.2f, -1.4f, 1.4f);
            float rad = gv.loaded() ? gv.radius() : 1.0f;
            if (vdist <= 0) vdist = rad * 2.4f;
            vdist = std::clamp(vdist * (1.0f - in.pinch * 0.004f) * (1.0f + (in.axes[4] - in.axes[5]) * float(dt) * 1.5f), rad * 0.3f, rad * 8.0f);
            if (std::fabs(in.dragDx) + std::fabs(in.dragDy) + std::fabs(in.pinch) > 1) ck.camera = true;
            const float *c = gv.loaded() ? gv.center() : origin;
            std::memcpy(at, c, 12);
            eye[0] = at[0] + vdist * std::cos(vpitch) * std::sin(vyaw); eye[1] = at[1] + vdist * std::sin(vpitch);
            eye[2] = at[2] + vdist * std::cos(vpitch) * std::cos(vyaw);
            gv.addItems(items, &sc.grey, &viewMat);
            zNear = std::max(1e-3f, vdist * 0.01f); zFar = vdist + rad * 4.0f;
            std::memcpy(f.shadowCenter, c, 12); f.shadowRadius = rad * 1.2f;
            f.pointCount = 0;
        } else if (mode == 0) {
            // Explore: camera drag/pinch, move with stick.
            sc.yaw -= in.dragDx * 0.005f + in.axes[2] * float(dt) * 2.0f;
            sc.pitch = std::clamp(sc.pitch + in.dragDy * 0.004f + in.axes[3] * float(dt) * 1.5f, 0.05f, 1.4f);
            sc.dist = std::clamp(sc.dist - in.pinch * 0.02f + (in.axes[5] - in.axes[4]) * float(dt) * 6.0f, 3.0f, 25.0f);
            if (std::fabs(in.dragDx) + std::fabs(in.dragDy) + std::fabs(in.pinch) > 1) ck.camera = true;
            float fx = -std::sin(sc.yaw), fz = -std::cos(sc.yaw), rxv = -fz, rzv = fx;
            float mv[3] = {(rxv * in.axes[0] - fx * in.axes[1]) * 4.0f * float(dt), -0.2f * float(dt),
                           (rzv * in.axes[0] - fz * in.axes[1]) * 4.0f * float(dt)};
            moveSphere(sc.pos, 0.6f, mv, sc.pillars, 0.0f);
            sc.pos[0] = std::clamp(sc.pos[0], -19.f, 19.f); sc.pos[2] = std::clamp(sc.pos[2], -19.f, 19.f);
            at[0] = sc.pos[0]; at[1] = sc.pos[1] + 0.8f; at[2] = sc.pos[2];
            eye[0] = at[0] + sc.dist * std::cos(sc.pitch) * std::sin(sc.yaw); eye[1] = at[1] + sc.dist * std::sin(sc.pitch);
            eye[2] = at[2] + sc.dist * std::cos(sc.pitch) * std::cos(sc.yaw);
            sampleClip(sc.sway, float(animT), sc.bind, pose);
            worldFromLocal(sc.parents, pose, w); skinPalette(w, sc.inverseBind, pal);
            ck.animation = true;
            DrawItem fig{&sc.figure, &sc.accent, {}, {1, 1, 1, 1}, 0, &shiny}; mat4Identity(fig.model);
            fig.model[12] = sc.pos[0]; fig.model[13] = sc.pos[1] - 0.6f; fig.model[14] = sc.pos[2];
            items.push_back(fig);
            // Transparent glass panel and an emissive lamp next to the fire pillar.
            DrawItem pane{&sc.box, &sc.blue, {}, {0.6f, 0.8f, 1.0f, 0.35f}, -1, &glass}; mat4Identity(pane.model);
            pane.model[0] = 3; pane.model[5] = 2; pane.model[10] = 0.1f; pane.model[12] = 0; pane.model[13] = 1; pane.model[14] = -6;
            items.push_back(pane);
            DrawItem lamp{&sc.box, &sc.glow, {}, {1, 1, 1, 1}, -1, &emissive}; mat4Identity(lamp.model);
            lamp.model[0] = lamp.model[5] = lamp.model[10] = 0.3f; lamp.model[12] = -3; lamp.model[13] = 3.2f; lamp.model[14] = -3;
            items.push_back(lamp);
            for (auto &p : sc.props) { DrawItem d{&p.mesh, p.hasTex ? &p.tex : &sc.grey, {}, {1, 1, 1, 1}}; std::memcpy(d.model, p.model, 64); items.push_back(d); }
            ps.setEmitterActive(eFire, true);
            f.pointCount = 1;
            float flick = 1.0f + 0.15f * std::sin(float(animT) * 17.0f) + 0.1f * std::sin(float(animT) * 7.3f);
            f.points[0] = PointLight{{-3, 3.6f, -3}, 7.0f, {2.2f * flick, 1.2f * flick, 0.4f * flick}};
            f.shadowCenter[0] = sc.pos[0]; f.shadowCenter[2] = sc.pos[2]; f.shadowRadius = 14;
        } else {
            // Fight: fixed 60 Hz simulation; player = fighter 0 (stick + buttons), AI = fighter 1.
            ps.setEmitterActive(eFire, false);
            FighterInput pin;
            // Stick relative to the fight camera.
            float cf[3] = {fcam.at[0] - fcam.eye[0], 0, fcam.at[2] - fcam.eye[2]};
            float cl = std::sqrt(cf[0] * cf[0] + cf[2] * cf[2]);
            if (cl > 1e-4f) { cf[0] /= cl; cf[2] /= cl; }
            float cr[3] = {-cf[2], 0, cf[0]};
            float sx = in.axes[0] + in.axes[6], sy = in.axes[1] + in.axes[7];
            pin.moveX = cr[0] * sx - cf[0] * sy; pin.moveZ = cr[2] * sx - cf[2] * sy;
            pin.attack = in.buttons & 1u; pin.jump = in.buttons & 2u; pin.skill = in.buttons & 4u; pin.charge = in.buttons & 8u;
            pin.guard = in.buttons & 16u; pin.dash = in.buttons & 32u; pin.special = in.buttons & 64u;
            fightAcc += dt;
            while (fightAcc >= 1.0 / 60) {
                fightAcc -= 1.0 / 60;
                FighterInput both[2] = {pin, ai.think(*match, 1, 1.0f / 60)};
                match->step(1.0f / 60, both);
                for (auto &e : match->takeEvents()) {
                    if (e.type == MatchEvent::Hit) { ck.hit = true; ps.setEmitterPos(eSpark, e.pos); ps.burst(eSpark, uint32_t(24 * rt->effects + 4)); rt->mixer.play(sHit, 0.8f, false); }
                    if (e.type == MatchEvent::Block) { ck.block = true; ps.setEmitterPos(eSpark, e.pos); ps.burst(eSpark, uint32_t(8 * rt->effects + 2)); rt->mixer.play(sBlock, 0.8f, false); }
                    if (e.type == MatchEvent::Skill) { ck.skill = true; rt->mixer.play(sSkill, 0.6f, false); }
                    if (e.type == MatchEvent::Special && e.damage == 0) { ck.special = true; ps.setEmitterPos(eSpark, e.pos); ps.burst(eSpark, uint32_t(60 * rt->effects + 10)); }
                    if (e.type == MatchEvent::KO || e.type == MatchEvent::Timeout) {
                        ck.ko = true; rt->mixer.play(sKo, 1.0f, false);
                        if (match->winner() == 0) ++wins; else if (match->winner() == 1) ++losses;
                        matchOverAt = t;
                    }
                }
            }
            if (match->over() && matchOverAt > 0 && t - matchOverAt > 4) { match.reset(new Match(archetype(rt->playerArch), archetype(rt->opponentArch), arena)); matchOverAt = -1; writeSave(); }
            for (auto &p : match->projectiles()) { ps.setEmitterPos(eTrail, p.pos); ps.burst(eTrail, uint32_t(3 * rt->effects + 1)); }
            const Fighter &me = match->fighter(0);
            if (me.state == FState::Charge) { float ap[3] = {me.pos[0], me.pos[1] + 0.2f, me.pos[2]}; ps.setEmitterPos(eAura, ap); ps.burst(eAura, uint32_t(4 * rt->effects + 1)); }
            fcam.update(match->fighter(0).pos, match->fighter(1).pos, float(dt));
            std::memcpy(eye, fcam.eye, 12); std::memcpy(at, fcam.at, 12);
            camYawForInput = std::atan2(fcam.eye[0] - fcam.at[0], fcam.eye[2] - fcam.at[2]);
            ck.animation = true; ck.camera = true;
            for (int k = 0; k < 2; ++k) {
                const Fighter &ft = match->fighter(k);
                float lean = 0, sway = 8 * std::sin(float(animT) * 2 + float(k)), lay = 0;
                switch (ft.state) {
                    case FState::Attack: lean = 50 * std::min(1.0f, ft.stateTime / 0.1f); sway = 0; break;
                    case FState::Skill: lean = 30; break;
                    case FState::Special: lean = -20; sway = 0; break;
                    case FState::Hitstun: lean = -35; break;
                    case FState::Guard: lean = 20; sway = 0; break;
                    case FState::Charge: lean = -10; sway = 4 * std::sin(float(animT) * 20); break;
                    case FState::KO: lay = -std::min(90.0f, ft.stateTime * 300); break;
                    default: break;
                }
                figure(k == 0 ? &sc.accent : &sc.blue, ft.pos, ft.yaw, lean, sway, lay, &shiny);
            }
            for (auto &p : match->projectiles()) {
                DrawItem orb{&sc.box, &sc.glow, {}, {0.6f, 0.9f, 1.0f, 1}, -1, &emissive}; mat4Identity(orb.model);
                orb.model[0] = orb.model[5] = orb.model[10] = p.radius * 1.6f;
                orb.model[12] = p.pos[0]; orb.model[13] = p.pos[1]; orb.model[14] = p.pos[2];
                items.push_back(orb);
            }
            f.pointCount = 0;
            for (auto &p : match->projectiles())
                if (f.pointCount < kMaxPointLights) f.points[f.pointCount++] = PointLight{{p.pos[0], p.pos[1], p.pos[2]}, 4.0f, {0.6f, 1.2f, 2.0f}};
            f.shadowRadius = 13;
        }
        (void)camYawForInput;
        float up[3] = {0, 1, 0};
        mat4Perspective(1.0f, aspect, zNear, zFar, proj);
        mat4LookAt(eye, at, up, view);
        cameraBasis(view, right, upv);
        if (mode == 1) {
            for (int k = 0; k < 2; ++k) {
                const Fighter &ft = match->fighter(k);
                float hp[3] = {ft.pos[0], ft.pos[1] + ft.def.height + 0.45f, ft.pos[2]}, en[3] = {hp[0], hp[1] - 0.14f, hp[2]};
                float red[4] = {0.9f, 0.2f, 0.15f, 1}, cyan[4] = {0.3f, 0.8f, 1.0f, 1};
                billboardBar(hp, 1.2f, ft.hp / ft.def.maxHp, &r.whiteTexture(), red, right, upv);
                billboardBar(en, 1.2f, ft.energy / ft.def.maxEnergy, &r.whiteTexture(), cyan, right, upv);
            }
        }
        ps.update(float(dt));
        ps.build(right, upv, eye, false, pverts);
        if (!pverts.empty()) ck.particles = true;
        std::memcpy(f.view, view, 64); std::memcpy(f.proj, proj, 64); std::memcpy(f.camPos, eye, 12);
        float clear[4] = {0.10f, 0.12f, 0.16f, 1}; std::memcpy(f.clear, clear, 16);
        f.bonePalette = &pal; f.particles = &pverts; f.particlesAdditive = true;
        if (!r.drawScene(f, items, err)) {
            if (err.find("usang") != std::string::npos && r.resize(rt->winW, rt->winH, err)) continue;
            rt->status = "frame gagal: " + err; LOGE("%s", rt->status.c_str());
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        } else {
            ck.frames = true; ck.shadows = active.shadowMapSize > 0; ck.bloom = active.bloom; ck.fxaa = active.fxaa;
            for (auto &it : items) if (it.material && it.material->blend == BlendMode::Blend) ck.transparency = true;
        }
        if (rt->mixer.framesRendered() > 0 && rt->audio.running()) ck.audio = true;
        // Periodic autosave (30 s) besides pause/stop.
        if (t - lastSave > 30) { lastSave = t; writeSave(); }
        // Diagnostics + thermal governor (2 Hz).
        if (t - lastDiag >= 0.5) {
            lastDiag = t;
            sampler.sample(sys, t);
            ThermalInputs ti;
            ti.cpuC = sys.cpuMaxC; ti.gpuC = sys.gpuMaxC; ti.skinC = sys.skinMaxC; ti.batteryC = sys.batteryC;
            ti.status = athermal.status();
            ti.headroom = athermal.headroom(10);   // 10 s forecast; NaN (-1) if polled faster than the platform allows
            if (ti.headroom >= 0) lastHeadroom = ti.headroom;
            if (ti.status >= 0) ck.thermalApi = true;
            lastStatus = ti.status;
            int level = rt->thermalAuto ? gov.update(ti, t) : 0;
            if (level != appliedLevel) {
                // Level 1: 30 FPS, cheapest shadow filter, bloom at 1/4. Level 2: also render scale x0.75, 1024 shadow
                // map, no bloom, half particle density.
                RenderSettings ns = rt->user;
                ns.fpsCap = gov.fpsCap(rt->user.fpsCap); ns.renderScale = gov.renderScale(rt->user.renderScale);
                if (level >= 1) { ns.shadowPcf = 0; ns.bloomDownsample = 4; }
                if (level >= 2) { ns.shadowMapSize = std::min(ns.shadowMapSize, 1024); ns.bloom = false; }
                if (r.applySettings(ns, err)) {
                    active = ns; appliedLevel = level;
                    float dens = rt->effects * (level >= 2 ? 0.5f : 1.0f);
                    ps.setEmitterRate(eFire, 60 * dens);
                    LOGI("termal level %d: %d FPS, skala %.2f", level, ns.fpsCap, double(ns.renderScale));
                }
            }
            std::string j = toJson(sys, fs, active.fpsCap, active.renderScale, appliedLevel);
            char extra[2048];
            const Fighter &a0 = match->fighter(0), &a1 = match->fighter(1);
            snprintf(extra, sizeof extra, ",\"internalW\":%u,\"internalH\":%u,\"frames\":%llu,\"audio\":%s,\"audioFrames\":%llu,"
                     "\"cacheBudgetMiB\":%llu,\"workers\":%u,\"thermalReason\":\"%s\",\"thermalStatus\":%d,\"headroom\":%.2f,"
                     "\"mode\":%d,\"particles\":%zu,\"shadowMap\":%d,\"bloom\":%s,\"fxaa\":%s,\"modEntries\":%zu,\"props\":%zu,"
                     "\"fight\":{\"hp\":[%.0f,%.0f],\"energy\":[%.0f,%.0f],\"combo\":%d,\"time\":%.0f,\"over\":%s,\"winner\":%d,\"wins\":%d,\"losses\":%d,\"ai\":%d},"
                     "\"checks\":%s}",
                     iw, ih, (unsigned long long)r.framesRendered(),
                     rt->audio.running() ? "true" : "false", (unsigned long long)rt->mixer.framesRendered(),
                     (unsigned long long)(rt->cache ? assetBudgetForRam(sys.memTotalBytes) >> 20 : 0), rt->pool ? rt->pool->workers() : 0u, gov.reason(), lastStatus, lastHeadroom,
                     mode, ps.alive(), active.shadowMapSize, active.bloom ? "true" : "false", active.fxaa ? "true" : "false",
                     rt->overlay ? rt->overlay->size() : size_t(0), sc.props.size(),
                     double(a0.hp), double(a1.hp), double(a0.energy), double(a1.energy), a0.combo, double(match->timeLeft()),
                     match->over() ? "true" : "false", match->winner(), wins, losses, ai.difficulty(), ck.json().c_str());
            j.pop_back(); j += extra;
            {
                std::shared_ptr<GameLibrary> lib;
                { std::lock_guard<std::mutex> l(rt->m); lib = rt->lib; }
                std::string esc;
                for (char ch : viewStatus) { if (ch == '"' || ch == '\\') esc += '\\'; if (uint8_t(ch) >= 0x20) esc += ch; }
                char vb[160];
                snprintf(vb, sizeof vb, ",\"viewCat\":%d,\"viewIdx\":%d,\"viewCount\":%zu,\"viewStatus\":\"", viewCat, viewIdx[viewCat],
                         lib ? lib->lists[viewCat].size() : size_t(0));
                j.pop_back();
                j += vb; j += esc; j += "\",\"viewer\":"; j += gv.json(); j += ",\"library\":"; j += lib ? lib->json : std::string("null"); j += "}";
            }
            std::lock_guard<std::mutex> l(rt->m);
            rt->diag = j;
        }
    }
    writeSave();
    gv.unload(r);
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
                                        jint fpsCap, jint mipSkip, jboolean aspect, jboolean thermalAuto,
                                        jint shadowQuality, jboolean fxaa, jboolean bloom, jint effectsQuality,
                                        jstring savePath, jstring overlayPath, jstring assetDir,
                                        jint startMode, jint playerArch, jint opponentArch, jint aiLevel,
                                        jint anisotropy, jfloat sharpen) {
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
    // Graphics: start from the preset closest to the requested scale, then apply the explicit options.
    rt->user = renderPreset(renderScale >= 0.95f ? 2 : renderScale >= 0.7f ? 1 : 0);
    rt->user.renderScale = renderScale; rt->user.fpsCap = fpsCap; rt->user.textureMipSkip = mipSkip;
    rt->user.keepAspect16x10 = aspect == JNI_TRUE; rt->thermalAuto = thermalAuto == JNI_TRUE;
    switch (shadowQuality) {
        case 0: rt->user.shadowMapSize = 0; break;
        case 1: rt->user.shadowMapSize = 1024; rt->user.shadowPcf = 0; break;
        case 2: rt->user.shadowMapSize = 2048; rt->user.shadowPcf = 1; break;
        default: rt->user.shadowMapSize = 2048; rt->user.shadowPcf = 2; break;
    }
    rt->user.fxaa = fxaa == JNI_TRUE; rt->user.bloom = bloom == JNI_TRUE;
    rt->user.anisotropy = std::clamp<int>(anisotropy, 1, 16); rt->user.sharpen = std::clamp<float>(sharpen, 0.0f, 1.0f);
    const float dens[3] = {0.35f, 0.7f, 1.0f};
    rt->effects = dens[std::clamp<int>(effectsQuality, 0, 2)];
    rt->savePath = str(env, savePath); rt->overlayPath = str(env, overlayPath); rt->assetDir = str(env, assetDir);
    rt->startMode = std::clamp<int>(startMode, -1, 2); rt->playerArch = std::clamp<int>(playerArch, 0, 1);
    rt->opponentArch = std::clamp<int>(opponentArch, 0, 1); rt->aiLevel = std::clamp<int>(aiLevel, 0, 2);
    if (!rt->savePath.empty()) {
        bool fromBak = false;
        if ((rt->saveLoaded = rt->save.load(rt->savePath, err, &fromBak))) LOGI("save dimuat%s", fromBak ? " dari cadangan" : "");
        else LOGI("save: %s", err.c_str());
    }
    unsigned hw = std::thread::hardware_concurrency();
    rt->pool.reset(new JobPool(hw > 2 ? std::min(4u, hw - 2) : 1));   // leave cores for render + audio threads
    SystemSample s0; SystemSampler().sample(s0, 0);
    rt->cache.reset(new AssetCache(assetBudgetForRam(s0.memTotalBytes)));
    if (!rt->assetDir.empty()) {
        rt->assets.reset(new AssetManager(rt->assetDir, rt->cache.get(), rt->pool.get(), 48000));
        if (!rt->overlayPath.empty()) {
            auto ov = std::make_shared<VfsOverlay>();
            std::string e;
            if (ov->loadFile(rt->overlayPath, e)) { rt->assets->setOverlay(ov); rt->overlay = ov; LOGI("overlay mod: %zu entri", ov->size()); }
            else LOGI("overlay mod: %s", e.c_str());
        }
    }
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
    if (p) g_rt->saveRequest = true;   // persist state when the app leaves the foreground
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

// Mounts the user's own game files for the viewer (mode 2). Called from a background thread of the activity;
// fds stay owned by the caller (they are dup'ed). Returns the mount summary as JSON.
JFN() jstring JNICALL JCLS(nativeMountGame)(JNIEnv *env, jclass, jint exeFd, jintArray cpkFds, jobjectArray relPaths) {
    std::vector<int> fds;
    std::vector<std::string> rels;
    jsize n = env->GetArrayLength(cpkFds);
    jint *a = env->GetIntArrayElements(cpkFds, nullptr);
    for (jsize i = 0; i < n; ++i) {
        fds.push_back(a[i]);
        rels.push_back(str(env, static_cast<jstring>(env->GetObjectArrayElement(relPaths, i))));
    }
    env->ReleaseIntArrayElements(cpkFds, a, JNI_ABORT);
    auto lib = mountGameLibrary(exeFd, fds, rels);
    std::string out = lib->json;
    if (Runtime *rt = g_rt) {
        { std::lock_guard<std::mutex> l(rt->m); rt->lib = lib; }
        rt->viewReq = true;
        rt->cv.notify_all();
    }
    return env->NewStringUTF(out.c_str());
}

// category: 0 characters, 1 stages; delta: -1 previous, +1 next, 0 reload.
JFN() void JNICALL JCLS(nativeViewerSelect)(JNIEnv *, jclass, jint category, jint delta) {
    Runtime *rt = g_rt;
    if (!rt) return;
    rt->viewCat = category;
    rt->viewDelta += delta;
    rt->viewReq = true;
    rt->cv.notify_all();
}
