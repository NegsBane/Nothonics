// Terrain rendering with CDLOD: the CPU selects quadtree nodes by distance; each node draws one
// instanced grid patch whose vertices morph toward the next coarser level near the end of their
// level's range, so levels meet without cracks or popping. Heights come from a heightmap; normals
// and the slope/height material blend are computed per pixel.
#define NT_MATERIAL_SET 3
#include "Render/Lighting.slang"
#include "Render/Materials.slang"
#include "Render/AnimeTexture.slang"

struct TerrainParams {
    float4 origin;    // x, base height, z, world size
    float4 heightmap; // samples per side, height scale, painted layers: none, four (1) or eight (2); holes on (1)
    float4 lod;       // patch resolution (quads per side), morph start (fraction of a range), level count, 0
    float4 ranges[2]; // the distance range of each level (8 levels)
    float4 grass;     // rgb, roughness
    float4 rock;
    float4 snow;
    float4 material;  // snow height (above base), snow blend (m), rock slope start (1 - normal.y), rock slope end
    float4 layers[8]; // splat layer colors (rgb) and roughness
    uint4 layerTextures[8]; // their color and normal textures (kNoTexture: none); size of a repeat in meters (float bits)
};
[[vk::binding(0, 2)]] ConstantBuffer<TerrainParams> gTerrain;
[[vk::binding(1, 2)]] Texture2D<float> gHeightmap;
[[vk::binding(2, 2)]] StructuredBuffer<float4> gNodes; // node min corner x, z; size; level
[[vk::binding(3, 2)]] Texture2D<float4> gSplat;        // per sample: weights of the first four layers; to the right of them those of the others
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

float4 splatWeights(float2 xz, uint four) {
    const float2 g = clamp((xz - gTerrain.origin.xz) / gTerrain.origin.w * (gTerrain.heightmap.x - 1.0), 0.0, gTerrain.heightmap.x - 1.0);
    const int last = int(gTerrain.heightmap.x) - 1;
    const int2 i = min(int2(floor(g)), int2(last - 1));
    const float2 f = g - float2(i);
    const int2 at = i + int2(four * (last + 1), 0);
    const float4 a = lerp(gSplat.Load(int3(at, 0)), gSplat.Load(int3(at + int2(1, 0), 0)), f.x);
    const float4 b = lerp(gSplat.Load(int3(at + int2(0, 1), 0)), gSplat.Load(int3(at + int2(1, 1), 0)), f.x);
    return lerp(a, b, f.y);
}

struct UvGradients3 {
    float3 dx;
    float3 dy;
};

// Discards fragments over holes.
void clipHoles(float3 world) {
    if (gTerrain.heightmap.w < 0.5) return;
    const float2 g = (world.xz - gTerrain.origin.xz) / gTerrain.origin.w * (gTerrain.heightmap.x - 1.0);
    const int cells = int(gTerrain.heightmap.x) - 1;
    const int2 c = clamp(int2(floor(g)), int2(0), int2(cells - 1));
    if (gHoles.Load(int3(c, 0)) > 0.5) discard;
}

static const uint kNoLayerTexture = 0xFFFFFFFF;

// A layer's texture seen along one axis, larger in the distance, where its repetition would show.
float3 layerColor(uint texture, float2 uv, UvGradients g, float far) {
    float3 c = sampleColor(texture, uv, g).rgb;
    if (far > 0.0) {
        UvGradients wide;
        wide.dx = g.dx * 0.17;
        wide.dy = g.dy * 0.17;
        c = lerp(c, sampleColor(texture, uv * 0.17, wide).rgb, far);
    }
    return c;
}

// Where the borders of drawn ground run: along those of the map, but by hand.
float2 drawnBorder(float2 world) {
    const float2 wide = float2(drawnChance(world * 0.35), drawnChance(world * 0.35 + 57.0)), fine = float2(drawnChance(world * 1.9 + 13.0), drawnChance(world * 1.9 + 91.0));
    return world + (wide - 0.5) * 2.4 + (fine - 0.5) * 0.5;
}

// Drawn ground without a picture: lighter and darker patches. `covers`: what a pixel covers, in meters.
float drawnPatches(float2 world, float covers) {
    const float place = 1.5 * (drawnChance(world * 0.22) - 0.5) + 0.7 * (drawnChance(world * 0.9 + 31.0) - 0.5) + 0.25 * (drawnChance(world * 3.7 + 7.0) - 0.5);
    const float edge = 0.02 + covers * 0.6;
    return 1.0 + 0.11 * (1.0 - smoothstep(0.1, 1.0, covers)) * (smoothstep(0.32 - edge, 0.32 + edge, place) - smoothstep(0.32 - edge, 0.32 + edge, -place));
}

// The painted layers at a point: color and roughness; the normal gets the bumps of their normal maps. Textures lie on
// the ground from above, and on steep ground from the sides.
float4 paintedLayers(float3 world, UvGradients3 g, inout float3 normal) {
    const bool eight = gTerrain.heightmap.z > 1.5;
    const bool anime = (gFrame.flags & kFrameAnime) != 0;
    const float2 at = anime ? drawnBorder(world.xz) : world.xz;
    float4 weights[2] = {splatWeights(at, 0), eight ? splatWeights(at, 1) : float4(0.0)};
    if (anime) {
        // Drawn ground ends where the other begins: the layer that has most is all there is, with a clean edge
        const float4 larger = max(weights[0], weights[1]);
        const float most = max(max(larger.x, larger.y), max(larger.z, larger.w));
        const float soft = 0.04 + 0.4 * saturate(max(length(g.dx.xz), length(g.dy.xz)));
        weights[0] = saturate((weights[0] - most + soft) / soft);
        weights[1] = saturate((weights[1] - most + soft) / soft) * (eight ? 1.0 : 0.0);
    }
    float total = 0.0;
    float3 axes = pow(abs(normal), float3(4.0));
    axes /= axes.x + axes.y + axes.z;
    axes = max(axes - 0.05, 0.0);
    axes /= axes.x + axes.y + axes.z;
    const float far = 0.6 * smoothstep(20.0, 90.0, length(world - gFrame.cameraPosition.xyz));
    const float3 flat = normal;
    float3 bumped = float3(0.0);
    float4 result = float4(0.0);
    for (uint l = 0; l < (eight ? 8 : 4); ++l) {
        float weight = weights[l / 4][l % 4];
        if (weight < 0.004) continue;
        float4 m = gTerrain.layers[l];
        const uint4 t = gTerrain.layerTextures[l];
        const float scale = 1.0 / asfloat(t.z);
        float3 color = float3(0.0);
        float3 bump = float3(0.0);
        for (uint axis = 0; axis < 3; ++axis) {
            if (axes[axis] <= 0.0 || (t.x == kNoLayerTexture && t.y == kNoLayerTexture)) continue;
            // Along x: z to the right and y up; along y: x to the right and z down; along z: x to the right and y up.
            const float2 uv = scale * (axis == 0 ? float2(world.z, -world.y) : axis == 1 ? world.xz : float2(world.x, -world.y));
            UvGradients d;
            d.dx = scale * (axis == 0 ? float2(g.dx.z, -g.dx.y) : axis == 1 ? g.dx.xz : float2(g.dx.x, -g.dx.y));
            d.dy = scale * (axis == 0 ? float2(g.dy.z, -g.dy.y) : axis == 1 ? g.dy.xz : float2(g.dy.x, -g.dy.y));
            if (t.x != kNoLayerTexture && anime) color += axes[axis] * paintedGround(t.x, uv, d, axis == 1 ? world.xz : float2(world.x + world.z, world.y), sampleColor(t.x, uv, d).rgb);
            else if (t.x != kNoLayerTexture) color += axes[axis] * layerColor(t.x, uv, d, far);
#if NT_BINDLESS
            if (t.y != kNoLayerTexture) {
                if (anime) d = paintedBumps(d);
                const float2 b = (sampleData(t.y, uv, d).xy * 2.0 - 1.0) * (anime ? animeBumps() : 1.0);
                bump += axes[axis] * (axis == 0 ? float3(0.0, b.y, b.x) : axis == 1 ? float3(b.x, 0.0, -b.y) : float3(b.x, b.y, 0.0));
            }
#endif
        }
        if (t.x != kNoLayerTexture) {
            m.rgb *= color;
            // Where two meet, what is bright lies on top: blades of grass reach over the earth of a road
            if (weight < 0.996 && !anime) weight *= 0.12 + saturate(1.6 * sqrt(dot(m.rgb, float3(0.3, 0.6, 0.1))));
        } else if (anime) {
            m.rgb *= drawnPatches(world.xz, max(length(g.dx.xz), length(g.dy.xz)));
        }
        total += weight;
        result += m * weight;
        bumped += bump * weight;
    }
    total = max(total, 1e-4);
    result /= total;
    bumped /= total;
    bumped -= flat * dot(bumped, flat);
    normal = normalize(flat + bumped);
    return result;
}

Surface terrainSurface(float3 world) {
    UvGradients3 gradients;
    gradients.dx = ddx(world);
    gradients.dy = ddy(world);
    float3 n = terrainNormal(world.xz);
    const float slope = 1.0 - n.y;
    const bool anime = (gFrame.flags & kFrameAnime) != 0;
    float rockBlend = smoothstep(gTerrain.material.z, gTerrain.material.w, slope);
    float snowBlend = smoothstep(gTerrain.material.x - gTerrain.material.y, gTerrain.material.x + gTerrain.material.y,
                                       world.y - gTerrain.origin.y) * (1.0 - rockBlend * 0.7);
    if (anime) {
        const float chance = (drawnChance(world.xz * 0.6) - 0.5) * 0.4;
        rockBlend = smoothstep(0.45, 0.55, rockBlend + chance);
        snowBlend = smoothstep(0.45, 0.55, snowBlend + chance);
    }
    // A little per-pixel variation keeps large areas from looking flat.
    const float noise = random01(hash(uint(int(floor((world.x - gTerrain.origin.x) * 4.0)) * 7919 + int(floor((world.z - gTerrain.origin.z) * 4.0)) * 104729))) * 0.08 - 0.04;
    float4 m = lerp(gTerrain.grass, gTerrain.rock, rockBlend);
    m = lerp(m, gTerrain.snow, snowBlend);
    if (anime && gTerrain.heightmap.z < 0.5) m.rgb *= drawnPatches(world.xz, max(length(gradients.dx.xz), length(gradients.dy.xz)));
    if (gTerrain.heightmap.z > 0.5) {
        // Painted layers replace the automatic blend.
        m = paintedLayers(world, gradients, n);
    }
    Surface s;
    s.skin = false, s.figure = 0.0, s.tender = 0.0;
    s.position = world;
    s.normal = n;
    s.view = normalize(gFrame.cameraPosition.xyz - world);
    s.albedo = saturate(m.rgb * (1.0 + (anime ? 0.0 : noise)));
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
