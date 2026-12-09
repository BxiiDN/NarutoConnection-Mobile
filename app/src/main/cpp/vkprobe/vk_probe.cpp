// SPDX-License-Identifier: MIT
#define VK_NO_PROTOTYPES
#include "vk_probe.h"

#include <dlfcn.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "../nscore/io.h"

#if defined(__ANDROID__) && defined(__aarch64__) && defined(NSC_HAVE_ADRENOTOOLS)
#include <adrenotools/driver.h>
#define NSC_ADRENOTOOLS 1
#endif

namespace vkprobe {
namespace {

using nscore::Json;
using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point t) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
}

long rssKiB() {
    std::ifstream f("/proc/self/status");
    std::string line;
    while (std::getline(f, line))
        if (line.rfind("VmRSS:", 0) == 0) return std::strtol(line.c_str() + 6, nullptr, 10);
    return -1;
}

std::string verStr(uint32_t v) {
    char b[32];
    std::snprintf(b, sizeof b, "%u.%u.%u", VK_API_VERSION_MAJOR(v), VK_API_VERSION_MINOR(v), VK_API_VERSION_PATCH(v));
    return b;
}

std::string qcomDriverStr(uint32_t v) {
    // Qualcomm proprietary drivers encode 512.<x>.<y> using the standard layout.
    return verStr(v);
}

struct Fns {
    PFN_vkGetInstanceProcAddr gipa = nullptr;
    PFN_vkEnumerateInstanceVersion enumInstVer = nullptr;
    PFN_vkEnumerateInstanceExtensionProperties enumInstExt = nullptr;
    PFN_vkCreateInstance createInstance = nullptr;
    PFN_vkDestroyInstance destroyInstance = nullptr;
    PFN_vkEnumeratePhysicalDevices enumPhys = nullptr;
    PFN_vkGetPhysicalDeviceProperties props = nullptr;
    PFN_vkGetPhysicalDeviceProperties2 props2 = nullptr;
    PFN_vkGetPhysicalDeviceFeatures feats = nullptr;
    PFN_vkGetPhysicalDeviceMemoryProperties memProps = nullptr;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties qfProps = nullptr;
    PFN_vkGetPhysicalDeviceFormatProperties fmtProps = nullptr;
    PFN_vkEnumerateDeviceExtensionProperties enumDevExt = nullptr;
    PFN_vkCreateDevice createDevice = nullptr;
    PFN_vkGetDeviceProcAddr gdpa = nullptr;
};

#define LOAD_I(inst, name, field) f.field = reinterpret_cast<decltype(f.field)>(f.gipa(inst, name))

struct Dev {
    VkDevice d = VK_NULL_HANDLE;
    PFN_vkDestroyDevice destroyDevice;
    PFN_vkGetDeviceQueue getQueue;
    PFN_vkCreateCommandPool createPool;
    PFN_vkDestroyCommandPool destroyPool;
    PFN_vkAllocateCommandBuffers allocCb;
    PFN_vkBeginCommandBuffer beginCb;
    PFN_vkEndCommandBuffer endCb;
    PFN_vkResetCommandBuffer resetCb;
    PFN_vkCmdFillBuffer cmdFill;
    PFN_vkCmdCopyBuffer cmdCopy;
    PFN_vkCmdPipelineBarrier cmdBarrier;
    PFN_vkCmdClearColorImage cmdClear;
    PFN_vkCmdCopyImageToBuffer cmdImg2Buf;
    PFN_vkCmdWriteTimestamp cmdTs;
    PFN_vkCmdResetQueryPool cmdResetQ;
    PFN_vkQueueSubmit submit;
    PFN_vkQueueWaitIdle waitIdle;
    PFN_vkCreateBuffer createBuffer;
    PFN_vkDestroyBuffer destroyBuffer;
    PFN_vkGetBufferMemoryRequirements bufReq;
    PFN_vkCreateImage createImage;
    PFN_vkDestroyImage destroyImage;
    PFN_vkGetImageMemoryRequirements imgReq;
    PFN_vkAllocateMemory alloc;
    PFN_vkFreeMemory freeMem;
    PFN_vkBindBufferMemory bindBuf;
    PFN_vkBindImageMemory bindImg;
    PFN_vkMapMemory map;
    PFN_vkUnmapMemory unmap;
    PFN_vkCreateQueryPool createQP;
    PFN_vkDestroyQueryPool destroyQP;
    PFN_vkGetQueryPoolResults getQR;
};

int findMem(const VkPhysicalDeviceMemoryProperties &mp, uint32_t bits, VkMemoryPropertyFlags want) {
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want) return int(i);
    return -1;
}

void emitFeatures(Json &j, const VkPhysicalDeviceFeatures &f) {
    j.key("features").beginObject();
#define F(x) j.kvb(#x, f.x != VK_FALSE)
    F(textureCompressionBC); F(textureCompressionETC2); F(textureCompressionASTC_LDR); F(geometryShader);
    F(tessellationShader); F(samplerAnisotropy); F(depthClamp); F(depthBiasClamp); F(fillModeNonSolid);
    F(multiDrawIndirect); F(drawIndirectFirstInstance); F(shaderFloat64); F(shaderInt64); F(shaderInt16);
    F(independentBlend); F(dualSrcBlend); F(logicOp); F(imageCubeArray); F(fragmentStoresAndAtomics);
    F(vertexPipelineStoresAndAtomics); F(shaderStorageImageWriteWithoutFormat); F(occlusionQueryPrecise);
    F(pipelineStatisticsQuery); F(fullDrawIndexUint32); F(robustBufferAccess); F(sampleRateShading);
#undef F
    j.endObject();
}

}  // namespace

void *openDriver(const Request &req, std::string &err) {
    void *lib = nullptr;
    if (req.custom) {
#ifdef NSC_ADRENOTOOLS
        lib = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, ADRENOTOOLS_DRIVER_CUSTOM,
                                         req.tmpDir.empty() ? nullptr : req.tmpDir.c_str(), req.nativeLibDir.c_str(),
                                         req.driverDir.c_str(), req.driverName.c_str(), nullptr, nullptr);
        if (!lib) err = "adrenotools_open_libvulkan mengembalikan null (driver/hook gagal dimuat).";
#else
        err = "Build ini tidak menyertakan libadrenotools (hanya tersedia untuk arm64 Android).";
#endif
    } else {
#ifdef __ANDROID__
        lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
#else
        lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
#endif
        if (!lib) err = std::string("dlopen libvulkan gagal: ") + (dlerror() ?: "?");
    }
    return lib;
}

std::string run(const Request &req) {
    Json j;
    j.beginObject();
    j.kv("mode", req.custom ? "custom" : "system");
    j.kv("driverName", req.driverName);
#if defined(__aarch64__)
    j.kv("processAbi", "arm64-v8a");
#elif defined(__x86_64__)
    j.kv("processAbi", "x86_64");
#else
    j.kv("processAbi", "lain");
#endif
    const long rss0 = rssKiB();
    auto fail = [&](const std::string &stage, const std::string &msg) {
        j.kvb("ok", false).kv("failedStage", stage).kv("error", msg).kvi("rssKiB", rssKiB()).endObject();
        return j.out();
    };
    auto t0 = Clock::now();
    std::string loadErr;
    void *lib = openDriver(req, loadErr);
    if (!lib) return fail("load", loadErr);
    j.kvd("loadMs", msSince(t0));
    Fns f;
    f.gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
    if (!f.gipa) return fail("load", "vkGetInstanceProcAddr tidak diekspor.");
    LOAD_I(VK_NULL_HANDLE, "vkEnumerateInstanceVersion", enumInstVer);
    LOAD_I(VK_NULL_HANDLE, "vkEnumerateInstanceExtensionProperties", enumInstExt);
    LOAD_I(VK_NULL_HANDLE, "vkCreateInstance", createInstance);
    if (!f.createInstance) return fail("load", "vkCreateInstance tidak tersedia.");
    uint32_t instVer = VK_API_VERSION_1_0;
    if (f.enumInstVer) f.enumInstVer(&instVer);
    j.kv("instanceVersion", verStr(instVer));

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "NarutoConnection Driver Probe";
    app.apiVersion = instVer >= VK_API_VERSION_1_3 ? VK_API_VERSION_1_3 : instVer >= VK_API_VERSION_1_1 ? VK_API_VERSION_1_1 : VK_API_VERSION_1_0;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    VkInstance inst = VK_NULL_HANDLE;
    t0 = Clock::now();
    VkResult vr = f.createInstance(&ici, nullptr, &inst);
    if (vr != VK_SUCCESS) return fail("instance", "vkCreateInstance = " + std::to_string(vr));
    j.kvd("instanceMs", msSince(t0));
    LOAD_I(inst, "vkDestroyInstance", destroyInstance);
    LOAD_I(inst, "vkEnumeratePhysicalDevices", enumPhys);
    LOAD_I(inst, "vkGetPhysicalDeviceProperties", props);
    LOAD_I(inst, "vkGetPhysicalDeviceProperties2", props2);
    LOAD_I(inst, "vkGetPhysicalDeviceFeatures", feats);
    LOAD_I(inst, "vkGetPhysicalDeviceMemoryProperties", memProps);
    LOAD_I(inst, "vkGetPhysicalDeviceQueueFamilyProperties", qfProps);
    LOAD_I(inst, "vkGetPhysicalDeviceFormatProperties", fmtProps);
    LOAD_I(inst, "vkEnumerateDeviceExtensionProperties", enumDevExt);
    LOAD_I(inst, "vkCreateDevice", createDevice);
    LOAD_I(inst, "vkGetDeviceProcAddr", gdpa);

    uint32_t nPhys = 0;
    f.enumPhys(inst, &nPhys, nullptr);
    if (!nPhys) { f.destroyInstance(inst, nullptr); return fail("device", "Tidak ada perangkat fisik Vulkan."); }
    std::vector<VkPhysicalDevice> phys(nPhys);
    f.enumPhys(inst, &nPhys, phys.data());
    VkPhysicalDevice pd = phys[0];
    VkPhysicalDeviceProperties p{};
    f.props(pd, &p);
    j.kv("deviceName", p.deviceName).kv("vendorId", nscore::hex32(p.vendorID)).kv("deviceId", nscore::hex32(p.deviceID));
    j.kv("apiVersion", verStr(p.apiVersion)).kvu("driverVersionRaw", p.driverVersion);
    j.kv("driverVersion", p.vendorID == 0x5143 ? qcomDriverStr(p.driverVersion) : verStr(p.driverVersion));
    if (f.props2 && p.apiVersion >= VK_API_VERSION_1_2 && app.apiVersion >= VK_API_VERSION_1_1) {
        VkPhysicalDeviceDriverProperties dp{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
        VkPhysicalDeviceProperties2 p2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        p2.pNext = &dp;
        f.props2(pd, &p2);
        j.kvu("driverId", dp.driverID).kv("driverNameVk", dp.driverName).kv("driverInfo", dp.driverInfo);
        char cv[32];
        std::snprintf(cv, sizeof cv, "%u.%u.%u.%u", dp.conformanceVersion.major, dp.conformanceVersion.minor,
                      dp.conformanceVersion.subminor, dp.conformanceVersion.patch);
        j.kv("conformanceVersion", cv);
    }
    VkPhysicalDeviceFeatures feats{};
    f.feats(pd, &feats);
    emitFeatures(j, feats);
    j.key("limits").beginObject();
    j.kvu("maxImageDimension2D", p.limits.maxImageDimension2D).kvd("maxSamplerAnisotropy", p.limits.maxSamplerAnisotropy);
    j.kvu("framebufferColorSampleCounts", p.limits.framebufferColorSampleCounts);
    j.kvd("timestampPeriodNs", p.limits.timestampPeriod).kvb("timestampComputeAndGraphics", p.limits.timestampComputeAndGraphics);
    j.kvu("maxComputeSharedMemorySize", p.limits.maxComputeSharedMemorySize);
    j.endObject();
    struct NamedFmt { const char *n; VkFormat f; };
    const NamedFmt fmts[] = {{"BC1_RGBA_UNORM", VK_FORMAT_BC1_RGBA_UNORM_BLOCK}, {"BC3_UNORM", VK_FORMAT_BC3_UNORM_BLOCK},
                             {"BC4_UNORM", VK_FORMAT_BC4_UNORM_BLOCK}, {"BC5_UNORM", VK_FORMAT_BC5_UNORM_BLOCK},
                             {"BC7_UNORM", VK_FORMAT_BC7_UNORM_BLOCK}, {"ETC2_RGBA8", VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK},
                             {"ASTC_4x4", VK_FORMAT_ASTC_4x4_UNORM_BLOCK}, {"R16G16B16A16_SFLOAT", VK_FORMAT_R16G16B16A16_SFLOAT},
                             {"D24_UNORM_S8", VK_FORMAT_D24_UNORM_S8_UINT}, {"D32_SFLOAT", VK_FORMAT_D32_SFLOAT}};
    j.key("formatSampled").beginObject();
    for (auto &nf : fmts) {
        VkFormatProperties fp{};
        f.fmtProps(pd, nf.f, &fp);
        j.kvb(nf.n, (fp.optimalTilingFeatures & (VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) != 0);
    }
    j.endObject();
    uint32_t nExt = 0;
    f.enumDevExt(pd, nullptr, &nExt, nullptr);
    std::vector<VkExtensionProperties> exts(nExt);
    f.enumDevExt(pd, nullptr, &nExt, exts.data());
    j.kvu("deviceExtensionCount", nExt);
    const char *keyExt[] = {"VK_KHR_swapchain", "VK_EXT_transform_feedback", "VK_EXT_robustness2",
                            "VK_EXT_custom_border_color", "VK_KHR_timeline_semaphore", "VK_EXT_extended_dynamic_state",
                            "VK_EXT_depth_clip_enable", "VK_EXT_vertex_attribute_divisor", "VK_KHR_maintenance4",
                            "VK_EXT_descriptor_indexing", "VK_KHR_dynamic_rendering", "VK_EXT_line_rasterization",
                            "VK_EXT_provoking_vertex", "VK_EXT_shader_stencil_export", "VK_KHR_pipeline_library",
                            "VK_EXT_graphics_pipeline_library", "VK_KHR_shader_float16_int8", "VK_EXT_memory_budget"};
    j.key("keyExtensions").beginObject();
    for (auto *k : keyExt) {
        bool has = false;
        for (auto &e : exts) has |= std::strcmp(e.extensionName, k) == 0;
        j.kvb(k, has);
    }
    j.endObject();
    VkPhysicalDeviceMemoryProperties mp{};
    f.memProps(pd, &mp);
    j.key("memoryHeapsMiB").beginArray();
    for (uint32_t i = 0; i < mp.memoryHeapCount; ++i) j.unum(mp.memoryHeaps[i].size >> 20);
    j.endArray();

    // ------------------------------------------------------------- workload
    uint32_t nQf = 0;
    f.qfProps(pd, &nQf, nullptr);
    std::vector<VkQueueFamilyProperties> qf(nQf);
    f.qfProps(pd, &nQf, qf.data());
    int fam = -1;
    for (uint32_t i = 0; i < nQf; ++i)
        if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { fam = int(i); break; }
    if (fam < 0) { f.destroyInstance(inst, nullptr); return fail("queue", "Tidak ada antrian grafis."); }
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = uint32_t(fam);
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    Dev d{};
    t0 = Clock::now();
    vr = f.createDevice(pd, &dci, nullptr, &d.d);
    if (vr != VK_SUCCESS) { f.destroyInstance(inst, nullptr); return fail("device", "vkCreateDevice = " + std::to_string(vr)); }
    j.kvd("deviceMs", msSince(t0));
#define LOAD_D(name, field) d.field = reinterpret_cast<decltype(d.field)>(f.gdpa(d.d, name))
    LOAD_D("vkDestroyDevice", destroyDevice); LOAD_D("vkGetDeviceQueue", getQueue);
    LOAD_D("vkCreateCommandPool", createPool); LOAD_D("vkDestroyCommandPool", destroyPool);
    LOAD_D("vkAllocateCommandBuffers", allocCb); LOAD_D("vkBeginCommandBuffer", beginCb);
    LOAD_D("vkEndCommandBuffer", endCb); LOAD_D("vkResetCommandBuffer", resetCb);
    LOAD_D("vkCmdFillBuffer", cmdFill); LOAD_D("vkCmdCopyBuffer", cmdCopy);
    LOAD_D("vkCmdPipelineBarrier", cmdBarrier); LOAD_D("vkCmdClearColorImage", cmdClear);
    LOAD_D("vkCmdCopyImageToBuffer", cmdImg2Buf); LOAD_D("vkCmdWriteTimestamp", cmdTs);
    LOAD_D("vkCmdResetQueryPool", cmdResetQ); LOAD_D("vkQueueSubmit", submit); LOAD_D("vkQueueWaitIdle", waitIdle);
    LOAD_D("vkCreateBuffer", createBuffer); LOAD_D("vkDestroyBuffer", destroyBuffer);
    LOAD_D("vkGetBufferMemoryRequirements", bufReq); LOAD_D("vkCreateImage", createImage);
    LOAD_D("vkDestroyImage", destroyImage); LOAD_D("vkGetImageMemoryRequirements", imgReq);
    LOAD_D("vkAllocateMemory", alloc); LOAD_D("vkFreeMemory", freeMem); LOAD_D("vkBindBufferMemory", bindBuf);
    LOAD_D("vkBindImageMemory", bindImg); LOAD_D("vkMapMemory", map); LOAD_D("vkUnmapMemory", unmap);
    LOAD_D("vkCreateQueryPool", createQP); LOAD_D("vkDestroyQueryPool", destroyQP); LOAD_D("vkGetQueryPoolResults", getQR);
#undef LOAD_D
    VkQueue q;
    d.getQueue(d.d, uint32_t(fam), 0, &q);
    VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pci.queueFamilyIndex = uint32_t(fam);
    VkCommandPool pool;
    d.createPool(d.d, &pci, nullptr, &pool);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    d.allocCb(d.d, &cai, &cb);

    const VkDeviceSize bytes = VkDeviceSize(std::max(1u, std::min(req.workloadMiB, 256u))) << 20;
    auto makeBuffer = [&](VkDeviceSize sz, VkBufferUsageFlags usage, VkMemoryPropertyFlags want, VkBuffer &b,
                          VkDeviceMemory &m) -> bool {
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bci.size = sz;
        bci.usage = usage;
        if (d.createBuffer(d.d, &bci, nullptr, &b) != VK_SUCCESS) return false;
        VkMemoryRequirements r;
        d.bufReq(d.d, b, &r);
        int mt = findMem(mp, r.memoryTypeBits, want);
        if (mt < 0) return false;
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        mai.allocationSize = r.size;
        mai.memoryTypeIndex = uint32_t(mt);
        if (d.alloc(d.d, &mai, nullptr, &m) != VK_SUCCESS) return false;
        return d.bindBuf(d.d, b, m, 0) == VK_SUCCESS;
    };
    VkBuffer gpuA{}, gpuB{}, host{};
    VkDeviceMemory memA{}, memB{}, memH{};
    const VkMemoryPropertyFlags hostFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    bool okBuf = makeBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, gpuA, memA) &&
                 makeBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, gpuB, memB) &&
                 makeBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, hostFlags, host, memH);
    bool workloadOk = false, clearOk = false;
    double gpuMsTotal = 0, cpuMsTotal = 0, gpuMsMin = 1e9, gpuMsMax = 0;
    std::vector<double> frameMs;
    if (okBuf) {
        VkQueryPoolCreateInfo qpci{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qpci.queryType = VK_QUERY_TYPE_TIMESTAMP;
        qpci.queryCount = 2;
        VkQueryPool qp;
        d.createQP(d.d, &qpci, nullptr, &qp);
        const uint32_t pattern = 0x4E53434Eu;  // "NSCN"
        unsigned iters = std::max(1u, std::min(req.iterations, 200u));
        for (unsigned it = 0; it < iters; ++it) {
            d.resetCb(cb, 0);
            VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            d.beginCb(cb, &bi);
            d.cmdResetQ(cb, qp, 0, 2);
            d.cmdTs(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qp, 0);
            d.cmdFill(cb, gpuA, 0, bytes, pattern + it);
            VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            mb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
            d.cmdBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, nullptr, 0, nullptr);
            VkBufferCopy cp{0, 0, bytes};
            d.cmdCopy(cb, gpuA, gpuB, 1, &cp);
            d.cmdBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, nullptr, 0, nullptr);
            d.cmdCopy(cb, gpuB, host, 1, &cp);
            d.cmdTs(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, qp, 1);
            d.endCb(cb);
            VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
            si.commandBufferCount = 1;
            si.pCommandBuffers = &cb;
            auto c0 = Clock::now();
            if (d.submit(q, 1, &si, VK_NULL_HANDLE) != VK_SUCCESS || d.waitIdle(q) != VK_SUCCESS) break;
            double cpu = msSince(c0);
            cpuMsTotal += cpu;
            frameMs.push_back(cpu);
            uint64_t ts[2] = {0, 0};
            if (d.getQR(d.d, qp, 0, 2, sizeof ts, ts, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS) {
                double g = double(ts[1] - ts[0]) * p.limits.timestampPeriod / 1e6;
                gpuMsTotal += g;
                gpuMsMin = std::min(gpuMsMin, g);
                gpuMsMax = std::max(gpuMsMax, g);
            }
            if (it == iters - 1) {
                void *ptr = nullptr;
                if (d.map(d.d, memH, 0, bytes, 0, &ptr) == VK_SUCCESS) {
                    const uint32_t *w = static_cast<const uint32_t *>(ptr);
                    bool good = true;
                    for (VkDeviceSize k = 0; k < bytes / 4; k += 4099) good &= w[k] == pattern + it;
                    good &= w[bytes / 4 - 1] == pattern + it;
                    workloadOk = good;
                    d.unmap(d.d, memH);
                }
            }
        }
        d.destroyQP(d.d, qp, nullptr);
        // Image clear + readback (exercises the image/layout path of the driver)
        VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ii.imageType = VK_IMAGE_TYPE_2D;
        ii.format = VK_FORMAT_R8G8B8A8_UNORM;
        ii.extent = {256, 256, 1};
        ii.mipLevels = 1;
        ii.arrayLayers = 1;
        ii.samples = VK_SAMPLE_COUNT_1_BIT;
        ii.tiling = VK_IMAGE_TILING_OPTIMAL;
        ii.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        VkImage img{};
        VkDeviceMemory imgMem{};
        if (d.createImage(d.d, &ii, nullptr, &img) == VK_SUCCESS) {
            VkMemoryRequirements r;
            d.imgReq(d.d, img, &r);
            int mt = findMem(mp, r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            mai.allocationSize = r.size;
            mai.memoryTypeIndex = uint32_t(mt < 0 ? 0 : mt);
            if (mt >= 0 && d.alloc(d.d, &mai, nullptr, &imgMem) == VK_SUCCESS && d.bindImg(d.d, img, imgMem, 0) == VK_SUCCESS) {
                d.resetCb(cb, 0);
                VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
                d.beginCb(cb, &bi);
                VkImageMemoryBarrier ib{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
                ib.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                ib.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                ib.srcQueueFamilyIndex = ib.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                ib.image = img;
                ib.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                ib.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                d.cmdBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &ib);
                VkClearColorValue cc{};
                cc.float32[0] = 0.25f; cc.float32[1] = 0.5f; cc.float32[2] = 0.75f; cc.float32[3] = 1.0f;
                d.cmdClear(cb, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cc, 1, &ib.subresourceRange);
                ib.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                ib.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                ib.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                ib.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
                d.cmdBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &ib);
                VkBufferImageCopy bic{};
                bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                bic.imageExtent = {256, 256, 1};
                d.cmdImg2Buf(cb, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, host, 1, &bic);
                d.endCb(cb);
                VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
                si.commandBufferCount = 1;
                si.pCommandBuffers = &cb;
                if (d.submit(q, 1, &si, VK_NULL_HANDLE) == VK_SUCCESS && d.waitIdle(q) == VK_SUCCESS) {
                    void *ptr = nullptr;
                    if (d.map(d.d, memH, 0, 256 * 256 * 4, 0, &ptr) == VK_SUCCESS) {
                        auto *px = static_cast<const uint8_t *>(ptr);
                        auto near = [](int a, int b) { return std::abs(a - b) <= 1; };
                        clearOk = true;
                        for (int k : {0, 255 * 256 + 255, 128 * 256 + 7}) {
                            const uint8_t *q4 = px + k * 4;
                            clearOk &= near(q4[0], 64) && near(q4[1], 128) && near(q4[2], 191) && q4[3] == 255;
                        }
                        d.unmap(d.d, memH);
                    }
                }
            }
            if (imgMem) d.freeMem(d.d, imgMem, nullptr);
            d.destroyImage(d.d, img, nullptr);
        }
    }
    const size_t n = frameMs.size();
    j.key("workload").beginObject();
    j.kvu("bytesPerIteration", uint64_t(bytes) * 3).kvu("iterations", n).kvb("bufferAllocOk", okBuf);
    j.kvb("dataVerified", workloadOk).kvb("imageClearVerified", clearOk);
    if (n) {
        std::vector<double> s = frameMs;
        std::sort(s.begin(), s.end());
        j.kvd("cpuMsAvg", cpuMsTotal / double(n)).kvd("cpuMsP50", s[n / 2]).kvd("cpuMsP95", s[std::min(n - 1, n * 95 / 100)]);
        j.kvd("gpuMsAvg", gpuMsTotal / double(n)).kvd("gpuMsMin", gpuMsMin).kvd("gpuMsMax", gpuMsMax);
        if (gpuMsTotal > 0) j.kvd("gpuCopyGBps", (double(bytes) * 3.0 * double(n)) / (gpuMsTotal / 1000.0) / 1e9);
    }
    j.endObject();
    if (host) { d.destroyBuffer(d.d, host, nullptr); d.freeMem(d.d, memH, nullptr); }
    if (gpuB) { d.destroyBuffer(d.d, gpuB, nullptr); d.freeMem(d.d, memB, nullptr); }
    if (gpuA) { d.destroyBuffer(d.d, gpuA, nullptr); d.freeMem(d.d, memA, nullptr); }
    d.destroyPool(d.d, pool, nullptr);
    d.destroyDevice(d.d, nullptr);
    f.destroyInstance(inst, nullptr);
    j.kvi("rssKiBBefore", rss0).kvi("rssKiB", rssKiB());
    j.kvb("ok", okBuf && workloadOk && clearOk);
    j.endObject();
    // The library handle is intentionally not closed: the probe process exits right after reporting.
    return j.out();
}

}  // namespace vkprobe
