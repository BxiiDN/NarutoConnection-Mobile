// SPDX-License-Identifier: MIT
#include "thermal.h"

namespace nsc {

int ThermalGovernor::update(double t, double now) {
    if (t < 0 || now - lastChange_ < p_.minDwellSeconds) return level_;
    int want = level_;
    if (t >= p_.up2C) want = 2;
    else if (t >= p_.up1C) want = level_ >= 1 ? level_ : 1;
    if (level_ == 2 && t < p_.up2C - p_.hysteresisC) want = t >= p_.up1C ? 1 : (t < p_.up1C - p_.hysteresisC ? 0 : 1);
    else if (level_ == 1 && t < p_.up1C - p_.hysteresisC) want = 0;
    if (want != level_) { level_ = want; lastChange_ = now; }
    return level_;
}

}  // namespace nsc
