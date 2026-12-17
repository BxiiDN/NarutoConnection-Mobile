// SPDX-License-Identifier: MIT
// Minimal collision for movement: a sphere (character proxy) against axis-aligned boxes and a ground
// plane, resolved by minimum push-out. Several boxes are resolved iteratively.
#pragma once
#include <vector>

namespace nsc {

struct Aabb { float min[3], max[3]; };

// Pushes the sphere centre c (radius r) out of the box. Returns true if they overlapped.
bool resolveSphereAabb(float c[3], float r, const Aabb &b);
// Keeps the sphere above the plane y = groundY; returns true if it was pushed (i.e. it is grounded).
bool resolveSphereGround(float c[3], float r, float groundY);
// Moves the sphere by delta then resolves against all boxes and the ground (up to `iterations` passes).
// Returns true when grounded after the move.
bool moveSphere(float c[3], float r, const float delta[3], const std::vector<Aabb> &boxes, float groundY, int iterations = 4);

}  // namespace nsc
