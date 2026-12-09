// SPDX-License-Identifier: MIT
#include "input.h"

#include <cmath>

namespace nsc {

void InputState::touches(const int32_t *ids, const float *xy, int n) {
    std::lock_guard<std::mutex> l(m_);
    n = n < 0 ? 0 : (n > InputSnapshot::kMaxTouches ? InputSnapshot::kMaxTouches : n);
    for (int i = 0; i < n; ++i) { s_.touches[i].id = ids[i]; s_.touches[i].x = xy[2 * i]; s_.touches[i].y = xy[2 * i + 1]; }
    s_.touchCount = n;
    if (n == 1 && lastCount_ == 1) { s_.dragDx += xy[0] - lastX_; s_.dragDy += xy[1] - lastY_; }
    if (n >= 2) {
        float d = std::hypot(xy[2] - xy[0], xy[3] - xy[1]);
        if (lastCount_ >= 2) s_.pinch += d - lastDist_;
        lastDist_ = d;
    }
    if (n >= 1) { lastX_ = xy[0]; lastY_ = xy[1]; }
    lastCount_ = n;
}
void InputState::axis(int i, float v) { if (i >= 0 && i < 8) { std::lock_guard<std::mutex> l(m_); s_.axes[i] = v; } }
void InputState::button(int bit, bool down) {
    if (bit < 0 || bit > 31) return;
    std::lock_guard<std::mutex> l(m_);
    if (down) { s_.buttons |= 1u << bit; latched_ |= 1u << bit; } else s_.buttons &= ~(1u << bit);
}
InputSnapshot InputState::take() {
    std::lock_guard<std::mutex> l(m_);
    InputSnapshot r = s_;
    r.buttons |= latched_;
    latched_ = 0;
    s_.dragDx = s_.dragDy = s_.pinch = 0;
    return r;
}

}  // namespace nsc
