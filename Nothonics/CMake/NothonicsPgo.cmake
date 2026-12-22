# Profile-guided optimization (Clang instrumentation PGO), for Shipping builds.
#
#   NT_PGO=Generate  instrument the build; run the training target to record and merge a profile
#   NT_PGO=Use       optimize with NT_PGO_PROFILE
#
# Workflow (Windows x64 shown; see README):
#   cmake --preset windows-x64-shipping-pgo-generate
#   cmake --build --preset windows-x64-shipping-pgo-generate --target nt_pgo_train
#   cmake --preset windows-x64-shipping-pgo && cmake --build --preset windows-x64-shipping-pgo

set(NT_PGO "Off" CACHE STRING "Profile-guided optimization: Off, Generate or Use")
set_property(CACHE NT_PGO PROPERTY STRINGS Off Generate Use)
set(NT_PGO_PROFILE "${CMAKE_SOURCE_DIR}/Profiles/${NT_PLATFORM}-${NT_ARCH}.profdata"
    CACHE FILEPATH "Merged profile (.profdata): written by nt_pgo_train, read when NT_PGO=Use")

if(NOT NT_PGO STREQUAL "Off" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    message(FATAL_ERROR "Nothonics: PGO is supported with the clang++ toolchains only")
endif()

if(NT_PGO STREQUAL "Generate")
    target_compile_options(NothonicsCompilerOptions INTERFACE -fprofile-instr-generate)
    target_link_options(NothonicsCompilerOptions INTERFACE -fprofile-instr-generate)

    get_filename_component(_nt_compiler_dir ${CMAKE_CXX_COMPILER} DIRECTORY)
    find_program(NT_LLVM_PROFDATA llvm-profdata HINTS ${_nt_compiler_dir} REQUIRED)
elseif(NT_PGO STREQUAL "Use")
    if(NOT EXISTS ${NT_PGO_PROFILE})
        message(FATAL_ERROR "Nothonics: NT_PGO=Use but ${NT_PGO_PROFILE} does not exist. "
                            "Build the nt_pgo_train target of an NT_PGO=Generate configuration first.")
    endif()
    set(_nt_use -fprofile-instr-use=${NT_PGO_PROFILE})
    target_compile_options(NothonicsCompilerOptions INTERFACE ${_nt_use}
        -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date -Wno-profile-instr-missing)
    target_link_options(NothonicsCompilerOptions INTERFACE ${_nt_use})
elseif(NOT NT_PGO STREQUAL "Off")
    message(FATAL_ERROR "Nothonics: NT_PGO must be Off, Generate or Use")
endif()

# nt_add_pgo_training(<target> <args>...)
#   In a Generate build, adds the nt_pgo_train target: runs <target> with <args>, then merges the raw
#   profiles into NT_PGO_PROFILE.
function(nt_add_pgo_training TARGET)
    if(NOT NT_PGO STREQUAL "Generate")
        return()
    endif()
    set(raw_dir ${CMAKE_BINARY_DIR}/pgo-raw)
    add_custom_target(nt_pgo_train
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${raw_dir}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${raw_dir}
        COMMAND ${CMAKE_COMMAND} -E env LLVM_PROFILE_FILE=${raw_dir}/${TARGET}-%p.profraw $<TARGET_FILE:${TARGET}> ${ARGN}
        COMMAND ${CMAKE_COMMAND} -DPROFDATA=${NT_LLVM_PROFDATA} -DRAW_DIR=${raw_dir} -DOUTPUT=${NT_PGO_PROFILE}
                -P ${NT_ENGINE_DIR}/CMake/PgoMerge.cmake
        DEPENDS ${TARGET}
        COMMENT "PGO training: running ${TARGET} ${ARGN}"
        VERBATIM)
endfunction()
