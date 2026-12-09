// SPDX-License-Identifier: MIT
#include "diagnostics.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <unistd.h>

namespace nsc {

void FrameStats::add(double ms) { ms_[n_ % ms_.size()] = ms; ++n_; }
double FrameStats::avgMs() const {
    size_t c = count(); if (!c) return 0;
    double s = 0; for (size_t i = 0; i < c; ++i) s += ms_[i];
    return s / double(c);
}
double FrameStats::fps() const { double a = avgMs(); return a > 0 ? 1000.0 / a : 0; }
double FrameStats::maxMs() const { size_t c = count(); double m = 0; for (size_t i = 0; i < c; ++i) m = std::max(m, ms_[i]); return m; }
double FrameStats::p99Ms() const {
    size_t c = count(); if (!c) return 0;
    std::vector<double> v(ms_.begin(), ms_.begin() + long(c));
    size_t k = std::min(c - 1, size_t(double(c) * 0.99));
    std::nth_element(v.begin(), v.begin() + long(k), v.end());
    return v[k];
}

static bool readText(const std::string &p, std::string &out) {
    FILE *f = fopen(p.c_str(), "r");
    if (!f) return false;
    char b[4096]; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f);
    b[n] = 0; out = b;
    while (!out.empty() && isspace(uint8_t(out.back()))) out.pop_back();
    return true;
}
static uint64_t memField(const std::string &txt, const char *key) {
    const char *p = strstr(txt.c_str(), key);
    return p ? strtoull(p + strlen(key), nullptr, 10) * 1024ull : 0;
}

void SystemSampler::sample(SystemSample &s, double now) {
    std::string t;
    if (readText(root_ + "/proc/self/stat", t)) {
        // Fields after the ")" of comm: state is field 3; utime/stime are fields 14/15.
        size_t rp = t.rfind(')');
        if (rp != std::string::npos) {
            const char *q = t.c_str() + rp + 2;
            uint64_t ut = 0, st = 0;
            for (int field = 3; *q && field <= 15; ++field) {
                if (field == 14) ut = strtoull(q, nullptr, 10);
                if (field == 15) st = strtoull(q, nullptr, 10);
                q = strchr(q, ' '); if (!q) break; ++q;
            }
            uint64_t ticks = ut + st;
            long hz = sysconf(_SC_CLK_TCK); if (hz <= 0) hz = 100;
            if (lastT_ >= 0 && now > lastT_) s.cpuPercent = 100.0 * double(ticks - lastTicks_) / double(hz) / (now - lastT_);
            lastT_ = now; lastTicks_ = ticks;
        }
    }
    if (readText(root_ + "/proc/self/statm", t)) {
        unsigned long long size = 0, res = 0;
        if (sscanf(t.c_str(), "%llu %llu", &size, &res) == 2) s.rssBytes = res * uint64_t(sysconf(_SC_PAGESIZE) > 0 ? sysconf(_SC_PAGESIZE) : 4096);
    }
    if (readText(root_ + "/proc/meminfo", t)) { s.memTotalBytes = memField(t, "MemTotal:"); s.memAvailableBytes = memField(t, "MemAvailable:"); }
    s.zones.clear();
    std::string tz = root_ + "/sys/class/thermal";
    if (DIR *d = opendir(tz.c_str())) {
        while (dirent *e = readdir(d)) {
            if (strncmp(e->d_name, "thermal_zone", 12) != 0) continue;
            std::string type, temp;
            if (!readText(tz + "/" + e->d_name + "/type", type) || !readText(tz + "/" + e->d_name + "/temp", temp)) continue;
            double v = atof(temp.c_str());
            if (std::fabs(v) > 1000) v /= 1000.0;   // millidegrees on most kernels
            if (v < -40 || v > 150) continue;       // disabled / bogus sensors
            s.zones.push_back({type, v});
            std::string lt = type; for (auto &ch : lt) ch = char(tolower(uint8_t(ch)));
            if (lt.find("cpu") != std::string::npos) s.cpuMaxC = std::max(s.cpuMaxC, v);
            else if (lt.find("gpu") != std::string::npos) s.gpuMaxC = std::max(s.gpuMaxC, v);
            else if (lt.find("battery") != std::string::npos) s.batteryC = v;
            else if (lt.find("skin") != std::string::npos || lt.find("quiet") != std::string::npos) s.skinMaxC = std::max(s.skinMaxC, v);
        }
        closedir(d);
    }
    std::sort(s.zones.begin(), s.zones.end(), [](const ThermalZone &a, const ThermalZone &b) { return a.type < b.type; });
    std::string kg = root_ + "/sys/class/kgsl/kgsl-3d0/";
    if (readText(kg + "gpu_busy_percentage", t)) s.gpuBusyPercent = atoi(t.c_str());
    if (readText(kg + "clock_mhz", t)) s.gpuClockMHz = atol(t.c_str());
    else if (readText(kg + "gpuclk", t)) s.gpuClockMHz = atol(t.c_str()) / 1000000;
}

std::string toJson(const SystemSample &s, const FrameStats &f, int fpsCap, float renderScale, int level) {
    char b[1024];
    snprintf(b, sizeof b,
             "{\"fps\":%.1f,\"frameMsAvg\":%.2f,\"frameMsP99\":%.2f,\"frameMsMax\":%.2f,\"fpsCap\":%d,\"renderScale\":%.2f,"
             "\"thermalLevel\":%d,\"cpuPercent\":%.1f,\"rssMiB\":%.1f,\"memAvailMiB\":%.0f,\"memTotalMiB\":%.0f,"
             "\"cpuC\":%.1f,\"gpuC\":%.1f,\"skinC\":%.1f,\"batteryC\":%.1f,\"gpuBusy\":%d,\"gpuMHz\":%ld,\"zones\":%zu}",
             f.fps(), f.avgMs(), f.p99Ms(), f.maxMs(), fpsCap, double(renderScale), level, s.cpuPercent,
             double(s.rssBytes) / 1048576.0, double(s.memAvailableBytes) / 1048576.0, double(s.memTotalBytes) / 1048576.0,
             s.cpuMaxC, s.gpuMaxC, s.skinMaxC, s.batteryC, s.gpuBusyPercent, s.gpuClockMHz, s.zones.size());
    return b;
}

}  // namespace nsc
