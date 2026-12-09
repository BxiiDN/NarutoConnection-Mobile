// SPDX-License-Identifier: MIT
// Vulkan driver probe. Loads either the system Vulkan loader or a custom driver
// (through libadrenotools on Android/arm64), reports capabilities and runs a small
// shader-free GPU workload (fill + copy + image clear + readback) with validation.
#pragma once

#include <string>

namespace vkprobe {

struct Request {
    bool custom = false;          // false: system driver; true: libadrenotools custom driver
    std::string nativeLibDir;     // ApplicationInfo.nativeLibraryDir (adrenotools hook libs)
    std::string driverDir;        // private dir that contains the driver .so (must end with '/')
    std::string driverName;       // e.g. vulkan.ad07XX.so (libraryName from meta.json)
    std::string tmpDir;           // writable private dir (only used on API < 29)
    unsigned workloadMiB = 32;
    unsigned iterations = 20;
};

std::string run(const Request &req);  // JSON report

// Opens the requested driver (system loader or custom via libadrenotools). Returns the dlopen handle.
void *openDriver(const Request &req, std::string &err);

}  // namespace vkprobe
