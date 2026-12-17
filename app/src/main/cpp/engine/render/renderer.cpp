// SPDX-License-Identifier: MIT
#include "renderer.h"

#include <cstddef>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

#include "../asset/texdecode.h"
#include "engine_spv.h"

#ifdef __ANDROID__
#include <android/native_window.h>
#include <vulkan/vulkan_android.h>
#endif

namespace nsc {

#define VKCHECK(expr, what)                                                                      \
    do { VkResult r_ = (expr); if (r_ != VK_SUCCESS) { err = std::string(what) + " gagal (VkResult " + std::to_string(r_) + ")"; return false; } } while (0)

bool VkFn::loadGlobal(PFN_vkGetInstanceProcAddr gipa) {
    vkGetInstanceProcAddr = gipa;
#define L(n) n = reinterpret_cast<PFN_##n>(gipa(VK_NULL_HANDLE, #n));
    NSC_VK_GLOBAL(L)
#undef L
    return vkCreateInstance != nullptr;
}
void VkFn::loadInstance(VkInstance i) {
#define L(n) n = reinterpret_cast<PFN_##n>(vkGetInstanceProcAddr(i, #n));
    NSC_VK_INSTANCE(L)
#undef L
}
void VkFn::loadDevice(VkDevice d) {
#define L(n) n = reinterpret_cast<PFN_##n>(vkGetDeviceProcAddr(d, #n));
    NSC_VK_DEVICE(L)
#undef L
}

// ---------------------------------------------------------------------------------- math
void mat4Identity(float m[16]) { std::memset(m, 0, 64); m[0] = m[5] = m[10] = m[15] = 1; }
void mat4Mul(const float a[16], const float b[16], float o[16]) {
    float r[16];
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
            r[c * 4 + row] = s;
        }
    std::memcpy(o, r, 64);
}
void mat4Perspective(float fovy, float aspect, float zn, float zf, float o[16]) {
    float f = 1.0f / std::tan(fovy / 2);
    std::memset(o, 0, 64);
    o[0] = f / aspect; o[5] = -f;  // Vulkan: y down in clip space
    o[10] = zf / (zn - zf); o[11] = -1; o[14] = zn * zf / (zn - zf);
}
void mat4LookAt(const float e[3], const float at[3], const float up[3], float o[16]) {
    float f[3] = {at[0] - e[0], at[1] - e[1], at[2] - e[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (auto &v : f) v /= fl;
    float s[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]};
    float sl = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    for (auto &v : s) v /= sl;
    float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
    mat4Identity(o);
    o[0] = s[0]; o[4] = s[1]; o[8] = s[2];
    o[1] = u[0]; o[5] = u[1]; o[9] = u[2];
    o[2] = -f[0]; o[6] = -f[1]; o[10] = -f[2];
    o[12] = -(s[0] * e[0] + s[1] * e[1] + s[2] * e[2]);
    o[13] = -(u[0] * e[0] + u[1] * e[1] + u[2] * e[2]);
    o[14] = (f[0] * e[0] + f[1] * e[1] + f[2] * e[2]);
}

// ---------------------------------------------------------------------------------- setup
Renderer::~Renderer() { shutdown(); }

bool Renderer::init(PFN_vkGetInstanceProcAddr gipa, ANativeWindow *window, uint32_t w, uint32_t h,
                    const RenderSettings &s, const std::string &cachePath, std::string &err) {
    if (!gipa || !vk_.loadGlobal(gipa)) { err = "vkGetInstanceProcAddr tidak valid"; return false; }
    set_ = s; cachePath_ = cachePath; outW_ = w; outH_ = h;
    if (!createDevice(window, err)) return false;
    if (!createOutput(err)) return false;
    if (!createPipeline(err)) return false;
    return createSceneTarget(err);
}

bool Renderer::createDevice(ANativeWindow *window, std::string &err) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "NarutoConnection"; app.pEngineName = "nsc"; app.apiVersion = VK_API_VERSION_1_1;
    std::vector<const char *> iext;
#ifdef __ANDROID__
    if (window) { iext.push_back(VK_KHR_SURFACE_EXTENSION_NAME); iext.push_back(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME); }
#else
    (void)window;
#endif
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app; ici.enabledExtensionCount = uint32_t(iext.size()); ici.ppEnabledExtensionNames = iext.data();
    VKCHECK(vk_.vkCreateInstance(&ici, nullptr, &inst_), "vkCreateInstance");
    vk_.loadInstance(inst_);
#ifdef __ANDROID__
    if (window) {
        auto create = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(vk_.vkGetInstanceProcAddr(inst_, "vkCreateAndroidSurfaceKHR"));
        VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        sci.window = window;
        VKCHECK(create(inst_, &sci, nullptr, &surface_), "vkCreateAndroidSurfaceKHR");
    }
#endif
    uint32_t n = 0;
    vk_.vkEnumeratePhysicalDevices(inst_, &n, nullptr);
    if (!n) { err = "tidak ada GPU Vulkan"; return false; }
    std::vector<VkPhysicalDevice> pds(n);
    vk_.vkEnumeratePhysicalDevices(inst_, &n, pds.data());
    phys_ = pds[0];
    VkPhysicalDeviceProperties props;
    vk_.vkGetPhysicalDeviceProperties(phys_, &props);
    info_.name = props.deviceName; info_.vendorId = props.vendorID; info_.deviceId = props.deviceID;
    info_.apiVersion = props.apiVersion; info_.driverVersion = props.driverVersion;
    pushLimit_ = props.limits.maxPushConstantsSize;
    VkPhysicalDeviceFeatures feats;
    vk_.vkGetPhysicalDeviceFeatures(phys_, &feats);
    info_.bcSupported = feats.textureCompressionBC == VK_TRUE;
    info_.maxAnisotropy = feats.samplerAnisotropy == VK_TRUE ? std::max(1, int(props.limits.maxSamplerAnisotropy)) : 1;
    uint32_t qn = 0;
    vk_.vkGetPhysicalDeviceQueueFamilyProperties(phys_, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> qf(qn);
    vk_.vkGetPhysicalDeviceQueueFamilyProperties(phys_, &qn, qf.data());
    qfam_ = UINT32_MAX;
    for (uint32_t i = 0; i < qn; ++i) {
        VkBool32 present = VK_TRUE;
        if (surface_) vk_.vkGetPhysicalDeviceSurfaceSupportKHR(phys_, i, surface_, &present);
        if ((qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) { qfam_ = i; break; }
    }
    if (qfam_ == UINT32_MAX) { err = "tidak ada antrean grafis"; return false; }
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = qfam_; qci.queueCount = 1; qci.pQueuePriorities = &prio;
    VkPhysicalDeviceFeatures enable{};
    enable.textureCompressionBC = info_.bcSupported ? VK_TRUE : VK_FALSE;
    enable.samplerAnisotropy = info_.maxAnisotropy > 1 ? VK_TRUE : VK_FALSE;
    std::vector<const char *> dext;
    if (surface_) dext.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci; dci.pEnabledFeatures = &enable;
    dci.enabledExtensionCount = uint32_t(dext.size()); dci.ppEnabledExtensionNames = dext.data();
    VKCHECK(vk_.vkCreateDevice(phys_, &dci, nullptr, &dev_), "vkCreateDevice");
    vk_.loadDevice(dev_);
    vk_.vkGetDeviceQueue(dev_, qfam_, 0, &queue_);
    VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; pci.queueFamilyIndex = qfam_;
    VKCHECK(vk_.vkCreateCommandPool(dev_, &pci, nullptr, &pool_), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool_; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    VKCHECK(vk_.vkAllocateCommandBuffers(dev_, &cai, &cmd_), "vkAllocateCommandBuffers");
    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VKCHECK(vk_.vkCreateFence(dev_, &fci, nullptr, &fence_), "vkCreateFence");
    VkSemaphoreCreateInfo sci2{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VKCHECK(vk_.vkCreateSemaphore(dev_, &sci2, nullptr, &acquireSem_), "vkCreateSemaphore");
    VKCHECK(vk_.vkCreateSemaphore(dev_, &sci2, nullptr, &renderSem_), "vkCreateSemaphore");
    for (VkFormat f : {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM}) {
        VkFormatProperties fp;
        vk_.vkGetPhysicalDeviceFormatProperties(phys_, f, &fp);
        if (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) { depthFormat_ = f; break; }
    }
    return true;
}

bool Renderer::createOutput(std::string &err) {
    if (!surface_) {
        // Offscreen output image (host tests / readback).
        return makeImage(outW_, outH_, 1, outFormat_, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                         VK_IMAGE_ASPECT_COLOR_BIT, offImage_, offMem_, nullptr, err) &&
               (outImages_.assign(1, offImage_), true);
    }
    VkSurfaceCapabilitiesKHR caps;
    vk_.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys_, surface_, &caps);
    uint32_t fn = 0;
    vk_.vkGetPhysicalDeviceSurfaceFormatsKHR(phys_, surface_, &fn, nullptr);
    std::vector<VkSurfaceFormatKHR> fmts(fn);
    vk_.vkGetPhysicalDeviceSurfaceFormatsKHR(phys_, surface_, &fn, fmts.data());
    VkSurfaceFormatKHR chosen = fmts[0];
    for (auto &f : fmts)
        if (f.format == VK_FORMAT_R8G8B8A8_UNORM || f.format == VK_FORMAT_B8G8R8A8_UNORM) { chosen = f; break; }
    outFormat_ = chosen.format;
    if (caps.currentExtent.width != UINT32_MAX) { outW_ = caps.currentExtent.width; outH_ = caps.currentExtent.height; }
    VkSwapchainCreateInfoKHR sc{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    sc.surface = surface_;
    sc.minImageCount = std::max(caps.minImageCount, 2u);
    if (caps.maxImageCount) sc.minImageCount = std::min(sc.minImageCount + 1, caps.maxImageCount);
    sc.imageFormat = chosen.format; sc.imageColorSpace = chosen.colorSpace;
    sc.imageExtent = {outW_, outH_}; sc.imageArrayLayers = 1;
    sc.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    // The output is a plain blit, which cannot rotate. On a device whose panel is natively portrait
    // (Xiaomi Pad 6: 1800x2880) a landscape app gets currentTransform = ROTATE_90/270; passing that
    // through as preTransform without rotating the image shows the scene turned by 90 degrees.
    // IDENTITY makes the compositor rotate, which is correct for the blit path.
    sc.preTransform = (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
                                                                                         : caps.currentTransform;
    surfaceTransform_ = uint32_t(caps.currentTransform);
    sc.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ? VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR : VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sc.presentMode = VK_PRESENT_MODE_FIFO_KHR;  // vsync; FPS cap below that is done by pace()
    sc.clipped = VK_TRUE;
    VKCHECK(vk_.vkCreateSwapchainKHR(dev_, &sc, nullptr, &swap_), "vkCreateSwapchainKHR");
    uint32_t in = 0;
    vk_.vkGetSwapchainImagesKHR(dev_, swap_, &in, nullptr);
    outImages_.resize(in);
    vk_.vkGetSwapchainImagesKHR(dev_, swap_, &in, outImages_.data());
    return true;
}

void Renderer::destroyOutput() {
    if (swap_) { vk_.vkDestroySwapchainKHR(dev_, swap_, nullptr); swap_ = VK_NULL_HANDLE; }
    if (offImage_) { vk_.vkDestroyImage(dev_, offImage_, nullptr); vk_.vkFreeMemory(dev_, offMem_, nullptr); offImage_ = VK_NULL_HANDLE; }
    outImages_.clear();
}

void Renderer::sceneRect(int32_t &x, int32_t &y, uint32_t &w, uint32_t &h) const {
    w = outW_; h = outH_; x = y = 0;
    if (!set_.keepAspect16x10) return;
    // Largest 16:10 rectangle inside the output, centred.
    if (uint64_t(outW_) * 10 > uint64_t(outH_) * 16) { w = outH_ * 16 / 10; x = int32_t((outW_ - w) / 2); }
    else { h = outW_ * 10 / 16; y = int32_t((outH_ - h) / 2); }
}

static constexpr VkFormat kHdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
static constexpr VkFormat kLdrFormat = VK_FORMAT_R8G8B8A8_UNORM;
static constexpr VkFormat kShadowFormat = VK_FORMAT_D16_UNORM;   // depth + sampled support is mandatory in Vulkan 1.0
static constexpr VkImageLayout kShadowRead = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
static constexpr uint32_t kMeshPush = 112;   // mat4 model, vec4 tint, vec4 material, ivec4 skin
static constexpr uint32_t kPostPush = 32;

// std140 mirror of shaders/frame.glsl.
struct FrameUbo {
    float viewProj[16], shadowViewProj[16];
    float camPos[4], sunDir[4], sunColor[4], skyAmbient[4], groundAmbient[4], fog[4];
    float pointPos[16], pointColor[16];
    int32_t counts[4];
    float shadowParams[4];
};
static_assert(sizeof(FrameUbo) == 384, "FrameUbo harus cocok dengan frame.glsl");

RenderSettings renderPreset(int q) {
    RenderSettings s;
    if (q <= 0) {          // hemat: 30 FPS, ~0.37x pixels of 2880x1800, cheap shadows and bloom
        s.renderScale = 0.6f; s.fpsCap = 30; s.textureMipSkip = 1;
        s.shadowMapSize = 1024; s.shadowPcf = 0; s.bloomDownsample = 4;
    } else if (q == 1) {   // seimbang
        s.renderScale = 0.75f; s.fpsCap = 60; s.shadowMapSize = 2048; s.shadowPcf = 1; s.bloomDownsample = 4;
    } else {               // tinggi
        s.renderScale = 1.0f; s.fpsCap = 60; s.shadowMapSize = 2048; s.shadowPcf = 2; s.bloomDownsample = 2;
    }
    return s;
}

bool Renderer::createSceneTarget(std::string &err) {
    int32_t x, y; uint32_t w, h;
    sceneRect(x, y, w, h);
    float sc = std::clamp(set_.renderScale, 0.25f, 1.0f);
    sceneW_ = std::max(1u, uint32_t(std::lround(w * sc)));
    sceneH_ = std::max(1u, uint32_t(std::lround(h * sc)));
    if (!makeImage(sceneW_, sceneH_, 1, kHdrFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, colorImg_, colorMem_, &colorView_, err)) return false;
    if (!makeImage(sceneW_, sceneH_, 1, depthFormat_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                   depthImg_, depthMem_, &depthView_, err)) return false;
    VkImageView views[2] = {colorView_, depthView_};
    VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fci.renderPass = pass_; fci.attachmentCount = 2; fci.pAttachments = views;
    fci.width = sceneW_; fci.height = sceneH_; fci.layers = 1;
    VKCHECK(vk_.vkCreateFramebuffer(dev_, &fci, nullptr, &fb_), "vkCreateFramebuffer");
    return createPostTargets(err);
}

VkDescriptorSet Renderer::postSet(VkImageView a, VkImageView b, std::string &err) {
    VkDescriptorSet s = VK_NULL_HANDLE;
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool = dpool_; ai.descriptorSetCount = 1; ai.pSetLayouts = &postDsl_;
    if (vk_.vkAllocateDescriptorSets(dev_, &ai, &s) != VK_SUCCESS) { err = "vkAllocateDescriptorSets(post) gagal"; return VK_NULL_HANDLE; }
    VkDescriptorImageInfo ii[2] = {{clampSampler_, a, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                   {clampSampler_, b, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet w[2]{};
    for (uint32_t i = 0; i < 2; ++i) {
        w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w[i].dstSet = s; w[i].dstBinding = i; w[i].descriptorCount = 1;
        w[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w[i].pImageInfo = &ii[i];
    }
    vk_.vkUpdateDescriptorSets(dev_, 2, w, 0, nullptr);
    return s;
}

bool Renderer::createPostTargets(std::string &err) {
    auto fbOf = [&](VkRenderPass rp, VkImageView v, uint32_t w, uint32_t h, VkFramebuffer &fb) {
        VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fci.renderPass = rp; fci.attachmentCount = 1; fci.pAttachments = &v; fci.width = w; fci.height = h; fci.layers = 1;
        if (vk_.vkCreateFramebuffer(dev_, &fci, nullptr, &fb) != VK_SUCCESS) { err = "vkCreateFramebuffer(post) gagal"; return false; }
        return true;
    };
    // LDR output (0), the tonemapped input of the FXAA pass (1) and the input of the sharpen pass (2).
    for (int i = 0; i < 3; ++i) {
        if ((i == 1 && !set_.fxaa) || (i == 2 && set_.sharpen <= 0)) continue;
        VkImageUsageFlags u = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (i == 0 ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : VK_IMAGE_USAGE_SAMPLED_BIT);
        if (!makeImage(sceneW_, sceneH_, 1, kLdrFormat, u, VK_IMAGE_ASPECT_COLOR_BIT, ldrImg_[i], ldrMem_[i], &ldrView_[i], err) ||
            !fbOf(i == 0 ? ldrSrcPass_ : ldrReadPass_, ldrView_[i], sceneW_, sceneH_, ldrFb_[i])) return false;
    }
    if (set_.bloom) {
        uint32_t ds = set_.bloomDownsample >= 4 ? 4 : 2;
        bloomW_ = std::max(1u, sceneW_ / ds); bloomH_ = std::max(1u, sceneH_ / ds);
        for (int i = 0; i < 2; ++i)
            if (!makeImage(bloomW_, bloomH_, 1, kHdrFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                           VK_IMAGE_ASPECT_COLOR_BIT, bloomImg_[i], bloomMem_[i], &bloomView_[i], err) ||
                !fbOf(hdrPass_, bloomView_[i], bloomW_, bloomH_, bloomFb_[i])) return false;
    }
    // Shadow map: always allocated so the frame descriptor stays valid (16x16 when shadows are off).
    shadowSize_ = set_.shadowMapSize > 0 ? uint32_t(std::clamp(set_.shadowMapSize, 256, 4096)) : 16u;
    if (!makeImage(shadowSize_, shadowSize_, 1, kShadowFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_DEPTH_BIT, shadowImg_, shadowMem_, &shadowView_, err) ||
        !fbOf(shadowPass_, shadowView_, shadowSize_, shadowSize_, shadowFb_)) return false;
    // Sampled layout up front: frames without a shadow pass still bind it (shader skips it when counts.y = 0).
    if (!oneShot([&](VkCommandBuffer c) {
            VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; b.newLayout = kShadowRead;
            b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b.image = shadowImg_; b.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
            b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            vk_.vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0,
                                     nullptr, 1, &b);
            // Bloom images too: the composite set binds bloom 0 on frames that skip the bloom passes.
            for (int i = 0; i < 2 && set_.bloom; ++i) {
                VkImageMemoryBarrier bb = b;
                bb.image = bloomImg_[i]; bb.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                bb.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                vk_.vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0,
                                         nullptr, 1, &bb);
            }
        }, err)) return false;
    VkDescriptorImageInfo si{shadowSampler_, shadowView_, kShadowRead};
    VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstSet = frameSet_; w.dstBinding = 1; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    w.pImageInfo = &si;
    vk_.vkUpdateDescriptorSets(dev_, 1, &w, 0, nullptr);
    if (set_.bloom) {
        if (!(setBright_ = postSet(colorView_, colorView_, err)) || !(setBlurH_ = postSet(bloomView_[0], bloomView_[0], err)) ||
            !(setBlurV_ = postSet(bloomView_[1], bloomView_[1], err))) return false;
    }
    if (!(setComposite_ = postSet(colorView_, set_.bloom ? bloomView_[0] : white_.view, err))) return false;
    if (set_.fxaa && !(setFxaa_ = postSet(ldrView_[1], ldrView_[1], err))) return false;
    if (set_.sharpen > 0 && !(setSharpen_ = postSet(ldrView_[2], ldrView_[2], err))) return false;
    return true;
}

void Renderer::destroySceneTarget() {
    if (!dev_) return;
    for (VkDescriptorSet *s : {&setBright_, &setBlurH_, &setBlurV_, &setComposite_, &setFxaa_, &setSharpen_})
        if (*s) { vk_.vkFreeDescriptorSets(dev_, dpool_, 1, s); *s = VK_NULL_HANDLE; }
    auto img = [&](VkImage &i, VkDeviceMemory &m, VkImageView &v, VkFramebuffer &f) {
        if (f) vk_.vkDestroyFramebuffer(dev_, f, nullptr);
        if (v) vk_.vkDestroyImageView(dev_, v, nullptr);
        if (i) vk_.vkDestroyImage(dev_, i, nullptr);
        if (m) vk_.vkFreeMemory(dev_, m, nullptr);
        i = VK_NULL_HANDLE; m = VK_NULL_HANDLE; v = VK_NULL_HANDLE; f = VK_NULL_HANDLE;
    };
    VkFramebuffer none = VK_NULL_HANDLE;
    img(colorImg_, colorMem_, colorView_, fb_);
    img(depthImg_, depthMem_, depthView_, none);
    img(shadowImg_, shadowMem_, shadowView_, shadowFb_);
    for (int i = 0; i < 2; ++i) img(bloomImg_[i], bloomMem_[i], bloomView_[i], bloomFb_[i]);
    for (int i = 0; i < 3; ++i) img(ldrImg_[i], ldrMem_[i], ldrView_[i], ldrFb_[i]);
}

VkSampler Renderer::textureSampler() const {
    int i = 0;
    while (i < 4 && (2 << i) <= set_.anisotropy) ++i;
    return sampler_[i];
}

bool Renderer::applySettings(const RenderSettings &s, std::string &err) {
    vk_.vkDeviceWaitIdle(dev_);
    set_ = s;
    destroySceneTarget();
    return createSceneTarget(err);
}

bool Renderer::resize(uint32_t w, uint32_t h, std::string &err) {
    vk_.vkDeviceWaitIdle(dev_);
    outW_ = w; outH_ = h;
    destroySceneTarget(); destroyOutput();
    return createOutput(err) && createSceneTarget(err);
}

// Colour-only pass for post-processing targets. toTransfer: the image is blitted afterwards.
static VkResult colorPass(const VkFn &vk, VkDevice d, VkFormat f, bool toTransfer, VkRenderPass *out) {
    VkAttachmentDescription at{};
    at.format = f; at.samples = VK_SAMPLE_COUNT_1_BIT;
    at.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at.storeOp = VK_ATTACHMENT_STORE_OP_STORE;   // full-screen pass writes every pixel
    at.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    at.finalLayout = toTransfer ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &cref;
    VkSubpassDependency dep[2]{};
    dep[0].srcSubpass = VK_SUBPASS_EXTERNAL; dep[0].dstSubpass = 0;
    dep[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep[0].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep[1].srcSubpass = 0; dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dep[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; dep[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    // Same dependency for both variants: render passes that differ in dependencies are not compatible, and the
    // post pipelines are created against one LDR pass and used with both.
    dep[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_SHADER_READ_BIT;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount = 1; rp.pAttachments = &at; rp.subpassCount = 1; rp.pSubpasses = &sp; rp.dependencyCount = 2; rp.pDependencies = dep;
    return vk.vkCreateRenderPass(d, &rp, nullptr, out);
}

// kind: 0 mesh opaque, 1 mesh alpha blend, 2 mesh additive, 3 shadow depth, 4 particle additive, 5 particle blend, 6 post.
VkPipeline Renderer::makePipeline(VkShaderModule vs, VkShaderModule fs, VkRenderPass pass, VkPipelineLayout layout, int kind,
                                  std::string &err) {
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs; st[1].pName = "main";
    VkVertexInputBindingDescription vb{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[5] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos)},
                                               {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
                                               {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
                                               {3, 0, VK_FORMAT_R8G8B8A8_UINT, offsetof(Vertex, bones)},
                                               {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, weights)}};
    VkVertexInputBindingDescription pb{0, sizeof(ParticleVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription pa[3] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(ParticleVertex, pos)},
                                               {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(ParticleVertex, uv)},
                                               {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(ParticleVertex, color)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    if (kind <= 3) { vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vb; vi.vertexAttributeDescriptionCount = 5; vi.pVertexAttributeDescriptions = va; }
    else if (kind <= 5) { vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &pb; vi.vertexAttributeDescriptionCount = 3; vi.pVertexAttributeDescriptions = pa; }
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1;
    if (kind == 3) { rs.depthBiasEnable = VK_TRUE; rs.depthBiasConstantFactor = 1.25f; rs.depthBiasSlopeFactor = 1.75f; }
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = VK_TRUE; ds.depthWriteEnable = (kind == 0 || kind == 3) ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = 0xF;
    if (kind == 1 || kind == 5) {
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; cba.alphaBlendOp = VK_BLEND_OP_ADD;
    } else if (kind == 2 || kind == 4) {
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE; cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cba.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = kind == 3 ? 0 : 1; cb.pAttachments = &cba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dy.dynamicStateCount = 2; dy.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    gp.stageCount = fs ? 2 : 1; gp.pStages = st; gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia; gp.pViewportState = &vp;
    gp.pRasterizationState = &rs; gp.pMultisampleState = &ms; gp.pDepthStencilState = kind == 6 ? nullptr : &ds;
    gp.pColorBlendState = &cb; gp.pDynamicState = &dy; gp.layout = layout; gp.renderPass = pass;
    VkPipeline p = VK_NULL_HANDLE;
    VkResult r = vk_.vkCreateGraphicsPipelines(dev_, pcache_, 1, &gp, nullptr, &p);
    if (r != VK_SUCCESS) { err = "vkCreateGraphicsPipelines(jenis " + std::to_string(kind) + ") gagal " + std::to_string(r); return VK_NULL_HANDLE; }
    return p;
}

bool Renderer::createPipeline(std::string &err) {
    // Scene pass: HDR colour (sampled by post) + depth (discarded after the pass: no store on tilers).
    VkAttachmentDescription at[2]{};
    at[0].format = kHdrFormat; at[0].samples = VK_SAMPLE_COUNT_1_BIT;
    at[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; at[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    at[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; at[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    at[1] = at[0];
    at[1].format = depthFormat_; at[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, dref{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &cref; sp.pDepthStencilAttachment = &dref;
    VkSubpassDependency dep[2]{};
    dep[0].srcSubpass = VK_SUBPASS_EXTERNAL; dep[0].dstSubpass = 0;   // shadow map written -> sampled; previous reads -> overwrite
    dep[0].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[0].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep[0].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep[0].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                           VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep[1].srcSubpass = 0; dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dep[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; dep[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; dep[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount = 2; rp.pAttachments = at; rp.subpassCount = 1; rp.pSubpasses = &sp; rp.dependencyCount = 2; rp.pDependencies = dep;
    VKCHECK(vk_.vkCreateRenderPass(dev_, &rp, nullptr, &pass_), "vkCreateRenderPass(scene)");
    {   // Shadow pass: depth only, kept for sampling.
        VkAttachmentDescription sa{};
        sa.format = kShadowFormat; sa.samples = VK_SAMPLE_COUNT_1_BIT;
        sa.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; sa.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        sa.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; sa.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        sa.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; sa.finalLayout = kShadowRead;
        VkAttachmentReference sref{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription ssp{};
        ssp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; ssp.pDepthStencilAttachment = &sref;
        VkSubpassDependency sd[2]{};
        sd[0].srcSubpass = VK_SUBPASS_EXTERNAL; sd[0].dstSubpass = 0;
        sd[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; sd[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        sd[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        sd[1].srcSubpass = 0; sd[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        sd[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT; sd[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        sd[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; sd[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        VkRenderPassCreateInfo srp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        srp.attachmentCount = 1; srp.pAttachments = &sa; srp.subpassCount = 1; srp.pSubpasses = &ssp; srp.dependencyCount = 2; srp.pDependencies = sd;
        VKCHECK(vk_.vkCreateRenderPass(dev_, &srp, nullptr, &shadowPass_), "vkCreateRenderPass(shadow)");
    }
    VKCHECK(colorPass(vk_, dev_, kHdrFormat, false, &hdrPass_), "vkCreateRenderPass(hdr)");
    VKCHECK(colorPass(vk_, dev_, kLdrFormat, false, &ldrReadPass_), "vkCreateRenderPass(ldr)");
    VKCHECK(colorPass(vk_, dev_, kLdrFormat, true, &ldrSrcPass_), "vkCreateRenderPass(ldr out)");

    // Descriptor layouts: 0 texture, 1 bone palette, 2 frame uniforms + shadow map; post: two textures.
    VkDescriptorSetLayoutBinding b{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount = 1; dl.pBindings = &b;
    VKCHECK(vk_.vkCreateDescriptorSetLayout(dev_, &dl, nullptr, &dsl_), "vkCreateDescriptorSetLayout");
    VkDescriptorSetLayoutBinding bb{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
    dl.pBindings = &bb;
    VKCHECK(vk_.vkCreateDescriptorSetLayout(dev_, &dl, nullptr, &boneDsl_), "vkCreateDescriptorSetLayout(bones)");
    VkDescriptorSetLayoutBinding fb[2] = {{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
                                          {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    dl.bindingCount = 2; dl.pBindings = fb;
    VKCHECK(vk_.vkCreateDescriptorSetLayout(dev_, &dl, nullptr, &frameDsl_), "vkCreateDescriptorSetLayout(frame)");
    VkDescriptorSetLayoutBinding pbnd[2] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
                                            {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    dl.pBindings = pbnd;
    VKCHECK(vk_.vkCreateDescriptorSetLayout(dev_, &dl, nullptr, &postDsl_), "vkCreateDescriptorSetLayout(post)");
    VkDescriptorPoolSize ps[3] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4096 + 32}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1},
                                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; dp.maxSets = 4096 + 16; dp.poolSizeCount = 3; dp.pPoolSizes = ps;
    VKCHECK(vk_.vkCreateDescriptorPool(dev_, &dp, nullptr, &dpool_), "vkCreateDescriptorPool");
    VkSamplerCreateInfo smp{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    smp.magFilter = smp.minFilter = VK_FILTER_LINEAR; smp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    smp.addressModeU = smp.addressModeV = smp.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT; smp.maxLod = 16;
    for (int i = 0; i < 5; ++i) {
        const int level = std::min(1 << i, info_.maxAnisotropy);
        smp.anisotropyEnable = level > 1 ? VK_TRUE : VK_FALSE; smp.maxAnisotropy = float(level);
        VKCHECK(vk_.vkCreateSampler(dev_, &smp, nullptr, &sampler_[i]), "vkCreateSampler");
    }
    smp.anisotropyEnable = VK_FALSE; smp.maxAnisotropy = 1.0f;
    smp.addressModeU = smp.addressModeV = smp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; smp.maxLod = 0;
    VKCHECK(vk_.vkCreateSampler(dev_, &smp, nullptr, &clampSampler_), "vkCreateSampler(clamp)");
    smp.addressModeU = smp.addressModeV = smp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    smp.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE; smp.compareEnable = VK_TRUE; smp.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    smp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    VKCHECK(vk_.vkCreateSampler(dev_, &smp, nullptr, &shadowSampler_), "vkCreateSampler(shadow)");

    const auto hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    // Bone palette: one host-visible storage buffer, persistently mapped. A single frame is in flight
    // (drawScene waits on the fence first), so the CPU never overwrites data the GPU is still reading.
    if (!makeBuffer(VkDeviceSize(kMaxBoneMatrices) * 64, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, boneBuf_, boneMem_, err)) return false;
    VKCHECK(vk_.vkMapMemory(dev_, boneMem_, 0, VK_WHOLE_SIZE, 0, reinterpret_cast<void **>(&boneMapped_)), "vkMapMemory(bones)");
    for (uint32_t i = 0; i < kMaxBoneMatrices; ++i)
        for (int k = 0; k < 16; ++k) boneMapped_[i * 16 + k] = (k % 5 == 0) ? 1.f : 0.f;
    if (!makeBuffer(sizeof(FrameUbo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, hv, uboBuf_, uboMem_, err)) return false;
    VKCHECK(vk_.vkMapMemory(dev_, uboMem_, 0, VK_WHOLE_SIZE, 0, &uboMapped_), "vkMapMemory(ubo)");
    std::memset(uboMapped_, 0, sizeof(FrameUbo));
    // Particles: dynamic vertices (4 per quad), static quad index buffer.
    if (!makeBuffer(VkDeviceSize(kMaxParticleQuads) * 4 * sizeof(ParticleVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, hv, partVb_, partVmem_, err) ||
        !makeBuffer(VkDeviceSize(kMaxParticleQuads) * 6 * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, hv, partIb_, partImem_, err)) return false;
    VKCHECK(vk_.vkMapMemory(dev_, partVmem_, 0, VK_WHOLE_SIZE, 0, &partMapped_), "vkMapMemory(particles)");
    {
        uint32_t *ix;
        VKCHECK(vk_.vkMapMemory(dev_, partImem_, 0, VK_WHOLE_SIZE, 0, reinterpret_cast<void **>(&ix)), "vkMapMemory(particle idx)");
        for (uint32_t q = 0; q < kMaxParticleQuads; ++q) {
            const uint32_t b4 = q * 4, o[6] = {0, 1, 2, 0, 2, 3};
            for (int k = 0; k < 6; ++k) ix[q * 6 + uint32_t(k)] = b4 + o[k];
        }
        vk_.vkUnmapMemory(dev_, partImem_);
    }
    {
        VkDescriptorSetLayout l[2] = {boneDsl_, frameDsl_};
        VkDescriptorSet s[2];
        VkDescriptorSetAllocateInfo ba{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ba.descriptorPool = dpool_; ba.descriptorSetCount = 2; ba.pSetLayouts = l;
        VKCHECK(vk_.vkAllocateDescriptorSets(dev_, &ba, s), "vkAllocateDescriptorSets(bones/frame)");
        boneSet_ = s[0]; frameSet_ = s[1];
        VkDescriptorBufferInfo bi{boneBuf_, 0, VK_WHOLE_SIZE}, ui{uboBuf_, 0, sizeof(FrameUbo)};
        VkWriteDescriptorSet w[2]{};
        w[0].sType = w[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w[0].dstSet = boneSet_; w[0].descriptorCount = 1; w[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; w[0].pBufferInfo = &bi;
        w[1].dstSet = frameSet_; w[1].descriptorCount = 1; w[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w[1].pBufferInfo = &ui;
        vk_.vkUpdateDescriptorSets(dev_, 2, w, 0, nullptr);
    }
    if (pushLimit_ < kMeshPush) { err = "maxPushConstantsSize " + std::to_string(pushLimit_) + " < " + std::to_string(kMeshPush); return false; }
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, kMeshPush};
    VkDescriptorSetLayout sets[3] = {dsl_, boneDsl_, frameDsl_};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 3; pl.pSetLayouts = sets; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pcr;
    VKCHECK(vk_.vkCreatePipelineLayout(dev_, &pl, nullptr, &layout_), "vkCreatePipelineLayout");
    VkPushConstantRange ppr{VK_SHADER_STAGE_FRAGMENT_BIT, 0, kPostPush};
    pl.setLayoutCount = 1; pl.pSetLayouts = &postDsl_; pl.pPushConstantRanges = &ppr;
    VKCHECK(vk_.vkCreatePipelineLayout(dev_, &pl, nullptr, &postLayout_), "vkCreatePipelineLayout(post)");

    // Pipeline cache: real on-disk cache (the launcher's "shader cache"); invalid blobs are ignored by the driver.
    std::vector<uint8_t> blob;
    if (!cachePath_.empty()) {
        if (FILE *f = fopen(cachePath_.c_str(), "rb")) {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            if (n > 0 && n < (64 << 20)) { blob.resize(size_t(n)); if (fread(blob.data(), 1, blob.size(), f) != blob.size()) blob.clear(); }
            fclose(f);
        }
    }
    VkPipelineCacheCreateInfo pcc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    pcc.initialDataSize = blob.size(); pcc.pInitialData = blob.empty() ? nullptr : blob.data();
    if (vk_.vkCreatePipelineCache(dev_, &pcc, nullptr, &pcache_) != VK_SUCCESS) {
        pcc.initialDataSize = 0; pcc.pInitialData = nullptr;
        VKCHECK(vk_.vkCreatePipelineCache(dev_, &pcc, nullptr, &pcache_), "vkCreatePipelineCache");
    }

    struct Spv { const uint32_t *code; size_t size; };
    const Spv spv[] = {{mesh_vert_spv, mesh_vert_spv_size}, {mesh_frag_spv, mesh_frag_spv_size}, {shadow_vert_spv, shadow_vert_spv_size},
                       {particle_vert_spv, particle_vert_spv_size}, {particle_frag_spv, particle_frag_spv_size},
                       {post_vert_spv, post_vert_spv_size}, {bright_frag_spv, bright_frag_spv_size}, {blur_frag_spv, blur_frag_spv_size},
                       {composite_frag_spv, composite_frag_spv_size}, {fxaa_frag_spv, fxaa_frag_spv_size},
                       {sharpen_frag_spv, sharpen_frag_spv_size}};
    constexpr size_t kMods = sizeof(spv) / sizeof(spv[0]);
    VkShaderModule m[kMods] = {};
    bool ok = true;
    for (size_t i = 0; i < kMods && ok; ++i) {
        VkShaderModuleCreateInfo smi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        smi.codeSize = spv[i].size; smi.pCode = spv[i].code;
        if (vk_.vkCreateShaderModule(dev_, &smi, nullptr, &m[i]) != VK_SUCCESS) { err = "vkCreateShaderModule #" + std::to_string(i) + " gagal"; ok = false; }
    }
    if (ok) {
        ok = (pipe_ = makePipeline(m[0], m[1], pass_, layout_, 0, err)) && (pipeBlend_ = makePipeline(m[0], m[1], pass_, layout_, 1, err)) &&
             (pipeAdd_ = makePipeline(m[0], m[1], pass_, layout_, 2, err)) &&
             (pipeShadow_ = makePipeline(m[2], VK_NULL_HANDLE, shadowPass_, layout_, 3, err)) &&
             (pipePartAdd_ = makePipeline(m[3], m[4], pass_, layout_, 4, err)) &&
             (pipePartBlend_ = makePipeline(m[3], m[4], pass_, layout_, 5, err)) &&
             (pipeBright_ = makePipeline(m[5], m[6], hdrPass_, postLayout_, 6, err)) &&
             (pipeBlur_ = makePipeline(m[5], m[7], hdrPass_, postLayout_, 6, err)) &&
             (pipeComposite_ = makePipeline(m[5], m[8], ldrReadPass_, postLayout_, 6, err)) &&
             (pipeFxaa_ = makePipeline(m[5], m[9], ldrReadPass_, postLayout_, 6, err)) &&
             (pipeSharpen_ = makePipeline(m[5], m[10], ldrReadPass_, postLayout_, 6, err));
    }
    for (auto mod : m) if (mod) vk_.vkDestroyShaderModule(dev_, mod, nullptr);
    if (!ok) return false;
    savePipelineCache();
    // Built-in textures (procedural): white 1x1 and a soft round particle sprite.
    uint8_t w4[4] = {255, 255, 255, 255};
    if (!uploadRgba(w4, 1, 1, white_, err)) return false;
    std::vector<uint8_t> dot(64 * 64 * 4);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            float dx = (x + 0.5f) / 32.0f - 1.0f, dy = (y + 0.5f) / 32.0f - 1.0f;
            float a = std::clamp(1.0f - std::sqrt(dx * dx + dy * dy), 0.0f, 1.0f);
            uint8_t *p = &dot[size_t(y * 64 + x) * 4];
            p[0] = p[1] = p[2] = 255; p[3] = uint8_t(std::lround(a * a * 255.0f));
        }
    return uploadRgba(dot.data(), 64, 64, particleTex_, err);
}

bool Renderer::savePipelineCache() {
    if (cachePath_.empty() || !pcache_) return false;
    size_t n = 0;
    if (vk_.vkGetPipelineCacheData(dev_, pcache_, &n, nullptr) != VK_SUCCESS || !n) return false;
    std::vector<uint8_t> d(n);
    if (vk_.vkGetPipelineCacheData(dev_, pcache_, &n, d.data()) != VK_SUCCESS) return false;
    std::string tmp = cachePath_ + ".tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(d.data(), 1, n, f) == n;
    fclose(f);
    return ok && std::rename(tmp.c_str(), cachePath_.c_str()) == 0;
}

// ---------------------------------------------------------------------------------- resources
uint32_t Renderer::memType(uint32_t bits, VkMemoryPropertyFlags f) const {
    VkPhysicalDeviceMemoryProperties mp;
    vk_.vkGetPhysicalDeviceMemoryProperties(phys_, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & f) == f) return i;
    return UINT32_MAX;
}

bool Renderer::makeImage(uint32_t w, uint32_t h, uint32_t mips, VkFormat f, VkImageUsageFlags u, VkImageAspectFlags a,
                         VkImage &img, VkDeviceMemory &mem, VkImageView *view, std::string &err) {
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType = VK_IMAGE_TYPE_2D; ii.format = f; ii.extent = {w, h, 1}; ii.mipLevels = mips; ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL; ii.usage = u; ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VKCHECK(vk_.vkCreateImage(dev_, &ii, nullptr, &img), "vkCreateImage");
    VkMemoryRequirements mr;
    vk_.vkGetImageMemoryRequirements(dev_, img, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size; ai.memoryTypeIndex = memType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (ai.memoryTypeIndex == UINT32_MAX) { err = "tidak ada memori device-local"; return false; }
    VKCHECK(vk_.vkAllocateMemory(dev_, &ai, nullptr, &mem), "vkAllocateMemory(image)");
    VKCHECK(vk_.vkBindImageMemory(dev_, img, mem, 0), "vkBindImageMemory");
    if (view) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = f; vi.subresourceRange = {a, 0, mips, 0, 1};
        VKCHECK(vk_.vkCreateImageView(dev_, &vi, nullptr, view), "vkCreateImageView");
    }
    return true;
}

bool Renderer::makeBuffer(VkDeviceSize n, VkBufferUsageFlags u, VkMemoryPropertyFlags f, VkBuffer &b, VkDeviceMemory &m, std::string &err) {
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = n; bi.usage = u;
    VKCHECK(vk_.vkCreateBuffer(dev_, &bi, nullptr, &b), "vkCreateBuffer");
    VkMemoryRequirements mr;
    vk_.vkGetBufferMemoryRequirements(dev_, b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size; ai.memoryTypeIndex = memType(mr.memoryTypeBits, f);
    if (ai.memoryTypeIndex == UINT32_MAX) { err = "tipe memori buffer tidak ada"; return false; }
    VKCHECK(vk_.vkAllocateMemory(dev_, &ai, nullptr, &m), "vkAllocateMemory(buffer)");
    VKCHECK(vk_.vkBindBufferMemory(dev_, b, m, 0), "vkBindBufferMemory");
    return true;
}

bool Renderer::oneShot(const std::function<void(VkCommandBuffer)> &rec, std::string &err) {
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool_; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    VkCommandBuffer c;
    VKCHECK(vk_.vkAllocateCommandBuffers(dev_, &cai, &c), "vkAllocateCommandBuffers");
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vk_.vkBeginCommandBuffer(c, &bi);
    rec(c);
    vk_.vkEndCommandBuffer(c);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1; si.pCommandBuffers = &c;
    VkResult r = vk_.vkQueueSubmit(queue_, 1, &si, VK_NULL_HANDLE);
    if (r == VK_SUCCESS) r = vk_.vkQueueWaitIdle(queue_);
    vk_.vkFreeCommandBuffers(dev_, pool_, 1, &c);
    if (r != VK_SUCCESS) { err = "submit gagal " + std::to_string(r); return false; }
    return true;
}

static void barrier(const VkFn &vk, VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, uint32_t mips,
                    VkAccessFlags sa, VkAccessFlags da, VkPipelineStageFlags ss, VkPipelineStageFlags ds) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.oldLayout = from; b.newLayout = to; b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, 1}; b.srcAccessMask = sa; b.dstAccessMask = da;
    vk.vkCmdPipelineBarrier(c, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &b);
}

static VkFormat vkFormatOf(TexFormat f) {
    switch (f) {
        case TexFormat::BC1: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
        case TexFormat::BC2: return VK_FORMAT_BC2_UNORM_BLOCK;
        case TexFormat::BC3: return VK_FORMAT_BC3_UNORM_BLOCK;
        case TexFormat::BC4: return VK_FORMAT_BC4_UNORM_BLOCK;
        case TexFormat::BC5: return VK_FORMAT_BC5_UNORM_BLOCK;
        default: return VK_FORMAT_UNDEFINED;
    }
}

struct Level { uint32_t w, h; std::vector<uint8_t> bytes; };

bool Renderer::uploadTexture(const NutTexture &t, const uint8_t *file, GpuTexture &out, std::string &err) {
    if (t.format == TexFormat::Unknown) { err = "format tekstur NUT " + std::to_string(t.rawFormat) + " belum didukung"; return false; }
    if (t.cubemap) { err = "cubemap belum didukung renderer"; return false; }
    bool native = texFormatCompressed(t.format) && info_.bcSupported && !set_.forceCpuTextureDecode;
    VkFormat fmt = native ? vkFormatOf(t.format) : VK_FORMAT_R8G8B8A8_UNORM;
    std::vector<Level> levels;
    uint64_t off = t.dataOffset;
    uint32_t w = t.width, h = t.height;
    size_t skip = std::min<size_t>(size_t(std::max(0, set_.textureMipSkip)), t.mipSizes.size() - 1);
    for (size_t m = 0; m < t.mipSizes.size(); ++m) {
        uint64_t need = texLevelSize(t.format, w, h);
        if (need != t.mipSizes[m]) { if (m == 0) { err = "ukuran mip0 tidak cocok dengan format"; return false; } break; }
        if (m >= skip) {
            Level L{w, h, {}};
            if (native) L.bytes.assign(file + off, file + off + need);
            else if (!decodeToRgba8(t.format, file + off, w, h, L.bytes)) { err = "dekode CPU gagal"; return false; }
            levels.push_back(std::move(L));
        }
        off += t.mipSizes[m];
        w = std::max(1u, w / 2); h = std::max(1u, h / 2);
    }
    out.nativeBc = native;
    // Reuse the RGBA path for upload (it handles staging + layouts for any format).
    VkDeviceSize total = 0;
    for (auto &L : levels) total += L.bytes.size();
    VkBuffer sb; VkDeviceMemory sm;
    if (!makeBuffer(total, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, sb, sm, err)) return false;
    void *p; vk_.vkMapMemory(dev_, sm, 0, total, 0, &p);
    std::vector<VkBufferImageCopy> regions;
    VkDeviceSize o = 0;
    for (uint32_t i = 0; i < levels.size(); ++i) {
        std::memcpy(static_cast<uint8_t *>(p) + o, levels[i].bytes.data(), levels[i].bytes.size());
        VkBufferImageCopy r{};
        r.bufferOffset = o; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1}; r.imageExtent = {levels[i].w, levels[i].h, 1};
        regions.push_back(r);
        o += levels[i].bytes.size();
    }
    vk_.vkUnmapMemory(dev_, sm);
    uint32_t mips = uint32_t(levels.size());
    bool ok = makeImage(levels[0].w, levels[0].h, mips, fmt, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT, out.image, out.mem, &out.view, err) &&
              oneShot([&](VkCommandBuffer c) {
                  barrier(vk_, c, out.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mips, 0,
                          VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
                  vk_.vkCmdCopyBufferToImage(c, sb, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, uint32_t(regions.size()), regions.data());
                  barrier(vk_, c, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, mips,
                          VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
              }, err);
    vk_.vkDestroyBuffer(dev_, sb, nullptr); vk_.vkFreeMemory(dev_, sm, nullptr);
    if (!ok) return false;
    out.width = levels[0].w; out.height = levels[0].h;
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool = dpool_; da.descriptorSetCount = 1; da.pSetLayouts = &dsl_;
    VKCHECK(vk_.vkAllocateDescriptorSets(dev_, &da, &out.set), "vkAllocateDescriptorSets");
    VkDescriptorImageInfo dii{textureSampler(), out.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet wd{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    wd.dstSet = out.set; wd.descriptorCount = 1; wd.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; wd.pImageInfo = &dii;
    vk_.vkUpdateDescriptorSets(dev_, 1, &wd, 0, nullptr);
    return true;
}

bool Renderer::uploadRgba(const uint8_t *rgba, uint32_t w, uint32_t h, GpuTexture &out, std::string &err) {
    // Wrap as an uncompressed single-level NUT description and reuse the same path.
    NutTexture t; t.width = w; t.height = h; t.format = TexFormat::RGBA8; t.mipSizes = {w * h * 4}; t.dataOffset = 0; t.dataSize = w * h * 4;
    return uploadTexture(t, rgba, out, err);
}

bool Renderer::uploadMesh(const std::vector<Vertex> &v, const std::vector<uint32_t> &idx, GpuMesh &out, std::string &err) {
    const auto hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (!makeBuffer(v.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, hv, out.vb, out.vmem, err)) return false;
    if (!makeBuffer(idx.size() * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, hv, out.ib, out.imem, err)) return false;
    void *p;
    vk_.vkMapMemory(dev_, out.vmem, 0, VK_WHOLE_SIZE, 0, &p); std::memcpy(p, v.data(), v.size() * sizeof(Vertex)); vk_.vkUnmapMemory(dev_, out.vmem);
    vk_.vkMapMemory(dev_, out.imem, 0, VK_WHOLE_SIZE, 0, &p); std::memcpy(p, idx.data(), idx.size() * 4); vk_.vkUnmapMemory(dev_, out.imem);
    out.indexCount = uint32_t(idx.size());
    return true;
}

void Renderer::destroy(GpuTexture &t) {
    if (!dev_) return;
    vk_.vkDeviceWaitIdle(dev_);
    if (t.set) vk_.vkFreeDescriptorSets(dev_, dpool_, 1, &t.set);
    if (t.view) vk_.vkDestroyImageView(dev_, t.view, nullptr);
    if (t.image) vk_.vkDestroyImage(dev_, t.image, nullptr);
    if (t.mem) vk_.vkFreeMemory(dev_, t.mem, nullptr);
    t = GpuTexture{};
}
void Renderer::destroy(GpuMesh &m) {
    if (!dev_) return;
    vk_.vkDeviceWaitIdle(dev_);
    for (auto b : {m.vb, m.ib}) if (b) vk_.vkDestroyBuffer(dev_, b, nullptr);
    for (auto x : {m.vmem, m.imem}) if (x) vk_.vkFreeMemory(dev_, x, nullptr);
    m = GpuMesh{};
}

// ---------------------------------------------------------------------------------- frame
void Renderer::pace() {
    if (set_.fpsCap <= 0) return;
    using namespace std::chrono;
    int64_t period = 1000000000LL / set_.fpsCap;
    int64_t now = duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
    if (lastFrameNs_ && now - lastFrameNs_ < period) {
        std::this_thread::sleep_for(nanoseconds(period - (now - lastFrameNs_)));
        now = duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
    }
    lastFrameNs_ = now;
}

void Renderer::fullscreen(VkCommandBuffer c, VkRenderPass pass, VkFramebuffer fb, uint32_t w, uint32_t h, VkPipeline p,
                          VkDescriptorSet set, const float params[8]) {
    VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rb.renderPass = pass; rb.framebuffer = fb; rb.renderArea = {{0, 0}, {w, h}};
    vk_.vkCmdBeginRenderPass(c, &rb, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp{0, 0, float(w), float(h), 0, 1};
    VkRect2D sc{{0, 0}, {w, h}};
    vk_.vkCmdSetViewport(c, 0, 1, &vp);
    vk_.vkCmdSetScissor(c, 0, 1, &sc);
    vk_.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, postLayout_, 0, 1, &set, 0, nullptr);
    vk_.vkCmdPushConstants(c, postLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, kPostPush, params);
    vk_.vkCmdDraw(c, 3, 1, 0, 0);
    vk_.vkCmdEndRenderPass(c);
}

static void mat4Ortho(float l, float r, float b, float t, float zn, float zf, float o[16]) {   // Vulkan clip: y down, z 0..1
    std::memset(o, 0, 64);
    o[0] = 2 / (r - l); o[5] = -2 / (t - b); o[10] = 1 / (zn - zf);
    o[12] = -(r + l) / (r - l); o[13] = (t + b) / (t - b); o[14] = zn / (zn - zf); o[15] = 1;
}

bool Renderer::drawScene(const SceneFrame &f, const std::vector<DrawItem> &items, std::string &err) {
    // Validate before touching the fence or the command buffer: an early return later would leave the
    // fence unsignalled and hang the next frame.
    uint32_t paletteMats = 0;
    if (f.bonePalette) {
        if (f.bonePalette->size() % 16 || f.bonePalette->size() / 16 > kMaxBoneMatrices) { err = "palet tulang tidak valid"; return false; }
        paletteMats = uint32_t(f.bonePalette->size() / 16);
    }
    for (auto &it : items)
        if (it.boneBase >= 0 && uint32_t(it.boneBase) >= paletteMats) { err = "boneBase di luar palet"; return false; }
    uint32_t partQuads = 0;
    if (f.particles) {
        if (f.particles->size() % 4 || f.particles->size() / 4 > kMaxParticleQuads) { err = "jumlah vertex partikel tidak valid"; return false; }
        partQuads = uint32_t(f.particles->size() / 4);
    }
    if (f.pointCount < 0 || f.pointCount > kMaxPointLights) { err = "jumlah lampu titik tidak valid"; return false; }
    const bool legacy = f.legacyLight >= 0;
    const bool post = !legacy && f.postFx;
    const bool shadows = !legacy && f.lit && set_.shadowMapSize > 0 && f.shadowRadius > 0;

    // Frame uniforms.
    FrameUbo u{};
    mat4Mul(f.proj, f.view, u.viewProj);
    float sd[3] = {f.sunDir[0], f.sunDir[1], f.sunDir[2]};
    float sl = std::sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
    if (sl < 1e-6f) { sd[0] = 0; sd[1] = -1; sd[2] = 0; sl = 1; }
    for (float &v : sd) v /= sl;
    if (shadows) {
        // Orthographic light camera around the shadow sphere, snapped to whole shadow-map texels so the
        // edges do not shimmer when the sphere moves.
        const float r = f.shadowRadius, *ctr = f.shadowCenter;
        float eye[3] = {ctr[0] - sd[0] * r * 2, ctr[1] - sd[1] * r * 2, ctr[2] - sd[2] * r * 2};
        float up[3] = {0, 1, 0};
        if (std::fabs(sd[1]) > 0.99f) { up[1] = 0; up[2] = 1; }
        float lv[16], lp[16];
        mat4LookAt(eye, ctr, up, lv);
        float texel = 2 * r / float(shadowSize_);
        float cx = lv[0] * ctr[0] + lv[4] * ctr[1] + lv[8] * ctr[2] + lv[12];
        float cy = lv[1] * ctr[0] + lv[5] * ctr[1] + lv[9] * ctr[2] + lv[13];
        lv[12] += std::round(cx / texel) * texel - cx;
        lv[13] += std::round(cy / texel) * texel - cy;
        mat4Ortho(-r, r, -r, r, 0.0f, r * 4, lp);
        mat4Mul(lp, lv, u.shadowViewProj);
        u.shadowParams[0] = 0.0015f; u.shadowParams[1] = 1.0f / float(shadowSize_); u.shadowParams[2] = texel * 1.5f;
    }
    std::memcpy(u.camPos, f.camPos, 12); u.camPos[3] = f.time;
    std::memcpy(u.sunDir, sd, 12);
    u.sunDir[3] = legacy ? (f.legacyLight > 0 ? 2.0f : 0.0f) : (f.lit ? 1.0f : 0.0f);
    std::memcpy(u.sunColor, f.sunColor, 12);
    std::memcpy(u.skyAmbient, f.skyAmbient, 12);
    std::memcpy(u.groundAmbient, f.groundAmbient, 12);
    std::memcpy(u.fog, f.fogColor, 12); u.fog[3] = legacy ? 0 : f.fogDensity;
    for (int i = 0; i < f.pointCount; ++i) {
        std::memcpy(&u.pointPos[i * 4], f.points[i].pos, 12); u.pointPos[i * 4 + 3] = std::max(f.points[i].radius, 1e-3f);
        std::memcpy(&u.pointColor[i * 4], f.points[i].color, 12);
    }
    u.counts[0] = legacy ? 0 : f.pointCount; u.counts[1] = shadows ? 1 : 0; u.counts[2] = std::clamp(set_.shadowPcf, 0, 2);

    pace();
    VKCHECK(vk_.vkWaitForFences(dev_, 1, &fence_, VK_TRUE, UINT64_MAX), "vkWaitForFences");
    if (f.bonePalette) std::memcpy(boneMapped_, f.bonePalette->data(), f.bonePalette->size() * sizeof(float));
    if (partQuads) std::memcpy(partMapped_, f.particles->data(), f.particles->size() * sizeof(ParticleVertex));
    std::memcpy(uboMapped_, &u, sizeof u);
    uint32_t imgIndex = 0;
    if (swap_) {
        VkResult r = vk_.vkAcquireNextImageKHR(dev_, swap_, UINT64_MAX, acquireSem_, VK_NULL_HANDLE, &imgIndex);
        if (r == VK_ERROR_OUT_OF_DATE_KHR) { err = "swapchain usang"; return false; }
        if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { err = "vkAcquireNextImageKHR " + std::to_string(r); return false; }
    }
    vk_.vkResetFences(dev_, 1, &fence_);
    VkCommandBuffer c = cmd_;
    vk_.vkResetCommandBuffer(c, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    vk_.vkBeginCommandBuffer(c, &bi);

    static const Material kDefault;
    VkDeviceSize zero = 0;
    auto drawMesh = [&](const DrawItem &it) {
        const Material &m = it.material ? *it.material : kDefault;
        struct { float model[16], tint[4], material[4]; int32_t skin[4]; } pc;
        static_assert(sizeof(pc) == kMeshPush, "push constant");
        std::memcpy(pc.model, it.model, 64); std::memcpy(pc.tint, it.tint, 16);
        pc.material[0] = std::max(m.shininess, 1.0f); pc.material[1] = m.specular; pc.material[2] = m.emissive; pc.material[3] = 0;
        pc.skin[0] = it.boneBase; pc.skin[1] = int32_t(paletteMats);
        pc.skin[2] = (m.blend == BlendMode::AlphaTest ? 1 : 0) | (m.unlit ? 2 : 0) | (m.receiveShadow ? 4 : 0);
        pc.skin[3] = 0;
        vk_.vkCmdPushConstants(c, layout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
        vk_.vkCmdBindVertexBuffers(c, 0, 1, &it.mesh->vb, &zero);
        vk_.vkCmdBindIndexBuffer(c, it.mesh->ib, 0, VK_INDEX_TYPE_UINT32);
        vk_.vkCmdDrawIndexed(c, it.mesh->indexCount, 1, 0, 0, 0);
    };
    auto valid = [](const DrawItem &it) { return it.mesh && it.tex && it.mesh->indexCount; };
    auto blendOf = [&](const DrawItem &it) { return it.material ? it.material->blend : kDefault.blend; };
    VkDescriptorSet shared[2] = {boneSet_, frameSet_};

    if (shadows) {
        VkClearValue dv{}; dv.depthStencil = {1.0f, 0};
        VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rb.renderPass = shadowPass_; rb.framebuffer = shadowFb_; rb.renderArea = {{0, 0}, {shadowSize_, shadowSize_}};
        rb.clearValueCount = 1; rb.pClearValues = &dv;
        vk_.vkCmdBeginRenderPass(c, &rb, VK_SUBPASS_CONTENTS_INLINE);
        VkViewport vp{0, 0, float(shadowSize_), float(shadowSize_), 0, 1};
        VkRect2D sc{{0, 0}, {shadowSize_, shadowSize_}};
        vk_.vkCmdSetViewport(c, 0, 1, &vp);
        vk_.vkCmdSetScissor(c, 0, 1, &sc);
        vk_.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeShadow_);
        vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 1, 2, shared, 0, nullptr);
        for (auto &it : items) {
            if (!valid(it)) continue;
            BlendMode b = blendOf(it);
            if ((it.material && !it.material->castShadow) || b == BlendMode::Blend || b == BlendMode::Additive) continue;
            drawMesh(it);
        }
        vk_.vkCmdEndRenderPass(c);
    }

    VkClearValue cv[2];
    std::memcpy(cv[0].color.float32, f.clear, 16);
    cv[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rb.renderPass = pass_; rb.framebuffer = fb_; rb.renderArea = {{0, 0}, {sceneW_, sceneH_}}; rb.clearValueCount = 2; rb.pClearValues = cv;
    vk_.vkCmdBeginRenderPass(c, &rb, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp{0, 0, float(sceneW_), float(sceneH_), 0, 1};
    VkRect2D sc{{0, 0}, {sceneW_, sceneH_}};
    vk_.vkCmdSetViewport(c, 0, 1, &vp);
    vk_.vkCmdSetScissor(c, 0, 1, &sc);
    vk_.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_);
    vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 1, 2, shared, 0, nullptr);
    std::vector<std::pair<float, const DrawItem *>> transparent;
    for (auto &it : items) {
        if (!valid(it)) continue;
        BlendMode b = blendOf(it);
        if (b == BlendMode::Blend || b == BlendMode::Additive) {
            float dx = it.model[12] - f.camPos[0], dy = it.model[13] - f.camPos[1], dz = it.model[14] - f.camPos[2];
            transparent.push_back({dx * dx + dy * dy + dz * dz, &it});
            continue;
        }
        vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &it.tex->set, 0, nullptr);
        drawMesh(it);
    }
    // Transparent: far to near (stable for equal distances), depth test without depth writes.
    std::stable_sort(transparent.begin(), transparent.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    VkPipeline bound = pipe_;
    for (auto &t : transparent) {
        VkPipeline want = blendOf(*t.second) == BlendMode::Additive ? pipeAdd_ : pipeBlend_;
        if (want != bound) { vk_.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, want); bound = want; }
        vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &t.second->tex->set, 0, nullptr);
        drawMesh(*t.second);
    }
    if (partQuads) {
        vk_.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, f.particlesAdditive ? pipePartAdd_ : pipePartBlend_);
        vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &particleTex_.set, 0, nullptr);
        vk_.vkCmdBindVertexBuffers(c, 0, 1, &partVb_, &zero);
        vk_.vkCmdBindIndexBuffer(c, partIb_, 0, VK_INDEX_TYPE_UINT32);
        vk_.vkCmdDrawIndexed(c, partQuads * 6, 1, 0, 0, 0);
    }
    vk_.vkCmdEndRenderPass(c);

    // Post-processing: bloom (bright pass + separable blur), composite (tonemap, vignette), FXAA.
    const bool doBloom = post && set_.bloom && set_.bloomIntensity > 0;
    const bool doFxaa = post && set_.fxaa;
    if (doBloom) {
        float off = (set_.bloomDownsample >= 4 ? 1.0f : 0.5f);
        float pb[8] = {off / float(sceneW_), off / float(sceneH_), set_.bloomThreshold, 0, 0, 0, 0, 0};
        fullscreen(c, hdrPass_, bloomFb_[0], bloomW_, bloomH_, pipeBright_, setBright_, pb);
        float ph[8] = {1.0f / float(bloomW_), 0, 0, 0, 0, 0, 0, 0};
        fullscreen(c, hdrPass_, bloomFb_[1], bloomW_, bloomH_, pipeBlur_, setBlurH_, ph);
        float pv[8] = {0, 1.0f / float(bloomH_), 0, 0, 0, 0, 0, 0};
        fullscreen(c, hdrPass_, bloomFb_[0], bloomW_, bloomH_, pipeBlur_, setBlurV_, pv);
    }
    float pc[8] = {doBloom ? set_.bloomIntensity : 0.0f, post ? set_.exposure : 1.0f, post && set_.tonemap ? 1.0f : 0.0f,
                   post ? set_.vignette : 0.0f, doFxaa ? 1.0f : 0.0f, 0, 0, 0};
    // Chain: composite -> [1] -> FXAA -> [2] -> sharpen -> [0]; a pass that is off is skipped.
    const bool doSharpen = post && set_.sharpen > 0;
    const int afterAa = doSharpen ? 2 : 0;
    const VkRenderPass afterAaPass = doSharpen ? ldrReadPass_ : ldrSrcPass_;
    const float tx = 1.0f / float(sceneW_), ty = 1.0f / float(sceneH_);
    if (doFxaa) {
        fullscreen(c, ldrReadPass_, ldrFb_[1], sceneW_, sceneH_, pipeComposite_, setComposite_, pc);
        float pf[8] = {tx, ty, 0, 0, 0, 0, 0, 0};
        fullscreen(c, afterAaPass, ldrFb_[afterAa], sceneW_, sceneH_, pipeFxaa_, setFxaa_, pf);
    } else {
        fullscreen(c, afterAaPass, ldrFb_[afterAa], sceneW_, sceneH_, pipeComposite_, setComposite_, pc);
    }
    if (doSharpen) {
        float ps[8] = {tx, ty, std::min(set_.sharpen, 1.0f), 0, 0, 0, 0, 0};
        fullscreen(c, ldrSrcPass_, ldrFb_[0], sceneW_, sceneH_, pipeSharpen_, setSharpen_, ps);
    }

    // Output: clear (letterbox bars) then scaled blit of the processed scene into the 16:10 rect.
    VkImage out = outImages_[imgIndex];
    barrier(vk_, c, out, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkClearColorValue black{};
    black.float32[3] = 1;
    VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vk_.vkCmdClearColorImage(c, out, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &rng);
    barrier(vk_, c, out, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    int32_t rx, ry; uint32_t rw, rh;
    sceneRect(rx, ry, rw, rh);
    VkImageBlit blit{};
    blit.srcSubresource = blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    blit.srcOffsets[1] = {int32_t(sceneW_), int32_t(sceneH_), 1};
    blit.dstOffsets[0] = {rx, ry, 0};
    blit.dstOffsets[1] = {rx + int32_t(rw), ry + int32_t(rh), 1};
    vk_.vkCmdBlitImage(c, ldrImg_[0], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, out, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                       sceneW_ == rw && sceneH_ == rh ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
    barrier(vk_, c, out, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            swap_ ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 1, VK_ACCESS_TRANSFER_WRITE_BIT,
            swap_ ? 0 : VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            swap_ ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT);
    vk_.vkEndCommandBuffer(c);
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1; si.pCommandBuffers = &c;
    if (swap_) { si.waitSemaphoreCount = 1; si.pWaitSemaphores = &acquireSem_; si.pWaitDstStageMask = &waitStage;
                 si.signalSemaphoreCount = 1; si.pSignalSemaphores = &renderSem_; }
    VKCHECK(vk_.vkQueueSubmit(queue_, 1, &si, fence_), "vkQueueSubmit");
    if (swap_) {
        VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &renderSem_; pi.swapchainCount = 1; pi.pSwapchains = &swap_; pi.pImageIndices = &imgIndex;
        VkResult r = vk_.vkQueuePresentKHR(queue_, &pi);
        if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { err = "vkQueuePresentKHR " + std::to_string(r); return false; }
    }
    ++frames_;
    return true;
}

bool Renderer::drawFrame(const float viewProj[16], const std::vector<DrawItem> &items, const float clear[4],
                         const float lightDir[4], std::string &err, const std::vector<float> *bonePalette) {
    SceneFrame f;
    std::memcpy(f.view, viewProj, 64);
    mat4Identity(f.proj);
    std::memcpy(f.clear, clear, 16);
    std::memcpy(f.sunDir, lightDir, 12);
    f.legacyLight = lightDir[3] > 0 ? 1 : 0;
    f.postFx = false;
    f.bonePalette = bonePalette;
    return drawScene(f, items, err);
}

bool Renderer::readback(std::vector<uint8_t> &rgba, std::string &err) {
    if (swap_ || !offImage_) { err = "readback hanya untuk mode offscreen"; return false; }
    vk_.vkWaitForFences(dev_, 1, &fence_, VK_TRUE, UINT64_MAX);
    VkDeviceSize n = VkDeviceSize(outW_) * outH_ * 4;
    VkBuffer b; VkDeviceMemory m;
    if (!makeBuffer(n, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, b, m, err)) return false;
    bool ok = oneShot([&](VkCommandBuffer c) {
        VkBufferImageCopy r{};
        r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {outW_, outH_, 1};
        vk_.vkCmdCopyImageToBuffer(c, offImage_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b, 1, &r);
    }, err);
    if (ok) {
        void *p; vk_.vkMapMemory(dev_, m, 0, n, 0, &p);
        rgba.assign(static_cast<uint8_t *>(p), static_cast<uint8_t *>(p) + n);
        vk_.vkUnmapMemory(dev_, m);
    }
    vk_.vkDestroyBuffer(dev_, b, nullptr); vk_.vkFreeMemory(dev_, m, nullptr);
    return ok;
}

void Renderer::shutdown() {
    if (!inst_) return;
    if (dev_) {
        vk_.vkDeviceWaitIdle(dev_);
        savePipelineCache();
        destroy(white_);
        destroy(particleTex_);
        destroySceneTarget();
        destroyOutput();
        for (VkPipeline p : {pipe_, pipeBlend_, pipeAdd_, pipeShadow_, pipePartAdd_, pipePartBlend_, pipeBright_, pipeBlur_,
                             pipeComposite_, pipeFxaa_, pipeSharpen_})
            if (p) vk_.vkDestroyPipeline(dev_, p, nullptr);
        pipe_ = pipeBlend_ = pipeAdd_ = pipeShadow_ = pipePartAdd_ = pipePartBlend_ = pipeBright_ = pipeBlur_ = pipeComposite_ = pipeFxaa_ = pipeSharpen_ = VK_NULL_HANDLE;
        if (pcache_) vk_.vkDestroyPipelineCache(dev_, pcache_, nullptr);
        for (VkPipelineLayout l : {layout_, postLayout_}) if (l) vk_.vkDestroyPipelineLayout(dev_, l, nullptr);
        for (VkSampler &s : sampler_) { if (s) vk_.vkDestroySampler(dev_, s, nullptr); s = VK_NULL_HANDLE; }
        for (VkSampler s : {clampSampler_, shadowSampler_}) if (s) vk_.vkDestroySampler(dev_, s, nullptr);
        if (dpool_) vk_.vkDestroyDescriptorPool(dev_, dpool_, nullptr);
        for (VkDescriptorSetLayout l : {dsl_, boneDsl_, frameDsl_, postDsl_}) if (l) vk_.vkDestroyDescriptorSetLayout(dev_, l, nullptr);
        for (VkDeviceMemory m : {boneMem_, uboMem_, partVmem_}) if (m) vk_.vkUnmapMemory(dev_, m);
        boneMapped_ = nullptr; uboMapped_ = nullptr; partMapped_ = nullptr;
        for (VkBuffer b : {boneBuf_, uboBuf_, partVb_, partIb_}) if (b) vk_.vkDestroyBuffer(dev_, b, nullptr);
        for (VkDeviceMemory m : {boneMem_, uboMem_, partVmem_, partImem_}) if (m) vk_.vkFreeMemory(dev_, m, nullptr);
        boneDsl_ = frameDsl_ = postDsl_ = VK_NULL_HANDLE; boneBuf_ = uboBuf_ = partVb_ = partIb_ = VK_NULL_HANDLE;
        boneMem_ = uboMem_ = partVmem_ = partImem_ = VK_NULL_HANDLE; boneSet_ = frameSet_ = VK_NULL_HANDLE;
        for (VkRenderPass p : {pass_, shadowPass_, hdrPass_, ldrReadPass_, ldrSrcPass_}) if (p) vk_.vkDestroyRenderPass(dev_, p, nullptr);
        if (fence_) vk_.vkDestroyFence(dev_, fence_, nullptr);
        for (auto s : {acquireSem_, renderSem_}) if (s) vk_.vkDestroySemaphore(dev_, s, nullptr);
        if (pool_) vk_.vkDestroyCommandPool(dev_, pool_, nullptr);
        vk_.vkDestroyDevice(dev_, nullptr);
    }
    if (surface_) vk_.vkDestroySurfaceKHR(inst_, surface_, nullptr);
    vk_.vkDestroyInstance(inst_, nullptr);
    inst_ = VK_NULL_HANDLE; dev_ = VK_NULL_HANDLE;
}

}  // namespace nsc
