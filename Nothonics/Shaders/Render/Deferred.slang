// Deferred lighting: shading from the G-buffer. Two forms:
//   deferredLighting (compute): reads the G-buffer textures and writes the HDR target
//   tiledLightingFragment: in the same render pass as the G-buffer, reading it from tile memory
//   (local read: mobile GPUs never write the G-buffer to memory)
#include "Render/Lighting.slang"

[[vk::binding(0, 2)]] Texture2D<float4> gAlbedo;   // rgb albedo, a occlusion
[[vk::binding(1, 2)]] Texture2D<float4> gNormal;   // octahedral normal
[[vk::binding(2, 2)]] Texture2D<float4> gMaterial; // roughness, metallic, unlit
[[vk::binding(3, 2)]] Texture2D<float4> gEmissive;
[[vk::binding(4, 2)]] Texture2D<float> gSceneDepth;
[[vk::binding(5, 2)]] [format("rgba16f")] WTexture2D<float4> gLit;

float3 shadePixel(int2 p, float depth, float4 albedo, float2 normal, float4 material, float3 emissive) {
    const float2 uv = (float2(p) + 0.5) * gFrame.viewport.zw;
    Surface s;
    s.position = reconstructPosition(uv, depth, gFrame.inverseViewProjection);
    s.view = normalize(gFrame.cameraPosition.xyz - s.position);
    s.normal = decodeOctahedral(normal);
    s.albedo = albedo.rgb;
    s.occlusion = albedo.a;
    s.roughness = material.r;
    s.metallic = material.g;
    s.emissive = emissive;
    s.alpha = 1.0;
    s.baked = float4(0.0, 0.0, 0.0, material.a); // its light is in the emissive part
    s.skin = material.b > 0.23;
    s.figure = (gFrame.flags & kFramePixelArt) != 0 ? saturate((material.b - (s.skin ? 0.25 : 0.0)) * 5.0) : 0.0;
    s.tender = s.skin && (gFrame.flags & kFramePixelArt) == 0 ? saturate((material.b - 0.25) * 5.0) : 0.0;
    if (material.b > 0.5) return s.albedo + s.emissive; // unlit
    const float viewDepth = -mul(gFrame.view, float4(s.position, 1.0)).z;
    float3 color = shadeSurface(s, float2(p) + 0.5, viewDepth);
    const float4 fog = heightFog(s.position);
    return color * fog.a + fog.rgb;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void deferredLighting(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gSceneDepth.Load(int3(p, 0));
    if (depth <= 0.0) {
        gLit.Store(p, float4(0.0)); // sky fills in later
        return;
    }
    const float3 color = shadePixel(p, depth, gAlbedo.Load(int3(p, 0)), gNormal.Load(int3(p, 0)).rg, gMaterial.Load(int3(p, 0)),
                                    gEmissive.Load(int3(p, 0)).rgb);
    gLit.Store(p, float4(color, 1.0));
}

#if NT_SHADER_SPIRV
// --- Tiled deferred (local read) --------------------------------------------------------------------
// Attachments of the single pass: 0 albedo, 1 normal, 2 material, 3 linear depth (R32F), 4 HDR (the
// G-buffer pass writes emissive there), 5 motion. Input attachment i reads color attachment i.

[[vk::input_attachment_index(0)]] [[vk::binding(0, 2)]] SubpassInput<float4> gTileAlbedo;
[[vk::input_attachment_index(1)]] [[vk::binding(1, 2)]] SubpassInput<float4> gTileNormal;
[[vk::input_attachment_index(2)]] [[vk::binding(2, 2)]] SubpassInput<float4> gTileMaterial;
[[vk::input_attachment_index(3)]] [[vk::binding(3, 2)]] SubpassInput<float4> gTileDepth;

struct TileOut {
    float4 position : SV_Position;
};

[shader("vertex")]
TileOut tiledVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    TileOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    return out;
}

// Every attachment is declared so hdr keeps location 4 (a lone SV_Target4 is assigned location 0);
// the pipeline masks all but hdr.
struct TileTargets {
    float4 albedo : SV_Target0;
    float2 normal : SV_Target1;
    float4 material : SV_Target2;
    float linearDepth : SV_Target3;
    float4 hdr : SV_Target4; // added to the emissive already there
    float2 motion : SV_Target5;
};

[shader("fragment")]
TileTargets tiledLightingFragment(TileOut input) {
    const float viewDepth = gTileDepth.SubpassLoad().r;
    TileTargets out = {};
    if (viewDepth <= 0.0) {
        out.hdr = float4(0.0);
        return out;
    }
    // Back to the reversed-Z depth the reconstruction expects.
    const float4 clip = mul(gFrame.projection, float4(0.0, 0.0, -viewDepth, 1.0));
    const float depth = clip.z / clip.w;
    out.hdr = float4(shadePixel(int2(input.position.xy), depth, gTileAlbedo.SubpassLoad(), gTileNormal.SubpassLoad().rg,
                                gTileMaterial.SubpassLoad(), float3(0.0)), 0.0);
    return out;
}
#endif
