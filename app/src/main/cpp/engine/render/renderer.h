// SPDX-License-Identifier: MIT
// Vulkan renderer of the native engine. One code path for Android (swapchain on ANativeWindow) and
// for host tests (offscreen target + readback). The scene is rendered into an internal target of
// (output size x renderScale) with depth, then blitted into a 16:10 letterboxed region of the output.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../asset/ntp3.h"
#include "vk_fn.h"

struct ANativeWindow;

namespace nsc {

struct RenderSettings {
    float renderScale = 1.0f;     // 0.5 .. 1.0 of the 16:10 viewport
    int fpsCap = 60;              // 30 or 60
    bool keepAspect16x10 = true;  // letterbox/pillarbox to 16:10
    int textureMipSkip = 0;       // drop this many top mip levels on upload (texture quality)
    bool forceCpuTextureDecode = false;
};

// bones/weights: GPU skinning. All weights 0 = rigid vertex (model matrix only).
struct Vertex { float pos[3]; float normal[3]; float uv[2]; uint8_t bones[4] = {0, 0, 0, 0}; float weights[4] = {0, 0, 0, 0}; };

struct GpuTexture { VkImage image = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE;
                    VkDescriptorSet set = VK_NULL_HANDLE; uint32_t width = 0, height = 0; bool nativeBc = false; };
struct GpuMesh { VkBuffer vb = VK_NULL_HANDLE, ib = VK_NULL_HANDLE; VkDeviceMemory vmem = VK_NULL_HANDLE, imem = VK_NULL_HANDLE;
                 uint32_t indexCount = 0; };

// boneBase: first matrix of this draw in the frame's bone palette (-1 = not skinned).
struct DrawItem { const GpuMesh *mesh; const GpuTexture *tex; float model[16]; float tint[4]; int32_t boneBase = -1; };
constexpr uint32_t kMaxBoneMatrices = 8192;  // per frame, 512 KiB

struct DeviceInfo {
    std::string name, driver;
    uint32_t vendorId = 0, deviceId = 0, apiVersion = 0, driverVersion = 0;
    bool bcSupported = false;
};

class Renderer {
public:
    ~Renderer();
    // gipa: vkGetInstanceProcAddr from the chosen driver. window may be null (offscreen).
    bool init(PFN_vkGetInstanceProcAddr gipa, ANativeWindow *window, uint32_t width, uint32_t height,
              const RenderSettings &s, const std::string &pipelineCachePath, std::string &err);
    void shutdown();
    const DeviceInfo &device() const { return info_; }
    const RenderSettings &settings() const { return set_; }
    bool applySettings(const RenderSettings &s, std::string &err);  // recreates the scene target
    bool resize(uint32_t width, uint32_t height, std::string &err);

    bool uploadTexture(const NutTexture &t, const uint8_t *fileData, GpuTexture &out, std::string &err);
    bool uploadRgba(const uint8_t *rgba, uint32_t w, uint32_t h, GpuTexture &out, std::string &err);
    bool uploadMesh(const std::vector<Vertex> &v, const std::vector<uint32_t> &idx, GpuMesh &out, std::string &err);
    void destroy(GpuTexture &t);
    void destroy(GpuMesh &m);

    // Renders one frame. view/proj are column-major. Returns false on device loss.
    // bonePalette: column-major mat4s (16 floats each) referenced by DrawItem::boneBase; at most kMaxBoneMatrices.
    bool drawFrame(const float viewProj[16], const std::vector<DrawItem> &items, const float clear[4],
                   const float lightDir[4], std::string &err, const std::vector<float> *bonePalette = nullptr);
    // Offscreen only: copies the last output image into rgba (width*height*4).
    bool readback(std::vector<uint8_t> &rgba, std::string &err);

    // Scene viewport (inside the output, after letterbox) and internal target size.
    void sceneRect(int32_t &x, int32_t &y, uint32_t &w, uint32_t &h) const;
    uint32_t internalWidth() const { return sceneW_; }
    uint32_t internalHeight() const { return sceneH_; }
    uint64_t framesRendered() const { return frames_; }
    bool savePipelineCache();

private:
    bool createDevice(ANativeWindow *window, std::string &err);
    bool createOutput(std::string &err);
    void destroyOutput();
    bool createSceneTarget(std::string &err);
    void destroySceneTarget();
    bool createPipeline(std::string &err);
    uint32_t memType(uint32_t bits, VkMemoryPropertyFlags f) const;
    bool makeImage(uint32_t w, uint32_t h, uint32_t mips, VkFormat f, VkImageUsageFlags u, VkImageAspectFlags a,
                   VkImage &img, VkDeviceMemory &mem, VkImageView *view, std::string &err);
    bool makeBuffer(VkDeviceSize n, VkBufferUsageFlags u, VkMemoryPropertyFlags f, VkBuffer &b, VkDeviceMemory &m, std::string &err);
    bool oneShot(const std::function<void(VkCommandBuffer)> &rec, std::string &err);
    void pace();

    VkFn vk_;
    DeviceInfo info_;
    RenderSettings set_;
    std::string cachePath_;
    VkInstance inst_ = VK_NULL_HANDLE;
    VkPhysicalDevice phys_ = VK_NULL_HANDLE;
    VkDevice dev_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    uint32_t qfam_ = 0;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkSwapchainKHR swap_ = VK_NULL_HANDLE;
    std::vector<VkImage> outImages_;
    VkImage offImage_ = VK_NULL_HANDLE; VkDeviceMemory offMem_ = VK_NULL_HANDLE;
    VkFormat outFormat_ = VK_FORMAT_R8G8B8A8_UNORM;
    uint32_t outW_ = 0, outH_ = 0, sceneW_ = 0, sceneH_ = 0;
    VkImage colorImg_ = VK_NULL_HANDLE, depthImg_ = VK_NULL_HANDLE;
    VkDeviceMemory colorMem_ = VK_NULL_HANDLE, depthMem_ = VK_NULL_HANDLE;
    VkImageView colorView_ = VK_NULL_HANDLE, depthView_ = VK_NULL_HANDLE;
    VkFramebuffer fb_ = VK_NULL_HANDLE;
    VkRenderPass pass_ = VK_NULL_HANDLE;
    VkPipelineCache pcache_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipe_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout dsl_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout boneDsl_ = VK_NULL_HANDLE;
    VkDescriptorSet boneSet_ = VK_NULL_HANDLE;
    VkBuffer boneBuf_ = VK_NULL_HANDLE;
    VkDeviceMemory boneMem_ = VK_NULL_HANDLE;
    float *boneMapped_ = nullptr;
    VkDescriptorPool dpool_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;
    VkCommandPool pool_ = VK_NULL_HANDLE;
    VkCommandBuffer cmd_ = VK_NULL_HANDLE;
    VkFence fence_ = VK_NULL_HANDLE;
    VkSemaphore acquireSem_ = VK_NULL_HANDLE, renderSem_ = VK_NULL_HANDLE;
    VkFormat depthFormat_ = VK_FORMAT_D32_SFLOAT;
    uint64_t frames_ = 0;
    int64_t lastFrameNs_ = 0;
};

// Column-major 4x4 helpers.
void mat4Identity(float m[16]);
void mat4Mul(const float a[16], const float b[16], float out[16]);
void mat4Perspective(float fovyRad, float aspect, float zn, float zf, float out[16]);  // Vulkan clip space
void mat4LookAt(const float eye[3], const float at[3], const float up[3], float out[16]);

}  // namespace nsc
