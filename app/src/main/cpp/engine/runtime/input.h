// SPDX-License-Identifier: MIT
// Input state shared between the UI thread (writers, from JNI) and the render thread (snapshot reader).
#pragma once
#include <array>
#include <cstdint>
#include <mutex>

namespace nsc {

struct InputSnapshot {
    static constexpr int kMaxTouches = 10;
    struct Touch { int32_t id = -1; float x = 0, y = 0; } touches[kMaxTouches];
    int touchCount = 0;
    float axes[8] = {0};       // LX LY RX RY LT RT HatX HatY (gamepad, -1..1 / 0..1)
    uint32_t buttons = 0;      // bitmask of engine actions
    float dragDx = 0, dragDy = 0;  // accumulated one-finger drag since last snapshot (pixels)
    float pinch = 0;               // accumulated two-finger distance change since last snapshot (pixels)
};

class InputState {
public:
    void touches(const int32_t *ids, const float *xy, int n);   // full pointer list after each touch event
    void axis(int index, float v);
    void button(int bit, bool down);
    InputSnapshot take();   // returns the current state; drag/pinch accumulators are reset
private:
    std::mutex m_;
    InputSnapshot s_;
    uint32_t latched_ = 0;   // buttons pressed since the last take(): a tap shorter than a frame is still seen once
    float lastX_ = 0, lastY_ = 0, lastDist_ = 0;
    int lastCount_ = 0;
};

}  // namespace nsc
