nt_add_module(RHI GPU_TESTS DEPENDS Core Math Platform PRIVATE_LIBS NothonicsVulkanHeaders)

if(TARGET RHITests)
    nt_add_shaders(RHITests
        SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Shaders/RhiTest.slang
        ENTRIES scaleMain:compute constantMain:compute bindlessScaleMain:compute:spirv triangleVertex:vertex triangleFragment:fragment
                sampleMain:compute meshMain:mesh:spirv rayGenMain:raygeneration:spirv missMain:miss:spirv
                closestHitMain:closesthit:spirv rayQueryMain:compute:spirv localReadFragment:fragment:spirv)
endif()

# Shader assets (RHI/ShaderFile.h) are compiled by tools and development builds.
if(NT_PLATFORM STREQUAL "Windows" AND NT_SLANGC)
    set_source_files_properties(Source/ShaderCompiler.cpp PROPERTIES COMPILE_DEFINITIONS
        "NT_SLANGC_PATH=\"${NT_SLANGC}\";NT_SHADER_FOLDER=\"${NT_ENGINE_DIR}/Shaders\"")
endif()
