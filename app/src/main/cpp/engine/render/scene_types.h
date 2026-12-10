// SPDX-License-Identifier: MIT
// Renderer-facing plain types without Vulkan dependencies (usable by CPU-only systems and host tests).
#pragma once
#include <cstdint>

namespace nsc {
struct ParticleVertex { float pos[3]; float uv[2]; float color[4]; };
constexpr uint32_t kMaxParticleQuads = 16384;
}  // namespace nsc
