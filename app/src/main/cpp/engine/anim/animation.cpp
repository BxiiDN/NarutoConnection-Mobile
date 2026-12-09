// SPDX-License-Identifier: MIT
#include "animation.h"

#include "../asset/skeleton.h"

#include <algorithm>
#include <cmath>

namespace nsc {

static Quat qmul(const Quat &a, const Quat &b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
static Quat axisAngle(int axis, float deg) {
    float h = deg * float(M_PI) / 360.0f, s = std::sin(h);
    Quat q; q.w = std::cos(h);
    (axis == 0 ? q.x : axis == 1 ? q.y : q.z) = s;
    return q;
}
Quat quatFromEulerZYXDeg(const float d[3]) {
    // Skeleton::world(ZYX) applies Z first: R = Rx * Ry * Rz.
    return qmul(qmul(axisAngle(0, d[0]), axisAngle(1, d[1])), axisAngle(2, d[2]));
}

Quat slerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0) { b = {-b.x, -b.y, -b.z, -b.w}; d = -d; }
    float wa, wb;
    if (d > 0.9995f) { wa = 1 - t; wb = t; }
    else { float th = std::acos(d), s = std::sin(th); wa = std::sin((1 - t) * th) / s; wb = std::sin(t * th) / s; }
    Quat r{wa * a.x + wb * b.x, wa * a.y + wb * b.y, wa * a.z + wb * b.z, wa * a.w + wb * b.w};
    float n = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
    if (n > 0) { r.x /= n; r.y /= n; r.z /= n; r.w /= n; }
    return r;
}

Mat4 composeTRS(const BoneTRS &p) {
    const Quat &q = p.r;
    float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z,
          wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    Mat4 m{};
    m[0] = (1 - 2 * (yy + zz)) * p.s[0]; m[1] = 2 * (xy + wz) * p.s[0];       m[2] = 2 * (xz - wy) * p.s[0];
    m[4] = 2 * (xy - wz) * p.s[1];       m[5] = (1 - 2 * (xx + zz)) * p.s[1]; m[6] = 2 * (yz + wx) * p.s[1];
    m[8] = 2 * (xz + wy) * p.s[2];       m[9] = 2 * (yz - wx) * p.s[2];       m[10] = (1 - 2 * (xx + yy)) * p.s[2];
    m[12] = p.t[0]; m[13] = p.t[1]; m[14] = p.t[2]; m[15] = 1;
    return m;
}

Mat4 mul(const Mat4 &a, const Mat4 &b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float v = 0;
            for (int k = 0; k < 4; ++k) v += a[size_t(k * 4 + row)] * b[size_t(c * 4 + k)];
            r[size_t(c * 4 + row)] = v;
        }
    return r;
}

bool invertAffine(const Mat4 &m, Mat4 &o) {
    // 3x3 inverse by cofactors, then -A^-1 * t.
    float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], i = m[10];
    float A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g;
    float det = a * A + b * B + c * C;
    if (std::fabs(det) < 1e-12f) return false;
    float inv = 1.0f / det;
    float r[9] = {A * inv, -(b * i - c * h) * inv, (b * f - c * e) * inv,
                  B * inv, (a * i - c * g) * inv, -(a * f - c * d) * inv,
                  C * inv, -(a * h - b * g) * inv, (a * e - b * d) * inv};  // row-major
    o = Mat4{};
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) o[size_t(col * 4 + row)] = r[row * 3 + col];
    for (int row = 0; row < 3; ++row)
        o[size_t(12 + row)] = -(r[row * 3] * m[12] + r[row * 3 + 1] * m[13] + r[row * 3 + 2] * m[14]);
    o[15] = 1;
    return true;
}

static size_t keyBefore(const std::vector<float> &t, float x) {
    auto it = std::upper_bound(t.begin(), t.end(), x);
    return it == t.begin() ? 0 : size_t(it - t.begin()) - 1;
}

void sampleClip(const Clip &c, float time, const std::vector<BoneTRS> &bind, std::vector<BoneTRS> &pose) {
    pose = bind;
    if (c.duration > 0) time = c.loop ? std::fmod(std::fmod(time, c.duration) + c.duration, c.duration) : std::clamp(time, 0.f, c.duration);
    for (const Track &tr : c.tracks) {
        if (tr.bone >= pose.size() || tr.times.empty() || tr.times.size() != tr.values.size()) continue;
        size_t k = keyBefore(tr.times, time), k2 = std::min(k + 1, tr.times.size() - 1);
        float u = 0;
        if (k2 != k && tr.interp == Interp::Linear && time > tr.times[k])
            u = std::min(1.f, (time - tr.times[k]) / (tr.times[k2] - tr.times[k]));
        const auto &a = tr.values[k], &b = tr.values[k2];
        BoneTRS &p = pose[tr.bone];
        if (tr.channel == Channel::Rotation) p.r = slerp({a[0], a[1], a[2], a[3]}, {b[0], b[1], b[2], b[3]}, u);
        else {
            float *dst = tr.channel == Channel::Translation ? p.t : p.s;
            for (int j = 0; j < 3; ++j) dst[j] = a[size_t(j)] + (b[size_t(j)] - a[size_t(j)]) * u;
        }
    }
}

void worldFromLocal(const std::vector<int16_t> &parents, const std::vector<BoneTRS> &pose, std::vector<Mat4> &world) {
    world.resize(pose.size());
    for (size_t i = 0; i < pose.size(); ++i) {
        Mat4 l = composeTRS(pose[i]);
        int16_t p = i < parents.size() ? parents[i] : -1;
        world[i] = (p >= 0 && size_t(p) < i) ? mul(world[size_t(p)], l) : l;
    }
}

void skinPalette(const std::vector<Mat4> &world, const std::vector<Mat4> &inverseBind, std::vector<float> &palette) {
    for (size_t i = 0; i < world.size(); ++i) {
        Mat4 s = i < inverseBind.size() ? mul(world[i], inverseBind[i]) : world[i];
        palette.insert(palette.end(), s.begin(), s.end());
    }
}

bool bindFromSkeleton(const Skeleton &sk, std::vector<BoneTRS> &bind, std::vector<int16_t> &parents,
                      std::vector<Mat4> &inverseBind) {
    bind.assign(sk.bones.size(), BoneTRS{});
    parents.assign(sk.bones.size(), -1);
    for (size_t i = 0; i < sk.bones.size(); ++i) {
        const Bone &b = sk.bones[i];
        for (int k = 0; k < 3; ++k) { bind[i].t[k] = b.pos[k]; bind[i].s[k] = b.scale[k]; }
        bind[i].r = quatFromEulerZYXDeg(b.rotDeg);
        parents[i] = b.parent;
    }
    std::vector<Mat4> world;
    worldFromLocal(parents, bind, world);
    inverseBind.resize(world.size());
    for (size_t i = 0; i < world.size(); ++i)
        if (!invertAffine(world[i], inverseBind[i])) return false;
    return true;
}

}  // namespace nsc
