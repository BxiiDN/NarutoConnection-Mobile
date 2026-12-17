// SPDX-License-Identifier: MIT
// CPU particle system: emitters spawn particles with randomised velocity; simulation (gravity, drag,
// lifetime, size/colour over life) runs on the CPU and produces camera-facing quads for the renderer
// (ParticleVertex, 4 per quad). Deterministic for a given seed (tests).
#pragma once
#include <cstdint>
#include <vector>

#include "../render/scene_types.h"

namespace nsc {

struct EmitterDesc {
    float rate = 50;                    // particles per second (continuous)
    float lifeMin = 0.6f, lifeMax = 1.2f;
    float speedMin = 1.0f, speedMax = 2.5f;
    float spread = 0.5f;                // cone half-angle (radians) around dir
    float dir[3] = {0, 1, 0};
    float gravity[3] = {0, -2.0f, 0};
    float drag = 0.5f;                  // velocity *= exp(-drag * dt)
    float sizeStart = 0.25f, sizeEnd = 0.05f;
    float colorStart[4] = {1.0f, 0.7f, 0.2f, 1.0f}, colorEnd[4] = {1.0f, 0.1f, 0.0f, 0.0f};
};

struct Particle { float pos[3], vel[3], age, life, seedSize; };

class ParticleSystem {
public:
    explicit ParticleSystem(uint32_t capacity = kMaxParticleQuads, uint32_t seed = 1) : cap_(capacity), rng_(seed ? seed : 1) {}
    int addEmitter(const EmitterDesc &d, const float pos[3]);
    void setEmitterPos(int id, const float pos[3]);
    void setEmitterActive(int id, bool on);
    void setEmitterRate(int id, float rate);
    void burst(int id, uint32_t count);                  // instant spawn (hits, impacts)
    void update(float dt);
    // Camera right/up vectors (world space, unit length) from the view matrix; sortBackToFront for alpha blending.
    void build(const float right[3], const float up[3], const float camPos[3], bool sortBackToFront,
               std::vector<ParticleVertex> &out) const;
    size_t alive() const { return parts_.size(); }
    uint64_t spawned() const { return spawned_; }
    uint64_t dropped() const { return dropped_; }        // spawns refused because the pool was full

private:
    struct Emitter { EmitterDesc d; float pos[3]; bool active = true; float carry = 0; };
    struct Live { Particle p; int emitter; };
    float rnd();                                          // [0, 1)
    void spawn(int id);
    uint32_t cap_;
    uint32_t rng_;
    std::vector<Emitter> em_;
    std::vector<Live> parts_;
    uint64_t spawned_ = 0, dropped_ = 0;
};

// Camera basis from a column-major view matrix (rows of the rotation part).
void cameraBasis(const float view[16], float right[3], float up[3]);

}  // namespace nsc
