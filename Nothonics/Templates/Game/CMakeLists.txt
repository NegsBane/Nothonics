cmake_minimum_required(VERSION 3.30)

project(@NAME@ VERSION 0.1.0 LANGUAGES CXX)
if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# The folder with Nothonics' CMakeLists.txt. The presets set it.
set(NOTHONICS "" CACHE PATH "The Nothonics repository")
option(NT_BUILD_TESTS "Build the engine's tests" OFF)
enable_testing()
add_subdirectory(${NOTHONICS}/Nothonics Nothonics)

file(GLOB_RECURSE sources CONFIGURE_DEPENDS Source/*.cpp Source/*.h)
nt_add_game(@NAME@
    HOST ${CMAKE_CURRENT_SOURCE_DIR}/Source/Main.cpp # the rest can change while the game runs
    SOURCES ${sources}
    TITLE "@TITLE@"
    VERSION ${PROJECT_VERSION}
    COMPANY ""
    ICON Icon.png
    ASSETS Assets
    EDITOR)

# Starts the game unseen, and fails if it reports a problem.
nt_add_game_test(@NAME@ --frames=60 --hidden)
