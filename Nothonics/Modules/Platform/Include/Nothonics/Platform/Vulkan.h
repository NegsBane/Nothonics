#pragma once

#include <Nothonics/Core/Span.h>
#include <Nothonics/Platform/Window.h>


// Vulkan integration points. Vulkan types are passed opaquely so that this header
// does not depend on the Vulkan headers.
namespace nt::platform {

// File name of the Vulkan loader library for this platform.
const char* vulkanLoaderLibraryName();

// Instance extensions required to present to this platform's windows.
Span<const char* const> vulkanInstanceExtensions();

// instance: VkInstance; getInstanceProcAddr: PFN_vkGetInstanceProcAddr; outSurface: VkSurfaceKHR*.
bool createVulkanSurface(const Window* window, void* instance, void* getInstanceProcAddr, void* outSurface);

} // namespace nt::platform
