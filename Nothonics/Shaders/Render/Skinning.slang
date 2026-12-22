// Mesh deformation (compute): morph targets, then linear blend or dual quaternion skinning, from a mesh's rest pose
// in the vertex pool into the copy that is drawn. Runs before the frame's passes.
#include "Render/Common.slang"

struct SkinPush {
    uint sourceVertex; // rest pose (first vertex in the pool)
    uint destVertex;   // the drawn copy
    uint vertexCount;
    uint skinOffset;   // into gSkin; 0xFFFFFFFF: no skinning
    uint jointOffset;  // into gJoints
    uint morphOffset;  // into gMorphDeltas: 2 float4 (position, normal delta) per target vertex
    uint morphCount;   // the highest bit: joints are dual quaternions
    uint weightOffset; // into gMorphWeights
};
[[vk::push_constant]] ConstantBuffer<SkinPush> gSkinPush;

[[vk::binding(0, 0)]] RWStructuredBuffer<Vertex> gPoolVertices;
[[vk::binding(1, 0)]] StructuredBuffer<uint4> gSkin; // x, w: 4 joint indices; y, z: 4 weights (pairs of 16 bits)
[[vk::binding(2, 0)]] StructuredBuffer<float4> gMorphDeltas;
[[vk::binding(3, 0)]] StructuredBuffer<float4x4> gJoints; // skinning matrices (joint * inverse bind), object space; or dual quaternions
[[vk::binding(4, 0)]] StructuredBuffer<float> gMorphWeights;

float3 safeNormalize(float3 v, float3 fallback) {
    const float l = dot(v, v);
    return l > 1e-12 ? v * rsqrt(l) : fallback;
}

float3 rotateByQuaternion(float4 q, float3 v) {
    const float3 t = 2.0 * cross(q.xyz, v);
    return v + q.w * t + cross(q.xyz, t);
}

[shader("compute")]
[numthreads(64, 1, 1)]
void deformVertices(uint3 id : SV_DispatchThreadID) {
    const uint i = id.x;
    if (i >= gSkinPush.vertexCount) return;
    Vertex v = gPoolVertices[gSkinPush.sourceVertex + i];
    float3 position = v.position;
    float3 normal = v.normal;
    float3 tangent = vertexTangent(v).xyz;
    const uint morphCount = gSkinPush.morphCount & 0x7FFFFFFF;
    const bool dualQuaternions = (gSkinPush.morphCount >> 31) != 0;
    for (uint t = 0; t < morphCount; ++t) {
        const float w = gMorphWeights[gSkinPush.weightOffset + t];
        if (w == 0.0) continue;
        const uint d = gSkinPush.morphOffset + (t * gSkinPush.vertexCount + i) * 2;
        position += gMorphDeltas[d].xyz * w;
        normal += gMorphDeltas[d + 1].xyz * w;
    }
    if (gSkinPush.skinOffset != 0xFFFFFFFF) {
        const uint4 s = gSkin[gSkinPush.skinOffset + i];
        const float weights[4] = {float(s.y & 0xFFFF) / 65535.0, float(s.y >> 16) / 65535.0, float(s.z & 0xFFFF) / 65535.0,
                                  float(s.z >> 16) / 65535.0};
        const uint joints[4] = {s.x & 0xFFFF, s.x >> 16, s.w & 0xFFFF, s.w >> 16};
        float3 p = float3(0.0);
        float3 n = float3(0.0);
        float3 tg = float3(0.0);
        if (dualQuaternions) {
            // Joints hold the real and the dual part in their first two columns.
            float4 real = float4(0.0);
            float4 dual = float4(0.0);
            float4 first = float4(0.0);
            for (uint k = 0; k < 4; ++k) {
                const float w = weights[k];
                const float4x4 columns = transpose(gJoints[gSkinPush.jointOffset + joints[k]]);
                if (k == 0) first = columns[0];
                const float signedWeight = dot(columns[0], first) < 0.0 ? -w : w; // the short way around
                real += columns[0] * signedWeight;
                dual += columns[1] * signedWeight;
            }
            const float scale = rsqrt(max(dot(real, real), 1e-12));
            real *= scale;
            dual *= scale;
            const float3 moved = 2.0 * (dual.xyz * real.w - real.xyz * dual.w + cross(real.xyz, dual.xyz));
            p = rotateByQuaternion(real, position) + moved;
            n = rotateByQuaternion(real, normal);
            tg = rotateByQuaternion(real, tangent);
        }
        for (uint k = 0; k < 4 && !dualQuaternions; ++k) {
            const float w = weights[k];
            if (w == 0.0) continue;
            const float4x4 joint = gJoints[gSkinPush.jointOffset + joints[k]];
            p += mul(joint, float4(position, 1.0)).xyz * w;
            n += mul(joint, float4(normal, 0.0)).xyz * w;
            tg += mul(joint, float4(tangent, 0.0)).xyz * w;
        }
        position = p;
        normal = n;
        tangent = tg;
    }
    v.position = position;
    v.normal = safeNormalize(normal, float3(0.0, 1.0, 0.0));
    v.tangent = packTangent(safeNormalize(tangent, float3(1.0, 0.0, 0.0)));
    gPoolVertices[gSkinPush.destVertex + i] = v;
}
