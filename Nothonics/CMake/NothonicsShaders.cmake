# nt_add_shaders(<target> SOURCE <file.slang> ENTRIES <entry>:<stage>[:spirv]... [VARIANT <suffix> DEFINES <name=value>...])
#
# Compiles each entry point of a Slang shader offline with slangc, for the target's GPU backend:
#   Vulkan: SPIR-V (validated with spirv-val when available)
#   WebGPU: WGSL
# and embeds it in a header <Name>.<entry>.h that defines
#   inline constexpr nt::rhi::ShaderCode k<Name>_<entry>   (bytecode, entry point name, stage)
# on <target>'s private include path. Entries marked :spirv (mesh and ray tracing stages) are
# empty on backends without them. Shaders see NT_SHADER_SPIRV or NT_SHADER_WGSL, and can import
# modules from Nothonics/Shaders. A VARIANT compiles the same file with other defines, into
# <Name><suffix>.<entry>.h and k<Name><suffix>_<entry>. Matrices are column-major (mul(M, v), like the Math module).

set(_NT_EMBED_SCRIPT ${CMAKE_CURRENT_LIST_DIR}/EmbedShader.cmake CACHE INTERNAL "Shader embedding script")

function(_nt_shader_stage_name stage out)
    set(map_vertex Vertex)
    set(map_fragment Fragment)
    set(map_pixel Fragment)
    set(map_compute Compute)
    set(map_amplification Task)
    set(map_task Task)
    set(map_mesh Mesh)
    set(map_raygeneration RayGen)
    set(map_miss Miss)
    set(map_closesthit ClosestHit)
    set(map_anyhit AnyHit)
    set(map_intersection Intersection)
    set(map_callable Callable)
    if(NOT DEFINED map_${stage})
        message(FATAL_ERROR "nt_add_shaders: unknown stage '${stage}'")
    endif()
    set(${out} ${map_${stage}} PARENT_SCOPE)
endfunction()

function(nt_add_shaders TARGET)
    cmake_parse_arguments(ARG "" "SOURCE;VARIANT" "ENTRIES;DEFINES" ${ARGN})

    if(NOT NT_SLANGC)
        message(FATAL_ERROR "Nothonics: slangc not found (install the Vulkan SDK)")
    endif()

    get_filename_component(name ${ARG_SOURCE} NAME_WE)
    string(APPEND name "${ARG_VARIANT}")
    set(out_dir ${CMAKE_CURRENT_BINARY_DIR}/Shaders)
    file(MAKE_DIRECTORY ${out_dir})
    # 39001: bindings may overlap between entry points (each compiles alone); 41012: capabilities
    # such as ray queries raise the profile, as intended.
    set(common_flags -I ${NT_ENGINE_DIR}/Shaders -matrix-layout-column-major -fvk-use-entrypoint-name -warnings-disable 39001,41012)
    foreach(define IN LISTS ARG_DEFINES)
        list(APPEND common_flags -D${define})
    endforeach()

    set(outputs "")
    foreach(entry_spec IN LISTS ARG_ENTRIES)
        string(REPLACE ":" ";" parts ${entry_spec})
        list(GET parts 0 entry)
        list(GET parts 1 stage)
        list(LENGTH parts part_count)
        set(spirv_only OFF)
        if(part_count GREATER 2)
            list(GET parts 2 flag)
            if(flag STREQUAL "spirv")
                set(spirv_only ON)
            endif()
        endif()
        _nt_shader_stage_name(${stage} stage_name)
        set(header ${out_dir}/${name}.${entry}.h)
        set(symbol k${name}_${entry})

        if(NT_GPU_BACKEND STREQUAL "WebGPU" AND spirv_only)
            add_custom_command(
                OUTPUT ${header}
                COMMAND ${CMAKE_COMMAND} -DOUTPUT=${header} -DSYMBOL=${symbol} -DKIND=none -DENTRY=${entry} -DSTAGE=${stage_name}
                        -DINPUT=${ARG_SOURCE} -P ${_NT_EMBED_SCRIPT}
                DEPENDS ${_NT_EMBED_SCRIPT}
                COMMENT "Shader ${name}.${entry}: not available on WebGPU"
                VERBATIM)
        elseif(NT_GPU_BACKEND STREQUAL "WebGPU")
            set(code ${out_dir}/${name}.${entry}.wgsl)
            add_custom_command(
                OUTPUT ${code}
                COMMAND ${NT_SLANGC} ${ARG_SOURCE} -target wgsl -entry ${entry} -stage ${stage} ${common_flags}
                        -DNT_SHADER_WGSL=1 -DNT_SHADER_SPIRV=0 -o ${code} -depfile ${code}.d
                DEPENDS ${ARG_SOURCE}
                DEPFILE ${code}.d
                COMMENT "Slang -> WGSL: ${name}.${entry}"
                VERBATIM)
            add_custom_command(
                OUTPUT ${header}
                COMMAND ${CMAKE_COMMAND} -DINPUT=${code} -DOUTPUT=${header} -DSYMBOL=${symbol} -DKIND=wgsl -DENTRY=${entry}
                        -DSTAGE=${stage_name} -P ${_NT_EMBED_SCRIPT}
                DEPENDS ${code} ${_NT_EMBED_SCRIPT}
                COMMENT "Embedding ${name}.${entry}.wgsl"
                VERBATIM)
        else()
            set(code ${out_dir}/${name}.${entry}.spv)
            set(validate "")
            if(NT_SPIRV_VAL)
                set(validate COMMAND ${NT_SPIRV_VAL} --target-env vulkan1.3 ${code})
            endif()
            set(flags -target spirv -profile spirv_1_6 -entry ${entry} -stage ${stage} ${common_flags} -DNT_SHADER_SPIRV=1 -DNT_SHADER_WGSL=0)
            get_filename_component(full_source ${ARG_SOURCE} ABSOLUTE)
            string(JOIN "\n" recipe ${NT_SLANGC} ${code}.d ${full_source} ${flags})
            file(CONFIGURE OUTPUT ${code}.recipe CONTENT "${recipe}" @ONLY)
            add_custom_command(
                OUTPUT ${code}
                COMMAND ${NT_SLANGC} ${ARG_SOURCE} ${flags} -o ${code} -depfile ${code}.d
                ${validate}
                DEPENDS ${ARG_SOURCE}
                DEPFILE ${code}.d
                COMMENT "Slang -> SPIR-V: ${name}.${entry}"
                VERBATIM)
            add_custom_command(
                OUTPUT ${header}
                COMMAND ${CMAKE_COMMAND} -DINPUT=${code} -DOUTPUT=${header} -DSYMBOL=${symbol} -DKIND=spirv -DENTRY=${entry}
                        -DSTAGE=${stage_name} -DRECIPE=${code}.recipe -P ${_NT_EMBED_SCRIPT}
                DEPENDS ${code} ${code}.recipe ${_NT_EMBED_SCRIPT}
                COMMENT "Embedding ${name}.${entry}.spv"
                VERBATIM)
        endif()
        list(APPEND outputs ${header})
    endforeach()

    target_sources(${TARGET} PRIVATE ${outputs} ${ARG_SOURCE})
    set_source_files_properties(${ARG_SOURCE} PROPERTIES HEADER_FILE_ONLY ON)
    target_include_directories(${TARGET} PRIVATE ${out_dir})
endfunction()

# nt_add_material_shader(<target> SOURCE <file.slang>)
#
# Compiles a material shader (Nothonics/Shaders/Render/Material.slang) for all passes and writes <Name>.material.h with
#   inline constexpr nt::render::MaterialShaderCode k<Name>Material
# for Renderer::addMaterialShader. (MESHLETS <file>: the engine's own shader has the meshlet stages in another file.)
function(nt_add_material_shader TARGET)
    cmake_parse_arguments(ARG "" "SOURCE;MESHLETS" "" ${ARGN})
    get_filename_component(source ${ARG_SOURCE} ABSOLUTE)
    get_filename_component(name ${source} NAME_WE)
    set(fragments depthFragment:fragment depthNormalFragment:fragment forwardFragment:fragment gbufferFragment:fragment markFragment:fragment)
    if(NOT ARG_MESHLETS)
        set(ARG_MESHLETS ${source})
    endif()
    get_filename_component(meshlets ${ARG_MESHLETS} NAME_WE)
    nt_add_shaders(${TARGET} SOURCE ${source} ENTRIES meshVertex:vertex shadowVertex:vertex ${fragments} tiledGbufferFragment:fragment:spirv)
    list(TRANSFORM fragments APPEND ":spirv")
    nt_add_shaders(${TARGET} SOURCE ${source} VARIANT Bindless DEFINES NT_BINDLESS=1 ENTRIES ${fragments} tiledGbufferFragment:fragment:spirv)
    nt_add_shaders(${TARGET} SOURCE ${ARG_MESHLETS} ENTRIES meshletTask:amplification:spirv meshletMesh:mesh:spirv)

    set(includes "")
    foreach(entry IN ITEMS meshVertex shadowVertex depthFragment depthNormalFragment forwardFragment gbufferFragment tiledGbufferFragment markFragment)
        string(APPEND includes "#include \"${name}.${entry}.h\"\n")
    endforeach()
    foreach(entry IN ITEMS depthFragment depthNormalFragment forwardFragment gbufferFragment tiledGbufferFragment markFragment)
        string(APPEND includes "#include \"${name}Bindless.${entry}.h\"\n")
    endforeach()
    string(APPEND includes "#include \"${meshlets}.meshletMesh.h\"\n#include \"${meshlets}.meshletTask.h\"\n")
    foreach(set IN ITEMS k${name} k${name}Bindless)
        set(set_${set} "{${set}_depthFragment, ${set}_depthNormalFragment, ${set}_forwardFragment, ${set}_gbufferFragment, ${set}_tiledGbufferFragment, ${set}_markFragment}")
    endforeach()
    file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/Shaders/${name}.material.h CONTENT "// Generated from ${source}. Do not edit.
#pragma once
#include <Nothonics/Render/MaterialShader.h>
${includes}
inline constexpr nt::render::MaterialShaderCode k${name}Material{
    k${name}_meshVertex, k${name}_shadowVertex, k${meshlets}_meshletTask, k${meshlets}_meshletMesh,
    ${set_k${name}},
    ${set_k${name}Bindless}};
" @ONLY)
endfunction()
