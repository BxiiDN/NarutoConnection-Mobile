// SPDX-License-Identifier: MIT
#include "selftest.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

#include "nscore/io.h"
#include "../anim/animation.h"

namespace nsc {

namespace {
void quad(std::vector<Vertex> &v, std::vector<uint32_t> &i) {
    float p[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}, uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int k = 0; k < 4; ++k) v.push_back({{p[k][0], p[k][1], 0}, {0, 0, 1}, {uv[k][0], uv[k][1]}});
    for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) i.push_back(k);
}
// Procedural two-bone bar (x in [-0.1, 0.1], y in [-1, 1]); lower half bound to bone 0, upper half to bone 1.
void skinnedBar(std::vector<Vertex> &v, std::vector<uint32_t> &i) {
    const int seg = 8;
    for (int k = 0; k <= seg; ++k) {
        float y = -1.0f + 2.0f * float(k) / seg;
        uint8_t bone = y < 0 ? 0 : 1;
        for (float x : {-0.1f, 0.1f}) {
            Vertex q{{x, y, 0}, {0, 0, 1}, {0.5f, 0.5f}};
            q.bones[0] = bone; q.weights[0] = 1;
            v.push_back(q);
        }
    }
    for (uint32_t k = 0; k < uint32_t(seg); ++k)
        for (uint32_t t : {2 * k, 2 * k + 1, 2 * k + 3, 2 * k, 2 * k + 3, 2 * k + 2}) i.push_back(t);
}
const uint8_t *px(const std::vector<uint8_t> &img, uint32_t w, uint32_t x, uint32_t y) { return &img[(size_t(y) * w + x) * 4]; }
double msSince(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}
}  // namespace

SelfTestResult rendererSelfTest(PFN_vkGetInstanceProcAddr gipa, const RenderSettings &launcher, const std::string &cachePath) {
    SelfTestResult res;
    nscore::Json j;
    j.beginObject();
    std::vector<std::string> failed;
    auto check = [&](bool c, const char *what) { if (!c) failed.push_back(what); };
    const uint32_t W = 400, H = 200;  // 2:1 output -> 16:10 pillarbox of 320x200
    RenderSettings s; s.fpsCap = 0;
    Renderer r; std::string err;
    auto t0 = std::chrono::steady_clock::now();
    if (!r.init(gipa, nullptr, W, H, s, cachePath, err)) {
        j.kvb("pass", false).kv("error", "init: " + err).endObject();
        res.json = j.out(); res.failures = 1; return res;
    }
    j.kvd("initMs", msSince(t0));
    j.kv("gpu", r.device().name).kvu("vendorId", r.device().vendorId).kvu("deviceId", r.device().deviceId);
    j.kvu("apiVersion", r.device().apiVersion).kvu("driverVersion", r.device().driverVersion);
    j.kvb("bcSupported", r.device().bcSupported);
    int32_t rx, ry; uint32_t rw, rh;
    r.sceneRect(rx, ry, rw, rh);
    check(rx == 40 && ry == 0 && rw == 320 && rh == 200, "letterbox16x10");

    std::vector<uint8_t> red(64), green(64);
    for (int k = 0; k < 16; ++k) { red[k * 4] = 255; red[k * 4 + 3] = 255; green[k * 4 + 1] = 255; green[k * 4 + 3] = 255; }
    GpuTexture tr, tg;
    check(r.uploadRgba(red.data(), 4, 4, tr, err), "uploadRgba");
    check(r.uploadRgba(green.data(), 4, 4, tg, err), "uploadRgba");
    std::vector<Vertex> v; std::vector<uint32_t> idx;
    quad(v, idx);
    GpuMesh m;
    check(r.uploadMesh(v, idx, m, err), "uploadMesh");
    float proj[16], view[16], vp[16];
    mat4Perspective(1.0f, 16.0f / 10.0f, 0.1f, 100.f, proj);
    float eye[3] = {0, 0, 5}, at[3] = {0, 0, 0}, up[3] = {0, 1, 0};
    mat4LookAt(eye, at, up, view);
    mat4Mul(proj, view, vp);
    DrawItem front{&m, &tr, {}, {1, 1, 1, 1}}, back{&m, &tg, {}, {1, 1, 1, 1}};
    mat4Identity(front.model); front.model[14] = 0.2f;
    mat4Identity(back.model); back.model[0] = back.model[5] = 2.0f; back.model[14] = -0.2f;
    float clear[4] = {0, 0, 1, 1}, light[4] = {0, 0, -1, 0};
    std::vector<uint8_t> img;
    check(r.drawFrame(vp, {front, back}, clear, light, err) && r.readback(img, err), "drawFrame");
    if (img.size() == size_t(W) * H * 4) {
        const uint8_t *c = px(img, W, W / 2, H / 2), *bar = px(img, W, 10, H / 2), *ring = px(img, W, 136, H / 2), *sky = px(img, W, 41, 1);
        check(c[0] == 255 && c[1] == 0 && c[2] == 0, "depthTest");
        check(bar[0] == 0 && bar[1] == 0 && bar[2] == 0, "letterboxBar");
        check(ring[1] == 255 && ring[0] == 0, "depthOrder");
        check(sky[2] == 255 && sky[0] == 0, "clearColor");
    }
    // Launcher render scale applied for real: internal target must shrink accordingly.
    RenderSettings s2 = s; s2.renderScale = launcher.renderScale;
    check(r.applySettings(s2, err), "applySettings");
    j.kvd("renderScale", launcher.renderScale).kvu("internalW", r.internalWidth()).kvu("internalH", r.internalHeight());
    check(r.internalWidth() == uint32_t(320 * std::min(1.0f, std::max(0.25f, launcher.renderScale)) + 0.5f), "renderScale");
    check(r.drawFrame(vp, {front, back}, clear, light, err) && r.readback(img, err), "drawScaled");
    if (img.size() == size_t(W) * H * 4) { const uint8_t *c = px(img, W, W / 2, H / 2); check(c[0] > 250 && c[1] < 5, "scaledCentre"); }

    // BC1 path: native (if the driver has BC) vs CPU decode must produce identical pixels.
    std::vector<uint8_t> bc(32);
    for (int b = 0; b < 4; ++b) { uint8_t blk[8] = {0x00, 0xF8, 0x1F, 0x00, 0xE4, 0xE4, 0x1B, 0x1B}; std::memcpy(&bc[b * 8], blk, 8); }
    NutTexture nt; nt.width = 8; nt.height = 8; nt.format = TexFormat::BC1; nt.mipSizes = {32}; nt.dataOffset = 0; nt.dataSize = 32;
    std::vector<uint8_t> a, b;
    GpuTexture tb1, tb2;
    RenderSettings s3 = s;
    check(r.applySettings(s3, err) && r.uploadTexture(nt, bc.data(), tb1, err), "uploadBC1");
    DrawItem q1{&m, &tb1, {}, {1, 1, 1, 1}}; mat4Identity(q1.model);
    check(r.drawFrame(vp, {q1}, clear, light, err) && r.readback(a, err), "drawBC1");
    s3.forceCpuTextureDecode = true;
    check(r.applySettings(s3, err) && r.uploadTexture(nt, bc.data(), tb2, err), "uploadBC1cpu");
    DrawItem q2{&m, &tb2, {}, {1, 1, 1, 1}}; mat4Identity(q2.model);
    check(r.drawFrame(vp, {q2}, clear, light, err) && r.readback(b, err), "drawBC1cpu");
    size_t diff = 0;
    for (size_t k = 0; k < a.size() && k < b.size(); ++k) if (a[k] != b[k]) ++diff;
    j.kvb("bc1Native", tb1.nativeBc).kvu("bc1DiffBytes", diff);
    // Hardware BC filtering may differ in the last bit from CPU decode + RGBA8 filtering; allow +-2 per channel.
    size_t big = 0;
    for (size_t k = 0; k < a.size() && k < b.size(); ++k) if ((a[k] > b[k] ? a[k] - b[k] : b[k] - a[k]) > 2) ++big;
    check(a.size() == b.size() && big == 0, "bc1NativeEqualsCpu");

    // GPU skinning: bind pose must equal the rigid shape; animated pose (bone 1 rotated -90 deg about Z by a
    // keyframed clip, slerp) must swing the upper half of the bar to +x.
    {
        std::vector<Vertex> bv; std::vector<uint32_t> bi;
        skinnedBar(bv, bi);
        GpuMesh bar;
        check(r.uploadMesh(bv, bi, bar, err), "uploadSkinned");
        std::vector<BoneTRS> bind(2); bind[0].t[1] = -1; bind[1].t[1] = 1;   // bone 1 at world y = 0
        std::vector<int16_t> par = {-1, 0};
        std::vector<Mat4> bw, inv(2);
        worldFromLocal(par, bind, bw);
        for (int k = 0; k < 2; ++k) check(invertAffine(bw[size_t(k)], inv[size_t(k)]), "inverseBind");
        Clip clip; clip.duration = 1; clip.loop = false;
        float z0[3] = {0, 0, 0}, zm90[3] = {0, 0, -90};
        Quat q0 = quatFromEulerZYXDeg(z0), q1 = quatFromEulerZYXDeg(zm90);
        Track tr2; tr2.bone = 1; tr2.channel = Channel::Rotation; tr2.times = {0, 1};
        tr2.values = {{q0.x, q0.y, q0.z, q0.w}, {q1.x, q1.y, q1.z, q1.w}};
        clip.tracks.push_back(tr2);
        auto toPx = [&](float x, float y, uint32_t &ox, uint32_t &oy) {
            float c[4];
            for (int row = 0; row < 4; ++row) c[row] = vp[row] * x + vp[4 + row] * y + vp[12 + row];
            ox = uint32_t(float(rx) + (c[0] / c[3] * 0.5f + 0.5f) * float(rw));
            oy = uint32_t(float(ry) + (c[1] / c[3] * 0.5f + 0.5f) * float(rh));
        };
        auto covered = [&](const std::vector<uint8_t> &im, float x, float y) {
            uint32_t ox, oy; toPx(x, y, ox, oy);
            if (ox >= W || oy >= H) return false;
            const uint8_t *p = px(im, W, ox, oy);
            return p[0] > 200 && p[2] < 50;   // red bar over blue clear
        };
        RenderSettings s7 = s;
        check(r.applySettings(s7, err), "applySkin");
        r.sceneRect(rx, ry, rw, rh);
        DrawItem d{&bar, &tr, {}, {1, 1, 1, 1}, 0}; mat4Identity(d.model);
        for (int pose = 0; pose < 2; ++pose) {
            std::vector<BoneTRS> cur; std::vector<Mat4> wd; std::vector<float> pal;
            sampleClip(clip, pose ? 1.0f : 0.0f, bind, cur);
            worldFromLocal(par, cur, wd);
            skinPalette(wd, inv, pal);
            std::vector<uint8_t> im;
            check(r.drawFrame(vp, {d}, clear, light, err, &pal) && r.readback(im, err), "drawSkinned");
            if (im.size() != size_t(W) * H * 4) continue;
            bool up = covered(im, 0, 0.6f), down = covered(im, 0, -0.6f), right = covered(im, 0.6f, 0), left = covered(im, -0.6f, 0);
            if (pose == 0) check(up && down && !right && !left, "skinBindPose");
            else check(down && right && !up && !left, "skinAnimated");
            j.kvb(pose ? "skinAnimRight" : "skinBindUp", pose ? right : up);
        }
        DrawItem bad = d; bad.boneBase = 5;
        std::vector<float> one(16, 0.f);
        check(!r.drawFrame(vp, {bad}, clear, light, err, &one), "skinPaletteBounds");
        err.clear();
        r.destroy(bar);
    }

    // Texture quality (mip skip) from the launcher.
    NutTexture mt; mt.width = 8; mt.height = 8; mt.format = TexFormat::RGBA8; mt.mipSizes = {256, 64, 16, 4};
    std::vector<uint8_t> mipdata(340, 200); mt.dataOffset = 0; mt.dataSize = 340;
    RenderSettings s4 = s; s4.textureMipSkip = launcher.textureMipSkip;
    GpuTexture tm;
    check(r.applySettings(s4, err) && r.uploadTexture(mt, mipdata.data(), tm, err), "mipSkipUpload");
    uint32_t expect = 8u >> std::min(3, std::max(0, launcher.textureMipSkip));
    check(tm.width == expect, "mipSkip");

    // FPS cap from the launcher: 12 frames.
    RenderSettings s5 = s; s5.fpsCap = launcher.fpsCap > 0 ? launcher.fpsCap : 60;
    check(r.applySettings(s5, err), "applyFps");
    auto t1 = std::chrono::steady_clock::now();
    for (int k = 0; k < 12; ++k) check(r.drawFrame(vp, {front}, clear, light, err), "drawPaced");
    double ms = msSince(t1);
    double expectMs = 11.0 * 1000.0 / s5.fpsCap;  // first frame is not delayed
    j.kvi("fpsCap", s5.fpsCap).kvd("pacedMsFor12", ms);
    check(ms >= expectMs * 0.95, "fpsCap");

    // Throughput: 200 frames uncapped at the internal resolution.
    RenderSettings s6 = s; s6.fpsCap = 0;
    check(r.applySettings(s6, err), "applyUncapped");
    auto t2 = std::chrono::steady_clock::now();
    for (int k = 0; k < 200; ++k) r.drawFrame(vp, {front, back}, clear, light, err);
    r.readback(img, err);
    j.kvd("uncappedFps", 200000.0 / msSince(t2));

    for (GpuTexture *t : {&tr, &tg, &tb1, &tb2, &tm}) r.destroy(*t);
    r.destroy(m);
    r.shutdown();
    long cacheBytes = -1;
    if (FILE *f = fopen(cachePath.c_str(), "rb")) { fseek(f, 0, SEEK_END); cacheBytes = ftell(f); fclose(f); }
    j.kvi("pipelineCacheBytes", cacheBytes);
    check(cacheBytes > 0, "pipelineCache");
    res.failures = int(failed.size());
    res.pass = failed.empty();
    j.kvb("pass", res.pass).key("failed").beginArray();
    for (auto &f : failed) j.str(f);
    j.endArray().kv("lastError", err).endObject();
    res.json = j.out();
    return res;
}

}  // namespace nsc
