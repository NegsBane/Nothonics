#include "VulkanLoader.h"

#include <Nothonics/Core/Log.h>

namespace nt::rhi::vk {

#define NT_VK_DEFINE(name) PFN_##name name = nullptr;
PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
NT_VK_GLOBAL_FUNCTIONS(NT_VK_DEFINE)
NT_VK_INSTANCE_FUNCTIONS(NT_VK_DEFINE)
NT_VK_SURFACE_FUNCTIONS(NT_VK_DEFINE)
NT_VK_DEBUG_FUNCTIONS(NT_VK_DEFINE)
NT_VK_DEVICE_FUNCTIONS(NT_VK_DEFINE)
NT_VK_SWAPCHAIN_FUNCTIONS(NT_VK_DEFINE)
NT_VK_OPTIONAL_DEVICE_FUNCTIONS(NT_VK_DEFINE)
#undef NT_VK_DEFINE

namespace {

bool reportMissing(const char* name) {
    NT_LOG_ERROR("RHI", "Vulkan function %s is not available", name);
    return false;
}

} // namespace

bool loadGlobalFunctions(void* getInstanceProcAddr) {
    vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<uptr>(getInstanceProcAddr));
    if (!vkGetInstanceProcAddr) {
        return reportMissing("vkGetInstanceProcAddr");
    }
    bool ok = true;
#define NT_VK_LOAD(name)                                                                       \
    name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(VK_NULL_HANDLE, #name));         \
    ok = (name != nullptr || reportMissing(#name)) && ok;
    NT_VK_GLOBAL_FUNCTIONS(NT_VK_LOAD)
#undef NT_VK_LOAD
    return ok;
}

bool loadInstanceFunctions(VkInstance instance) {
    bool ok = true;
#define NT_VK_LOAD(name)                                                                \
    name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(instance, #name));        \
    ok = (name != nullptr || reportMissing(#name)) && ok;
    NT_VK_INSTANCE_FUNCTIONS(NT_VK_LOAD)
#undef NT_VK_LOAD
#define NT_VK_LOAD_OPTIONAL(name) name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(instance, #name));
    NT_VK_SURFACE_FUNCTIONS(NT_VK_LOAD_OPTIONAL)
    NT_VK_DEBUG_FUNCTIONS(NT_VK_LOAD_OPTIONAL)
#undef NT_VK_LOAD_OPTIONAL
    return ok;
}

bool loadDeviceFunctions(VkDevice device) {
    bool ok = true;
#define NT_VK_LOAD(name)                                                          \
    name = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(device, #name));      \
    ok = (name != nullptr || reportMissing(#name)) && ok;
    NT_VK_DEVICE_FUNCTIONS(NT_VK_LOAD)
#undef NT_VK_LOAD
#define NT_VK_LOAD_OPTIONAL(name) name = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(device, #name));
    NT_VK_SWAPCHAIN_FUNCTIONS(NT_VK_LOAD_OPTIONAL)
    NT_VK_OPTIONAL_DEVICE_FUNCTIONS(NT_VK_LOAD_OPTIONAL)
#undef NT_VK_LOAD_OPTIONAL
    return ok;
}

const char* resultString(VkResult result) {
    switch (result) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_NOT_READY: return "VK_NOT_READY";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_INCOMPLETE: return "VK_INCOMPLETE";
    case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
    case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
    case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
    case VK_ERROR_OUT_OF_POOL_MEMORY: return "VK_ERROR_OUT_OF_POOL_MEMORY";
    case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
    case VK_ERROR_INVALID_SHADER_NV: return "VK_ERROR_INVALID_SHADER_NV";
    case VK_PIPELINE_COMPILE_REQUIRED: return "VK_PIPELINE_COMPILE_REQUIRED";
    default: return "VK_ERROR_(other)";
    }
}

} // namespace nt::rhi::vk
