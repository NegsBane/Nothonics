cmake_minimum_required(VERSION 3.30)

project(Nothonics VERSION 0.1.0 LANGUAGES CXX)

if(WIN32)
    enable_language(RC) # icons and version numbers of programs
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # static CRT (clang-cl check build)

option(NT_BUILD_TESTS "Build engine unit tests" ON)
if(NT_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(Nothonics)
add_subdirectory(Sandbox)
if(NT_BUILD_TESTS)
    add_subdirectory(Nothonics/Templates)
endif()
