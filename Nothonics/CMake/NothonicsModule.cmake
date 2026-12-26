# nt_add_module(<Name> [GPU_TESTS] [DEPENDS <Module>...] [PRIVATE_LIBS <target>...])
#
# Declares engine module <Name> from Modules/<Name>:
#   Include/  public headers   (#include <Nothonics/<Name>/...>)
#   Source/   private sources; subfolders named after a platform (Windows, Web)
#             or GPU backend (Vulkan, WebGPU) build only for that target
#   Tests/    unit tests, built into <Name>Tests and registered with CTest; Tests/Golden has the pictures
#             that rendered tests compare with (see Test/Golden.h)
#   Benchmarks/  micro-benchmarks, built into <Name>Benchmarks (CTest runs them with --quick)
# GPU_TESTS: the tests and benchmarks draw or compute on the GPU (see nt_gpu_test).
#
# Creates static library target Nothonics<Name> with alias Nothonics::<Name>.

# nt_add_pack(<Name> [ASSETS <folder>] [PACKS <Pack>...] [DEPENDS <Module>...])
#
# Declares the asset pack <Name> from Packs/<Name>, in folders like those of a module:
#   #include <Nothonics/Packs/<Name>/...>
# The library is Nothonics::<Name>Pack, its tests are <Name>PackTests.
# ASSETS: files that it loads while the game runs. Each game that uses the pack gets them as <Name>.ntpak (see nt_add_game).
# In its sources NT_PACK_FILE is the name of that file, and NT_PACK_FOLDER, until the game ships, the folder: for mountGameAssets.
function(nt_add_pack NAME)
    cmake_parse_arguments(ARG "GPU_TESTS" "ASSETS" "PACKS;DEPENDS" ${ARGN})
    list(TRANSFORM ARG_PACKS APPEND Pack)
    set(gpu)
    if(ARG_GPU_TESTS)
        set(gpu GPU_TESTS)
    endif()
    nt_add_module(${NAME}Pack ${gpu} DEPENDS ${ARG_PACKS} ${ARG_DEPENDS})
    if(NOT NT_BUILD_TESTS)
        set_target_properties(Nothonics${NAME}Pack PROPERTIES EXCLUDE_FROM_ALL ON) # only for games that use it
    endif()
    if(ARG_ASSETS)
        get_filename_component(assets ${ARG_ASSETS} ABSOLUTE)
        set_target_properties(Nothonics${NAME}Pack PROPERTIES NT_PACK_ASSETS ${assets})
        foreach(target Nothonics${NAME}Pack ${NAME}PackTests)
            if(NOT TARGET ${target})
                continue()
            endif()
            target_compile_definitions(${target} PRIVATE "NT_PACK_FILE=\"${NAME}.ntpak\"")
            if(NT_PLATFORM STREQUAL "Windows")
                target_compile_definitions(${target} PRIVATE "$<$<NOT:$<CONFIG:Shipping>>:NT_PACK_FOLDER=\"${assets}\">")
            endif()
        endforeach()
    endif()
endfunction()

# nt_gpu_test(<test>): CTest runs one such test at a time, whatever -j says. Several at once can stall the
# GPU for so long that the driver gives up, which may take the whole computer down.
function(nt_gpu_test TEST)
    if(TEST ${TEST}) # Web tests exist only if there is a browser
        set_property(TEST ${TEST} APPEND PROPERTY RESOURCE_LOCK gpu)
        # Overlays that other programs install (recorders, chat) hook into every window and cause validation messages of their own.
        set_property(TEST ${TEST} APPEND PROPERTY ENVIRONMENT "VK_LOADER_LAYERS_DISABLE=~implicit~")
    endif()
endfunction()

# On the desktop, tests read (and update) the pictures where they are. Web pages cannot: there the program has them.
function(_nt_golden_images TARGET FOLDER)
    if(NOT NT_PLATFORM STREQUAL "Web")
        target_compile_definitions(${TARGET} PRIVATE NT_GOLDEN_FOLDER="${FOLDER}")
        return()
    endif()
    file(GLOB pictures CONFIGURE_DEPENDS ${FOLDER}/*.png)
    set(arrays "")
    set(table "")
    foreach(picture IN LISTS pictures)
        get_filename_component(name ${picture} NAME_WE)
        string(APPEND arrays "constexpr unsigned char k_${name}[] = {\n#embed \"${picture}\"\n};\n")
        string(APPEND table "    {\"${name}\", k_${name}, sizeof(k_${name})},\n")
    endforeach()
    set(source ${CMAKE_CURRENT_BINARY_DIR}/GoldenImages.cpp)
    file(CONFIGURE OUTPUT ${source} CONTENT "// Made by the build
#include <Nothonics/Test/Golden.h>
#pragma clang diagnostic ignored \"-Wc23-extensions\"
namespace {
${arrays}constexpr nt::test::GoldenFile kFiles[] = {
${table}};
} // namespace
nt::Span<const nt::test::GoldenFile> nt::test::goldenFiles() { return kFiles; }
" @ONLY)
    set_source_files_properties(${source} PROPERTIES OBJECT_DEPENDS "${pictures}")
    target_sources(${TARGET} PRIVATE ${source})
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
        if(NOT NT_DEBUG_ENGINE)
            set_target_properties(${target} PROPERTIES NT_OPTIMIZED_IN_DEBUG ON)
        endif()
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
        if(EXISTS ${dir}/Tests/Golden)
            _nt_golden_images(${NAME}Tests ${dir}/Tests/Golden)
        endif()
        if(NT_PLATFORM STREQUAL "Web")
            nt_web_package(${NAME}Tests TEST)
            nt_add_web_test(${NAME} ${NAME}Tests JUNIT)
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
