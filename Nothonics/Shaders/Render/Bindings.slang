// The renderer's bind groups. Set 0: the frame (camera, lights, shadows, environment).
// Set 1: the scene (instances, meshes, materials, vertices). Set 2: per pass, or the material textures (Materials.slang).
//
// WebGPU promises only 8 storage buffers to each stage, counting all that the layouts of a pipeline show to it. So on the
// Web, vertex shaders see gLights and set 1; fragment shaders all of set 0, gInstances and gMaterials; compute shaders
// gLights, gInstances, gMeshes and gMaterials (deferred lighting and fog see all of set 0). See Renderer::initialize.
#pragma once
#include "Render/Common.slang"

[[vk::binding(0, 0)]] ConstantBuffer<FrameConstants> gFrame;
[[vk::binding(1, 0)]] StructuredBuffer<GpuLight> gLights;
[[vk::binding(2, 0)]] StructuredBuffer<uint4> gClusterGrid;  // light offset, light count, decal offset, decal count
[[vk::binding(3, 0)]] StructuredBuffer<uint> gClusterItems;
[[vk::binding(4, 0)]] DepthTexture2DArray gShadowMaps;
[[vk::binding(5, 0)]] cbuffer ShadowMatrices {
    float4x4 gShadowMatrices[36]; // kMaxShadowLayers of the renderer
    float4 gShadowFractions[36];  // x: how much of the layer's width and height is in use
    float4 gCascadeVolumes[4 * kShadowVolumePlanes]; // of each cascade: who can throw a shadow into it (ShadowVolume.h)
}
[[vk::binding(6, 0)]] SamplerComparisonState gShadowSampler;
[[vk::binding(7, 0)]] SamplerState gLinearClamp;
[[vk::binding(8, 0)]] SamplerState gLinearRepeat;
[[vk::binding(9, 0)]] TextureCube<float4> gEnvironment;
[[vk::binding(10, 0)]] Texture2D<float4> gBrdfLut;
[[vk::binding(11, 0)]] StructuredBuffer<GpuDecal> gDecals;
[[vk::binding(12, 0)]] Texture2DArray<float4> gDecalAtlas;
[[vk::binding(13, 0)]] Texture2D<float4> gAmbientOcclusion;
[[vk::binding(14, 0)]] Texture2D<float4> gGiProbes;
[[vk::binding(15, 0)]] SamplerState gPointClamp;

[[vk::binding(0, 1)]] StructuredBuffer<GpuInstance> gInstances;
[[vk::binding(1, 1)]] StructuredBuffer<GpuMesh> gMeshes;
[[vk::binding(2, 1)]] StructuredBuffer<GpuMaterial> gMaterials;
[[vk::binding(3, 1)]] StructuredBuffer<Vertex> gVertices;
[[vk::binding(6, 1)]] StructuredBuffer<uint> gIndices;
[[vk::binding(16, 0)]] cbuffer IrradianceSH { float4 gIrradianceSH[9]; } // coefficients (rgb) of the sky/probe irradiance
[[vk::binding(17, 0)]] Texture2D<float4> gShadowMask;              // r: ray-traced sun visibility (1 when off)
[[vk::binding(18, 0)]] Texture2D<float4> gReflections;             // screen-space / ray-traced reflections: rgb, weight

// The records of an instance's mesh: the coarsest level of detail whose error is not visible, and, while it has just
// become so, the finer level it is replacing (`share` below 1: the part of the pixels that show `mesh`). Every pass
// (shadows too) uses the camera's choice, so they all draw the same surface.
struct LodChoice {
    GpuMesh mesh;
    GpuMesh finer;
    float share;
};
LodChoice selectLod(GpuInstance instance) {
    LodChoice choice;
    choice.mesh = gMeshes[instance.mesh];
    choice.finer = choice.mesh;
    choice.share = 1.0;
    if (gFrame.lod.x <= 0.0 || choice.mesh.nextLod == 0xFFFFFFFF) return choice;
    const float scale = max(length(instance.world[0].xyz), max(length(instance.world[1].xyz), length(instance.world[2].xyz)));
    const float nearest = max(length(instance.sphere.xyz - gFrame.cameraPosition.xyz) - instance.sphere.w, 0.0);
    float allowed = (gFrame.lod.y != 0.0 ? nearest : 1.0) / (gFrame.lod.x * scale);
    // Pixel art counts its large squares as pixels. A coarser crown has fewer leaves, which are missed at any size
    if ((gFrame.flags & kFramePixelArt) != 0 && (gMaterials[instance.material].flags & kMaterialPlant) != 0) allowed *= 0.25;
    float band = gFrame.lod.z; // how much farther than where it first shows a level replaces the finer one completely
    for (uint i = 0; i < 16 && choice.mesh.nextLod != 0xFFFFFFFF; ++i) {
        const GpuMesh coarser = gMeshes[choice.mesh.nextLod];
        if (coarser.lodError > allowed) {
            // Done before the next level begins.
            if (choice.mesh.lodError > 0.0) band = min(band, coarser.lodError / choice.mesh.lodError - 1.0);
            break;
        }
        choice.finer = choice.mesh;
        choice.mesh = coarser;
    }
    if (band > 0.0 && choice.mesh.lodError > 0.0) choice.share = saturate((allowed / choice.mesh.lodError - 1.0) / band);
    return choice;
}
