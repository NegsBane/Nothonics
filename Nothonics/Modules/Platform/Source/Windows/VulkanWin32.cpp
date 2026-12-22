#include "Win32Common.h"

#include <Nothonics/Platform/Vulkan.h>

#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>

namespace nt::platform {

const char* vulkanLoaderLibraryName() { return "vulkan-1.dll"; }

Span<const char* const> vulkanInstanceExtensions() {
    static const char* const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    return extensions;
}

bool createVulkanSurface(const Window* window, void* instance, void* getInstanceProcAddr, void* outSurface) {
    auto getProc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<uptr>(getInstanceProcAddr));
    auto vkInstance = static_cast<VkInstance>(instance);
    auto createSurface =
        reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(getProc(vkInstance, "vkCreateWin32SurfaceKHR"));
    if (!createSurface) {
        return false;
    }
    const NativeWindowHandles handles = windowNativeHandles(window);
    VkWin32SurfaceCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    info.hinstance = static_cast<HINSTANCE>(handles.instance);
    info.hwnd = static_cast<HWND>(handles.window);
    return createSurface(vkInstance, &info, nullptr, static_cast<VkSurfaceKHR*>(outSurface)) == VK_SUCCESS;
}

} // namespace nt::platform
