// Host tests: generic combat rules, AI, fight camera, save state, mod overlay, open-format asset manager.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <unistd.h>

#include "engine/asset/asset_manager.h"
#include "engine/game/combat.h"
#include "engine/runtime/savestate.h"

using namespace nsc;
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "GAGAL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)
static bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

static Match closeMatch(float gap) {
    Arena ar; Match m(archetypeStriker(), archetypeStriker(), ar);
    m.fighter(0).pos[2] = gap / 2; m.fighter(1).pos[2] = -gap / 2;
    m.fighter(0).yaw = 3.14159265f; m.fighter(1).yaw = 0;
    return m;
}
static void run(Match &m, FighterInput a, FighterInput b, float seconds) {
    FighterInput in[2] = {a, b};
    for (int i = 0; i < int(seconds * 60); ++i) m.step(1.0f / 60, in);
}

static void testMelee() {
    Match m = closeMatch(1.2f);
    FighterInput atk; atk.attack = true;
    run(m, atk, {}, 0.2f);
    auto ev = m.takeEvents();
    CHECK(ev.size() == 1 && ev[0].type == MatchEvent::Hit && ev[0].attacker == 0 && near(ev[0].damage, 30));
    CHECK(near(m.fighter(1).hp, 950 - 30) && m.fighter(1).state == FState::Hitstun);
    // Guard from the front: 10% chip, no hitstun.
    Match g = closeMatch(1.2f);
    FighterInput guard; guard.guard = true;
    run(g, {}, guard, 0.1f);
    run(g, atk, guard, 0.2f);
    auto ge = g.takeEvents();
    CHECK(ge.size() == 1 && ge[0].type == MatchEvent::Block && near(ge[0].damage, 3));
    CHECK(g.fighter(1).state == FState::Guard);
}

static void testCombo() {
    Match m = closeMatch(1.1f);
    FighterInput press; press.attack = true;
    FighterInput none;
    FighterInput in[2];
    float total = 0; int hits = 0;
    for (int i = 0; i < 120; ++i) {
        in[0] = (i % 4 < 2) ? press : none;   // tap every 4 frames
        m.step(1.0f / 60, in);
        for (auto &e : m.takeEvents()) if (e.type == MatchEvent::Hit) { total += e.damage; ++hits; }
    }
    CHECK(hits == 4);
    CHECK(m.fighter(0).maxCombo == 4);
    CHECK(near(total, 30 + 35 * 0.9f + 45 * 0.8f + 75 * 0.7f, 0.05f));   // 10% scaling per hit
}

static void testSkillSpecialEnergy() {
    Match m = closeMatch(8.0f);
    m.fighter(0).energy = 50;
    FighterInput sk; sk.skill = true;
    run(m, sk, {}, 1.0f / 60);
    CHECK(m.projectiles().size() == 1);
    CHECK(m.fighter(0).energy < 50 - 20 + 0.2f);
    run(m, {}, {}, 1.0f);
    bool hit = false;
    for (auto &e : m.takeEvents()) hit |= e.type == MatchEvent::Hit && near(e.damage, 70);
    CHECK(hit && m.projectiles().empty());
    // Charge raises energy faster than passive regen.
    Match c = closeMatch(10.0f);
    c.fighter(0).energy = 0; c.fighter(1).energy = 0;
    FighterInput ch; ch.charge = true;
    run(c, ch, {}, 1.0f);
    CHECK(c.fighter(0).energy > 30 && c.fighter(1).energy < 6);
    // Special: area burst.
    Match s = closeMatch(2.0f);
    s.fighter(0).energy = 100;
    FighterInput sp; sp.special = true;
    run(s, sp, {}, 0.6f);
    bool burst = false;
    for (auto &e : s.takeEvents()) burst |= e.type == MatchEvent::Special && e.damage > 0;
    CHECK(burst && s.fighter(0).energy < 100 - 60 + 10);   // cost 60, then regen + energy gained on the hit
}

static void testKoTimeoutArena() {
    Match m = closeMatch(1.2f);
    m.fighter(1).hp = 10;
    FighterInput atk; atk.attack = true;
    run(m, atk, {}, 0.3f);
    CHECK(m.over() && m.winner() == 0 && m.fighter(1).state == FState::KO);
    Arena ar; Match t(archetypeStriker(), archetypeBrawler(), ar, 1.0f);
    t.fighter(1).hp = 500;
    run(t, {}, {}, 1.2f);
    CHECK(t.over() && t.winner() == 0);
    // Arena edge and obstacles.
    Arena box; box.radius = 6; box.obstacles.push_back({{-1, 0, -4}, {1, 2, -3}});
    Match w(archetypeStriker(), archetypeStriker(), box);
    FighterInput walk; walk.moveX = 1;
    run(w, walk, {}, 5.0f);
    float r = std::sqrt(w.fighter(0).pos[0] * w.fighter(0).pos[0] + w.fighter(0).pos[2] * w.fighter(0).pos[2]);
    CHECK(r <= 6 - w.fighter(0).def.radius + 1e-3f);
    FighterInput fwd; fwd.moveZ = -1;   // fighter 1 starts at z=-3 behind the obstacle face z=-3..-4? walk into it
    Match o(archetypeStriker(), archetypeStriker(), box);
    o.fighter(1).pos[2] = -1.5f;
    run(o, {}, fwd, 2.0f);
    CHECK(o.fighter(1).pos[2] >= -3 + o.fighter(1).def.radius - 0.02f);
}

static int playAi(int dA, int dB, uint32_t seed, float *hpA = nullptr) {
    Arena ar; Match m(archetypeStriker(), archetypeStriker(), ar, 60);
    FighterAI a(dA, seed * 2 + 1), b(dB, seed * 2 + 2);
    for (int i = 0; i < 60 * 60 && !m.over(); ++i) {
        FighterInput in[2] = {a.think(m, 0, 1.0f / 60), b.think(m, 1, 1.0f / 60)};
        m.step(1.0f / 60, in);
        m.takeEvents();
    }
    if (hpA) *hpA = m.fighter(0).hp;
    return m.winner();
}

static void testAi() {
    float h1 = 0, h2 = 0;
    int w1 = playAi(1, 1, 7, &h1), w2 = playAi(1, 1, 7, &h2);
    CHECK(w1 == w2 && near(h1, h2));                  // deterministic
    int hardWins = 0, easyWins = 0;
    for (uint32_t s = 1; s <= 20; ++s) {
        int w = (s & 1) ? playAi(2, 0, s) : 1 - playAi(0, 2, s);   // hard AI on alternating sides; result from its view
        if (w == 0) ++hardWins; else if (w == 1) ++easyWins;
    }
    printf("AI sulit vs mudah: %d menang, %d kalah dari 20\n", hardWins, easyWins);
    CHECK(hardWins >= 14);
}

static void testCamera() {
    FightCamera cam;
    float a[3] = {-4, 0, 1}, b[3] = {3, 0, -2};
    for (int i = 0; i < 300; ++i) cam.update(a, b, 1.0f / 60);
    // Both fighters inside a 1.0 rad vertical FOV, 16:10 frustum.
    float f[3] = {cam.at[0] - cam.eye[0], cam.at[1] - cam.eye[1], cam.at[2] - cam.eye[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (float &v : f) v /= fl;
    for (const float *p : {a, b}) {
        float d[3] = {p[0] - cam.eye[0], p[1] + 1 - cam.eye[1], p[2] - cam.eye[2]};
        float dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        float cosang = (d[0] * f[0] + d[1] * f[1] + d[2] * f[2]) / dl;
        CHECK(cosang > std::cos(0.5f));   // within the half vertical FOV (stricter than the horizontal one)
    }
}

static void testSaveState(const std::string &dir) {
    std::string path = dir + "/sub/state.txt", err;
    SaveState s; s.setNum("pos.x", 1.25); s.setStr("mode", "fight"); s.setNum("wins", 3);
    CHECK(s.save(path, err));
    SaveState r; CHECK(r.load(path, err) && near(float(r.num("pos.x", 0)), 1.25f) && r.str("mode") == "fight" && r.num("wins", 0) == 3);
    s.setNum("wins", 4);
    CHECK(s.save(path, err));   // previous valid file becomes .bak
    // Corrupt the main file: load falls back to the backup (wins = 3).
    { std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary); f.seekp(14); f.put('X'); }
    SaveState c; bool bak = false;
    CHECK(c.load(path, err, &bak) && bak && c.num("wins", 0) == 3);
    SaveState none; CHECK(!none.load(dir + "/missing.txt", err));
}

static void testOverlayAndAssets(const std::string &dir) {
    std::string err;
    auto ov = std::make_shared<VfsOverlay>();
    CHECK(!ov->parse("{\"format\":\"other\",\"version\":1,\"entries\":{}}", err));
    std::string json = "{\"format\":\"nsc-vfs-overlay\",\"version\":1,\"generatedAt\":1,\"note\":\"x \\\"q\\\"\",\"entries\":{"
                       "\"Models\\\\Box.OBJ\":{\"file\":\"" + dir + "/mod/box2.obj\",\"mod\":\"m1\",\"size\":10},"
                       "\"empty\":{}}}";
    CHECK(ov->parse(json, err) && ov->size() == 1);
    CHECK(ov->find("models/box.obj") && ov->find("MODELS/BOX.obj")->mod == "m1" && !ov->find("models/other.obj"));
    if (system(("mkdir -p '" + dir + "/root/models' '" + dir + "/mod'").c_str())) {}
    std::ofstream(dir + "/root/models/box.obj") << "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nf 1/1 2/2 3/3 4/4\n";
    std::ofstream(dir + "/mod/box2.obj") << "v 0 0 0\nv 2 0 0\nv 0 2 0\nvn 0 0 1\nf 1//1 2//1 3//1\n";
    std::ofstream(dir + "/root/models/bad.obj") << "v 0 0 0\nf 1 2 3\n";
    // WAV: 4 frames mono 16-bit at 24 kHz.
    {
        std::ofstream w(dir + "/root/beep.wav", std::ios::binary);
        auto u32 = [&](uint32_t v) { w.put(char(v)); w.put(char(v >> 8)); w.put(char(v >> 16)); w.put(char(v >> 24)); };
        auto u16 = [&](uint16_t v) { w.put(char(v)); w.put(char(v >> 8)); };
        w << "RIFF"; u32(36 + 8); w << "WAVE" << "fmt "; u32(16); u16(1); u16(1); u32(24000); u32(48000); u16(2); u16(16);
        w << "data"; u32(8); u16(0); u16(16384); u16(uint16_t(-16384)); u16(0);
    }
    // TGA: 2x1 bottom-up BGRA.
    {
        std::ofstream t(dir + "/root/px.tga", std::ios::binary);
        uint8_t h[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 1, 0, 32, 8};
        t.write(reinterpret_cast<char *>(h), 18);
        uint8_t px[8] = {255, 0, 0, 255, 0, 0, 255, 128};   // blue, red(a=128)
        t.write(reinterpret_cast<char *>(px), 8);
    }
    AssetCache cache(1 << 20);
    JobPool pool(2);
    AssetManager am(dir + "/root", &cache, &pool, 48000);
    auto m = am.mesh("models/box.obj", err);
    CHECK(m && m->vertexCount() == 4 && m->idx.size() == 6 && near(m->normal[2], 1) && near(m->uv[1], 1));   // quad fan, computed normals, v flipped
    auto m2 = am.mesh("models/box.obj", err);
    CHECK(m2.get() == m.get() && am.stats().decodeShared == 1);
    am.setOverlay(ov);
    auto mo = am.mesh("models/box.obj", err);   // different cache key? same key -> still shared while m alive
    CHECK(mo.get() == m.get());
    m.reset(); m2.reset(); mo.reset();
    auto mr = am.mesh("models/box.obj", err);   // re-decoded through the overlay now
    CHECK(mr && mr->vertexCount() == 3 && near(mr->bmax[0], 2) && am.stats().overlayHits >= 1);
    CHECK(!am.mesh("models/bad.obj", err) && err.find("luar rentang") != std::string::npos);
    std::string abs;
    CHECK(!am.resolve("../etc/passwd", abs, err) && !am.resolve("/etc/passwd", abs, err) && !am.resolve("a//b", abs, err));
    auto a = am.audio("beep.wav", err);
    CHECK(a && a->sampleRate == 48000 && a->stereo.size() == 2 * 8 && near(a->stereo[2], a->stereo[3]));   // 4 frames @24k -> 8 @48k, mono duplicated
    auto im = am.image("px.tga", err);
    CHECK(im && im->width == 2 && im->rgba[0] == 0 && im->rgba[2] == 255 && im->rgba[4] == 255 && im->rgba[7] == 128);
    // Async requests complete through poll().
    int okCount = 0, failCount = 0;
    am.request(AssetKind::Mesh, "models/bad.obj", [&](bool ok, const std::string &) { ok ? ++okCount : ++failCount; });
    am.request(AssetKind::Audio, "beep.wav", [&](bool ok, const std::string &) { ok ? ++okCount : ++failCount; });
    pool.waitIdle();
    CHECK(am.poll() == 2 && okCount == 1 && failCount == 1 && am.pending() == 0);
    auto files = am.list({".obj", ".wav"});
    CHECK(files.size() == 3 && files[0] == "beep.wav");
}

int main() {
    char tmpl[] = "/tmp/nscgameXXXXXX";
    std::string dir = mkdtemp(tmpl) ? tmpl : "/tmp/nscgame";
    testMelee(); testCombo(); testSkillSpecialEnergy(); testKoTimeoutArena(); testAi(); testCamera();
    testSaveState(dir); testOverlayAndAssets(dir);
    std::string rm = "rm -rf '" + dir + "'"; if (system(rm.c_str())) {}
    printf("game tests: %s (%d gagal)\n", g_fail ? "GAGAL" : "LULUS", g_fail);
    return g_fail ? 1 : 0;
}
