# Sandbox: sample application that exercises the Nothonics engine.
#   Source/Game  gameplay code (a static library for now; becomes a hot-reloadable module later)
#   Source/Host  the executable

file(GLOB_RECURSE sandbox_game_sources CONFIGURE_DEPENDS Source/Game/*.cpp Source/Game/*.h)
add_library(SandboxGame STATIC ${sandbox_game_sources})
target_include_directories(SandboxGame PUBLIC Source)
target_link_libraries(SandboxGame
    PUBLIC Nothonics::Platform Nothonics::Jobs Nothonics::Input Nothonics::RHI Nothonics::Render Nothonics::Physics Nothonics::Gameplay
        Nothonics::Audio Nothonics::UI Nothonics::Runtime
    PRIVATE Nothonics::CompilerOptions)

add_executable(Sandbox Source/Host/Main.cpp)
target_link_libraries(Sandbox PRIVATE SandboxGame Nothonics::CompilerOptions)
# The files of the Island demo: packed next to the program, but read as they are while they are made.
nt_cook_assets(Sandbox Assets)
if(NT_PLATFORM STREQUAL "Windows")
    target_compile_definitions(SandboxGame PRIVATE "$<$<NOT:$<CONFIG:Shipping>>:NT_SANDBOX_ASSETS=\"${CMAKE_CURRENT_SOURCE_DIR}/Assets\">")
endif()
nt_windows_resources(Sandbox TITLE "Nothonics Sandbox" VERSION ${PROJECT_VERSION})

# PGO training: run the gravity demo unattended through several drops.
nt_add_pgo_training(Sandbox --demo=gravity --autorun=20)

# The Web: Sandbox.html runs it in a canvas (arguments come from the URL query).
if(NT_PLATFORM STREQUAL "Web")
    nt_web_package(Sandbox TEST)
endif()

# Sandbox_package: a setup program, or a folder for a Web server.
nt_package_game(Sandbox TITLE "Nothonics Sandbox" VERSION ${PROJECT_VERSION})

# Smoke run: every demo starts, draws its frames and stops, without errors or validation messages.
if(NT_BUILD_TESTS)
    if(NT_PLATFORM STREQUAL "Web")
        nt_add_web_test(SandboxSmoke Sandbox ARGS --smoke=60) # a hidden canvas has no size to draw to
    else()
        add_test(NAME SandboxSmoke COMMAND Sandbox --smoke=60 --hidden)
        nt_test_environment(SandboxSmoke)
        # Overlays that other programs install (recorders, chat) hook into every window and cause validation messages of their own.
        set_property(TEST SandboxSmoke APPEND PROPERTY ENVIRONMENT "VK_LOADER_LAYERS_DISABLE=~implicit~")
    endif()
    nt_gpu_test(SandboxSmoke)
endif()
