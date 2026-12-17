// SPDX-License-Identifier: MIT
// Vulkan function table loaded from an arbitrary vkGetInstanceProcAddr (system loader, or a custom
// driver such as Turnip opened through libadrenotools).
#pragma once
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#define NSC_VK_GLOBAL(X) X(vkCreateInstance) X(vkEnumerateInstanceExtensionProperties)
#define NSC_VK_INSTANCE(X)                                                                                  \
    X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties)                      \
    X(vkGetPhysicalDeviceFeatures) X(vkGetPhysicalDeviceQueueFamilyProperties)                               \
    X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceFormatProperties) X(vkCreateDevice)          \
    X(vkGetDeviceProcAddr) X(vkEnumerateDeviceExtensionProperties) X(vkDestroySurfaceKHR)                    \
    X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)                     \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR) X(vkGetPhysicalDeviceSurfacePresentModesKHR)
#define NSC_VK_DEVICE(X)                                                                                    \
    X(vkDestroyDevice) X(vkGetDeviceQueue) X(vkDeviceWaitIdle) X(vkQueueSubmit) X(vkQueueWaitIdle)           \
    X(vkCreateCommandPool) X(vkDestroyCommandPool) X(vkAllocateCommandBuffers) X(vkFreeCommandBuffers)       \
    X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkResetCommandBuffer) X(vkCreateFence) X(vkDestroyFence) \
    X(vkWaitForFences) X(vkResetFences) X(vkCreateSemaphore) X(vkDestroySemaphore) X(vkCreateImage)          \
    X(vkDestroyImage) X(vkCreateImageView) X(vkDestroyImageView) X(vkGetImageMemoryRequirements)             \
    X(vkBindImageMemory) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements)               \
    X(vkBindBufferMemory) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkUnmapMemory)                \
    X(vkCreateRenderPass) X(vkDestroyRenderPass) X(vkCreateFramebuffer) X(vkDestroyFramebuffer)              \
    X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreatePipelineLayout) X(vkDestroyPipelineLayout)    \
    X(vkCreateGraphicsPipelines) X(vkDestroyPipeline) X(vkCreatePipelineCache) X(vkDestroyPipelineCache)     \
    X(vkGetPipelineCacheData) X(vkCreateDescriptorSetLayout) X(vkDestroyDescriptorSetLayout)                 \
    X(vkCreateDescriptorPool) X(vkDestroyDescriptorPool) X(vkAllocateDescriptorSets) X(vkFreeDescriptorSets)                         \
    X(vkUpdateDescriptorSets) X(vkCreateSampler) X(vkDestroySampler) X(vkCmdBeginRenderPass)                 \
    X(vkCmdEndRenderPass) X(vkCmdBindPipeline) X(vkCmdBindVertexBuffers) X(vkCmdBindIndexBuffer)             \
    X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDrawIndexed) X(vkCmdDraw) X(vkCmdSetViewport)                 \
    X(vkCmdSetScissor) X(vkCmdPipelineBarrier) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer)           \
    X(vkCmdBlitImage) X(vkCmdClearColorImage) X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR)               \
    X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)

namespace nsc {
struct VkFn {
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
#define NSC_DECL(n) PFN_##n n = nullptr;
    NSC_VK_GLOBAL(NSC_DECL) NSC_VK_INSTANCE(NSC_DECL) NSC_VK_DEVICE(NSC_DECL)
#undef NSC_DECL
    bool loadGlobal(PFN_vkGetInstanceProcAddr gipa);
    void loadInstance(VkInstance i);
    void loadDevice(VkDevice d);
};
}  // namespace nsc
