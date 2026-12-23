# NtTexture: what is in a picture or texture, conversions between them, and comparisons.
add_executable(NtTexture Main.cpp)
target_link_libraries(NtTexture PRIVATE Nothonics::Asset Nothonics::Jobs Nothonics::CompilerOptions)
nt_windows_manifest(NtTexture)
if(NT_BUILD_TESTS)
    add_test(NAME NtTexture COMMAND NtTexture --self-test)
    nt_test_environment(NtTexture)
endif()
