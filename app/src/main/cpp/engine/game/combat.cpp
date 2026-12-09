// SPDX-License-Identifier: MIT
#include "combat.h"

#include <algorithm>
#include <cmath>

namespace nsc {

namespace {
constexpr float kPi = 3.14159265f;
float len2(float x, float z) { return std::sqrt(x * x + z * z); }
float wrapAngle(float a) { while (a > kPi) a -= 2 * kPi; while (a < -kPi) a += 2 * kPi; return a; }
// Distance from point p to the fighter's vertical capsule axis (segment y in [r, h - r]).
float capsuleDist(const Fighter &f, const float p[3]) {
    float lo = f.pos[1] + f.def.radius, hi = f.pos[1] + f.def.height - f.def.radius;
    float y = std::clamp(p[1], lo, hi);
    float dx = p[0] - f.pos[0], dy = p[1] - y, dz = p[2] - f.pos[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
}  // namespace

FighterDef archetypeStriker() {
    FighterDef d; d.name = "Striker";
    d.maxHp = 950; d.walkSpeed = 5.0f; d.dashSpeed = 12; d.skillDamage = 70; d.skillCost = 20;
    auto mk = [](const char *n, float st, float ac, float rc, float dmg, float kb, float hs, int next) {
        MoveDef m; m.name = n; m.startup = st; m.active = ac; m.recovery = rc; m.damage = dmg; m.knockback = kb; m.hitstun = hs; m.next = next; return m;
    };
    d.moves = {mk("jab", 0.08f, 0.06f, 0.16f, 30, 1.0f, 0.32f, 1), mk("cross", 0.09f, 0.06f, 0.18f, 35, 1.2f, 0.34f, 2),
               mk("hook", 0.11f, 0.07f, 0.22f, 45, 1.6f, 0.38f, 3), mk("finisher", 0.16f, 0.09f, 0.40f, 75, 6.0f, 0.60f, -1)};
    d.moves[3].launch = 3.5f; d.moves[3].reach = 1.1f;
    return d;
}

FighterDef archetypeBrawler() {
    FighterDef d; d.name = "Brawler";
    d.maxHp = 1150; d.walkSpeed = 3.8f; d.dashSpeed = 9; d.jumpVel = 7; d.radius = 0.55f; d.height = 2.0f;
    d.specialDamage = 220; d.specialRadius = 3.0f;
    auto mk = [](const char *n, float st, float ac, float rc, float dmg, float kb, float hs, int next) {
        MoveDef m; m.name = n; m.startup = st; m.active = ac; m.recovery = rc; m.damage = dmg; m.knockback = kb; m.hitstun = hs; m.next = next; return m;
    };
    d.moves = {mk("palm", 0.12f, 0.08f, 0.22f, 50, 1.5f, 0.38f, 1), mk("elbow", 0.14f, 0.08f, 0.24f, 60, 1.8f, 0.40f, 2),
               mk("launcher", 0.20f, 0.10f, 0.45f, 95, 3.0f, 0.70f, -1)};
    d.moves[2].launch = 6.5f; d.moves[2].reach = 1.2f; d.moves[2].hitRadius = 0.7f;
    return d;
}

Match::Match(const FighterDef &a, const FighterDef &b, const Arena &arena, float timeLimit) : arena_(arena), timeLeft_(timeLimit) {
    f_[0].def = a; f_[1].def = b;
    for (int i = 0; i < 2; ++i) { f_[i].hp = f_[i].def.maxHp; f_[i].energy = f_[i].def.maxEnergy * 0.3f; }
    f_[0].pos[2] = 3; f_[1].pos[2] = -3;
    f_[0].yaw = kPi; f_[1].yaw = 0;   // facing each other
}

void Match::constrain(Fighter &f, const float delta[3]) {
    float c[3] = {f.pos[0], f.pos[1] + f.def.radius, f.pos[2]};
    float d[3] = {delta[0], 0, delta[2]};
    moveSphere(c, f.def.radius, d, arena_.obstacles, -1e9f);   // horizontal only; vertical handled by the jump
    f.pos[0] = c[0]; f.pos[2] = c[2];
    f.pos[1] += delta[1];
    float r = len2(f.pos[0], f.pos[2]), lim = arena_.radius - f.def.radius;
    if (r > lim) { f.pos[0] *= lim / r; f.pos[2] *= lim / r; }
    if (f.pos[1] <= 0) { f.pos[1] = 0; if (f.vel[1] < 0) f.vel[1] = 0; f.grounded = true; } else f.grounded = false;
}

void Match::applyHit(int att, int def, float damage, float knock, float launch, float hitstun, const float from[3], MatchEvent::Type kind) {
    Fighter &a = f_[att], &d = f_[def];
    if (d.state == FState::KO) return;
    float dx = d.pos[0] - from[0], dz = d.pos[2] - from[2], l = len2(dx, dz);
    if (l < 1e-4f) { dx = std::sin(a.yaw); dz = std::cos(a.yaw); l = 1; }
    dx /= l; dz /= l;
    // Guard holds against hits from the front half-space.
    bool front = std::sin(d.yaw) * -dx + std::cos(d.yaw) * -dz > 0;
    MatchEvent e{kind, att, def, 0, {d.pos[0], d.pos[1] + d.def.height * 0.6f, d.pos[2]}, 0};
    if (d.state == FState::Guard && front) {
        float chip = damage * d.def.guardChip;
        d.hp = std::max(0.0f, d.hp - chip);
        d.vel[0] = dx * knock * 0.5f; d.vel[2] = dz * knock * 0.5f;
        d.energy = std::min(d.def.maxEnergy, d.energy + 3);
        e.type = MatchEvent::Block; e.damage = chip;
    } else {
        // Combo scaling: each further hit of a streak does 10% less, down to 50%.
        bool streak = d.state == FState::Hitstun;
        a.combo = streak ? a.combo + 1 : 1;
        a.maxCombo = std::max(a.maxCombo, a.combo);
        float scale = std::max(0.5f, 1.0f - 0.1f * float(a.combo - 1));
        float dmg = damage * scale;
        d.hp = std::max(0.0f, d.hp - dmg);
        d.state = FState::Hitstun; d.stateTime = 0; d.move = -1;
        d.vel[0] = dx * knock; d.vel[2] = dz * knock;
        if (launch > 0) { d.vel[1] = launch; d.grounded = false; }
        d.stun = hitstun;
        d.yaw = std::atan2(-dx, -dz);
        a.energy = std::min(a.def.maxEnergy, a.energy + (kind == MatchEvent::Hit && a.move >= 0 ? a.def.moves[size_t(a.move)].energyGain : 4));
        e.damage = dmg; e.combo = a.combo;
    }
    events_.push_back(e);
    if (d.hp <= 0) {
        d.state = FState::KO; d.stateTime = 0;
        events_.push_back({MatchEvent::KO, att, def, 0, {d.pos[0], d.pos[1], d.pos[2]}, a.combo});
        over_ = true; winner_ = att;
    }
}

void Match::stepFighter(int i, float dt, const FighterInput &in) {
    Fighter &f = f_[i];
    const Fighter &o = f_[1 - i];
    const FighterDef &d = f.def;
    bool pAttack = in.attack && !f.prevAttack, pSkill = in.skill && !f.prevSkill, pSpecial = in.special && !f.prevSpecial;
    bool pJump = in.jump && !f.prevJump, pDash = in.dash && !f.prevDash;
    f.prevAttack = in.attack; f.prevSkill = in.skill; f.prevSpecial = in.special; f.prevJump = in.jump; f.prevDash = in.dash;
    f.stateTime += dt;
    float toO = std::atan2(o.pos[0] - f.pos[0], o.pos[2] - f.pos[2]);
    float mv = std::min(1.0f, len2(in.moveX, in.moveZ));
    float delta[3] = {0, 0, 0};

    switch (f.state) {
        case FState::KO: break;
        case FState::Hitstun:
            if (f.stateTime >= f.stun && f.grounded) { f.state = FState::Idle; f.stateTime = 0; f_[1 - i].combo = 0; }
            break;
        case FState::Attack: {
            const MoveDef &m = d.moves[size_t(f.move)];
            float t = f.stateTime;
            if (pAttack && m.next >= 0 && t > m.startup) f.chainQueued = true;
            if (t < m.startup + m.active) {
                float fx = std::sin(f.yaw), fz = std::cos(f.yaw);
                delta[0] += fx * m.lunge * dt; delta[2] += fz * m.lunge * dt;
            }
            if (!f.moveHit && t >= m.startup && t < m.startup + m.active) {
                float hp[3] = {f.pos[0] + std::sin(f.yaw) * m.reach, f.pos[1] + m.hitHeight, f.pos[2] + std::cos(f.yaw) * m.reach};
                if (capsuleDist(o, hp) <= m.hitRadius + o.def.radius) {
                    f.moveHit = true;
                    applyHit(i, 1 - i, m.damage, m.knockback, m.launch, m.hitstun, f.pos, MatchEvent::Hit);
                }
            }
            if (t >= m.startup + m.active + m.recovery * (f.chainQueued ? 0.4f : 1.0f)) {
                if (f.chainQueued && m.next >= 0) { f.move = m.next; f.stateTime = 0; f.moveHit = false; f.chainQueued = false; f.yaw = toO; }
                else { f.state = FState::Idle; f.stateTime = 0; f.move = -1; }
            }
            break;
        }
        case FState::Skill:
            if (f.stateTime >= 0.35f) { f.state = FState::Idle; f.stateTime = 0; }
            break;
        case FState::Special:
            if (f.stateTime >= d.specialStartup && f.move == -2) {
                f.move = -3;   // burst fired once
                float dist = len2(o.pos[0] - f.pos[0], o.pos[2] - f.pos[2]);
                events_.push_back({MatchEvent::Special, i, 1 - i, 0, {f.pos[0], f.pos[1] + 1, f.pos[2]}, 0});
                if (dist <= d.specialRadius + o.def.radius && std::fabs(o.pos[1] - f.pos[1]) < 2.5f)
                    applyHit(i, 1 - i, d.specialDamage, 7.0f, 4.0f, 0.8f, f.pos, MatchEvent::Special);
            }
            if (f.stateTime >= d.specialStartup + 0.5f) { f.state = FState::Idle; f.stateTime = 0; f.move = -1; }
            break;
        case FState::Dash:
            delta[0] += std::sin(f.yaw) * d.dashSpeed * dt; delta[2] += std::cos(f.yaw) * d.dashSpeed * dt;
            f.dashLeft -= dt;
            if (f.dashLeft <= 0) { f.state = FState::Idle; f.stateTime = 0; }
            break;
        default: {   // Idle, Walk, Jump, Guard, Charge: free states
            if (f.grounded && in.guard) { f.state = FState::Guard; f.yaw = toO; break; }
            if (f.grounded && in.charge) {
                f.state = FState::Charge;
                f.energy = std::min(d.maxEnergy, f.energy + d.chargeRate * dt);
                break;
            }
            if (pSpecial && f.grounded && f.energy >= d.specialCost) {
                f.energy -= d.specialCost; f.state = FState::Special; f.stateTime = 0; f.move = -2; f.yaw = toO; break;
            }
            if (pSkill && f.energy >= d.skillCost) {
                f.energy -= d.skillCost; f.state = FState::Skill; f.stateTime = 0; f.yaw = toO;
                Projectile p{i, {f.pos[0] + std::sin(toO) * 0.8f, f.pos[1] + 1.1f, f.pos[2] + std::cos(toO) * 0.8f},
                             {std::sin(toO) * d.skillSpeed, 0, std::cos(toO) * d.skillSpeed}, d.skillRadius, d.skillDamage, 0, d.skillRange};
                proj_.push_back(p);
                events_.push_back({MatchEvent::Skill, i, 1 - i, 0, {p.pos[0], p.pos[1], p.pos[2]}, 0});
                break;
            }
            if (pAttack && !d.moves.empty()) {
                f.state = FState::Attack; f.move = 0; f.stateTime = 0; f.moveHit = false; f.chainQueued = false; f.yaw = toO; break;
            }
            if (pDash && f.grounded) {
                f.state = FState::Dash; f.dashLeft = d.dashTime; f.stateTime = 0;
                if (mv > 0.2f) f.yaw = std::atan2(in.moveX, in.moveZ);
                break;
            }
            if (pJump && f.grounded) { f.vel[1] = d.jumpVel; f.grounded = false; }
            if (mv > 0.05f) {
                delta[0] += in.moveX / std::max(mv, 1.0f) * d.walkSpeed * dt;
                delta[2] += in.moveZ / std::max(mv, 1.0f) * d.walkSpeed * dt;
                // Turn towards the movement, keep facing the opponent when close.
                float dist = len2(o.pos[0] - f.pos[0], o.pos[2] - f.pos[2]);
                float want = dist < 4 ? toO : std::atan2(in.moveX, in.moveZ);
                f.yaw += wrapAngle(want - f.yaw) * std::min(1.0f, 12 * dt);
                f.state = f.grounded ? FState::Walk : FState::Jump;
            } else f.state = f.grounded ? FState::Idle : FState::Jump;
        }
    }
    // Leave guard/charge when released.
    if ((f.state == FState::Guard && !in.guard) || (f.state == FState::Charge && !in.charge)) { f.state = FState::Idle; f.stateTime = 0; }
    // Passive energy regeneration outside of charge.
    if (f.state != FState::Charge && f.state != FState::KO) f.energy = std::min(d.maxEnergy, f.energy + d.energyRegen * dt);
    // Physics: knockback decays on the ground, gravity in the air.
    if (!f.grounded || f.vel[1] > 0) f.vel[1] -= d.gravity * dt;
    float damp = f.grounded ? std::exp(-8.0f * dt) : std::exp(-1.0f * dt);
    f.vel[0] *= damp; f.vel[2] *= damp;
    delta[0] += f.vel[0] * dt; delta[1] += f.vel[1] * dt; delta[2] += f.vel[2] * dt;
    constrain(f, delta);
}

void Match::step(float dt, const FighterInput in[2]) {
    if (over_) return;
    timeLeft_ -= dt;
    // Fighters act in alternating order each step so neither side gets a systematic first-hit advantage.
    int order[2] = {flip_ ? 1 : 0, flip_ ? 0 : 1};
    flip_ = !flip_;
    for (int k = 0; k < 2 && !over_; ++k) stepFighter(order[k], dt, in[order[k]]);
    // Body separation: fighters cannot overlap.
    float dx = f_[1].pos[0] - f_[0].pos[0], dz = f_[1].pos[2] - f_[0].pos[2], dist = len2(dx, dz);
    float minD = f_[0].def.radius + f_[1].def.radius;
    if (dist < minD && std::fabs(f_[1].pos[1] - f_[0].pos[1]) < 1.5f) {
        if (dist < 1e-4f) { dx = 1; dz = 0; dist = 1; }
        float push = (minD - dist) / 2;
        for (int i = 0; i < 2; ++i) {
            float s = i == 0 ? -1.f : 1.f;
            float d[3] = {s * dx / dist * push, 0, s * dz / dist * push};
            constrain(f_[i], d);
        }
    }
    // Projectiles.
    for (auto &p : proj_) {
        for (int k = 0; k < 3; ++k) p.pos[k] += p.vel[k] * dt;
        p.travelled += len2(p.vel[0], p.vel[2]) * dt;
        Fighter &t = f_[1 - p.owner];
        if (!over_ && capsuleDist(t, p.pos) <= p.radius + t.def.radius) {
            applyHit(p.owner, 1 - p.owner, p.damage, 3.0f, 1.0f, 0.45f, p.pos, MatchEvent::Hit);
            p.travelled = p.range + 1;
        }
        for (auto &b : arena_.obstacles)
            if (p.pos[0] > b.min[0] && p.pos[0] < b.max[0] && p.pos[1] > b.min[1] && p.pos[1] < b.max[1] && p.pos[2] > b.min[2] && p.pos[2] < b.max[2])
                p.travelled = p.range + 1;
    }
    proj_.erase(std::remove_if(proj_.begin(), proj_.end(), [](const Projectile &p) { return p.travelled > p.range; }), proj_.end());
    if (!over_ && timeLeft_ <= 0) {
        timeLeft_ = 0; over_ = true;
        float a = f_[0].hp / f_[0].def.maxHp, b = f_[1].hp / f_[1].def.maxHp;
        winner_ = a > b ? 0 : b > a ? 1 : -1;
        events_.push_back({MatchEvent::Timeout, winner_, winner_ < 0 ? -1 : 1 - winner_, 0, {0, 0, 0}, 0});
    }
}

// ---------------------------------------------------------------------------------- AI
FighterAI::FighterAI(int difficulty, uint32_t seed) : diff_(std::clamp(difficulty, 0, 2)), rng_(seed ? seed : 1) {}
float FighterAI::rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return float(rng_ >> 8) / float(1u << 24); }

FighterInput FighterAI::think(const Match &m, int self, float dt) {
    FighterInput in;
    const Fighter &me = m.fighter(self), &op = m.fighter(1 - self);
    if (m.over() || me.state == FState::KO) return in;
    const float reactionTime[3] = {0.45f, 0.25f, 0.12f};
    const float guardChance[3] = {0.15f, 0.45f, 0.75f};
    float dx = op.pos[0] - me.pos[0], dz = op.pos[2] - me.pos[2], dist = len2(dx, dz);
    float nx = dist > 1e-4f ? dx / dist : 0, nz = dist > 1e-4f ? dz / dist : 1;
    decisionCooldown_ -= dt;
    // Defence: a telegraphed opponent attack in reach (or a projectile heading here) -> guard after the reaction delay.
    bool threat = (op.state == FState::Attack && dist < 2.6f) || (op.state == FState::Special && dist < op.def.specialRadius + 1);
    for (auto &p : m.projectiles())
        if (p.owner != self) {
            float px = me.pos[0] - p.pos[0], pz = me.pos[2] - p.pos[2];
            if (px * p.vel[0] + pz * p.vel[2] > 0 && len2(px, pz) < 6) threat = true;
        }
    if (threat) {
        reaction_ += dt;
        if (reaction_ >= reactionTime[diff_]) {
            if (!guarding_ && decisionCooldown_ <= 0) { guarding_ = rnd() < guardChance[diff_]; decisionCooldown_ = 0.3f; }
            if (guarding_) { in.guard = true; return in; }
        }
    } else { reaction_ = 0; guarding_ = false; }
    // Offence.
    if (me.energy >= me.def.specialCost && dist < me.def.specialRadius && rnd() < 0.02f * float(diff_ + 1)) { in.special = true; return in; }
    if (dist > 6 && me.energy >= me.def.skillCost && decisionCooldown_ <= 0 && rnd() < 0.3f) { in.skill = true; decisionCooldown_ = 1.2f; return in; }
    if (dist > 5 && me.energy < me.def.maxEnergy * 0.5f && op.state != FState::Attack && dist > 9 && rnd() < 0.5f) { in.charge = true; return in; }
    // Hesitation: lower difficulties idle for short random stretches.
    const float hesitate[3] = {0.35f, 0.12f, 0.0f};
    if (decisionCooldown_ <= 0 && rnd() < hesitate[diff_] * dt * 6) { decisionCooldown_ = 0.4f + rnd() * 0.4f; idle_ = true; }
    if (idle_) { if (decisionCooldown_ > 0) return in; idle_ = false; }
    if (dist < 1.6f) {
        // Punish: opponent in attack recovery or hitstun -> attack immediately (hard/normal).
        bool opening = (op.state == FState::Attack && op.move >= 0 &&
                        op.stateTime > op.def.moves[size_t(op.move)].startup + op.def.moves[size_t(op.move)].active) ||
                       op.state == FState::Hitstun || op.state == FState::Charge;
        float pressRate = opening ? (diff_ == 0 ? 0.3f : 0.9f) : 0.35f + 0.25f * float(diff_);
        // Easy stops after the first hit of a chain; harder levels finish the chain.
        bool canChain = diff_ > 0 || me.state != FState::Attack;
        in.attack = canChain && (me.state != FState::Attack || me.stateTime > 0.12f) && rnd() < pressRate;
        if (me.hp < me.def.maxHp * 0.25f && rnd() < 0.05f) { in.dash = true; in.moveX = -nx; in.moveZ = -nz; }   // back off when low
        return in;
    }
    // Approach, occasionally dash in or jump.
    in.moveX = nx; in.moveZ = nz;
    if (dist > 4 && rnd() < 0.01f * float(diff_ + 1)) in.dash = true;
    if (rnd() < 0.003f) in.jump = true;
    return in;
}

// ---------------------------------------------------------------------------------- camera
void FightCamera::update(const float a[3], const float b[3], float dt, float fovY) {
    float mid[3] = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2 + 1.0f, (a[2] + b[2]) / 2};
    float dx = b[0] - a[0], dz = b[2] - a[2], sep = len2(dx, dz);
    // Perpendicular to the fighter line, on the side the camera already is (no flips when they cross).
    float px = sep > 1e-3f ? -dz / sep : 1, pz = sep > 1e-3f ? dx / sep : 0;
    float cx = eye[0] - at[0], cz = eye[2] - at[2];
    if (cx * px + cz * pz < 0) { px = -px; pz = -pz; }
    float dist = std::max(6.0f, (sep * 0.5f + 2.0f) / std::tan(fovY * 0.5f) * 0.9f);
    float target[3] = {mid[0] + px * dist, mid[1] + 2.5f + sep * 0.1f, mid[2] + pz * dist};
    float k = 1.0f - std::exp(-6.0f * dt);
    for (int i = 0; i < 3; ++i) { eye[i] += (target[i] - eye[i]) * k; at[i] += (mid[i] - at[i]) * k; }
    side = px;
}

}  // namespace nsc
