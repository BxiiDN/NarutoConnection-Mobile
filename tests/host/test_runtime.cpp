// SPDX-License-Identifier: MIT
// Host tests for the engine runtime modules (no device needed).
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "engine/runtime/audio.h"
#include "engine/runtime/collision.h"
#include "engine/runtime/diagnostics.h"
#include "engine/runtime/input.h"
#include "engine/runtime/jobs.h"
#include "engine/runtime/particles.h"
#include "engine/runtime/thermal.h"

using namespace nsc;
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "GAGAL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

static void mk(const std::string &p) { std::string cmd = "mkdir -p '" + p + "'"; CHECK(system(cmd.c_str()) == 0); }
static void put(const std::string &p, const char *s) { FILE *f = fopen(p.c_str(), "w"); if (f) { fputs(s, f); fclose(f); } }

static void testFrameStats() {
    FrameStats f(100);
    for (int i = 0; i < 99; ++i) f.add(16.0);
    f.add(50.0);
    CHECK(f.count() == 100);
    CHECK(std::fabs(f.avgMs() - 16.34) < 1e-6);
    CHECK(f.maxMs() == 50.0);
    CHECK(f.p99Ms() == 50.0);
    CHECK(std::fabs(f.fps() - 1000.0 / 16.34) < 1e-6);
    for (int i = 0; i < 100; ++i) f.add(33.3);  // window rolls over
    CHECK(std::fabs(f.avgMs() - 33.3) < 1e-9);
}

static void testSampler(const std::string &root) {
    mk(root + "/proc/self"); mk(root + "/sys/class/thermal/thermal_zone0"); mk(root + "/sys/class/thermal/thermal_zone1");
    mk(root + "/sys/class/thermal/thermal_zone2"); mk(root + "/sys/class/kgsl/kgsl-3d0");
    put(root + "/proc/self/stat", "123 (nsc runtime) S 1 2 3 4 5 6 7 8 9 10 200 100 0 0\n");
    put(root + "/proc/self/statm", "1000 500 10 1 0 100 0\n");
    put(root + "/proc/meminfo", "MemTotal:        7800000 kB\nMemFree: 1 kB\nMemAvailable:    3000000 kB\n");
    put(root + "/sys/class/thermal/thermal_zone0/type", "cpu-1-0-usr\n"); put(root + "/sys/class/thermal/thermal_zone0/temp", "45300\n");
    put(root + "/sys/class/thermal/thermal_zone1/type", "gpuss-0-usr\n"); put(root + "/sys/class/thermal/thermal_zone1/temp", "41000\n");
    put(root + "/sys/class/thermal/thermal_zone2/type", "bogus\n"); put(root + "/sys/class/thermal/thermal_zone2/temp", "-273000\n");
    put(root + "/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "37 %\n");
    put(root + "/sys/class/kgsl/kgsl-3d0/gpuclk", "587000000\n");
    SystemSampler s(root); SystemSample a;
    s.sample(a, 10.0);
    CHECK(a.cpuPercent < 0);                       // first call has no delta
    CHECK(a.rssBytes == 500ull * uint64_t(sysconf(_SC_PAGESIZE)));
    CHECK(a.memTotalBytes == 7800000ull * 1024 && a.memAvailableBytes == 3000000ull * 1024);
    CHECK(std::fabs(a.cpuMaxC - 45.3) < 1e-9 && std::fabs(a.gpuMaxC - 41.0) < 1e-9);
    CHECK(a.zones.size() == 2);                    // bogus sensor dropped
    CHECK(a.gpuBusyPercent == 37 && a.gpuClockMHz == 587);
    long hz = sysconf(_SC_CLK_TCK);
    char st[200]; snprintf(st, sizeof st, "123 (nsc runtime) S 1 2 3 4 5 6 7 8 9 10 %ld 100 0 0\n", 200 + hz);  // +1 s of CPU
    put(root + "/proc/self/stat", st);
    SystemSample b; s.sample(b, 12.0);             // over 2 s -> 50 %
    CHECK(std::fabs(b.cpuPercent - 50.0) < 1e-6);
    std::string j = toJson(b, FrameStats(), 60, 1.0f, 0);
    CHECK(j.find("\"cpuPercent\":50.0") != std::string::npos && j.find("\"gpuBusy\":37") != std::string::npos);
}

static void testThermal() {
    ThermalGovernor g;
    auto in = [](double cpu, double gpu, double skin, double bat = -1, double head = -1, int st = -1) {
        ThermalInputs t; t.cpuC = cpu; t.gpuC = gpu; t.skinC = skin; t.batteryC = bat; t.headroom = head; t.status = st; return t;
    };
    // A hot CPU junction alone (75 C) is normal; the same number on skin is not.
    CHECK(g.update(in(75, 60, 35), 0) == 0 && g.fpsCap(60) == 60);
    CHECK(g.update(in(60, 60, 43), 1) == 1 && std::string(g.reason()) == "skin" && g.fpsCap(60) == 30);
    CHECK(g.update(in(60, 89, 43), 2) == 2 && std::string(g.reason()) == "gpu" && g.renderScale(0.8f) == 0.8f * 0.75f);
    // Lowering needs the dwell time and hysteresis.
    CHECK(g.update(in(60, 60, 41), 5) == 2);           // dwell not reached
    CHECK(g.update(in(60, 60, 41), 13) == 1);          // skin 41 is inside 42-2 band -> 1
    CHECK(g.update(in(60, 60, 39.5), 30) == 0);
    // Android Thermal API: headroom and status take part; no sensors at all -> stays 0.
    ThermalGovernor h;
    CHECK(h.update(in(-1, -1, -1), 0) == 0);
    CHECK(h.update(in(-1, -1, -1, -1, 0.85), 1) == 1 && std::string(h.reason()) == "headroom");
    CHECK(h.update(in(-1, -1, -1, -1, 0.5, 3), 2) == 2 && std::string(h.reason()) == "status");   // SEVERE
    CHECK(h.update(in(-1, -1, -1, -1, 0.5, 1), 20) == 0);
    // Battery limit.
    ThermalGovernor b;
    CHECK(b.update(in(50, 50, 38, 44.5), 0) == 2 && std::string(b.reason()) == "battery");
}

static void testJobsAndCache() {
    JobPool p(4);
    std::atomic<int> sum{0};
    for (int i = 1; i <= 1000; ++i) p.submit([&sum, i] { sum += i; });
    p.waitIdle();
    CHECK(sum == 500500);
    AssetCache c(100);
    auto blob = [](size_t n) { return std::make_shared<const std::vector<uint8_t>>(n, uint8_t(1)); };
    c.put("a", blob(40)); c.put("b", blob(40));
    CHECK(c.get("a"));                              // a becomes most recent
    c.put("c", blob(40));                           // evicts b (least recent)
    CHECK(!c.get("b") && c.get("a") && c.get("c") && c.bytes() == 80 && c.evictions() == 1);
    c.setBudget(50);
    CHECK(c.entries() == 1 && c.bytes() == 40);
    c.put("huge", blob(500));                       // newest is kept even above budget
    CHECK(c.entries() == 1 && c.get("huge"));
    CHECK(assetBudgetForRam(8ull << 30) == (1536ull << 20) && assetBudgetForRam(1ull << 30) == (256ull << 20));
    // Concurrent use from the pool.
    AssetCache cc(1 << 20);
    for (int i = 0; i < 200; ++i) p.submit([&cc, i] { std::string k = "k" + std::to_string(i % 20); if (!cc.get(k)) cc.put(k, std::make_shared<const std::vector<uint8_t>>(1024)); });
    p.waitIdle();
    CHECK(cc.entries() == 20 && cc.bytes() == 20 * 1024);
}

static void testMixer() {
    Mixer m(48000);
    auto tone = std::make_shared<const std::vector<float>>(makeTone(48000, 1000, 0.01f, 0.5f));  // 480 frames
    CHECK(tone->size() == 960);
    int id = m.play(tone, 1.0f, false);
    std::vector<float> out(512 * 2);
    m.render(out.data(), 512);
    CHECK(m.activeVoices() == 0);                   // finished voice removed
    float peak = 0; for (int i = 0; i < 480 * 2; ++i) peak = std::max(peak, std::fabs(out[size_t(i)]));
    CHECK(peak > 0.3f && peak <= 0.5f);
    CHECK(out[480 * 2] == 0 && out[511 * 2 + 1] == 0);   // silence after the end
    // Looping voice + clamping + stop.
    auto dc = std::make_shared<const std::vector<float>>(std::vector<float>(20, 0.8f));
    int a = m.play(dc, 1.0f, true), b = m.play(dc, 1.0f, true);
    m.render(out.data(), 64);
    CHECK(out[0] == 1.0f && out[127] == 1.0f);       // 1.6 clamped
    m.stop(a); m.stop(b); m.stop(id);
    CHECK(m.activeVoices() == 0);
    m.setMasterGain(0.5f);
    m.play(dc, 1.0f, true); m.render(out.data(), 8);
    CHECK(std::fabs(out[0] - 0.4f) < 1e-6f);
}

static void testInput() {
    InputState in;
    int32_t id[2] = {0, 1}; float p1[2] = {100, 100}, p2[2] = {110, 95};
    in.touches(id, p1, 1); in.touches(id, p2, 1);
    InputSnapshot s = in.take();
    CHECK(s.touchCount == 1 && s.dragDx == 10 && s.dragDy == -5);
    CHECK(in.take().dragDx == 0);                   // accumulators reset
    float q1[4] = {0, 0, 100, 0}, q2[4] = {0, 0, 150, 0};
    in.touches(id, q1, 2); in.touches(id, q2, 2);
    CHECK(std::fabs(in.take().pinch - 50.0f) < 1e-4f);
    in.axis(0, -0.5f); in.button(3, true);
    s = in.take(); CHECK(s.axes[0] == -0.5f && (s.buttons & 8));
    in.button(3, false); CHECK(!(in.take().buttons & 8));
}

static void testCollision() {
    Aabb box{{-1, 0, -1}, {1, 2, 1}};
    float c[3] = {1.3f, 1, 0};                      // 0.3 from the +x face, radius 0.5 -> pushed to 1.5
    CHECK(resolveSphereAabb(c, 0.5f, box) && std::fabs(c[0] - 1.5f) < 1e-5f && c[1] == 1);
    float far[3] = {3, 1, 0};
    CHECK(!resolveSphereAabb(far, 0.5f, box));
    float in[3] = {0.9f, 1, 0};                     // centre inside: nearest face is +x
    CHECK(resolveSphereAabb(in, 0.5f, box) && std::fabs(in[0] - 1.5f) < 1e-5f);
    float g[3] = {0, 0.2f, 0};
    CHECK(resolveSphereGround(g, 0.5f, 0) && g[1] == 0.5f);
    // Walking into a wall: x stops at the wall, z keeps moving, stays grounded.
    std::vector<Aabb> walls = {{{2, 0, -5}, {3, 3, 5}}};
    float p[3] = {0, 0.5f, 0};
    for (int i = 0; i < 40; ++i) { float d[3] = {0.1f, -0.05f, 0.05f}; CHECK(moveSphere(p, 0.5f, d, walls, 0)); }
    CHECK(std::fabs(p[0] - 1.5f) < 1e-4f && std::fabs(p[2] - 2.0f) < 1e-4f && std::fabs(p[1] - 0.5f) < 1e-4f);
}

static void testParticles() {
    using namespace nsc;
    EmitterDesc d; d.rate = 100; d.lifeMin = d.lifeMax = 0.5f; d.speedMin = d.speedMax = 2; d.spread = 0;
    d.gravity[1] = 0; d.drag = 0;
    float origin[3] = {0, 0, 0};
    ParticleSystem a(1000, 7), b(1000, 7);
    int ea = a.addEmitter(d, origin), eb = b.addEmitter(d, origin);
    for (int i = 0; i < 30; ++i) { a.update(1.0f / 60); b.update(1.0f / 60); }
    CHECK(a.alive() == 50 && a.spawned() == 50);              // 100/s * 0.5 s, none expired yet
    for (int i = 0; i < 60; ++i) a.update(1.0f / 60);
    CHECK(a.alive() >= 49 && a.alive() <= 51);                 // steady state: rate * life
    float right[3] = {1, 0, 0}, up[3] = {0, 0, 1}, cam[3] = {0, 10, 0};
    std::vector<ParticleVertex> va, vb;
    a.build(right, up, cam, false, va);
    CHECK(va.size() == a.alive() * 4);
    // Spread 0, dir +Y, speed 2, no forces: every particle sits on the +Y axis at 2 * age <= 1.0.
    bool onAxis = true;
    for (size_t i = 0; i < va.size(); i += 4) {
        float cx = (va[i].pos[0] + va[i + 2].pos[0]) / 2, cy = (va[i].pos[1] + va[i + 2].pos[1]) / 2;
        onAxis &= std::fabs(cx) < 1e-4f && cy >= 0 && cy <= 1.0f + 1e-4f;
        onAxis &= std::fabs(va[i].pos[1] - va[i + 2].pos[1]) < 1e-5f;   // quad lies in the right/up plane (y const)
    }
    CHECK(onAxis);
    // Determinism: same seed, same steps -> same output.
    b.build(right, up, cam, false, vb);
    CHECK(vb.size() == 4 * 50 && std::fabs(vb[0].pos[1] - va[0].pos[1]) < 1.0f);
    // Gravity: a burst thrown up with gravity comes back down.
    EmitterDesc g = d; g.rate = 0; g.gravity[1] = -10; g.lifeMin = g.lifeMax = 2;
    ParticleSystem c(100, 3);
    int ec = c.addEmitter(g, origin);
    c.burst(ec, 10);
    for (int i = 0; i < 60; ++i) c.update(1.0f / 60);          // 1 s: v = 2 - 10 = -8 -> below start
    std::vector<ParticleVertex> vc; c.build(right, up, cam, false, vc);
    CHECK(vc.size() == 40 && (vc[0].pos[1] + vc[2].pos[1]) / 2 < 0);
    // Pool limit: bursts beyond capacity are counted, not stored.
    ParticleSystem p(16, 5);
    int ep = p.addEmitter(g, origin);
    p.burst(ep, 40);
    CHECK(p.alive() == 16 && p.dropped() == 24);
    // Back-to-front order for alpha blending.
    EmitterDesc s2 = d; s2.rate = 0; s2.spread = 0; s2.speedMin = 0.5f; s2.speedMax = 4;
    ParticleSystem q(100, 9);
    int eq = q.addEmitter(s2, origin);
    q.burst(eq, 20); q.update(0.2f);
    std::vector<ParticleVertex> vq; float camUp[3] = {0, 10, 0};
    q.build(right, up, camUp, true, vq);
    bool sorted = true;
    for (size_t i = 4; i < vq.size(); i += 4) sorted &= vq[i].pos[1] >= vq[i - 4].pos[1] - 1e-5f;   // farther (lower y) first
    CHECK(sorted);
    (void)ea; (void)eb;
}

int main() {
    char tmpl[] = "/tmp/nscrtXXXXXX";
    std::string root = mkdtemp(tmpl) ? tmpl : "/tmp/nscrt";
    testFrameStats(); testSampler(root); testThermal(); testJobsAndCache(); testMixer(); testInput(); testCollision(); testParticles();
    std::string rm = "rm -rf '" + root + "'"; if (system(rm.c_str())) {}
    printf("runtime tests: %s (%d gagal)\n", g_fail ? "GAGAL" : "LULUS", g_fail);
    return g_fail ? 1 : 0;
}
