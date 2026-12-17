// SPDX-License-Identifier: MIT
#include "particles.h"

#include <algorithm>
#include <cmath>

namespace nsc {

float ParticleSystem::rnd() {   // xorshift32
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return float(rng_ >> 8) / float(1u << 24);
}

int ParticleSystem::addEmitter(const EmitterDesc &d, const float pos[3]) {
    Emitter e; e.d = d; e.pos[0] = pos[0]; e.pos[1] = pos[1]; e.pos[2] = pos[2];
    em_.push_back(e);
    return int(em_.size() - 1);
}
void ParticleSystem::setEmitterPos(int id, const float pos[3]) {
    if (id >= 0 && size_t(id) < em_.size()) for (int k = 0; k < 3; ++k) em_[size_t(id)].pos[k] = pos[k];
}
void ParticleSystem::setEmitterRate(int id, float rate) {
    if (id >= 0 && size_t(id) < em_.size()) em_[size_t(id)].d.rate = rate < 0 ? 0 : rate;
}

void ParticleSystem::setEmitterActive(int id, bool on) { if (id >= 0 && size_t(id) < em_.size()) em_[size_t(id)].active = on; }

void ParticleSystem::spawn(int id) {
    if (parts_.size() >= cap_) { ++dropped_; return; }
    const EmitterDesc &d = em_[size_t(id)].d;
    // Random direction inside a cone around d.dir.
    float dl = std::sqrt(d.dir[0] * d.dir[0] + d.dir[1] * d.dir[1] + d.dir[2] * d.dir[2]);
    float a[3] = {0, 1, 0};
    if (dl > 1e-6f) for (int k = 0; k < 3; ++k) a[k] = d.dir[k] / dl;
    float t[3] = {std::fabs(a[1]) < 0.9f ? 0.f : 1.f, std::fabs(a[1]) < 0.9f ? 1.f : 0.f, 0};
    float b1[3] = {a[1] * t[2] - a[2] * t[1], a[2] * t[0] - a[0] * t[2], a[0] * t[1] - a[1] * t[0]};
    float bl = std::sqrt(b1[0] * b1[0] + b1[1] * b1[1] + b1[2] * b1[2]);
    for (float &v : b1) v /= bl;
    float b2[3] = {a[1] * b1[2] - a[2] * b1[1], a[2] * b1[0] - a[0] * b1[2], a[0] * b1[1] - a[1] * b1[0]};
    float cosT = 1.0f - rnd() * (1.0f - std::cos(d.spread)), sinT = std::sqrt(std::max(0.0f, 1 - cosT * cosT));
    float phi = rnd() * 6.2831853f;
    float speed = d.speedMin + (d.speedMax - d.speedMin) * rnd();
    Live l;
    for (int k = 0; k < 3; ++k) {
        l.p.pos[k] = em_[size_t(id)].pos[k];
        l.p.vel[k] = speed * (a[k] * cosT + (b1[k] * std::cos(phi) + b2[k] * std::sin(phi)) * sinT);
    }
    l.p.age = 0;
    l.p.life = d.lifeMin + (d.lifeMax - d.lifeMin) * rnd();
    l.p.seedSize = 0.8f + 0.4f * rnd();
    l.emitter = id;
    parts_.push_back(l);
    ++spawned_;
}

void ParticleSystem::burst(int id, uint32_t count) {
    if (id < 0 || size_t(id) >= em_.size()) return;
    for (uint32_t i = 0; i < count; ++i) spawn(id);
}

void ParticleSystem::update(float dt) {
    if (dt <= 0) return;
    dt = std::min(dt, 0.1f);   // long hitch: do not explode the simulation
    for (auto &p : parts_) {
        const EmitterDesc &d = em_[size_t(p.emitter)].d;
        float damp = std::exp(-d.drag * dt);
        for (int k = 0; k < 3; ++k) {
            p.p.vel[k] = (p.p.vel[k] + d.gravity[k] * dt) * damp;
            p.p.pos[k] += p.p.vel[k] * dt;
        }
        p.p.age += dt;
    }
    parts_.erase(std::remove_if(parts_.begin(), parts_.end(), [](const Live &l) { return l.p.age >= l.p.life; }), parts_.end());
    for (size_t i = 0; i < em_.size(); ++i) {
        Emitter &e = em_[i];
        if (!e.active || e.d.rate <= 0) continue;
        e.carry += e.d.rate * dt;
        while (e.carry >= 1.0f) { spawn(int(i)); e.carry -= 1.0f; }
    }
}

void ParticleSystem::build(const float right[3], const float up[3], const float cam[3], bool sortBackToFront,
                           std::vector<ParticleVertex> &out) const {
    out.clear();
    std::vector<uint32_t> order(parts_.size());
    for (uint32_t i = 0; i < order.size(); ++i) order[i] = i;
    if (sortBackToFront) {
        std::vector<float> d2(parts_.size());
        for (size_t i = 0; i < parts_.size(); ++i) {
            float dx = parts_[i].p.pos[0] - cam[0], dy = parts_[i].p.pos[1] - cam[1], dz = parts_[i].p.pos[2] - cam[2];
            d2[i] = dx * dx + dy * dy + dz * dz;
        }
        std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return d2[a] > d2[b]; });
    }
    out.reserve(order.size() * 4);
    static const float corner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}, uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (uint32_t i : order) {
        const Live &l = parts_[i];
        const EmitterDesc &d = em_[size_t(l.emitter)].d;
        float t = std::clamp(l.p.age / l.p.life, 0.0f, 1.0f);
        float size = (d.sizeStart + (d.sizeEnd - d.sizeStart) * t) * l.p.seedSize * 0.5f;
        float col[4];
        for (int k = 0; k < 4; ++k) col[k] = d.colorStart[k] + (d.colorEnd[k] - d.colorStart[k]) * t;
        for (int c = 0; c < 4; ++c) {
            ParticleVertex v;
            for (int k = 0; k < 3; ++k) v.pos[k] = l.p.pos[k] + (right[k] * corner[c][0] + up[k] * corner[c][1]) * size;
            v.uv[0] = uv[c][0]; v.uv[1] = uv[c][1];
            for (int k = 0; k < 4; ++k) v.color[k] = col[k];
            out.push_back(v);
        }
    }
}

void cameraBasis(const float v[16], float right[3], float up[3]) {
    right[0] = v[0]; right[1] = v[4]; right[2] = v[8];
    up[0] = v[1]; up[1] = v[5]; up[2] = v[9];
}

}  // namespace nsc
