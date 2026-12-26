// Meshlet rendering with task and mesh shaders (desktop tier). One indirect task dispatch per
// instance (written by culling: x = task groups, y = 1 when visible); each task group culls 32
// meshlets (frustum, normal cone) and launches mesh groups for the survivors.
#include "Render/Mesh.slang"

#if NT_SHADER_SPIRV
[[vk::binding(0, 3)]] StructuredBuffer<Meshlet> gMeshlets;
[[vk::binding(1, 3)]] StructuredBuffer<uint> gMeshletVertices;
[[vk::binding(2, 3)]] StructuredBuffer<uint> gMeshletTriangles;
[[vk::binding(3, 3)]] StructuredBuffer<DrawCommand> gDraws;

struct TaskPayload {
    uint instance; // with the cross-fade
    uint meshlets[32];
};
groupshared TaskPayload gPayload;
groupshared uint gSurvivors;

float4x4 viewProjectionForPass() {
    return gPush.mode == 1 ? gShadowMatrices[gPush.shadowLayer] : gFrame.viewProjection;
}

bool sphereVisible(float4x4 m, float3 center, float radius) {
    const float4 r0 = float4(m[0][0], m[0][1], m[0][2], m[0][3]);
    const float4 r1 = float4(m[1][0], m[1][1], m[1][2], m[1][3]);
    const float4 r3 = float4(m[3][0], m[3][1], m[3][2], m[3][3]);
    const float4 planes[4] = {r3 + r0, r3 - r0, r3 + r1, r3 - r1};
    for (uint i = 0; i < 4; ++i) {
        if (dot(planes[i].xyz, center) + planes[i].w < -radius * length(planes[i].xyz)) return false;
    }
    return true;
}

[shader("amplification")]
[numthreads(32, 1, 1)]
void meshletTask(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID, uint drawIndex : SV_DrawIndex) {
    const uint drawInstance = gDraws[gPush.firstDraw + drawIndex].firstInstance;
    const GpuInstance instance = gInstances[drawInstance & kInstanceMask];
    const LodChoice lod = selectLod(instance);
    const uint fade = drawInstance >> 24;
    const bool coarser = fade != 0 ? (fade & 128) != 0 : lod.share >= (gPush.mode == 1 ? 0.5 : 0.0);
    GpuMesh mesh = lod.mesh;
    if (!coarser) mesh = lod.finer;
    if (thread.x == 0) {
        gSurvivors = 0;
        gPayload.instance = drawInstance;
    }
    GroupMemoryBarrierWithGroupSync();
    const uint local = group.x * 32 + thread.x;
    if (local < mesh.meshletCount) {
        const Meshlet meshlet = gMeshlets[mesh.meshletOffset + local];
        const float3 center = transformPoint(instance.world, meshlet.sphere.xyz);
        const float scale = max(length(instance.world[0].xyz), max(length(instance.world[1].xyz), length(instance.world[2].xyz)));
        const float displacement = gMaterials[instance.material].displacement;
        bool visible = sphereVisible(viewProjectionForPass(), center, meshlet.sphere.w * scale + displacement);
        if (visible && meshlet.cone.w <= 1.0 && gPush.mode != 1 && displacement == 0.0 && (instance.flags & kInstanceTwoSided) == 0) {
            // Back-facing cluster: every triangle faces away from the camera.
            const float3 axis = normalize(transformVector(instance.world, meshlet.cone.xyz));
            const float3 toCenter = normalize(center - gFrame.cameraPosition.xyz);
            visible = dot(toCenter, axis) < meshlet.cone.w + meshlet.sphere.w * scale / max(length(center - gFrame.cameraPosition.xyz), 1e-3);
        }
        if (visible) {
            uint slot;
            InterlockedAdd(gSurvivors, 1, slot);
            gPayload.meshlets[slot] = mesh.meshletOffset + local;
        }
    }
    GroupMemoryBarrierWithGroupSync();
    DispatchMesh(gSurvivors, 1, 1, gPayload);
}

[shader("mesh")]
[outputtopology("triangle")]
[numthreads(64, 1, 1)]
void meshletMesh(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID, in payload TaskPayload payload,
                 out indices uint3 triangles[124], out vertices VertexOut verts[64]) {
    const Meshlet meshlet = gMeshlets[payload.meshlets[group.x]];
    const GpuInstance instance = gInstances[payload.instance & kInstanceMask];
    const GpuMesh mesh = gMeshes[instance.mesh];
    SetMeshOutputCounts(meshlet.vertexCount, meshlet.triangleCount);
    const float4x4 viewProjection = viewProjectionForPass();
    if (thread.x < meshlet.vertexCount) {
        const uint base = instance.vertexOverride != 0xFFFFFFFF ? instance.vertexOverride : mesh.vertexOffset;
        const Vertex v = gVertices[base + gMeshletVertices[meshlet.vertexOffset + thread.x]];
        const MeshVertex placed = placeVertex(v, instance, payload.instance);
        VertexOut o;
        o.position = mul(viewProjection, float4(placed.position, 1.0));
        o.world = placed.position;
        o.normal = placed.normal;
        o.tangent = placed.tangent;
        o.uv = placed.uv;
        o.current = mul(gFrame.unjitteredViewProjection, float4(placed.position, 1.0));
        o.previous = mul(gFrame.previousViewProjection, float4(placed.previousPosition, 1.0));
        o.material = placed.material;
        o.instance = placed.instance;
        o.lightmapUv = placed.lightmapUv;
        o.color = placed.color;
        verts[thread.x] = o;
    }
    for (uint t = thread.x; t < meshlet.triangleCount; t += 64) {
        const uint packed = gMeshletTriangles[meshlet.triangleOffset + t];
        triangles[t] = uint3(packed & 0xFF, (packed >> 8) & 0xFF, (packed >> 16) & 0xFF);
    }
}
#endif
