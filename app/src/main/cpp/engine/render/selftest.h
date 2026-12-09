// SPDX-License-Identifier: MIT
// Renderer self-test with procedural content only (no game data). Runs on any Vulkan driver:
// lavapipe in CI, the Qualcomm driver or Turnip on the device. Returns a JSON report.
#pragma once
#include <string>

#include "renderer.h"

namespace nsc {
struct SelfTestResult { bool pass = false; int failures = 0; std::string json; };
// settings: launcher values (render scale, FPS cap, texture mip skip) are exercised on top of fixed checks.
SelfTestResult rendererSelfTest(PFN_vkGetInstanceProcAddr gipa, const RenderSettings &launcher, const std::string &pipelineCachePath);
}
