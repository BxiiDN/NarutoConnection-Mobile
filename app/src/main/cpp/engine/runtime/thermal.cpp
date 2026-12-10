// SPDX-License-Identifier: MIT
#include "thermal.h"

#include <algorithm>
#include <cmath>
#include <dlfcn.h>

namespace nsc {

int ThermalGovernor::sensorLevel(double t, const SensorLimits &s, int cur) const {
    if (t < 0) return 0;
    if (t >= s.l2C) return 2;
    if (t >= s.l1C) return cur >= 2 && t >= s.l2C - s.hysteresisC ? 2 : 1;
    // Below l1: keep the current level while inside the hysteresis band of that level's threshold.
    if (cur >= 2 && t >= s.l2C - s.hysteresisC) return 2;
    if (cur >= 1 && t >= s.l1C - s.hysteresisC) return 1;
    return 0;
}

int ThermalGovernor::update(const ThermalInputs &in, double now) {
    struct Src { const char *name; int lvl; };
    Src src[6] = {{"cpu", sensorLevel(in.cpuC, p_.cpu, level_)}, {"gpu", sensorLevel(in.gpuC, p_.gpu, level_)},
                  {"skin", sensorLevel(in.skinC, p_.skin, level_)}, {"battery", sensorLevel(in.batteryC, p_.battery, level_)},
                  {"headroom", 0}, {"status", 0}};
    if (in.headroom >= 0) {
        double h = in.headroom;
        src[4].lvl = h >= p_.headroomL2 ? 2 : h >= p_.headroomL1 ? 1 : 0;
        if (src[4].lvl < level_ && h >= p_.headroomL1 - 0.05 * level_) src[4].lvl = std::min(level_, h >= p_.headroomL2 - 0.05 ? 2 : 1);
    }
    if (in.status >= 0) src[5].lvl = in.status >= 3 ? 2 : in.status >= 2 ? 1 : 0;   // 2 MODERATE, 3 SEVERE
    int want = 0; const char *why = "-";
    for (const Src &s : src) if (s.lvl > want) { want = s.lvl; why = s.name; }
    if (want > level_ || (want < level_ && now - lastChange_ >= p_.minDwellSeconds)) {
        level_ = want; lastChange_ = now; reason_ = want ? why : "-";
    }
    return level_;
}

using GetMgr = void *(*)();
using RelMgr = void (*)(void *);
using GetStatus = int (*)(void *);
using GetHeadroom = float (*)(void *, int);

AndroidThermal::AndroidThermal() {
    lib_ = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib_) return;
    auto acquire = reinterpret_cast<GetMgr>(dlsym(lib_, "AThermal_acquireManager"));
    release_ = dlsym(lib_, "AThermal_releaseManager");
    getStatus_ = dlsym(lib_, "AThermal_getCurrentThermalStatus");
    getHeadroom_ = dlsym(lib_, "AThermal_getThermalHeadroom");
    if (acquire) mgr_ = acquire();
}
AndroidThermal::~AndroidThermal() {
    if (mgr_ && release_) reinterpret_cast<RelMgr>(release_)(mgr_);
    if (lib_) dlclose(lib_);
}
int AndroidThermal::status() const {
    return mgr_ && getStatus_ ? reinterpret_cast<GetStatus>(getStatus_)(mgr_) : -1;
}
double AndroidThermal::headroom(int s) const {
    if (!mgr_ || !getHeadroom_) return -1;
    float h = reinterpret_cast<GetHeadroom>(getHeadroom_)(mgr_, s);
    return std::isnan(h) ? -1 : double(h);   // NaN when unsupported or called too often
}

}  // namespace nsc
