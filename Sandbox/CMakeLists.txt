# Sandbox: sample application that exercises the Nothonics engine.
#   Source/Game  gameplay code (a static library for now; becomes a hot-reloadable module later)
#   Source/Host  the executable

file(GLOB_RECURSE sandbox_game_sources CONFIGURE_DEPENDS Source/Game/*.cpp Source/Game/*.h)
add_library(SandboxGame STATIC ${sandbox_game_sources})
target_include_directories(SandboxGame PUBLIC Source)
target_link_libraries(SandboxGame
    PUBLIC Nothonics::Platform Nothonics::Jobs Nothonics::Input Nothonics::RHI Nothonics::Render Nothonics::Physics Nothonics::Gameplay
        Nothonics::Audio Nothonics::UI Nothonics::Network Nothonics::Runtime Nothonics::AI
        Nothonics::Characters Nothonics::Creator Nothonics::BasicsPack Nothonics::MedievalPack Nothonics::NaturePack Nothonics::VehiclesPack Nothonics::PixelsPack Nothonics::SeafaringPack Nothonics::PlacesPack
    PRIVATE Nothonics::CompilerOptions)

add_executable(Sandbox Source/Host/Main.cpp)
target_link_libraries(Sandbox PRIVATE SandboxGame Nothonics::CompilerOptions)
# The files of the Island demo: packed next to the program, but read as they are while they are made.
nt_cook_assets(Sandbox Assets)
nt_cook_pack_assets(Sandbox ModelsPack)
if(NT_PLATFORM STREQUAL "Windows")
    target_compile_definitions(SandboxGame PRIVATE "$<$<NOT:$<CONFIG:Shipping>>:NT_SANDBOX_ASSETS=\"${CMAKE_CURRENT_SOURCE_DIR}/Assets\">")
endif()
nt_windows_resources(Sandbox TITLE "Nothonics Sandbox" VERSION ${PROJECT_VERSION})

# The Networking demo's game without a window. It starts and ends without errors:
if(NOT NT_PLATFORM STREQUAL "Web")
    add_executable(SandboxServer Source/Host/Server.cpp)
    target_link_libraries(SandboxServer PRIVATE SandboxGame Nothonics::CompilerOptions)
    nt_windows_resources(SandboxServer TITLE "Nothonics Sandbox Server" VERSION ${PROJECT_VERSION})
    if(NT_BUILD_TESTS)
        add_test(NAME SandboxServer COMMAND SandboxServer --local --port=0 --web-port=0 --rtc-port=0 --quic-port=0 --seconds=2)
        nt_test_environment(SandboxServer)
    endif()
endif()

# PGO training: run the gravity demo unattended through several drops.
nt_add_pgo_training(Sandbox --demo=gravity --autorun=20)

# The Web: Sandbox.html runs it in a canvas (arguments come from the URL query).
if(NT_PLATFORM STREQUAL "Web")
    nt_web_package(Sandbox TEST)
endif()

# Sandbox_package: a setup program, or a folder for a Web server.
nt_package_game(Sandbox TITLE "Nothonics Sandbox" VERSION ${PROJECT_VERSION})

if(NT_BUILD_TESTS)
    file(GLOB sandbox_tests CONFIGURE_DEPENDS Tests/*.cpp)
    add_executable(SandboxTests ${sandbox_tests})
    target_link_libraries(SandboxTests PRIVATE SandboxGame Nothonics::Test NothonicsTestMain Nothonics::CompilerOptions)
    if(NT_PLATFORM STREQUAL "Web")
        nt_web_package(SandboxTests TEST)
        nt_add_web_test(SandboxTests SandboxTests JUNIT)
    else()
        add_test(NAME SandboxTests COMMAND SandboxTests)
        nt_test_environment(SandboxTests)
    endif()
endif()

# Smoke run: every demo starts, draws its frames and stops, then the selector shows, without errors or validation messages.
if(NT_BUILD_TESTS)
    if(NT_PLATFORM STREQUAL "Web")
        nt_add_web_test(SandboxSmoke Sandbox ARGS --smoke=60) # a hidden canvas has no size to draw to
    else()
        add_test(NAME SandboxSmoke COMMAND Sandbox --smoke=60 --hidden)
        nt_test_environment(SandboxSmoke)
    endif()
    nt_gpu_test(SandboxSmoke)
endif()
