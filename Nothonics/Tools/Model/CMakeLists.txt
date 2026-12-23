# NtModel: what is in a model, conversions, and simpler versions of models that have too much in them.
add_executable(NtModel Main.cpp)
target_link_libraries(NtModel PRIVATE Nothonics::Characters Nothonics::Geometry Nothonics::Platform Nothonics::Jobs Nothonics::CompilerOptions)
nt_windows_manifest(NtModel)
if(NT_BUILD_TESTS)
    add_test(NAME NtModel COMMAND NtModel --self-test)
    nt_test_environment(NtModel)
endif()
