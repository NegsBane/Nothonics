// GPU-driven culling and light clustering.
//   cullInstances: frustum + two-phase Hi-Z occlusion culling into indirect draw commands
//   buildHiZ:      the depth pyramid (farthest depth per region; reversed Z keeps the minimum)
//   assignClusters: lights and decals into the 16x9x24 froxel grid
#include "Render/Bindings.slang"

// The draws of each draw group are contiguous, in a range large enough for all its instances: the GPU count says how
// many there are, and where the device cannot read counts (WebGPU), the rest of the range is zero.
// Mesh shader path: each draw is a task dispatch (x = task groups, y = 1, z = 1).
[vk::constant_id(1)] const bool kMeshletArgs = false;

static const uint kCullPhase1 = 0;  // last frame's visible set (no occlusion test)
static const uint kCullPhase2 = 1;  // the rest, against this frame's Hi-Z
static const uint kCullShadow = 2;  // a shadow view: frustum only, casters only
static const uint kCullAll = 3;     // frustum only (no occlusion culling)

struct CullPush {
    uint mode;
    uint instanceCount;
    uint hizMipCount;
    uint shadowLayer;
    float2 hizSize;
    uint drawOffset; // where this pass's draws start in gDraws
    uint view;       // counters: kDrawGroups per view
};
[[vk::push_constant]] ConstantBuffer<CullPush> gCull;

[[vk::binding(0, 2)]] RWStructuredBuffer<DrawCommand> gDraws;
[[vk::binding(1, 2)]] RWStructuredBuffer<Atomic<uint>> gDrawCounts;
[[vk::binding(2, 2)]] RWStructuredBuffer<uint> gVisibility; // 1: visible last frame (camera)
[[vk::binding(3, 2)]] Texture2D<float> gHiZ;
struct GroupOffsets {
    uint4 first[kDrawGroups / 4]; // of each draw group in a view's draws
};
[[vk::binding(4, 2)]] ConstantBuffer<GroupOffsets> gGroups;

bool sphereInFrustum(float4x4 m, float3 center, float radius) {
    // Planes from the rows of the view-projection matrix (clip space x, y in [-w, w], z in [0, w]).
    const float4 r0 = float4(m[0][0], m[0][1], m[0][2], m[0][3]);
    const float4 r1 = float4(m[1][0], m[1][1], m[1][2], m[1][3]);
    const float4 r2 = float4(m[2][0], m[2][1], m[2][2], m[2][3]);
    const float4 r3 = float4(m[3][0], m[3][1], m[3][2], m[3][3]);
    const float4 planes[5] = {r3 + r0, r3 - r0, r3 + r1, r3 - r1, r3 - r2}; // left, right, bottom, top, near (reversed Z)
    for (uint i = 0; i < 5; ++i) {
        const float4 p = planes[i];
        const float d = dot(p.xyz, center) + p.w;
        if (d < -radius * length(p.xyz)) return false;
    }
    return true;
}

// A cascade is a square around its part of the picture, and much larger than it: only what is in that part or between
// it and the sun can throw a shadow there. Lamps have no such planes.
bool mayCast(uint layer, float3 center, float radius) {
    if (layer >= kMaxCascades) return true;
    for (uint i = 0; i < kShadowVolumePlanes; ++i) {
        const float4 p = gCascadeVolumes[layer * kShadowVolumePlanes + i];
        if (dot(p.xyz, center) + p.w < -radius) return false;
    }
    return true;
}

// True when the sphere is entirely behind the Hi-Z (conservative: visible when unsure).
bool occluded(float3 center, float radius) {
    float2 lo = float2(1e9);
    float2 hi = float2(-1e9);
    float nearest = 0.0;
    for (uint i = 0; i < 8; ++i) {
        const float3 corner = center + float3((i & 1) != 0 ? radius : -radius, (i & 2) != 0 ? radius : -radius, (i & 4) != 0 ? radius : -radius);
        const float4 clip = mul(gFrame.unjitteredViewProjection, float4(corner, 1.0));
        if (clip.w <= 1e-4) return false; // crosses the camera plane
        const float3 ndc = clip.xyz / clip.w;
        const float2 uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
        lo = min(lo, uv);
        hi = max(hi, uv);
        nearest = max(nearest, ndc.z);
    }
    lo = saturate(lo);
    hi = saturate(hi);
    const float2 extent = (hi - lo) * gCull.hizSize;
    const float level = clamp(ceil(log2(max(max(extent.x, extent.y), 1.0))), 0.0, float(gCull.hizMipCount - 1));
    const uint mip = uint(level);
    const float2 size = max(floor(gCull.hizSize / exp2(level)), float2(1.0));
    const int2 a = int2(lo * size);
    const int2 b = min(int2(hi * size), int2(size) - 1);
    float farthest = 1.0;
    farthest = min(farthest, gHiZ.Load(int3(a.x, a.y, int(mip))));
    farthest = min(farthest, gHiZ.Load(int3(b.x, a.y, int(mip))));
    farthest = min(farthest, gHiZ.Load(int3(a.x, b.y, int(mip))));
    farthest = min(farthest, gHiZ.Load(int3(b.x, b.y, int(mip))));
    return nearest < farthest; // reversed Z: smaller is farther
}

void emitDraw(uint instanceIndex, uint group, GpuMesh mesh, uint fade) {
    DrawCommand command;
    command.indexCount = kMeshletArgs ? (mesh.meshletCount + 31) / 32 : mesh.indexCount;
    command.instanceCount = 1;
    command.firstIndex = kMeshletArgs ? 1 : mesh.firstIndex;
    command.vertexOffset = 0;
    command.firstInstance = instanceIndex | fade;
    const uint slot = gDrawCounts[gCull.view * kDrawGroups + group].add(1);
    gDraws[gCull.drawOffset + gGroups.first[group / 4][group % 4] + slot] = command;
}

// Pixel art: a plant smaller than a few squares would be a crumb on the ground.
bool isCrumb(GpuInstance instance) {
    if ((gFrame.flags & kFramePixelArt) == 0 || (gMaterials[instance.material].flags & kMaterialPlant) == 0 || gFrame.lod.y == 0.0) return false;
    return instance.sphere.w < 2.2 * 2.0 * length(instance.sphere.xyz - gFrame.cameraPosition.xyz) / (abs(gFrame.projection[1][1]) * gFrame.viewport.y);
}

void drawInstance(uint index, GpuInstance instance) {
    if (isCrumb(instance)) return;
    const uint group = (instance.flags >> kInstanceGroupShift) % kDrawGroups;
    const LodChoice lod = selectLod(instance);
    if (lod.share >= 1.0 || gCull.mode == kCullShadow) {
        if (lod.share >= 0.5) emitDraw(index, group, lod.mesh, 0);
        else emitDraw(index, group, lod.finer, 0);
        return;
    }
    emitDraw(index, group, lod.mesh, fadeCode(lod.share, true));
    emitDraw(index, group, lod.finer, fadeCode(lod.share, false));
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cullInstances(uint3 id : SV_DispatchThreadID) {
    const uint index = id.x;
    if (index >= gCull.instanceCount) return;
    const GpuInstance instance = gInstances[index];
    const float3 center = instance.sphere.xyz;
    float radius = instance.sphere.w;
    // Material shaders may move the surface out of the mesh's bounds.
    if (radius > 0.0 && ((instance.flags >> kInstanceGroupShift) % kDrawGroups) >= 4) radius += gMaterials[instance.material].displacement;
    if (gCull.mode == kCullShadow) {
        const bool caster = (instance.flags & kInstanceCastShadow) != 0 && (instance.flags & kInstanceTransparent) == 0;
        if (caster && radius > 0.0 && sphereInFrustum(gShadowMatrices[gCull.shadowLayer], center, radius) && mayCast(gCull.shadowLayer, center, radius)) drawInstance(index, instance);
        return;
    }
    const bool opaque = (instance.flags & kInstanceTransparent) == 0;
    const bool inLayers = ((instance.flags >> kInstanceLayerShift) & gFrame.layerMask) != 0;
    const bool inFrustum = opaque && inLayers && radius > 0.0 && sphereInFrustum(gFrame.unjitteredViewProjection, center, radius);
    if (gCull.mode == kCullAll) {
        if (inFrustum) drawInstance(index, instance);
        return;
    }
    const bool wasVisible = gVisibility[index] != 0;
    if (gCull.mode == kCullPhase1) {
        if (inFrustum && wasVisible) drawInstance(index, instance);
        return;
    }
    // Phase 2: everything in the frustum is tested against this frame's Hi-Z; newly visible
    // instances are drawn now, and visibility is remembered for next frame.
    const bool visible = inFrustum && !occluded(center, radius);
    if (visible && !wasVisible) drawInstance(index, instance);
    gVisibility[index] = visible ? 1 : 0;
}

// Resets the counters of the draw lists.
[shader("compute")]
[numthreads(64, 1, 1)]
void clearCounts(uint3 id : SV_DispatchThreadID) {
    if (id.x < gCull.instanceCount) gDrawCounts[id.x].store(0); // instanceCount: the number of counters here
}

// --- Hi-Z ------------------------------------------------------------------------------------------

struct HiZPush {
    int2 sourceSize;
    int2 destSize;
    uint fromDepth; // mip 0 reads the depth buffer
    uint padding0;
    uint padding1;
    uint padding2;
};
[[vk::push_constant]] ConstantBuffer<HiZPush> gHiZPush;
[[vk::binding(0, 0)]] Texture2D<float> gHiZSource;
[[vk::binding(1, 0)]] [format("r32f")] WTexture2D<float> gHiZDest;

[shader("compute")]
[numthreads(8, 8, 1)]
void buildHiZ(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(p >= gHiZPush.destSize)) return;
    float farthest;
    if (gHiZPush.fromDepth != 0) {
        farthest = gHiZSource.Load(int3(p, 0));
    } else {
        // 2x2 (3x3 at odd edges) of the finer level: keep the farthest (smallest) depth.
        const int2 base = p * 2;
        farthest = 1.0;
        const int2 limit = gHiZPush.sourceSize - 1;
        const int extraX = (gHiZPush.sourceSize.x & 1) != 0 && p.x == gHiZPush.destSize.x - 1 ? 1 : 0;
        const int extraY = (gHiZPush.sourceSize.y & 1) != 0 && p.y == gHiZPush.destSize.y - 1 ? 1 : 0;
        for (int y = 0; y <= 1 + extraY; ++y) {
            for (int x = 0; x <= 1 + extraX; ++x) farthest = min(farthest, gHiZSource.Load(int3(min(base + int2(x, y), limit), 0)));
        }
    }
    gHiZDest.Store(p, farthest);
}

// --- Light clustering --------------------------------------------------------------------------------

struct ClusterPush {
    uint itemCapacity; // per cluster
    uint padding0;
    uint padding1;
    uint padding2;
};
[[vk::push_constant]] ConstantBuffer<ClusterPush> gClusterPush;
[[vk::binding(0, 2)]] RWStructuredBuffer<uint4> gGridOut;
[[vk::binding(1, 2)]] RWStructuredBuffer<uint> gItemsOut;

float sliceDepth(uint slice) {
    // Inverse of log2(z) * scale + bias = slice.
    return exp2((float(slice) - gFrame.cluster.y) / gFrame.cluster.x);
}

// View-space corner of a cluster on the plane at view depth z.
float3 viewCorner(float2 ndc, float z) {
    const float4 p = mul(gFrame.inverseProjection, float4(ndc, 0.5, 1.0));
    const float3 direction = p.xyz / p.w;
    if (gFrame.lod.y == 0.0) return float3(direction.xy, -z); // orthographic
    return direction * (z / -direction.z);
}

bool sphereIntersectsBox(float3 center, float radius, float3 lo, float3 hi) {
    const float3 closest = clamp(center, lo, hi);
    const float3 d = center - closest;
    return dot(d, d) <= radius * radius;
}

[shader("compute")]
[numthreads(16, 9, 1)]
void assignClusters(uint3 id : SV_DispatchThreadID) {
    const uint3 c = id;
    if (c.x >= kClusterX || c.y >= kClusterY || c.z >= kClusterZ) return;
    const uint cluster = (c.z * kClusterY + c.y) * kClusterX + c.x;
    // Cluster bounds in view space.
    const float2 ndcMin = float2(float(c.x) / kClusterX, 1.0 - float(c.y + 1) / kClusterY) * 2.0 - 1.0;
    const float2 ndcMax = float2(float(c.x + 1) / kClusterX, 1.0 - float(c.y) / kClusterY) * 2.0 - 1.0;
    const float zNear = c.z == 0 ? gFrame.cluster.z : sliceDepth(c.z);
    const float zFar = sliceDepth(c.z + 1);
    float3 lo = float3(1e30);
    float3 hi = float3(-1e30);
    const float zs[2] = {zNear, zFar};
    for (uint i = 0; i < 2; ++i) {
        const float3 a = viewCorner(ndcMin, zs[i]);
        const float3 b = viewCorner(ndcMax, zs[i]);
        lo = min(lo, min(a, b));
        hi = max(hi, max(a, b));
    }
    const uint base = cluster * gClusterPush.itemCapacity;
    uint count = 0;
    for (uint l = 0; l < gFrame.lightCount && count < gClusterPush.itemCapacity; ++l) {
        const GpuLight light = gLights[l];
        bool hit = light.type == kLightDirectional;
        if (!hit) {
            const float3 center = mul(gFrame.view, float4(light.position, 1.0)).xyz;
            hit = sphereIntersectsBox(center, light.range, lo, hi);
        }
        if (hit) gItemsOut[base + count++] = l;
    }
    const uint lightCount = count;
    for (uint d = 0; d < gFrame.decalCount && count < gClusterPush.itemCapacity; ++d) {
        const GpuDecal decal = gDecals[d];
        // The decal box's bounding sphere: its center and half-diagonal, from the inverse rows.
        const float3x3 m = float3x3(decal.worldToDecal[0].xyz, decal.worldToDecal[1].xyz, decal.worldToDecal[2].xyz);
        const float3 axisLengths = float3(1.0 / length(decal.worldToDecal[0].xyz), 1.0 / length(decal.worldToDecal[1].xyz),
                                          1.0 / length(decal.worldToDecal[2].xyz));
        const float3 offset = float3(decal.worldToDecal[0].w, decal.worldToDecal[1].w, decal.worldToDecal[2].w);
        // World center solves m * p + offset = 0 (orthogonal rows): p = -transpose(m) * offset scaled per row.
        const float3 worldCenter = -(m[0] * offset.x * axisLengths.x * axisLengths.x + m[1] * offset.y * axisLengths.y * axisLengths.y +
                                     m[2] * offset.z * axisLengths.z * axisLengths.z);
        const float radius = 0.5 * length(axisLengths);
        const float3 center = mul(gFrame.view, float4(worldCenter, 1.0)).xyz;
        if (sphereIntersectsBox(center, radius, lo, hi)) gItemsOut[base + count++] = d;
    }
    gGridOut[cluster] = uint4(base, lightCount, base + lightCount, count - lightCount);
}
