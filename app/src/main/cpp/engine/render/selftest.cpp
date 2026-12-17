// SPDX-License-Identifier: MIT
#include "selftest.h"

#include <algorithm>
#include <chrono>
#include <cmath>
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
// Horizontal square in the XZ plane (normal +Y), half-size h.
void floorQuad(std::vector<Vertex> &v, std::vector<uint32_t> &i, float h) {
    float p[4][2] = {{-h, -h}, {h, -h}, {h, h}, {-h, h}};
    for (int k = 0; k < 4; ++k) v.push_back({{p[k][0], 0, p[k][1]}, {0, 1, 0}, {0.5f, 0.5f}});
    for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) i.push_back(k);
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

    // ---- drawScene features (lighting, shadows, blending, particles, post-processing), checked by pixel comparisons.
    {
        j.kvu("pushConstantLimit", r.pushConstantLimit());
        RenderSettings sf = s; sf.fpsCap = 0; sf.renderScale = 1.0f; sf.shadowMapSize = 1024; sf.shadowPcf = 1;
        sf.bloom = false; sf.tonemap = false; sf.fxaa = false; sf.vignette = 0; sf.exposure = 1;
        check(r.applySettings(sf, err), "sceneApply");
        std::vector<Vertex> fv; std::vector<uint32_t> fi; floorQuad(fv, fi, 5.0f);
        std::vector<Vertex> cv; std::vector<uint32_t> ci; floorQuad(cv, ci, 0.6f);
        GpuMesh floorM, casterM;
        check(r.uploadMesh(fv, fi, floorM, err) && r.uploadMesh(cv, ci, casterM, err), "sceneMeshes");
        const GpuTexture &white = r.whiteTexture();
        int32_t ox, oy; uint32_t ow, oh; r.sceneRect(ox, oy, ow, oh);
        auto camera = [&](SceneFrame &f, const float e[3], const float a[3]) {
            float u[3] = {0, 1, 0};
            mat4LookAt(e, a, u, f.view);
            mat4Perspective(1.0f, 16.0f / 10.0f, 0.1f, 100.f, f.proj);
            std::memcpy(f.camPos, e, 12);
        };
        auto project = [&](const SceneFrame &f, const float w[3], uint32_t &x, uint32_t &y) {
            float m[16]; mat4Mul(f.proj, f.view, m);
            float c[4];
            for (int k = 0; k < 4; ++k) c[k] = m[k] * w[0] + m[4 + k] * w[1] + m[8 + k] * w[2] + m[12 + k];
            x = uint32_t(ox) + uint32_t((c[0] / c[3] * 0.5f + 0.5f) * float(ow));
            y = uint32_t(oy) + uint32_t((c[1] / c[3] * 0.5f + 0.5f) * float(oh));
        };
        auto sample = [&](const SceneFrame &f, const std::vector<DrawItem> &d, const float w[3], const char *what) -> const uint8_t * {
            if (!r.drawScene(f, d, err) || !r.readback(img, err)) { check(false, what); static uint8_t z[4] = {}; return z; }
            uint32_t x, y; project(f, w, x, y);
            return px(img, W, std::min(x, W - 1), std::min(y, H - 1));
        };
        // Shadows: sun straight down, caster 1 unit above the floor.
        SceneFrame f;
        float e1[3] = {0, 6, 4}, a1[3] = {0, 0, 0};
        camera(f, e1, a1);
        f.sunDir[0] = 0; f.sunDir[1] = -1; f.sunDir[2] = 0;
        for (int k = 0; k < 3; ++k) { f.sunColor[k] = 0.5f; f.skyAmbient[k] = 0.2f; f.groundAmbient[k] = 0.2f; }
        f.shadowRadius = 6;
        DrawItem fl{&floorM, &white, {}, {1, 1, 1, 1}}, ca{&casterM, &white, {}, {1, 1, 1, 1}};
        mat4Identity(fl.model); mat4Identity(ca.model); ca.model[13] = 1.0f;
        float under[3] = {0, 0, 0.5f}, open[3] = {3, 0, 0};   // under: below the caster, not hidden by it from the camera
        int shadowed = sample(f, {fl, ca}, under, "shadowDraw")[0];
        int lit = sample(f, {fl, ca}, open, "shadowDraw2")[0];
        SceneFrame fnos = f; fnos.shadowRadius = 0;
        int noShadow = sample(fnos, {fl, ca}, under, "shadowDraw3")[0];
        j.kvi("shadowUnder", shadowed).kvi("shadowOpen", lit).kvi("shadowOff", noShadow);
        check(shadowed < lit / 2 && noShadow > lit - 8, "shadowMap");
        // Point light only.
        SceneFrame fp = f; fp.shadowRadius = 0;
        for (int k = 0; k < 3; ++k) { fp.sunColor[k] = 0; fp.skyAmbient[k] = 0; fp.groundAmbient[k] = 0; }
        fp.pointCount = 1; fp.points[0] = PointLight{{0, 1, 0}, 3.0f, {2, 2, 2}};
        float nearP[3] = {0, 0, 0}, farP[3] = {3.8f, 0, 0};
        int pn = sample(fp, {fl}, nearP, "pointDraw")[0], pf = sample(fp, {fl}, farP, "pointDraw2")[0];
        j.kvi("pointNear", pn).kvi("pointFar", pf);
        check(pn > 150 && pf < 10, "pointLight");

        // Blending, sorting, additive: unlit quads facing the camera.
        SceneFrame fb; float e2[3] = {0, 0, 5}, a2[3] = {0, 0, 0}; camera(fb, e2, a2);
        fb.clear[0] = fb.clear[1] = fb.clear[2] = 0;
        Material opaqueM; opaqueM.unlit = true; opaqueM.blend = BlendMode::Opaque;
        Material blendM = opaqueM; blendM.blend = BlendMode::Blend;
        Material addM = opaqueM; addM.blend = BlendMode::Additive;
        DrawItem redQ{&m, &white, {}, {1, 0, 0, 1}, -1, &opaqueM};
        DrawItem blueQ{&m, &white, {}, {0, 0, 1, 0.5f}, -1, &blendM};
        DrawItem greenQ{&m, &white, {}, {0, 1, 0, 0.5f}, -1, &blendM};
        mat4Identity(redQ.model); redQ.model[14] = -0.5f;
        mat4Identity(blueQ.model); blueQ.model[14] = 0.5f;
        mat4Identity(greenQ.model); greenQ.model[14] = 0.0f;
        float centre[3] = {0, 0, 0.5f};
        const uint8_t *c1 = sample(fb, {redQ, blueQ}, centre, "blendDraw");
        int br = c1[0], bb = c1[2];
        check(br > 110 && br < 145 && bb > 110 && bb < 145, "alphaBlend");
        const uint8_t *c2 = sample(fb, {redQ, blueQ, greenQ}, centre, "sortDraw");   // near quad submitted first
        j.kvi("sortB", c2[2]).kvi("sortG", c2[1]);
        check(c2[2] > c2[1] + 40, "transparentSort");
        DrawItem addQ{&m, &white, {}, {0, 1, 0, 1}, -1, &addM};
        mat4Identity(addQ.model); addQ.model[14] = 0.5f;
        const uint8_t *c3 = sample(fb, {redQ, addQ}, centre, "addDraw");
        check(c3[0] > 240 && c3[1] > 240, "additive");

        // Particles: one additive billboard.
        SceneFrame fq = fb;
        std::vector<ParticleVertex> pv;
        float pc[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}}, puv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        for (int k = 0; k < 4; ++k) pv.push_back({{pc[k][0], pc[k][1], 0}, {puv[k][0], puv[k][1]}, {1, 0.5f, 0, 1}});
        fq.particles = &pv;
        float pcen[3] = {0, 0, 0};
        const uint8_t *c4 = sample(fq, {}, pcen, "particleDraw");
        j.kvi("particleR", c4[0]).kvi("particleG", c4[1]);
        check(c4[0] > 200 && c4[1] > 90 && c4[1] < 140 && c4[2] < 10, "particles");

        // Bloom: emissive quad on black; pixel beside it gets light only with bloom on.
        Material emis = opaqueM; emis.emissive = 3.0f;
        DrawItem glow{&m, &white, {}, {1, 1, 1, 1}, -1, &emis};
        mat4Identity(glow.model); glow.model[0] = glow.model[5] = 0.15f;
        float beside[3] = {0.25f, 0, 0};   // ~4 px outside the quad (blur reach ~8 px at half resolution)
        int offB = sample(fb, {glow}, beside, "bloomOff")[0];
        RenderSettings sb = sf; sb.bloom = true; sb.bloomIntensity = 1.0f; sb.bloomThreshold = 1.0f;
        check(r.applySettings(sb, err), "bloomApply");
        int onB = sample(fb, {glow}, beside, "bloomOn")[0];
        j.kvi("bloomOff", offB).kvi("bloomOn", onB);
        check(offB < 3 && onB > offB + 10, "bloom");
        // Tonemap: mid grey through ACES (0.5 -> ~0.616).
        RenderSettings st = sf; st.tonemap = true;
        check(r.applySettings(st, err), "tonemapApply");
        DrawItem grey{&m, &white, {}, {0.5f, 0.5f, 0.5f, 1}, -1, &opaqueM};
        mat4Identity(grey.model);
        int tm = sample(fb, {grey}, pcen, "tonemapDraw")[0];
        j.kvi("tonemapGrey", tm);
        check(tm >= 150 && tm <= 165, "tonemapAces");
        // FXAA: count intermediate pixels along the edges of a rotated white quad.
        DrawItem tilt{&m, &white, {}, {1, 1, 1, 1}, -1, &opaqueM};
        mat4Identity(tilt.model);
        float cs = std::cos(0.4f), sn = std::sin(0.4f);
        tilt.model[0] = cs; tilt.model[1] = sn; tilt.model[4] = -sn; tilt.model[5] = cs;
        auto soft = [&](const char *what) {
            int n = 0;
            if (!r.drawScene(fb, {tilt}, err) || !r.readback(img, err)) { check(false, what); return 0; }
            for (uint32_t y = 0; y < H; ++y)
                for (uint32_t x = uint32_t(ox); x < uint32_t(ox) + ow; ++x) { int g = px(img, W, x, y)[1]; n += g > 30 && g < 225; }
            return n;
        };
        check(r.applySettings(sf, err), "fxaaOffApply");
        int edgesOff = soft("fxaaOff");
        RenderSettings sx = sf; sx.fxaa = true;
        check(r.applySettings(sx, err), "fxaaApply");
        int edgesOn = soft("fxaaOn");
        j.kvi("fxaaEdgeOff", edgesOff).kvi("fxaaEdgeOn", edgesOn);
        check(edgesOn > edgesOff * 2, "fxaa");
        // Sharpening: a soft grey step must get steeper (adaptive), a flat area must not change.
        {
            std::vector<uint8_t> ramp(16 * 4);
            for (int k = 0; k < 16; ++k) { uint8_t v = k < 7 ? 90 : k > 8 ? 160 : k == 7 ? 112 : 138; for (int q = 0; q < 3; ++q) ramp[size_t(k * 4 + q)] = v; ramp[size_t(k * 4 + 3)] = 255; }
            GpuTexture rampT;
            check(r.uploadRgba(ramp.data(), 16, 1, rampT, err), "sharpenTexture");
            DrawItem rd{&m, &rampT, {}, {1, 1, 1, 1}, -1, &opaqueM};
            mat4Identity(rd.model);
            auto slope = [&](const char *what, int &flat) {
                int best = 0; flat = -1;
                if (!r.drawScene(fb, {rd}, err) || !r.readback(img, err)) { check(false, what); return 0; }
                uint32_t y = uint32_t(oy) + oh / 2;
                for (uint32_t x = uint32_t(ox) + ow / 4; x + 1 < uint32_t(ox) + ow * 3 / 4; ++x)
                    best = std::max(best, std::abs(int(px(img, W, x + 1, y)[1]) - int(px(img, W, x, y)[1])));
                flat = px(img, W, uint32_t(ox) + ow * 2 / 5, y)[1];
                return best;
            };
            int flat0, flat1;
            check(r.applySettings(sf, err), "sharpenOffApply");
            int s0 = slope("sharpenOff", flat0);
            RenderSettings sh = sf; sh.sharpen = 1.0f;
            check(r.applySettings(sh, err), "sharpenApply");
            int s1b = slope("sharpenOn", flat1);
            j.kvi("sharpenSlopeOff", s0).kvi("sharpenSlopeOn", s1b);
            check(s1b > s0 && std::abs(flat0 - flat1) <= 2, "sharpen");
            sh.fxaa = true;
            check(r.applySettings(sh, err) && r.drawScene(fb, {rd}, err), "sharpenWithFxaa");
            r.destroy(rampT);
        }
        // Anisotropic filtering: mip 0 is red, every smaller mip green. On a floor seen at a grazing angle isotropic
        // filtering falls back to the small mips (green); 16x keeps far more of mip 0.
        j.kvi("maxAnisotropy", r.device().maxAnisotropy);
        if (r.device().maxAnisotropy > 1) {
            NutTexture at; at.width = 512; at.height = 512;   // dense enough to be minified at this distance
            at.format = TexFormat::RGBA8; at.dataOffset = 0;
            std::vector<uint8_t> ad;
            for (uint32_t e = 512, lvl = 0; e; e >>= 1, ++lvl) {
                at.mipSizes.push_back(e * e * 4);
                for (uint32_t k = 0; k < e * e; ++k) { const uint8_t c[4] = {uint8_t(lvl ? 0 : 255), uint8_t(lvl ? 255 : 0), 0, 255}; ad.insert(ad.end(), c, c + 4); }
            }
            at.dataSize = uint32_t(ad.size());
            std::vector<Vertex> uvV = fv;                                  // the shared floor has one constant UV
            for (Vertex &x : uvV) { x.uv[0] = x.pos[0] / 10.0f + 0.5f; x.uv[1] = x.pos[2] / 10.0f + 0.5f; }
            GpuMesh uvFloor;
            check(r.uploadMesh(uvV, fi, uvFloor, err), "anisoMesh");
            Material flatM; flatM.unlit = true; flatM.blend = BlendMode::Opaque;
            SceneFrame fa; fa.lit = false;
            float ea[3] = {0, 0.35f, 5.0f}, aa[3] = {0, 0, 0};
            camera(fa, ea, aa);
            auto redSum = [&](int level, const char *what) -> long {
                RenderSettings sa = sf; sa.anisotropy = level;
                GpuTexture t;
                if (!r.applySettings(sa, err) || !r.uploadTexture(at, ad.data(), t, err)) { check(false, what); return 0; }
                DrawItem d{&uvFloor, &t, {}, {1, 1, 1, 1}, -1, &flatM};
                mat4Identity(d.model);
                long n = 0;
                if (!r.drawScene(fa, {d}, err) || !r.readback(img, err)) check(false, what);
                else for (uint32_t y = 0; y < H; ++y) for (uint32_t x = 0; x < W; ++x) n += px(img, W, x, y)[0];
                r.destroy(t);
                return n;
            };
            long iso = redSum(1, "anisoOff"), ani = redSum(16, "anisoOn");
            j.kvi("anisoRedOff", iso).kvi("anisoRedOn", ani);
            check(ani > iso + iso / 5, "anisotropy");
            r.destroy(uvFloor);
        }
        // Full default pipeline (all effects on) still draws.
        check(r.applySettings(renderPreset(2), err) && r.drawScene(f, {fl, ca, glow}, err), "presetTinggi");
        r.destroy(floorM); r.destroy(casterM);
    }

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
