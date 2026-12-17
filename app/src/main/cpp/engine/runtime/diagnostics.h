// SPDX-License-Identifier: MIT
// Runtime diagnostics: frame timing (FPS, average, p99, max) and system sampling from procfs/sysfs
// (process CPU %, RSS, system RAM, thermal zones, Adreno kgsl GPU busy/clock). Every path is relative
// to a root so tests can run against a fake tree; on Android the root is "".
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nsc {

class FrameStats {
public:
    explicit FrameStats(size_t window = 240) : ms_(window, 0.0) {}
    void add(double frameMs);
    size_t count() const { return n_ < ms_.size() ? n_ : ms_.size(); }
    double fps() const;          // frames / summed time over the window
    double avgMs() const;
    double p99Ms() const;
    double maxMs() const;
private:
    std::vector<double> ms_;
    size_t n_ = 0;
};

struct ThermalZone { std::string type; double celsius = 0; };

struct SystemSample {
    double cpuPercent = -1;        // this process, % of one core (can exceed 100 on several cores)
    uint64_t rssBytes = 0;
    uint64_t memTotalBytes = 0, memAvailableBytes = 0;
    double cpuMaxC = -1, gpuMaxC = -1, batteryC = -1, skinMaxC = -1;  // -1: not readable
    int gpuBusyPercent = -1;       // /sys/class/kgsl/kgsl-3d0/gpu_busy_percentage
    long gpuClockMHz = -1;         // /sys/class/kgsl/kgsl-3d0/clock_mhz or gpuclk
    std::vector<ThermalZone> zones;
};

class SystemSampler {
public:
    explicit SystemSampler(std::string root = "") : root_(std::move(root)) {}
    // Fills s. CPU % is computed from the delta of utime+stime since the previous call (first call: -1).
    void sample(SystemSample &s, double nowSeconds);
private:
    std::string root_;
    double lastT_ = -1;
    uint64_t lastTicks_ = 0;
};

std::string toJson(const SystemSample &s, const FrameStats &f, int fpsCap, float renderScale, int thermalLevel);

}  // namespace nsc
