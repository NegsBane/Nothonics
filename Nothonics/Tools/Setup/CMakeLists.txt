# NtSetup: the program that players run to install a game. NtPackage <folder> <setup.exe>: makes one for a game, a copy
# of NtSetup with the files behind it.
if(NOT NT_PLATFORM STREQUAL "Windows")
    return()
endif()
add_executable(NtSetup WIN32 SetupMain.cpp Install.cpp Install.h Payload.cpp Payload.h)
target_link_libraries(NtSetup PRIVATE Nothonics::Asset Nothonics::CompilerOptions user32 gdi32 advapi32 shell32 ole32 uuid comctl32)
target_include_directories(NtSetup PRIVATE ${NT_ENGINE_DIR}/Modules/Platform/Source/Windows)
nt_windows_resources(NtSetup TITLE "Setup" VERSION 1.0.0)
if(MSVC)
    target_link_options(NtSetup PRIVATE /ENTRY:mainCRTStartup)
endif()

add_executable(NtPackage PackageMain.cpp Payload.cpp Payload.h)
target_link_libraries(NtPackage PRIVATE Nothonics::Asset Nothonics::CompilerOptions version)
target_include_directories(NtPackage PRIVATE ${NT_ENGINE_DIR}/Modules/Platform/Source/Windows)
nt_windows_manifest(NtPackage)
add_dependencies(NtPackage NtSetup)

if(NT_BUILD_TESTS)
    # Packs a folder, installs it into another one without telling Windows, and removes it again.
    add_test(NAME NtSetup COMMAND NtPackage --self-test --setup=$<TARGET_FILE:NtSetup> --icon=$<TARGET_PROPERTY:NtSetup,NT_ICON>)
    nt_test_environment(NtSetup)
endif()
