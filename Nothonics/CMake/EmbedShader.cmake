# cmake -DINPUT=<file> -DOUTPUT=<file.h> -DSYMBOL=<name> -DKIND=<spirv|wgsl|none> -DENTRY=<entry> -DSTAGE=<Stage> [-DRECIPE=<file>] -P EmbedShader.cmake
# Writes compiled shader code as a C++ header defining `inline constexpr nt::rhi::ShaderCode SYMBOL`:
# SPIR-V as 32-bit words, WGSL as text. KIND none defines an empty ShaderCode (a stage the
# backend cannot run, such as ray tracing on the Web). RECIPE: how it was compiled, kept in builds
# that can reload shaders (RHI/ShaderReload.h).

set(prefix "// Generated from ${INPUT}. Do not edit.
#pragma once
#include <Nothonics/RHI/Pipeline.h>
")

if(KIND STREQUAL "none")
    file(WRITE ${OUTPUT} "${prefix}
inline constexpr nt::rhi::ShaderCode ${SYMBOL}{nullptr, 0, \"${ENTRY}\", nt::rhi::ShaderStage::${STAGE}};
")
    return()
endif()

file(READ ${INPUT} hex HEX)
string(LENGTH "${hex}" length)

if(KIND STREQUAL "spirv")
    math(EXPR remainder "${length} % 8")
    if(NOT remainder EQUAL 0)
        message(FATAL_ERROR "EmbedShader: ${INPUT} is not a whole number of 32-bit words")
    endif()
    # Byte order b0 b1 b2 b3 -> word 0xb3b2b1b0, then wrap lines every 8 words.
    string(REGEX REPLACE "(..)(..)(..)(..)" "0x\\4\\3\\2\\1," words "${hex}")
    string(REGEX REPLACE "((0x[0-9a-f]+,){8})" "\\1\n    " words "${words}")
    file(READ ${RECIPE} recipe)
    string(REPLACE "\n" "\\n" recipe "${recipe}")
    file(WRITE ${OUTPUT} "${prefix}
#if NT_ENABLE_SHADER_RELOAD
inline constexpr const char* ${SYMBOL}_recipe = \"${recipe}\";
#else
inline constexpr const char* ${SYMBOL}_recipe = nullptr;
#endif
inline constexpr nt::u32 ${SYMBOL}_data[] = {
    ${words}
};
inline constexpr nt::rhi::ShaderCode ${SYMBOL}{${SYMBOL}_data, sizeof(${SYMBOL}_data), \"${ENTRY}\", nt::rhi::ShaderStage::${STAGE}, ${SYMBOL}_recipe};
")
else()
    string(REGEX REPLACE "(..)" "0x\\1," bytes "${hex}")
    string(REGEX REPLACE "((0x[0-9a-f]+,){16})" "\\1\n    " bytes "${bytes}")
    file(WRITE ${OUTPUT} "${prefix}
inline constexpr char ${SYMBOL}_data[] = {
    ${bytes}0x00
};
inline constexpr nt::rhi::ShaderCode ${SYMBOL}{${SYMBOL}_data, sizeof(${SYMBOL}_data) - 1, \"${ENTRY}\", nt::rhi::ShaderStage::${STAGE}};
")
endif()
