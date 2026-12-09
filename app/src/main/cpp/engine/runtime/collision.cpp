// SPDX-License-Identifier: MIT
#include "collision.h"

#include <algorithm>
#include <cmath>

namespace nsc {

bool resolveSphereAabb(float c[3], float r, const Aabb &b) {
    float q[3], d[3], d2 = 0;
    for (int k = 0; k < 3; ++k) { q[k] = std::clamp(c[k], b.min[k], b.max[k]); d[k] = c[k] - q[k]; d2 += d[k] * d[k]; }
    if (d2 >= r * r) return false;
    if (d2 > 1e-12f) {                         // centre outside the box: push along the closest-point normal
        float len = std::sqrt(d2), push = r - len;
        for (int k = 0; k < 3; ++k) c[k] += d[k] / len * push;
        return true;
    }
    // Centre inside the box: leave through the nearest face.
    int axis = 0; float best = 1e30f, dir = 1;
    for (int k = 0; k < 3; ++k) {
        float lo = c[k] - b.min[k], hi = b.max[k] - c[k];
        if (lo < best) { best = lo; axis = k; dir = -1; }
        if (hi < best) { best = hi; axis = k; dir = 1; }
    }
    c[axis] = dir > 0 ? b.max[axis] + r : b.min[axis] - r;
    return true;
}

bool resolveSphereGround(float c[3], float r, float g) {
    if (c[1] - r >= g) return false;
    c[1] = g + r;
    return true;
}

bool moveSphere(float c[3], float r, const float delta[3], const std::vector<Aabb> &boxes, float g, int it) {
    for (int k = 0; k < 3; ++k) c[k] += delta[k];
    bool grounded = false;
    for (int pass = 0; pass < it; ++pass) {
        bool any = false;
        for (const Aabb &b : boxes) any |= resolveSphereAabb(c, r, b);
        grounded |= resolveSphereGround(c, r, g);
        if (!any) break;
    }
    return grounded || c[1] - r <= g + 1e-4f;
}

}  // namespace nsc
