// SPDX-License-Identifier: MIT
// Thermal governor: maps the hottest relevant temperature to a load level with hysteresis and a minimum
// dwell time, and the level to frame-rate cap / render scale. Level 0 = user settings, 1 = 30 FPS,
// 2 = 30 FPS + reduced render scale. Never raises above the user's own settings.
#pragma once

namespace nsc {

struct ThermalPolicy {
    double up1C = 46, up2C = 52;      // enter level 1 / 2 at or above (skin/CPU/GPU max)
    double hysteresisC = 4;           // leave a level only when this much cooler than its entry threshold
    double minDwellSeconds = 10;      // no change faster than this
    float level2ScaleFactor = 0.75f;  // render scale multiplier at level 2
};

class ThermalGovernor {
public:
    explicit ThermalGovernor(ThermalPolicy p = {}) : p_(p) {}
    // tempC < 0 (no sensor): level unchanged. Returns current level.
    int update(double tempC, double nowSeconds);
    int level() const { return level_; }
    int fpsCap(int userCap) const { return level_ >= 1 && (userCap <= 0 || userCap > 30) ? 30 : userCap; }
    float renderScale(float userScale) const { return level_ >= 2 ? userScale * p_.level2ScaleFactor : userScale; }
private:
    ThermalPolicy p_;
    int level_ = 0;
    double lastChange_ = -1e9;
};

}  // namespace nsc
