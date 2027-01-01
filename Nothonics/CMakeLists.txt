set(NT_ENGINE_DIR ${CMAKE_CURRENT_SOURCE_DIR} CACHE INTERNAL "Nothonics engine root")

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/CMake)

include(NothonicsPlatform)
include(NothonicsCompiler)
include(NothonicsVulkan)
include(NothonicsModule)
include(NothonicsShaders)
include(NothonicsWeb)
include(NothonicsPgo)
include(NothonicsGame)

# Modules are added in dependency order; a module without a CMakeLists.txt is not started yet.
set(NT_MODULES
    Core Math Platform Jobs ECS Input Geometry Asset RHI Render Terrain Physics
    Animation Audio UI Navigation AI Script Cook Network Gameplay Customization Creator Runtime Characters Test)

foreach(module IN LISTS NT_MODULES)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Modules/${module}/CMakeLists.txt)
        add_subdirectory(Modules/${module})
    endif()
endforeach()

add_subdirectory(Packs)

# Tools run on the desktop, for every target.
if(NOT NT_PLATFORM STREQUAL "Web")
    add_subdirectory(Editor)
    add_subdirectory(Tools/Cook)
    add_subdirectory(Tools/Perf)
    add_subdirectory(Tools/Docs)
    add_subdirectory(Tools/Setup)
    add_subdirectory(Tools/Reflect)
    add_subdirectory(Tools/Serve)
    add_subdirectory(Tools/Texture)
    add_subdirectory(Tools/Model)
endif()
