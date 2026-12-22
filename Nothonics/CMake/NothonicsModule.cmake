# nt_add_module(<Name> [GPU_TESTS] [DEPENDS <Module>...] [PRIVATE_LIBS <target>...])
#
# Declares engine module <Name> from Modules/<Name>:
#   Include/  public headers   (#include <Nothonics/<Name>/...>)
#   Source/   private sources; subfolders named after a platform (Windows, Web)
#             or GPU backend (Vulkan, WebGPU) build only for that target
#   Tests/    unit tests, built into <Name>Tests and registered with CTest
#   Benchmarks/  micro-benchmarks, built into <Name>Benchmarks (CTest runs them with --quick)
# GPU_TESTS: the tests and benchmarks draw or compute on the GPU (see nt_gpu_test).
#
# Creates static library target Nothonics<Name> with alias Nothonics::<Name>.

# nt_gpu_test(<test>): CTest runs one such test at a time, whatever -j says. Several at once can stall the
# GPU for so long that the driver gives up, which may take the whole computer down.
function(nt_gpu_test TEST)
    if(TEST ${TEST}) # Web tests exist only if there is a browser
        set_property(TEST ${TEST} APPEND PROPERTY RESOURCE_LOCK gpu)
    endif()
endfunction()

function(nt_add_module NAME)
    cmake_parse_arguments(ARG "GPU_TESTS" "" "DEPENDS;PRIVATE_LIBS" ${ARGN})

    set(target Nothonics${NAME})
    set(dir ${CMAKE_CURRENT_SOURCE_DIR})

    file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${dir}/Source/*.cpp ${dir}/Source/*.h)
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS ${dir}/Include/*.h)

    foreach(platform IN LISTS NT_ALL_PLATFORMS)
        if(NOT platform STREQUAL NT_PLATFORM)
            list(FILTER sources EXCLUDE REGEX "/Source/(.*/)?${platform}/")
        endif()
    endforeach()
    foreach(backend IN LISTS NT_ALL_GPU_BACKENDS)
        if(NOT backend STREQUAL NT_GPU_BACKEND)
            list(FILTER sources EXCLUDE REGEX "/Source/(.*/)?${backend}/")
        endif()
    endforeach()

    set(deps "")
    foreach(dep IN LISTS ARG_DEPENDS)
        list(APPEND deps Nothonics::${dep})
    endforeach()

    list(FILTER sources INCLUDE REGEX "\\.(cpp|h)$")
    set(compiled ${sources})
    list(FILTER compiled INCLUDE REGEX "\\.cpp$")

    if(compiled)
        add_library(${target} STATIC ${sources} ${headers})
        target_include_directories(${target} PUBLIC ${dir}/Include PRIVATE ${dir}/Source)
        target_link_libraries(${target} PUBLIC ${deps} PRIVATE Nothonics::CompilerOptions ${ARG_PRIVATE_LIBS})
    else()
        # Header-only module.
        add_library(${target} INTERFACE ${headers})
        target_include_directories(${target} INTERFACE ${dir}/Include)
        target_link_libraries(${target} INTERFACE ${deps})
    endif()
    add_library(Nothonics::${NAME} ALIAS ${target})

    file(GLOB tests CONFIGURE_DEPENDS ${dir}/Tests/*.cpp)
    if(NT_BUILD_TESTS AND tests)
        add_executable(${NAME}Tests ${tests})
        target_include_directories(${NAME}Tests PRIVATE ${dir}/Source)
        target_link_libraries(${NAME}Tests PRIVATE ${target} Nothonics::Test NothonicsTestMain Nothonics::CompilerOptions)
        if(NT_PLATFORM STREQUAL "Web")
            nt_web_package(${NAME}Tests TEST)
            nt_add_web_test(${NAME} ${NAME}Tests)
        else()
            add_test(NAME ${NAME} COMMAND ${NAME}Tests)
            nt_test_environment(${NAME})
        endif()
        if(ARG_GPU_TESTS)
            nt_gpu_test(${NAME})
        endif()
    endif()

    file(GLOB benchmarks CONFIGURE_DEPENDS ${dir}/Benchmarks/*.cpp)
    if(NT_BUILD_TESTS AND benchmarks)
        add_executable(${NAME}Benchmarks ${benchmarks})
        target_include_directories(${NAME}Benchmarks PRIVATE ${dir}/Source)
        target_link_libraries(${NAME}Benchmarks PRIVATE ${target} Nothonics::Test NothonicsBenchmarkMain Nothonics::CompilerOptions)
        if(NT_PLATFORM STREQUAL "Web")
            # Built and packaged only: open <Name>Benchmarks.html in a browser to run.
            nt_web_package(${NAME}Benchmarks)
        else()
            # A quick smoke run keeps benchmarks compiling and crash-free; run the executable
            # without --quick for real measurements (in an optimized build).
            add_test(NAME ${NAME}Benchmarks COMMAND ${NAME}Benchmarks --quick)
            nt_test_environment(${NAME}Benchmarks)
            set_property(GLOBAL APPEND PROPERTY NT_BENCHMARKS ${NAME}Benchmarks)
            if(ARG_GPU_TESTS)
                nt_gpu_test(${NAME}Benchmarks)
            endif()
        endif()
    endif()
endfunction()
