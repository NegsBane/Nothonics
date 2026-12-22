# NtPerf <benchmark programs>: measures and compares with an earlier measurement.
#   cmake --build --preset windows-x64-profile --target nt_perf_baseline   remembers how fast everything is
#   cmake --build --preset windows-x64-profile --target nt_perf            fails if something became slower
add_executable(NtPerf Main.cpp)
target_link_libraries(NtPerf PRIVATE Nothonics::Platform Nothonics::CompilerOptions)
nt_windows_manifest(NtPerf)

get_property(benchmarks GLOBAL PROPERTY NT_BENCHMARKS)
if(benchmarks)
    set(programs)
    foreach(benchmark IN LISTS benchmarks)
        list(APPEND programs $<TARGET_FILE:${benchmark}>)
    endforeach()
    # Times belong to one computer and one kind of build, so they stay in the build folder's neighborhood.
    cmake_path(GET CMAKE_BINARY_DIR FILENAME build_name)
    cmake_path(GET CMAKE_BINARY_DIR PARENT_PATH build_root)
    set(baseline ${build_root}/Performance/${build_name}.tsv)
    add_custom_target(nt_perf_baseline COMMAND NtPerf --baseline=${baseline} --update ${programs} DEPENDS ${benchmarks} USES_TERMINAL)
    add_custom_target(nt_perf COMMAND NtPerf --baseline=${baseline} ${programs} DEPENDS ${benchmarks} USES_TERMINAL)
endif()

if(NT_BUILD_TESTS)
    add_test(NAME NtPerf COMMAND NtPerf --self-test)
endif()
