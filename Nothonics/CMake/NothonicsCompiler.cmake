# Compiler and linker settings shared by every Nothonics target.
# Configurations: Debug, Development (optimized + asserts), Profile, Shipping (LTO).
#
# Two driver styles are supported:
#   GNU   clang / clang++ (llvm-mingw, WebAssembly): the main toolchains
#   MSVC  clang-cl with the MSVC libraries: the optional Windows check build

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "Nothonics requires Clang (clang++ or clang-cl)")
endif()

set(_nt_configs Debug Development Profile Shipping)
if(CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE IN_LIST _nt_configs)
    message(FATAL_ERROR "Nothonics: CMAKE_BUILD_TYPE must be one of: ${_nt_configs}")
endif()

option(NT_DEBUG_ENGINE "Debug builds: leave the engine unoptimized too, to step through it" OFF)
option(NT_SANITIZE "Build with the address and undefined behavior sanitizers" OFF)

add_library(NothonicsCompilerOptions INTERFACE)
add_library(Nothonics::CompilerOptions ALIAS NothonicsCompilerOptions)

target_compile_definitions(NothonicsCompilerOptions INTERFACE
    $<$<CONFIG:Debug>:NT_BUILD_DEBUG=1>
    $<$<CONFIG:Development>:NT_BUILD_DEVELOPMENT=1>
    $<$<CONFIG:Profile>:NT_BUILD_PROFILE=1>
    $<$<CONFIG:Shipping>:NT_BUILD_SHIPPING=1>
    $<$<PLATFORM_ID:Windows>:_WIN32_WINNT=0x0A00 WINVER=0x0A00 NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE>
)

get_filename_component(NT_REPOSITORY "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    # --- clang-cl + MSVC libraries (check build) ---------------------------------------------
    target_compile_options(NothonicsCompilerOptions INTERFACE
        /W4 /WX /GR- /EHs-c- /Z7 /permissive- /utf-8 /clang:-ffp-contract=off
        /clang:-Wpedantic /clang:-Wshadow /clang:-Wnon-virtual-dtor /clang:-Wimplicit-fallthrough
        $<$<STREQUAL:${NT_ARCH},x64>:/clang:-march=x86-64-v3>
        $<$<CONFIG:Debug>:$<IF:$<BOOL:$<TARGET_PROPERTY:NT_OPTIMIZED_IN_DEBUG>>,/clang:-O1,/Od>>
        $<$<CONFIG:Development>:/O2>
        $<$<CONFIG:Profile>:/O2>
        $<$<CONFIG:Shipping>:/O2>
    )
    target_compile_definitions(NothonicsCompilerOptions INTERFACE _HAS_EXCEPTIONS=0)
    target_link_options(NothonicsCompilerOptions INTERFACE /DEBUG)
else()
    # --- clang / clang++ ------------------------------------------------------------------------
    target_compile_options(NothonicsCompilerOptions INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wimplicit-fallthrough -Werror
        -fno-exceptions -fno-rtti
        # No implicit a*b+c -> fma fusion: identical float results on every platform (x64
        # and wasm differ in FMA support). Explicit fused operations (simd::madd) still fuse.
        -ffp-contract=off
        -g
        $<$<PLATFORM_ID:Windows>:-gcodeview>
        $<$<STREQUAL:${NT_ARCH},x64>:-march=x86-64-v3>
        # The engine's own modules are fast enough to play with; the game stays easy to step through.
        $<$<CONFIG:Debug>:$<IF:$<BOOL:$<TARGET_PROPERTY:NT_OPTIMIZED_IN_DEBUG>>,-O1,-O0>>
        $<$<CONFIG:Development>:-O2>
        $<$<CONFIG:Profile>:-O2>
        $<$<CONFIG:Shipping>:-O3 -flto=thin>
        # Players get no paths of the computer that built it, which have the name of whoever sits there.
        $<$<CONFIG:Shipping>:-fmacro-prefix-map=${NT_REPOSITORY}/=>
    )
    target_link_options(NothonicsCompilerOptions INTERFACE
        $<$<PLATFORM_ID:Windows>:-static -Wl,--pdb=>
        $<$<CONFIG:Shipping>:-flto=thin>
    )

    if(NT_PLATFORM STREQUAL "Web")
        # Freestanding WebAssembly: no C runtime or C++ library; Core provides the small runtime.
        target_compile_options(NothonicsCompilerOptions INTERFACE
            -msimd128 -mbulk-memory -mnontrapping-fptoint -msign-ext
            -nostdinc++ -fno-threadsafe-statics -fno-c++-static-destructors)
        target_link_options(NothonicsCompilerOptions INTERFACE
            -nostdlib
            -Wl,--no-entry
            -Wl,--undefined=nt_main
            -Wl,--export=nt_main
            -Wl,-z,stack-size=1048576)
        if(NT_WEB_THREADS)
            # Threads: shared memory imported from the loader (which hands it to its workers), atomics,
            # thread-local storage, and the globals a worker sets before running a thread.
            math(EXPR _nt_initial_bytes "${NT_WASM_SHARED_MEMORY_INITIAL_PAGES} * 65536")
            math(EXPR _nt_maximum_bytes "${NT_WASM_SHARED_MEMORY_MAXIMUM_PAGES} * 65536")
            target_compile_options(NothonicsCompilerOptions INTERFACE -matomics)
            target_compile_definitions(NothonicsCompilerOptions INTERFACE NT_WEB_THREADS=1)
            target_link_options(NothonicsCompilerOptions INTERFACE
                -Wl,--shared-memory
                -Wl,--import-memory
                -Wl,--initial-memory=${_nt_initial_bytes}
                -Wl,--max-memory=${_nt_maximum_bytes}
                -Wl,--export=__stack_pointer
                -Wl,--export=__wasm_init_tls
                -Wl,--export=__tls_size
                -Wl,--export=__tls_align)
        endif()
    endif()
endif()

if(NT_SANITIZE)
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC" OR NT_PLATFORM STREQUAL "Web")
        message(FATAL_ERROR "Nothonics: NT_SANITIZE is supported with the native clang++ toolchains only")
    endif()
    # Any report ends the program, so the test that caused it fails.
    set(_nt_sanitize -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_compile_options(NothonicsCompilerOptions INTERFACE ${_nt_sanitize})
    target_link_options(NothonicsCompilerOptions INTERFACE ${_nt_sanitize})
endif()

# nt_test_environment(<test>): what a test registered with CTest needs to run in this configuration.
function(nt_test_environment TEST)
    # A temp folder of its own, so that the tests of two configurations can run at the same time.
    file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/Testing/Temp)
    file(TO_NATIVE_PATH "${CMAKE_BINARY_DIR}/Testing/Temp" temp)
    set_property(TEST ${TEST} APPEND PROPERTY ENVIRONMENT "TMP=${temp}" "TEMP=${temp}")
    if(NT_SANITIZE)
        get_filename_component(compiler_dir ${CMAKE_CXX_COMPILER} DIRECTORY) # holds the runtime DLL on Windows
        set_tests_properties(${TEST} PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${compiler_dir};ASAN_OPTIONS=set:allocator_may_return_null=1;UBSAN_OPTIONS=set:print_stacktrace=1")
    endif()
endfunction()
