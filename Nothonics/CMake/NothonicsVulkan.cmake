# Locates the Vulkan SDK pieces Nothonics uses at build time: headers, slangc and spirv-val.
# Nothing from the SDK is linked; the Vulkan loader is opened at runtime.

add_library(NothonicsVulkanHeaders INTERFACE)
if(NT_GPU_BACKEND STREQUAL "Vulkan")
    find_path(NT_VULKAN_INCLUDE_DIR vulkan/vulkan.h
        HINTS $ENV{VULKAN_SDK}/Include $ENV{VULKAN_SDK}/include
        REQUIRED)
    target_include_directories(NothonicsVulkanHeaders SYSTEM INTERFACE ${NT_VULKAN_INCLUDE_DIR})
endif()

find_program(NT_SLANGC slangc HINTS $ENV{VULKAN_SDK}/Bin $ENV{VULKAN_SDK}/bin)
find_program(NT_SPIRV_VAL spirv-val HINTS $ENV{VULKAN_SDK}/Bin $ENV{VULKAN_SDK}/bin)
