# NtServe <folder>: shows Web builds in a browser on this computer.
add_executable(NtServe Main.cpp Server.cpp Server.h)
target_link_libraries(NtServe PRIVATE Nothonics::Platform Nothonics::CompilerOptions)
nt_windows_manifest(NtServe)
if(NT_BUILD_TESTS)
    add_test(NAME NtServe COMMAND NtServe --self-test)
    nt_test_environment(NtServe)
endif()
