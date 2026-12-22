# Shared settings for the WebAssembly toolchains (included by Web-wasm32.cmake / Web-wasm64.cmake).
# Freestanding: no C runtime or C++ library. Needs a Clang with the WebAssembly target and wasm-ld:
# the official LLVM release (C:/Program Files/LLVM).
# NT_LLVM_ROOT (environment) can point at another LLVM installation.

set(CMAKE_SYSTEM_NAME Generic)

find_program(NT_WASM_CLANGXX clang++
    PATHS "$ENV{NT_LLVM_ROOT}/bin" "$ENV{ProgramFiles}/LLVM/bin"
    NO_DEFAULT_PATH)
if(NOT NT_WASM_CLANGXX)
    find_program(NT_WASM_CLANGXX clang++ REQUIRED)
endif()
get_filename_component(_nt_llvm_bin ${NT_WASM_CLANGXX} DIRECTORY)

set(CMAKE_CXX_COMPILER ${NT_WASM_CLANGXX})
set(CMAKE_CXX_COMPILER_TARGET ${NT_WASM_TRIPLE})
find_program(CMAKE_AR llvm-ar HINTS ${_nt_llvm_bin} REQUIRED)
find_program(CMAKE_RANLIB llvm-ranlib HINTS ${_nt_llvm_bin} REQUIRED)

# CMake's compiler checks cannot link a freestanding executable.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_EXECUTABLE_SUFFIX ".wasm")
