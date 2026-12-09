// SPDX-License-Identifier: MIT
// Generic 3D arena-fighter rules for engine content: movement, dash, jump, guard, melee combo chains with
// hit spheres against fighter capsules, hitstun/knockback, HP, energy (charge, regen), an energy projectile
// skill and an area special, KO/time-out. Archetypes are engine data (original, procedural); nothing here
// is taken from any game. Fixed time step; deterministic for identical inputs.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../runtime/collision.h"

namespace nsc {

struct MoveDef {
    std::string name;
    float startup = 0.10f, active = 0.08f, recovery = 0.20f;   // seconds
    float damage = 40, reach = 0.9f, hitRadius = 0.55f, hitHeight = 1.0f;
    float knockback = 2.0f, launch = 0.0f, hitstun = 0.35f;
    float lunge = 1.5f;                // forward speed during startup+active
    int next = -1;                     // next move of the combo chain (attack pressed during recovery)
    float energyGain = 6;              // attacker energy on hit
};

struct FighterDef {
    std::string name;
    float maxHp = 1000, maxEnergy = 100, energyRegen = 4, chargeRate = 35;
    float walkSpeed = 4.5f, dashSpeed = 11, dashTime = 0.22f, jumpVel = 7.5f, gravity = 20;
    float radius = 0.45f, height = 1.8f;
    std::vector<MoveDef> moves;        // moves[0] starts the light combo chain
    // Skill: projectile. Special: burst around the fighter.
    float skillCost = 25, skillDamage = 90, skillSpeed = 14, skillRadius = 0.4f, skillRange = 18;
    float specialCost = 60, specialDamage = 180, specialRadius = 2.6f, specialStartup = 0.35f;
    float guardChip = 0.1f;            // fraction of damage taken through guard
};

// Built-in archetypes (balanced engine test data).
FighterDef archetypeStriker();         // fast, 4-hit chain, weaker skill
FighterDef archetypeBrawler();         // slow, 3-hit chain with launcher, strong special

enum class FState : uint8_t { Idle, Walk, Dash, Jump, Attack, Skill, Special, Hitstun, Guard, Charge, KO };

struct FighterInput {
    float moveX = 0, moveZ = 0;        // desired world-space direction (length <= 1)
    bool attack = false, skill = false, special = false, jump = false, dash = false, guard = false, charge = false;
};

struct Fighter {
    FighterDef def;
    float pos[3] = {0, 0, 0}, vel[3] = {0, 0, 0};
    float yaw = 0;                     // facing (radians, 0 = +Z)
    float hp = 0, energy = 0;
    FState state = FState::Idle;
    float stateTime = 0;
    int move = -1;                     // current move index while attacking
    bool moveHit = false, chainQueued = false;
    int combo = 0;                     // consecutive hits landed by this fighter on the current hitstun streak
    int maxCombo = 0;
    float dashLeft = 0, stun = 0;
    bool grounded = true;
    bool prevAttack = false, prevSkill = false, prevSpecial = false, prevJump = false, prevDash = false;
};

struct Projectile { int owner; float pos[3], vel[3]; float radius, damage, travelled, range; };

struct MatchEvent {
    enum Type : uint8_t { Hit, Block, Skill, Special, KO, Timeout } type;
    int attacker, defender;
    float damage;
    float pos[3];
    int combo;
};

struct Arena { float radius = 12; std::vector<Aabb> obstacles; };

class Match {
public:
    Match(const FighterDef &a, const FighterDef &b, const Arena &arena, float timeLimit = 99);
    void step(float dt, const FighterInput in[2]);   // call at a fixed rate (e.g. 60 Hz)
    const Fighter &fighter(int i) const { return f_[i]; }
    Fighter &fighter(int i) { return f_[i]; }
    const std::vector<Projectile> &projectiles() const { return proj_; }
    std::vector<MatchEvent> takeEvents() { std::vector<MatchEvent> e; e.swap(events_); return e; }
    bool over() const { return over_; }
    int winner() const { return winner_; }       // -1 draw / running
    float timeLeft() const { return timeLeft_; }
    const Arena &arena() const { return arena_; }

private:
    void stepFighter(int i, float dt, const FighterInput &in);
    void applyHit(int att, int def, float damage, float knock, float launch, float hitstun, const float from[3], MatchEvent::Type kind);
    void constrain(Fighter &f, const float delta[3]);
    Fighter f_[2];
    std::vector<Projectile> proj_;
    std::vector<MatchEvent> events_;
    Arena arena_;
    float timeLeft_;
    bool over_ = false;
    int winner_ = -1;
    bool flip_ = false;
};

// Opponent AI: approaches, attacks in range, guards on a telegraphed attack, uses the skill at range and the
// special when energy allows, charges when safe. Difficulty 0..2 sets reaction delay and decision quality.
class FighterAI {
public:
    explicit FighterAI(int difficulty = 1, uint32_t seed = 12345);
    FighterInput think(const Match &m, int self, float dt);
    int difficulty() const { return diff_; }
private:
    float rnd();
    int diff_;
    uint32_t rng_;
    float reaction_ = 0, decisionCooldown_ = 0;
    bool guarding_ = false, idle_ = false;
};

// Camera that frames both fighters from the side of the line between them, with smoothing.
struct FightCamera {
    float eye[3] = {0, 4, 10}, at[3] = {0, 1, 0};
    float side = 1;                    // which side of the fighter line the camera stays on
    void update(const float a[3], const float b[3], float dt, float fovY = 1.0f);
};

}  // namespace nsc
