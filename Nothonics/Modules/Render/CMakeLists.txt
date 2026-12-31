nt_add_module(Render GPU_TESTS DEPENDS Core Math Geometry Asset RHI)

# Entries marked :spirv use desktop-only features (ray queries, mesh shaders, input attachments)
# and are empty on WebGPU.
set(shaders ${NT_ENGINE_DIR}/Shaders)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Shape2D.slang ENTRIES vertexMain:vertex fragmentMain:fragment)
nt_add_material_shader(NothonicsRender SOURCE ${shaders}/Render/Mesh.slang MESHLETS ${shaders}/Render/Meshlet.slang)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Culling.slang
    ENTRIES cullInstances:compute clearCounts:compute buildHiZ:compute assignClusters:compute)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Sky.slang
    ENTRIES transmittanceLut:compute multiScatteringLut:compute skyViewLut:compute skyVertex:vertex skyFragment:fragment captureSky:compute)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/IBL.slang
    ENTRIES prefilterEnvironment:compute projectIrradiance:compute integrateBrdf:compute)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Effects.slang
    ENTRIES ambientOcclusion:compute bilateralBlur:compute screenSpaceReflections:compute injectFog:compute integrateFog:compute
            fogVertex:vertex applyFogFragment:fragment rayTracedShadows:compute:spirv rayTracedAmbientOcclusion:compute:spirv
            rayTracedReflections:compute:spirv)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Ink.slang ENTRIES inkVertex:vertex inkFragment:fragment)
# GI probes: rays by the hardware, or by the shader itself.
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Probes.slang VARIANT Hardware DEFINES NT_HARDWARE_RAYS=1 ENTRIES traceProbes:compute:spirv)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Probes.slang DEFINES NT_HARDWARE_RAYS=0 ENTRIES traceProbes:compute updateProbes:compute)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Probes.slang VARIANT Bindless DEFINES NT_HARDWARE_RAYS=0 NT_BINDLESS=1
    ENTRIES traceProbes:compute:spirv)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Deferred.slang
    ENTRIES deferredLighting:compute tiledVertex:vertex:spirv tiledLightingFragment:fragment:spirv)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Post.slang
    ENTRIES fullscreenVertex:vertex tonemapFragment:fragment luminanceHistogram:compute averageExposure:compute
            bloomDownsample:compute bloomUpsample:compute temporalResolve:compute depthOfField:compute motionBlur:compute
            mirrorCopy:compute)

nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Denoise.slang ENTRIES denoiseTemporal:compute denoiseSpatial:compute storeGeometry:compute)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Resolve.slang
    ENTRIES resolveVertex:vertex resolveGeometry:fragment resolveColor:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Display.slang
    ENTRIES displayVertex:vertex copyFragment:fragment fxaaFragment:fragment outlineFragment:fragment pixelFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Blit.slang ENTRIES blitVertex:vertex blitFragment:fragment)

# Render features
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Tiles.slang ENTRIES tileVertex:vertex tileFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Lighting2D.slang
    ENTRIES lightVertex:vertex lightFragment:fragment applyVertex:vertex applyFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Sprites.slang ENTRIES spriteVertex:vertex spriteFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/DebugDraw.slang ENTRIES debugVertex:vertex debugFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/WorldPanels.slang ENTRIES panelVertex:vertex panelFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/ColorFilter.slang ENTRIES filterVertex:vertex filterFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Skinning.slang ENTRIES deformVertices:compute)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Particles.slang
    ENTRIES simulateParticles:compute particleVertex:vertex particleAdditiveFragment:fragment particleAlphaFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/EffectParticles.slang
    ENTRIES quadVertex:vertex trailVertex:vertex flameVertex:vertex alphaFragment:fragment additiveFragment:fragment flameFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Water.slang ENTRIES waterVertex:vertex waterFragment:fragment veilVertex:vertex veilFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/WaterSheet.slang ENTRIES sheetVertex:vertex sheetFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Terrain.slang
    ENTRIES terrainVertex:vertex terrainDepthNormalFragment:fragment terrainShadowFragment:fragment terrainForwardFragment:fragment)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Terrain.slang VARIANT Bindless DEFINES NT_BINDLESS=1
    ENTRIES terrainDepthNormalFragment:fragment:spirv terrainForwardFragment:fragment:spirv)
nt_add_shaders(NothonicsRender SOURCE ${shaders}/Render/Foliage.slang
    ENTRIES resetFoliage:compute cullFoliage:compute foliageVertex:vertex foliageDepthNormalFragment:fragment
            foliageShadowFragment:fragment foliageForwardFragment:fragment)

if(TARGET RenderTests)
    nt_add_shaders(RenderTests SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Shaders/Texels.slang ENTRIES loadTexels:compute)
    nt_add_material_shader(RenderTests SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Shaders/TestMaterial.slang)
    nt_add_material_shader(RenderTests SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Shaders/ChoiceMaterial.slang)
    nt_add_shaders(RenderTests SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Shaders/TestPost.slang ENTRIES swapChannels:compute scaleRadiance:compute)
endif()
