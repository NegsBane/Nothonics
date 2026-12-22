# Detects the target platform, architecture and GPU backend.

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(NT_PLATFORM Windows)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "wasm")
    set(NT_PLATFORM Web)
else()
    message(FATAL_ERROR "Nothonics: unsupported target system '${CMAKE_SYSTEM_NAME}'")
endif()

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _nt_processor)
if(_nt_processor MATCHES "^(amd64|x86_64|x64)$")
    set(NT_ARCH x64)
elseif(_nt_processor MATCHES "^wasm")
    set(NT_ARCH ${_nt_processor})
else()
    message(FATAL_ERROR "Nothonics: unsupported target processor '${CMAKE_SYSTEM_PROCESSOR}'")
endif()

if(NT_PLATFORM STREQUAL "Web")
    set(NT_GPU_BACKEND WebGPU)
else()
    set(NT_GPU_BACKEND Vulkan)
endif()

# The Web: a build with threads (Web Workers on shared memory) needs a cross-origin isolated page;
# the default build runs anywhere, on one thread.
option(NT_WEB_THREADS "Build WebAssembly with threads (shared memory and atomics)" OFF)
if(NOT NT_PLATFORM STREQUAL "Web")
    set(NT_WEB_THREADS OFF)
endif()
# Shared memory needs fixed limits; the loader creates it with these (64 KiB pages).
set(NT_WASM_SHARED_MEMORY_INITIAL_PAGES 512)   # 32 MiB
set(NT_WASM_SHARED_MEMORY_MAXIMUM_PAGES 32768) # 2 GiB

set(NT_ALL_PLATFORMS Windows Web)
set(NT_ALL_GPU_BACKENDS Vulkan WebGPU)

# Visible to the whole build (the Sandbox is outside this directory).
set(NT_PLATFORM ${NT_PLATFORM} CACHE INTERNAL "Target platform")
set(NT_GPU_BACKEND ${NT_GPU_BACKEND} CACHE INTERNAL "GPU backend")
set(NT_ARCH ${NT_ARCH} CACHE INTERNAL "Target architecture")
set(NT_WEB_THREADS ${NT_WEB_THREADS} CACHE INTERNAL "Threaded Web build")
set(NT_WASM_SHARED_MEMORY_INITIAL_PAGES ${NT_WASM_SHARED_MEMORY_INITIAL_PAGES} CACHE INTERNAL "")
set(NT_WASM_SHARED_MEMORY_MAXIMUM_PAGES ${NT_WASM_SHARED_MEMORY_MAXIMUM_PAGES} CACHE INTERNAL "")

message(STATUS "Nothonics: platform=${NT_PLATFORM} arch=${NT_ARCH} gpu=${NT_GPU_BACKEND} config=${CMAKE_BUILD_TYPE}")
