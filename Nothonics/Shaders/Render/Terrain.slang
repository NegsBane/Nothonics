// Terrain rendering with CDLOD: the CPU selects quadtree nodes by distance; each node draws one
// instanced grid patch whose vertices morph toward the next coarser level near the end of their
// level's range, so levels meet without cracks or popping. Heights come from a heightmap; normals
// and the slope/height material blend are computed per pixel.
#include "Render/Lighting.slang"

struct TerrainParams {
    float4 origin;    // x, base height, z, world size
    float4 heightmap; // samples per side, height scale, splat layers on (1), holes on (1)
    float4 lod;       // patch resolution (quads per side), morph start (fraction of a range), level count, 0
    float4 ranges[2]; // the distance range of each level (8 levels)
    float4 grass;     // rgb, roughness
    float4 rock;
    float4 snow;
    float4 material;  // snow height (above base), snow blend (m), rock slope start (1 - normal.y), rock slope end
    float4 layers[4]; // splat layer colors (rgb) and roughness
};
[[vk::binding(0, 2)]] ConstantBuffer<TerrainParams> gTerrain;
[[vk::binding(1, 2)]] Texture2D<float> gHeightmap;
[[vk::binding(2, 2)]] StructuredBuffer<float4> gNodes; // node min corner x, z; size; level
[[vk::binding(3, 2)]] Texture2D<float4> gSplat;        // per sample: weights of the four layers
[[vk::binding(4, 2)]] Texture2D<float> gHoles;         // per cell: > 0.5 is a hole

struct TerrainPush {
    uint shadowLayer;
    uint mode; // 1: shadow pass
    uint padding0;
    uint padding1;
};
[[vk::push_constant]] ConstantBuffer<TerrainPush> gTerrainPush;

float levelRange(uint level) { return gTerrain.ranges[level / 4][level % 4]; }

float heightSample(int2 p) {
    const int last = int(gTerrain.heightmap.x) - 1;
    return gHeightmap.Load(int3(clamp(p, int2(0), int2(last)), 0));
}

// Bilinear height (world units) at world xz.
float terrainHeight(float2 xz) {
    const float2 g = (xz - gTerrain.origin.xz) / gTerrain.origin.w * (gTerrain.heightmap.x - 1.0);
    const int2 i = int2(floor(g));
    const float2 f = g - float2(i);
    const float h = lerp(lerp(heightSample(i), heightSample(i + int2(1, 0)), f.x), lerp(heightSample(i + int2(0, 1)), heightSample(i + int2(1, 1)), f.x), f.y);
    return gTerrain.origin.y + h * gTerrain.heightmap.y;
}

float3 terrainNormal(float2 xz) {
    const float texel = gTerrain.origin.w / (gTerrain.heightmap.x - 1.0);
    const float l = terrainHeight(xz - float2(texel, 0.0));
    const float r = terrainHeight(xz + float2(texel, 0.0));
    const float d = terrainHeight(xz - float2(0.0, texel));
    const float u = terrainHeight(xz + float2(0.0, texel));
    return normalize(float3(l - r, 2.0 * texel, d - u));
}

static const float2 kTerrainQuad[6] = {float2(0, 0), float2(0, 1), float2(1, 1), float2(0, 0), float2(1, 1), float2(1, 0)};

struct TerrainOut {
    float4 position : SV_Position;
    float3 world : WORLD;
    float4 current : CURRENT;
    float4 previous : PREVIOUS;
};

float3 terrainPosition(uint vertexId, uint instance) {
    const float4 node = gNodes[instance];
    const float n = gTerrain.lod.x;
    const uint quad = vertexId / 6;
    float2 cell = float2(float(quad % uint(n)), float(quad / uint(n))) + kTerrainQuad[vertexId % 6];
    float2 xz = node.xy + cell / n * node.z;
    // Geomorph: odd grid vertices slide onto the coarser level's edges near the end of the range.
    const uint level = uint(node.w);
    const float rangeEnd = levelRange(level);
    const float rangeStart = level > 0 ? levelRange(level - 1) : 0.0;
    const float morphStart = lerp(rangeStart, rangeEnd, gTerrain.lod.y);
    const float distance = length(float3(xz.x, terrainHeight(xz), xz.y) - gFrame.cameraPosition.xyz);
    const float k = saturate((distance - morphStart) / max(rangeEnd - morphStart, 1e-3));
    const float2 odd = frac(cell * 0.5) * 2.0;
    cell -= odd * k;
    xz = node.xy + cell / n * node.z;
    return float3(xz.x, terrainHeight(xz), xz.y);
}

[shader("vertex")]
TerrainOut terrainVertex(uint vertexId : SV_VertexID, uint instance : SV_InstanceID) {
    const float3 world = terrainPosition(vertexId, instance);
    TerrainOut out;
    out.world = world;
    out.position = gTerrainPush.mode == 1 ? mul(gShadowMatrices[gTerrainPush.shadowLayer], float4(world, 1.0))
                                          : mul(gFrame.viewProjection, float4(world, 1.0));
    out.current = mul(gFrame.unjitteredViewProjection, float4(world, 1.0));
    out.previous = mul(gFrame.previousViewProjection, float4(world, 1.0));
    return out;
}

float4 splatWeights(float2 xz) {
    const float2 g = clamp((xz - gTerrain.origin.xz) / gTerrain.origin.w * (gTerrain.heightmap.x - 1.0), 0.0, gTerrain.heightmap.x - 1.0);
    const int last = int(gTerrain.heightmap.x) - 1;
    const int2 i = min(int2(floor(g)), int2(last - 1));
    const float2 f = g - float2(i);
    const float4 a = lerp(gSplat.Load(int3(i, 0)), gSplat.Load(int3(i + int2(1, 0), 0)), f.x);
    const float4 b = lerp(gSplat.Load(int3(i + int2(0, 1), 0)), gSplat.Load(int3(i + int2(1, 1), 0)), f.x);
    return lerp(a, b, f.y);
}

// Discards fragments over holes.
void clipHoles(float3 world) {
    if (gTerrain.heightmap.w < 0.5) return;
    const float2 g = (world.xz - gTerrain.origin.xz) / gTerrain.origin.w * (gTerrain.heightmap.x - 1.0);
    const int cells = int(gTerrain.heightmap.x) - 1;
    const int2 c = clamp(int2(floor(g)), int2(0), int2(cells - 1));
    if (gHoles.Load(int3(c, 0)) > 0.5) discard;
}

Surface terrainSurface(float3 world) {
    const float3 n = terrainNormal(world.xz);
    const float slope = 1.0 - n.y;
    const float rockBlend = smoothstep(gTerrain.material.z, gTerrain.material.w, slope);
    const float snowBlend = smoothstep(gTerrain.material.x - gTerrain.material.y, gTerrain.material.x + gTerrain.material.y,
                                       world.y - gTerrain.origin.y) * (1.0 - rockBlend * 0.7);
    // A little per-pixel variation keeps large areas from looking flat.
    const float noise = random01(hash(uint(int(floor((world.x - gTerrain.origin.x) * 4.0)) * 7919 + int(floor((world.z - gTerrain.origin.z) * 4.0)) * 104729))) * 0.08 - 0.04;
    float4 m = lerp(gTerrain.grass, gTerrain.rock, rockBlend);
    m = lerp(m, gTerrain.snow, snowBlend);
    if (gTerrain.heightmap.z > 0.5) {
        // Painted layers replace the automatic blend.
        const float4 w = splatWeights(world.xz);
        const float total = max(w.x + w.y + w.z + w.w, 1e-4);
        m = (gTerrain.layers[0] * w.x + gTerrain.layers[1] * w.y + gTerrain.layers[2] * w.z + gTerrain.layers[3] * w.w) / total;
    }
    Surface s;
    s.position = world;
    s.normal = n;
    s.view = normalize(gFrame.cameraPosition.xyz - world);
    s.albedo = saturate(m.rgb * (1.0 + noise));
    s.metallic = 0.0;
    s.roughness = m.w;
    s.occlusion = 1.0;
    s.emissive = float3(0.0);
    s.alpha = 1.0;
    s.baked = float4(0.0);
    return s;
}

[shader("fragment")]
float4 terrainDepthNormalFragment(TerrainOut input) : SV_Target {
    clipHoles(input.world);
    const Surface s = terrainSurface(input.world);
    return float4(encodeOctahedral(s.normal), s.roughness, s.metallic);
}

[shader("fragment")]
void terrainShadowFragment(TerrainOut input) { clipHoles(input.world); }

struct TerrainTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1;
};

[shader("fragment")]
TerrainTargets terrainForwardFragment(TerrainOut input) {
    clipHoles(input.world);
    Surface s = terrainSurface(input.world);
    const float viewDepth = -mul(gFrame.view, float4(input.world, 1.0)).z;
    const float3 color = shadeSurface(s, input.position.xy, viewDepth);
    const float4 fog = heightFog(input.world);
    TerrainTargets out;
    out.color = float4(color * fog.a + fog.rgb, 1.0);
    const float2 current = input.current.xy / input.current.w;
    const float2 previous = input.previous.xy / input.previous.w;
    out.motion = (current - previous) * float2(0.5, -0.5);
    return out;
}
