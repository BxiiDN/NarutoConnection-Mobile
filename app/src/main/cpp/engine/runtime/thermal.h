// SPDX-License-Identifier: MIT
// Thermal governor. Each sensor class has its own thresholds (a CPU junction at 80 C is normal, skin at 46 C
// is not), plus the Android Thermal API (status, headroom forecast) when the platform provides it. The level
// is the strongest of all sources, raised immediately and lowered only after hysteresis and a dwell time.
// Level 0 = user settings, 1 = 30 FPS, 2 = 30 FPS + reduced render scale.
#pragma once

namespace nsc {

struct SensorLimits { double l1C, l2C, hysteresisC; };

struct ThermalPolicy {
    // Snapdragon 870 / Adreno 650 class device in a tablet chassis.
    SensorLimits cpu{82, 92, 6}, gpu{78, 88, 6}, skin{42, 46, 2}, battery{41, 44, 2};
    double headroomL1 = 0.80, headroomL2 = 0.95;   // AThermal_getThermalHeadroom (1.0 = severe throttling)
    double minDwellSeconds = 10;                    // lowering only; raising is immediate
    float level2ScaleFactor = 0.75f;
};

// Inputs: any value < 0 means "not available".
struct ThermalInputs {
    double cpuC = -1, gpuC = -1, skinC = -1, batteryC = -1;
    double headroom = -1;   // forecast headroom (API 31+)
    int status = -1;        // AThermal status 0 NONE .. 6 SHUTDOWN (API 30+)
};

class ThermalGovernor {
public:
    explicit ThermalGovernor(ThermalPolicy p = {}) : p_(p) {}
    int update(const ThermalInputs &in, double nowSeconds);
    int level() const { return level_; }
    const char *reason() const { return reason_; }
    int fpsCap(int userCap) const { return level_ >= 1 && (userCap <= 0 || userCap > 30) ? 30 : userCap; }
    float renderScale(float userScale) const { return level_ >= 2 ? userScale * p_.level2ScaleFactor : userScale; }
private:
    int sensorLevel(double t, const SensorLimits &s, int cur) const;
    ThermalPolicy p_;
    int level_ = 0;
    double lastChange_ = -1e9;
    const char *reason_ = "-";
};

// Android Thermal API through dlsym (libandroid, API 30/31); returns -1 where unavailable.
class AndroidThermal {
public:
    AndroidThermal();
    ~AndroidThermal();
    int status() const;
    double headroom(int forecastSeconds) const;
private:
    void *lib_ = nullptr, *mgr_ = nullptr;
    void *getStatus_ = nullptr, *getHeadroom_ = nullptr, *release_ = nullptr;
};

}  // namespace nsc
