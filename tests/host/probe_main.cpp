// SPDX-License-Identifier: MIT
// Runs the Vulkan probe against the system loader (e.g. Mesa lavapipe in CI).
#include <cstdio>
#include <string>

#include "vk_probe.h"

int main(int argc, char **argv) {
    vkprobe::Request r;
    r.workloadMiB = argc > 1 ? unsigned(std::stoul(argv[1])) : 16;
    r.iterations = 10;
    std::string out = vkprobe::run(r);
    std::puts(out.c_str());
    return out.find("\"ok\":true") != std::string::npos ? 0 : 1;
}
