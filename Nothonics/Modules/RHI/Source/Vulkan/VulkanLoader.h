#pragma once

// Runtime-loaded Vulkan entry points. Nothing links against the Vulkan loader; it is opened
// with the platform's dynamic library API and every function is fetched by name.

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#define NT_VK_GLOBAL_FUNCTIONS(X)              \
    X(vkCreateInstance)                        \
    X(vkEnumerateInstanceExtensionProperties)  \
    X(vkEnumerateInstanceLayerProperties)      \
    X(vkEnumerateInstanceVersion)

#define NT_VK_INSTANCE_FUNCTIONS(X)                  \
    X(vkDestroyInstance)                             \
    X(vkEnumeratePhysicalDevices)                    \
    X(vkGetPhysicalDeviceProperties)                 \
    X(vkGetPhysicalDeviceProperties2)                \
    X(vkGetPhysicalDeviceFeatures2)                  \
    X(vkGetPhysicalDeviceFormatProperties)           \
    X(vkGetPhysicalDeviceQueueFamilyProperties)      \
    X(vkGetPhysicalDeviceMemoryProperties)           \
    X(vkGetPhysicalDeviceMemoryProperties2)          \
    X(vkEnumerateDeviceExtensionProperties)          \
    X(vkCreateDevice)                                \
    X(vkGetDeviceProcAddr)

// Optional: present only with the surface extensions (devices with a window).
#define NT_VK_SURFACE_FUNCTIONS(X)                   \
    X(vkDestroySurfaceKHR)                           \
    X(vkGetPhysicalDeviceSurfaceSupportKHR)          \
    X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)     \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR)          \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR)

// Optional: present only when VK_EXT_debug_utils is enabled.
#define NT_VK_DEBUG_FUNCTIONS(X)            \
    X(vkCreateDebugUtilsMessengerEXT)       \
    X(vkDestroyDebugUtilsMessengerEXT)      \
    X(vkSetDebugUtilsObjectNameEXT)         \
    X(vkCmdBeginDebugUtilsLabelEXT)         \
    X(vkCmdEndDebugUtilsLabelEXT)           \
    X(vkCmdInsertDebugUtilsLabelEXT)

// Vulkan 1.3 core.
#define NT_VK_DEVICE_FUNCTIONS(X)               \
    X(vkDestroyDevice)                          \
    X(vkGetDeviceQueue)                         \
    X(vkDeviceWaitIdle)                         \
    X(vkQueueSubmit2)                           \
    X(vkQueueWaitIdle)                          \
    X(vkCreateImageView)                        \
    X(vkDestroyImageView)                       \
    X(vkCreateImage)                            \
    X(vkDestroyImage)                           \
    X(vkGetImageMemoryRequirements2)            \
    X(vkBindImageMemory)                        \
    X(vkCreateSampler)                          \
    X(vkDestroySampler)                         \
    X(vkCreateCommandPool)                      \
    X(vkDestroyCommandPool)                     \
    X(vkResetCommandPool)                       \
    X(vkAllocateCommandBuffers)                 \
    X(vkBeginCommandBuffer)                     \
    X(vkEndCommandBuffer)                       \
    X(vkCreateFence)                            \
    X(vkDestroyFence)                           \
    X(vkCreateSemaphore)                        \
    X(vkDestroySemaphore)                       \
    X(vkWaitSemaphores)                         \
    X(vkGetSemaphoreCounterValue)               \
    X(vkCreateBuffer)                           \
    X(vkDestroyBuffer)                          \
    X(vkGetBufferMemoryRequirements2)           \
    X(vkGetBufferDeviceAddress)                 \
    X(vkAllocateMemory)                         \
    X(vkFreeMemory)                             \
    X(vkBindBufferMemory)                       \
    X(vkMapMemory)                              \
    X(vkFlushMappedMemoryRanges)                \
    X(vkInvalidateMappedMemoryRanges)           \
    X(vkCreateShaderModule)                     \
    X(vkDestroyShaderModule)                    \
    X(vkCreateDescriptorSetLayout)              \
    X(vkDestroyDescriptorSetLayout)             \
    X(vkCreateDescriptorPool)                   \
    X(vkDestroyDescriptorPool)                  \
    X(vkAllocateDescriptorSets)                 \
    X(vkFreeDescriptorSets)                     \
    X(vkUpdateDescriptorSets)                   \
    X(vkCreatePipelineLayout)                   \
    X(vkDestroyPipelineLayout)                  \
    X(vkCreatePipelineCache)                    \
    X(vkDestroyPipelineCache)                   \
    X(vkGetPipelineCacheData)                   \
    X(vkCreateGraphicsPipelines)                \
    X(vkCreateComputePipelines)                 \
    X(vkDestroyPipeline)                        \
    X(vkCreateQueryPool)                        \
    X(vkDestroyQueryPool)                       \
    X(vkGetQueryPoolResults)                    \
    X(vkCmdPipelineBarrier2)                    \
    X(vkCmdBeginRendering)                      \
    X(vkCmdEndRendering)                        \
    X(vkCmdSetViewport)                         \
    X(vkCmdSetScissor)                          \
    X(vkCmdBindPipeline)                        \
    X(vkCmdBindDescriptorSets)                  \
    X(vkCmdBindVertexBuffers)                   \
    X(vkCmdBindIndexBuffer)                     \
    X(vkCmdPushConstants)                       \
    X(vkCmdDraw)                                \
    X(vkCmdDrawIndexed)                         \
    X(vkCmdDrawIndirect)                        \
    X(vkCmdDrawIndexedIndirect)                 \
    X(vkCmdDrawIndexedIndirectCount)            \
    X(vkCmdDispatch)                            \
    X(vkCmdDispatchIndirect)                    \
    X(vkCmdCopyBuffer)                          \
    X(vkCmdCopyBufferToImage)                   \
    X(vkCmdCopyImageToBuffer)                   \
    X(vkCmdCopyImage)                           \
    X(vkCmdBlitImage)                           \
    X(vkCmdFillBuffer)                          \
    X(vkCmdResetQueryPool)                      \
    X(vkCmdWriteTimestamp2)                     \
    X(vkCmdBeginQuery)                          \
    X(vkCmdEndQuery)

// Optional device functions, loaded when their extension is enabled.
#define NT_VK_SWAPCHAIN_FUNCTIONS(X) \
    X(vkCreateSwapchainKHR)          \
    X(vkDestroySwapchainKHR)         \
    X(vkGetSwapchainImagesKHR)       \
    X(vkAcquireNextImageKHR)         \
    X(vkQueuePresentKHR)

#define NT_VK_OPTIONAL_DEVICE_FUNCTIONS(X)            \
    X(vkCmdDrawMeshTasksEXT)                          \
    X(vkCmdDrawMeshTasksIndirectEXT)                  \
    X(vkCreateAccelerationStructureKHR)               \
    X(vkDestroyAccelerationStructureKHR)              \
    X(vkGetAccelerationStructureBuildSizesKHR)        \
    X(vkGetAccelerationStructureDeviceAddressKHR)     \
    X(vkCmdBuildAccelerationStructuresKHR)            \
    X(vkCreateRayTracingPipelinesKHR)                 \
    X(vkGetRayTracingShaderGroupHandlesKHR)           \
    X(vkCmdTraceRaysKHR)                              \
    X(vkGetDeviceFaultInfoEXT)                        \
    X(vkCmdSetCheckpointNV)                           \
    X(vkGetQueueCheckpointData2NV)                    \
    X(vkSetHdrMetadataEXT)

namespace nt::rhi::vk {

#define NT_VK_DECLARE(name) extern PFN_##name name;
extern PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
NT_VK_GLOBAL_FUNCTIONS(NT_VK_DECLARE)
NT_VK_INSTANCE_FUNCTIONS(NT_VK_DECLARE)
NT_VK_SURFACE_FUNCTIONS(NT_VK_DECLARE)
NT_VK_DEBUG_FUNCTIONS(NT_VK_DECLARE)
NT_VK_DEVICE_FUNCTIONS(NT_VK_DECLARE)
NT_VK_SWAPCHAIN_FUNCTIONS(NT_VK_DECLARE)
NT_VK_OPTIONAL_DEVICE_FUNCTIONS(NT_VK_DECLARE)
#undef NT_VK_DECLARE

// Each returns false if a required function is missing.
bool loadGlobalFunctions(void* getInstanceProcAddr);
bool loadInstanceFunctions(VkInstance instance);
bool loadDeviceFunctions(VkDevice device);

const char* resultString(VkResult result);

} // namespace nt::rhi::vk
