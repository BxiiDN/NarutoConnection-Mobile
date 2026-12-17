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
#include "scene_types.h"
#include "vk_fn.h"

struct ANativeWindow;

namespace nsc {

struct RenderSettings {
    float renderScale = 1.0f;     // 0.5 .. 1.0 of the 16:10 viewport
    int fpsCap = 60;              // 30 or 60
    bool keepAspect16x10 = true;  // letterbox/pillarbox to 16:10
    int textureMipSkip = 0;       // drop this many top mip levels on upload (texture quality)
    bool forceCpuTextureDecode = false;
    // Lighting / post-processing (used by drawScene; drawFrame keeps the legacy unprocessed path).
    int shadowMapSize = 2048;     // directional shadow map edge; 0 = no shadows
    int shadowPcf = 1;            // PCF radius: 0 = 1 tap, 1 = 3x3, 2 = 5x5
    bool bloom = true;
    float bloomThreshold = 1.0f, bloomIntensity = 0.6f;
    int bloomDownsample = 2;      // bloom resolution = scene / this (2 or 4)
    bool tonemap = true;          // ACES filmic
    float exposure = 1.0f;
    bool fxaa = true;
    float vignette = 0.2f;
    int anisotropy = 1;           // 1, 2, 4, 8, 16; applied to textures uploaded after the setting (clamped to the device)
    float sharpen = 0.0f;         // 0 = off .. 1; contrast-adaptive pass at the internal resolution
};

// Preset tuned for the target device (Adreno 650, 2880x1800): quality 0 = hemat (battery/thermal),
// 1 = seimbang, 2 = tinggi. Values are applied by the runtime and the launcher's graphics screen.
RenderSettings renderPreset(int quality);

// bones/weights: GPU skinning. All weights 0 = rigid vertex (model matrix only).
struct Vertex { float pos[3]; float normal[3]; float uv[2]; uint8_t bones[4] = {0, 0, 0, 0}; float weights[4] = {0, 0, 0, 0}; };

struct GpuTexture { VkImage image = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE;
                    VkDescriptorSet set = VK_NULL_HANDLE; uint32_t width = 0, height = 0; bool nativeBc = false; };
struct GpuMesh { VkBuffer vb = VK_NULL_HANDLE, ib = VK_NULL_HANDLE; VkDeviceMemory vmem = VK_NULL_HANDLE, imem = VK_NULL_HANDLE;
                 uint32_t indexCount = 0; };

enum class BlendMode : uint8_t { Opaque, AlphaTest, Blend, Additive };
// Blinn-Phong material. emissive adds colour * emissive (unaffected by light; drives bloom when > 1 after exposure).
struct Material {
    float shininess = 32.0f, specular = 0.25f, emissive = 0.0f;
    BlendMode blend = BlendMode::AlphaTest;
    bool unlit = false, castShadow = true, receiveShadow = true;
};

// boneBase: first matrix of this draw in the frame's bone palette (-1 = not skinned).
// material: null = default Material (alpha-tested, lit).
struct DrawItem { const GpuMesh *mesh; const GpuTexture *tex; float model[16]; float tint[4]; int32_t boneBase = -1;
                  const Material *material = nullptr; };

struct PointLight { float pos[3]; float radius; float color[3]; };   // color already multiplied by intensity
constexpr int kMaxPointLights = 4;

// Everything drawScene needs besides the draw list. Matrices column-major, Vulkan clip space.
struct SceneFrame {
    float view[16], proj[16];
    float camPos[3] = {0, 0, 0};
    float time = 0;
    float clear[4] = {0, 0, 0, 1};
    bool lit = true;
    float sunDir[3] = {-0.4f, -1.0f, -0.3f};          // direction the light travels
    float sunColor[3] = {1.0f, 0.96f, 0.9f};
    float skyAmbient[3] = {0.32f, 0.36f, 0.42f}, groundAmbient[3] = {0.14f, 0.12f, 0.10f};
    float fogColor[3] = {0.6f, 0.66f, 0.72f};
    float fogDensity = 0;                              // exp2 fog; 0 = off
    PointLight points[kMaxPointLights] = {};
    int pointCount = 0;
    float shadowCenter[3] = {0, 0, 0};
    float shadowRadius = 0;                            // sphere the shadow map covers; 0 = no shadows this frame
    const std::vector<float> *bonePalette = nullptr;
    const std::vector<ParticleVertex> *particles = nullptr;   // 4 vertices per quad
    bool particlesAdditive = true;
    bool postFx = true;                                // false: scene copied unprocessed (legacy path)
    int legacyLight = -1;                              // internal: drawFrame's lightDir.w handling
};
constexpr uint32_t kMaxBoneMatrices = 8192;  // per frame, 512 KiB

struct DeviceInfo {
    std::string name, driver;
    uint32_t vendorId = 0, deviceId = 0, apiVersion = 0, driverVersion = 0;
    bool bcSupported = false;
    int maxAnisotropy = 1;        // 1 = not supported by the driver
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

    // Full frame: shadow pass, lit opaque pass, sorted transparent pass, particles, bloom, tonemap, FXAA.
    bool drawScene(const SceneFrame &f, const std::vector<DrawItem> &items, std::string &err);
    // Legacy frame (no post-processing, half-Lambert light). view/proj are column-major. Returns false on device loss.
    // bonePalette: column-major mat4s (16 floats each) referenced by DrawItem::boneBase; at most kMaxBoneMatrices.
    bool drawFrame(const float viewProj[16], const std::vector<DrawItem> &items, const float clear[4],
                   const float lightDir[4], std::string &err, const std::vector<float> *bonePalette = nullptr);
    // Offscreen only: copies the last output image into rgba (width*height*4).
    bool readback(std::vector<uint8_t> &rgba, std::string &err);

    // Scene viewport (inside the output, after letterbox) and internal target size.
    void sceneRect(int32_t &x, int32_t &y, uint32_t &w, uint32_t &h) const;
    uint32_t internalWidth() const { return sceneW_; }
    uint32_t surfaceTransform() const { return surfaceTransform_; }
    uint32_t internalHeight() const { return sceneH_; }
    uint64_t framesRendered() const { return frames_; }
    const GpuTexture &whiteTexture() const { return white_; }
    const GpuTexture &particleTexture() const { return particleTex_; }
    uint32_t pushConstantLimit() const { return pushLimit_; }
    bool savePipelineCache();

private:
    bool createDevice(ANativeWindow *window, std::string &err);
    bool createOutput(std::string &err);
    void destroyOutput();
    bool createSceneTarget(std::string &err);
    void destroySceneTarget();
    bool createPipeline(std::string &err);
    bool createPostTargets(std::string &err);
    VkPipeline makePipeline(VkShaderModule vs, VkShaderModule fs, VkRenderPass pass, VkPipelineLayout layout, int kind,
                            std::string &err);
    VkDescriptorSet postSet(VkImageView a, VkImageView b, std::string &err);
    void fullscreen(VkCommandBuffer c, VkRenderPass pass, VkFramebuffer fb, uint32_t w, uint32_t h, VkPipeline p,
                    VkDescriptorSet set, const float params[8]);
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
    uint32_t surfaceTransform_ = 1;   // VkSurfaceTransformFlagBitsKHR reported by the surface (diagnostics)
    uint32_t outW_ = 0, outH_ = 0, sceneW_ = 0, sceneH_ = 0;
    VkImage colorImg_ = VK_NULL_HANDLE, depthImg_ = VK_NULL_HANDLE;
    VkDeviceMemory colorMem_ = VK_NULL_HANDLE, depthMem_ = VK_NULL_HANDLE;
    VkImageView colorView_ = VK_NULL_HANDLE, depthView_ = VK_NULL_HANDLE;
    VkFramebuffer fb_ = VK_NULL_HANDLE;
    VkRenderPass pass_ = VK_NULL_HANDLE;
    VkPipelineCache pcache_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipe_ = VK_NULL_HANDLE;                  // opaque / alpha-tested
    VkPipeline pipeBlend_ = VK_NULL_HANDLE, pipeAdd_ = VK_NULL_HANDLE, pipeShadow_ = VK_NULL_HANDLE;
    VkPipeline pipePartAdd_ = VK_NULL_HANDLE, pipePartBlend_ = VK_NULL_HANDLE;
    VkPipeline pipeBright_ = VK_NULL_HANDLE, pipeBlur_ = VK_NULL_HANDLE, pipeComposite_ = VK_NULL_HANDLE, pipeFxaa_ = VK_NULL_HANDLE, pipeSharpen_ = VK_NULL_HANDLE;
    VkRenderPass shadowPass_ = VK_NULL_HANDLE, hdrPass_ = VK_NULL_HANDLE, ldrReadPass_ = VK_NULL_HANDLE, ldrSrcPass_ = VK_NULL_HANDLE;
    VkPipelineLayout postLayout_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout frameDsl_ = VK_NULL_HANDLE, postDsl_ = VK_NULL_HANDLE;
    VkDescriptorSet frameSet_ = VK_NULL_HANDLE;
    VkBuffer uboBuf_ = VK_NULL_HANDLE; VkDeviceMemory uboMem_ = VK_NULL_HANDLE; void *uboMapped_ = nullptr;
    VkBuffer partVb_ = VK_NULL_HANDLE, partIb_ = VK_NULL_HANDLE; VkDeviceMemory partVmem_ = VK_NULL_HANDLE, partImem_ = VK_NULL_HANDLE;
    void *partMapped_ = nullptr;
    VkSampler clampSampler_ = VK_NULL_HANDLE, shadowSampler_ = VK_NULL_HANDLE;
    // Shadow map and post targets (recreated with the scene target).
    VkImage shadowImg_ = VK_NULL_HANDLE; VkDeviceMemory shadowMem_ = VK_NULL_HANDLE; VkImageView shadowView_ = VK_NULL_HANDLE;
    VkFramebuffer shadowFb_ = VK_NULL_HANDLE; uint32_t shadowSize_ = 0;
    VkImage bloomImg_[2] = {}; VkDeviceMemory bloomMem_[2] = {}; VkImageView bloomView_[2] = {}; VkFramebuffer bloomFb_[2] = {};
    uint32_t bloomW_ = 0, bloomH_ = 0;
    // 0 final, 1 FXAA input, 2 sharpen input (1 and 2 exist only while their pass is on)
    VkImage ldrImg_[3] = {}; VkDeviceMemory ldrMem_[3] = {}; VkImageView ldrView_[3] = {}; VkFramebuffer ldrFb_[3] = {};
    VkDescriptorSet setBright_ = VK_NULL_HANDLE, setBlurH_ = VK_NULL_HANDLE, setBlurV_ = VK_NULL_HANDLE,
                    setComposite_ = VK_NULL_HANDLE, setFxaa_ = VK_NULL_HANDLE, setSharpen_ = VK_NULL_HANDLE;
    GpuTexture white_, particleTex_;
    uint32_t pushLimit_ = 128;
    VkDescriptorSetLayout dsl_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout boneDsl_ = VK_NULL_HANDLE;
    VkDescriptorSet boneSet_ = VK_NULL_HANDLE;
    VkBuffer boneBuf_ = VK_NULL_HANDLE;
    VkDeviceMemory boneMem_ = VK_NULL_HANDLE;
    float *boneMapped_ = nullptr;
    VkDescriptorPool dpool_ = VK_NULL_HANDLE;
    VkSampler sampler_[5] = {};                         // index = log2(anisotropy); unsupported levels repeat the last one
    VkSampler textureSampler() const;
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
