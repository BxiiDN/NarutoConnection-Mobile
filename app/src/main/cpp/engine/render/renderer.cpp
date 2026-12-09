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
#include "mesh_spv.h"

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
    VkPhysicalDeviceFeatures feats;
    vk_.vkGetPhysicalDeviceFeatures(phys_, &feats);
    info_.bcSupported = feats.textureCompressionBC == VK_TRUE;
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
    sc.preTransform = caps.currentTransform;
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

bool Renderer::createSceneTarget(std::string &err) {
    int32_t x, y; uint32_t w, h;
    sceneRect(x, y, w, h);
    float sc = std::clamp(set_.renderScale, 0.25f, 1.0f);
    sceneW_ = std::max(1u, uint32_t(std::lround(w * sc)));
    sceneH_ = std::max(1u, uint32_t(std::lround(h * sc)));
    if (!makeImage(sceneW_, sceneH_, 1, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, colorImg_, colorMem_, &colorView_, err)) return false;
    if (!makeImage(sceneW_, sceneH_, 1, depthFormat_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                   depthImg_, depthMem_, &depthView_, err)) return false;
    VkImageView views[2] = {colorView_, depthView_};
    VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fci.renderPass = pass_; fci.attachmentCount = 2; fci.pAttachments = views;
    fci.width = sceneW_; fci.height = sceneH_; fci.layers = 1;
    VKCHECK(vk_.vkCreateFramebuffer(dev_, &fci, nullptr, &fb_), "vkCreateFramebuffer");
    return true;
}

void Renderer::destroySceneTarget() {
    if (!dev_) return;
    if (fb_) vk_.vkDestroyFramebuffer(dev_, fb_, nullptr);
    for (auto v : {colorView_, depthView_}) if (v) vk_.vkDestroyImageView(dev_, v, nullptr);
    for (auto i : {colorImg_, depthImg_}) if (i) vk_.vkDestroyImage(dev_, i, nullptr);
    for (auto m : {colorMem_, depthMem_}) if (m) vk_.vkFreeMemory(dev_, m, nullptr);
    fb_ = VK_NULL_HANDLE; colorView_ = depthView_ = VK_NULL_HANDLE; colorImg_ = depthImg_ = VK_NULL_HANDLE; colorMem_ = depthMem_ = VK_NULL_HANDLE;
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

bool Renderer::createPipeline(std::string &err) {
    VkAttachmentDescription at[2]{};
    at[0].format = VK_FORMAT_R8G8B8A8_UNORM; at[0].samples = VK_SAMPLE_COUNT_1_BIT;
    at[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; at[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    at[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; at[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    at[1] = at[0];
    at[1].format = depthFormat_; at[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, dref{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &cref; sp.pDepthStencilAttachment = &dref;
    VkSubpassDependency dep{};
    dep.srcSubpass = 0; dep.dstSubpass = VK_SUBPASS_EXTERNAL;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; dep.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; dep.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount = 2; rp.pAttachments = at; rp.subpassCount = 1; rp.pSubpasses = &sp; rp.dependencyCount = 1; rp.pDependencies = &dep;
    VKCHECK(vk_.vkCreateRenderPass(dev_, &rp, nullptr, &pass_), "vkCreateRenderPass");

    VkDescriptorSetLayoutBinding b{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount = 1; dl.pBindings = &b;
    VKCHECK(vk_.vkCreateDescriptorSetLayout(dev_, &dl, nullptr, &dsl_), "vkCreateDescriptorSetLayout");
    VkDescriptorSetLayoutBinding bb{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
    dl.pBindings = &bb;
    VKCHECK(vk_.vkCreateDescriptorSetLayout(dev_, &dl, nullptr, &boneDsl_), "vkCreateDescriptorSetLayout(bones)");
    VkDescriptorPoolSize ps[2] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4096}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; dp.maxSets = 4097; dp.poolSizeCount = 2; dp.pPoolSizes = ps;
    VKCHECK(vk_.vkCreateDescriptorPool(dev_, &dp, nullptr, &dpool_), "vkCreateDescriptorPool");
    VkSamplerCreateInfo smp{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    smp.magFilter = smp.minFilter = VK_FILTER_LINEAR; smp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    smp.addressModeU = smp.addressModeV = smp.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT; smp.maxLod = 16;
    VKCHECK(vk_.vkCreateSampler(dev_, &smp, nullptr, &sampler_), "vkCreateSampler");
    // Bone palette: one host-visible storage buffer, persistently mapped. A single frame is in flight
    // (drawFrame waits on the fence first), so the CPU never overwrites matrices the GPU is still reading.
    if (!makeBuffer(VkDeviceSize(kMaxBoneMatrices) * 64, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, boneBuf_, boneMem_, err)) return false;
    VKCHECK(vk_.vkMapMemory(dev_, boneMem_, 0, VK_WHOLE_SIZE, 0, reinterpret_cast<void **>(&boneMapped_)), "vkMapMemory(bones)");
    for (uint32_t i = 0; i < kMaxBoneMatrices; ++i)
        for (int k = 0; k < 16; ++k) boneMapped_[i * 16 + k] = (k % 5 == 0) ? 1.f : 0.f;
    {
        VkDescriptorSetAllocateInfo ba{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ba.descriptorPool = dpool_; ba.descriptorSetCount = 1; ba.pSetLayouts = &boneDsl_;
        VKCHECK(vk_.vkAllocateDescriptorSets(dev_, &ba, &boneSet_), "vkAllocateDescriptorSets(bones)");
        VkDescriptorBufferInfo bi{boneBuf_, 0, VK_WHOLE_SIZE};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = boneSet_; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; w.pBufferInfo = &bi;
        vk_.vkUpdateDescriptorSets(dev_, 1, &w, 0, nullptr);
    }
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 176};
    VkDescriptorSetLayout sets[2] = {dsl_, boneDsl_};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 2; pl.pSetLayouts = sets; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pcr;
    VKCHECK(vk_.vkCreatePipelineLayout(dev_, &pl, nullptr, &layout_), "vkCreatePipelineLayout");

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

    VkShaderModule vs, fs;
    VkShaderModuleCreateInfo smi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    smi.codeSize = mesh_vert_spv_size; smi.pCode = mesh_vert_spv;
    VKCHECK(vk_.vkCreateShaderModule(dev_, &smi, nullptr, &vs), "vkCreateShaderModule(vert)");
    smi.codeSize = mesh_frag_spv_size; smi.pCode = mesh_frag_spv;
    VKCHECK(vk_.vkCreateShaderModule(dev_, &smi, nullptr, &fs), "vkCreateShaderModule(frag)");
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
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vb; vi.vertexAttributeDescriptionCount = 5; vi.pVertexAttributeDescriptions = va;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = ds.depthWriteEnable = VK_TRUE; ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = 1; cb.pAttachments = &cba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dy.dynamicStateCount = 2; dy.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    gp.stageCount = 2; gp.pStages = st; gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia; gp.pViewportState = &vp;
    gp.pRasterizationState = &rs; gp.pMultisampleState = &ms; gp.pDepthStencilState = &ds; gp.pColorBlendState = &cb;
    gp.pDynamicState = &dy; gp.layout = layout_; gp.renderPass = pass_;
    VkResult r = vk_.vkCreateGraphicsPipelines(dev_, pcache_, 1, &gp, nullptr, &pipe_);
    vk_.vkDestroyShaderModule(dev_, vs, nullptr);
    vk_.vkDestroyShaderModule(dev_, fs, nullptr);
    if (r != VK_SUCCESS) { err = "vkCreateGraphicsPipelines gagal " + std::to_string(r); return false; }
    savePipelineCache();
    return true;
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
    VkDescriptorImageInfo dii{sampler_, out.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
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

bool Renderer::drawFrame(const float viewProj[16], const std::vector<DrawItem> &items, const float clear[4],
                         const float lightDir[4], std::string &err, const std::vector<float> *bonePalette) {
    // Validate before touching the fence or the command buffer: an early return later would leave the
    // fence unsignalled and hang the next frame.
    uint32_t paletteMats = 0;
    if (bonePalette) {
        if (bonePalette->size() % 16 || bonePalette->size() / 16 > kMaxBoneMatrices) { err = "palet tulang tidak valid"; return false; }
        paletteMats = uint32_t(bonePalette->size() / 16);
    }
    for (auto &it : items)
        if (it.boneBase >= 0 && uint32_t(it.boneBase) >= paletteMats) { err = "boneBase di luar palet"; return false; }
    pace();
    VKCHECK(vk_.vkWaitForFences(dev_, 1, &fence_, VK_TRUE, UINT64_MAX), "vkWaitForFences");
    if (bonePalette) std::memcpy(boneMapped_, bonePalette->data(), bonePalette->size() * sizeof(float));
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
    VkClearValue cv[2];
    std::memcpy(cv[0].color.float32, clear, 16);
    cv[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rb.renderPass = pass_; rb.framebuffer = fb_; rb.renderArea = {{0, 0}, {sceneW_, sceneH_}}; rb.clearValueCount = 2; rb.pClearValues = cv;
    vk_.vkCmdBeginRenderPass(c, &rb, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp{0, 0, float(sceneW_), float(sceneH_), 0, 1};
    VkRect2D sc{{0, 0}, {sceneW_, sceneH_}};
    vk_.vkCmdSetViewport(c, 0, 1, &vp);
    vk_.vkCmdSetScissor(c, 0, 1, &sc);
    vk_.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_);
    vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 1, 1, &boneSet_, 0, nullptr);
    for (auto &it : items) {
        if (!it.mesh || !it.tex || !it.mesh->indexCount) continue;
        struct { float mvp[16], model[16], light[4], tint[4]; int32_t skin[4]; } pc;
        mat4Mul(viewProj, it.model, pc.mvp);
        std::memcpy(pc.model, it.model, 64); std::memcpy(pc.light, lightDir, 16); std::memcpy(pc.tint, it.tint, 16);
        pc.skin[0] = it.boneBase; pc.skin[1] = int32_t(paletteMats); pc.skin[2] = pc.skin[3] = 0;
        vk_.vkCmdPushConstants(c, layout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
        vk_.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &it.tex->set, 0, nullptr);
        VkDeviceSize zero = 0;
        vk_.vkCmdBindVertexBuffers(c, 0, 1, &it.mesh->vb, &zero);
        vk_.vkCmdBindIndexBuffer(c, it.mesh->ib, 0, VK_INDEX_TYPE_UINT32);
        vk_.vkCmdDrawIndexed(c, it.mesh->indexCount, 1, 0, 0, 0);
    }
    vk_.vkCmdEndRenderPass(c);
    // Output: clear (letterbox bars) then scaled blit of the scene into the 16:10 rect.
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
    vk_.vkCmdBlitImage(c, colorImg_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, out, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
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
        destroySceneTarget();
        destroyOutput();
        if (pipe_) vk_.vkDestroyPipeline(dev_, pipe_, nullptr);
        if (pcache_) vk_.vkDestroyPipelineCache(dev_, pcache_, nullptr);
        if (layout_) vk_.vkDestroyPipelineLayout(dev_, layout_, nullptr);
        if (sampler_) vk_.vkDestroySampler(dev_, sampler_, nullptr);
        if (dpool_) vk_.vkDestroyDescriptorPool(dev_, dpool_, nullptr);
        if (dsl_) vk_.vkDestroyDescriptorSetLayout(dev_, dsl_, nullptr);
        if (boneDsl_) vk_.vkDestroyDescriptorSetLayout(dev_, boneDsl_, nullptr);
        if (boneMem_) { vk_.vkUnmapMemory(dev_, boneMem_); boneMapped_ = nullptr; }
        if (boneBuf_) vk_.vkDestroyBuffer(dev_, boneBuf_, nullptr);
        if (boneMem_) vk_.vkFreeMemory(dev_, boneMem_, nullptr);
        boneDsl_ = VK_NULL_HANDLE; boneBuf_ = VK_NULL_HANDLE; boneMem_ = VK_NULL_HANDLE; boneSet_ = VK_NULL_HANDLE;
        if (pass_) vk_.vkDestroyRenderPass(dev_, pass_, nullptr);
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
