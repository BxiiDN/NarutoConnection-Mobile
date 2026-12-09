// SPDX-License-Identifier: MIT
// Runs the shared renderer self-test on the host Vulkan driver (Mesa lavapipe in CI).
#include <cstdio>
#include <dlfcn.h>

#include "engine/render/selftest.h"

int main(int argc, char **argv) {
    void *h = dlopen("libvulkan.so.1", RTLD_NOW);
    auto gipa = h ? reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(h, "vkGetInstanceProcAddr")) : nullptr;
    if (!gipa) { printf("libvulkan.so.1 tidak tersedia\n"); return 77; }
    std::string cache = argc > 1 ? argv[1] : "/tmp/nsc_pcache.bin";
    std::remove(cache.c_str());
    nsc::RenderSettings launcher;
    launcher.renderScale = 0.5f; launcher.fpsCap = 30; launcher.textureMipSkip = 1;
    auto r = nsc::rendererSelfTest(gipa, launcher, cache);
    printf("%s\nrenderer self-test: %s (%d gagal)\n", r.json.c_str(), r.pass ? "LULUS" : "GAGAL", r.failures);
    return r.pass ? 0 : 1;
}
