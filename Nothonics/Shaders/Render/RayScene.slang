// Rays through the scene: which mesh they hit first, or whether anything is in their way.
//   NT_HARDWARE_RAYS 1: ray queries. The instances are those of the scene (set 1).
//   NT_HARDWARE_RAYS 0: any GPU with compute shaders, through hierarchies that the CPU built (SceneRays.cpp): one over
//                       the instances, and one for each mesh, of a simplified copy of it.
#pragma once
#include "Render/Bindings.slang"

struct RayHit {
    float distance;
    float3 position;
    float3 normal; // of the surface; may point away from the ray
    float2 uv;
    uint material;
};

// What rays can hit.
static const uint kRaysAll = 1;
static const uint kRaysShadow = 2; // instances that cast shadows

#if NT_HARDWARE_RAYS
[[vk::binding(8, 2)]] RaytracingAccelerationStructure gScene;

// How far away something is in the way (any such thing, not the nearest); negative: nothing is.
float blockerDistance(float3 origin, float3 direction, float maxDistance, uint mask = kRaysShadow) {
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE> query;
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0;
    ray.TMax = maxDistance;
    query.TraceRayInline(gScene, RAY_FLAG_NONE, mask, ray);
    query.Proceed();
    return query.CommittedStatus() != COMMITTED_NOTHING ? query.CommittedRayT() : -1.0;
}

bool nearestHit(float3 origin, float3 direction, float maxDistance, out RayHit hit) {
    hit = RayHit(0.0, float3(0.0), float3(0.0), float2(0.0), 0);
    RayQuery<RAY_FLAG_FORCE_OPAQUE> query;
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0;
    ray.TMax = maxDistance;
    query.TraceRayInline(gScene, RAY_FLAG_NONE, kRaysAll, ray);
    query.Proceed();
    if (query.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return false;
    const GpuInstance instance = gInstances[query.CommittedInstanceID()];
    const GpuMesh mesh = gMeshes[instance.mesh];
    const uint first = mesh.firstIndex + query.CommittedPrimitiveIndex() * 3;
    const Vertex v0 = gVertices[mesh.vertexOffset + gIndices[first]], v1 = gVertices[mesh.vertexOffset + gIndices[first + 1]],
                 v2 = gVertices[mesh.vertexOffset + gIndices[first + 2]];
    const float2 b = query.CommittedTriangleBarycentrics();
    const float3 w = float3(1.0 - b.x - b.y, b.x, b.y);
    hit.distance = query.CommittedRayT();
    hit.position = origin + direction * hit.distance;
    hit.normal = transformNormal(instance.world, normalize(v0.normal * w.x + v1.normal * w.y + v2.normal * w.z));
    hit.uv = float2(v0.u, v0.v) * w.x + float2(v1.u, v1.v) * w.y + float2(v2.u, v2.v) * w.z;
    hit.material = instance.material;
    return true;
}
#else
// These must match SceneRays.cpp and geometry::BvhNode.
struct RayNode {
    float3 low;
    uint first; // inner nodes: the left child, which the right one follows; leaves: the first triangle or instance
    float3 high;
    uint count; // in a leaf; 0: an inner node
};
struct RayTriangle {
    float3 corner;
    uint uv0; // texture coordinates of the corners, two halves each
    float3 edge1;
    uint uv1;
    float3 edge2;
    uint uv2;
};
struct RayInstance {
    float4 toObject[3];
    uint root;
    uint material;
    uint mask;
    uint padding;
};
[[vk::binding(20, 1)]] StructuredBuffer<RayNode> gRayNodes; // of the meshes
[[vk::binding(21, 1)]] StructuredBuffer<RayTriangle> gRayTriangles;
[[vk::binding(22, 1)]] StructuredBuffer<RayNode> gRayTop; // of the instances
[[vk::binding(23, 1)]] StructuredBuffer<RayInstance> gRayInstances;

// Where a ray enters a box; more than `nearest`: it does not, or too late.
float enterBox(float3 low, float3 high, float3 origin, float3 inverse, float nearest) {
    const float3 a = (low - origin) * inverse, b = (high - origin) * inverse;
    const float3 near = min(a, b), far = max(a, b);
    const float from = max(max(near.x, near.y), max(near.z, 0.0)), to = min(min(far.x, far.y), min(far.z, nearest));
    return from <= to ? from : 3e38;
}
float3 inverseDirection(float3 d) { return 1.0 / select(abs(d) < 1e-8, float3(1e-8), d); }

struct Traversal {
    float distance;
    uint triangle;
    uint instance;
    float2 at;
};

static const uint kNothing = 0xFFFFFFFF;
static const uint kStack = 40; // nodes that wait; more are left out

Traversal traverse(float3 origin, float3 direction, float maxDistance, uint mask, bool any) {
    Traversal best;
    best.distance = maxDistance;
    best.triangle = kNothing;
    best.instance = kNothing;
    best.at = float2(0.0);
    uint stack[kStack];
    stack[0] = 0;
    uint waiting = 0, outside = 0; // outside: how many of them are instances' nodes, while inside of a mesh
    bool inside = false;
    uint instance = kNothing;
    float3 o = origin, d = direction, inverse = inverseDirection(direction);
    uint node = 0;
    for (uint guard = 0; guard < 4096; ++guard) {
        RayNode n;
        if (inside) n = gRayNodes[node];
        else n = gRayTop[node];
        if (n.count == 0) {
            RayNode l, r;
            if (inside) {
                l = gRayNodes[n.first];
                r = gRayNodes[n.first + 1];
            } else {
                l = gRayTop[n.first];
                r = gRayTop[n.first + 1];
            }
            const float a = enterBox(l.low, l.high, o, inverse, best.distance), b = enterBox(r.low, r.high, o, inverse, best.distance);
            const bool leftFirst = a <= b;
            if (max(a, b) < 1e38 && waiting < kStack) {
                stack[waiting] = leftFirst ? n.first + 1 : n.first;
                ++waiting;
            }
            if (min(a, b) < 1e38) {
                node = leftFirst ? n.first : n.first + 1;
                continue;
            }
        } else if (inside) {
            for (uint i = n.first; i < n.first + n.count; ++i) {
                const RayTriangle t = gRayTriangles[i];
                const float3 p = cross(d, t.edge2);
                const float det = dot(t.edge1, p);
                if (det == 0.0) continue;
                const float3 s = o - t.corner;
                const float3 q = cross(s, t.edge1);
                const float u = dot(s, p) / det, v = dot(d, q) / det, distance = dot(t.edge2, q) / det;
                if (u < 0.0 || v < 0.0 || u + v > 1.0 || distance <= 0.0 || distance >= best.distance) continue;
                best.distance = distance;
                best.triangle = i;
                best.instance = instance;
                best.at = float2(u, v);
                if (any) return best;
            }
        } else {
            const RayInstance next = gRayInstances[n.first]; // one in each leaf
            if ((next.mask & mask) != 0) {
                instance = n.first;
                o = transformPoint(next.toObject, origin);
                d = transformVector(next.toObject, direction);
                inverse = inverseDirection(d);
                node = next.root;
                inside = true;
                outside = waiting;
                continue;
            }
        }
        if (inside && waiting == outside) { // the mesh is done
            inside = false;
            o = origin;
            d = direction;
            inverse = inverseDirection(d);
        }
        if (waiting == 0) break;
        --waiting;
        node = stack[waiting];
    }
    return best;
}

float blockerDistance(float3 origin, float3 direction, float maxDistance, uint mask = kRaysShadow) {
    const Traversal found = traverse(origin, direction, maxDistance, mask, true);
    return found.triangle != kNothing ? found.distance : -1.0;
}

float2 cornerUv(uint bits) {
    return float2(f16tof32(bits & 0xFFFF), f16tof32(bits >> 16));
}

bool nearestHit(float3 origin, float3 direction, float maxDistance, out RayHit hit) {
    hit = RayHit(0.0, float3(0.0), float3(0.0), float2(0.0), 0);
    const Traversal found = traverse(origin, direction, maxDistance, kRaysAll, false);
    if (found.triangle == kNothing) return false;
    const RayTriangle t = gRayTriangles[found.triangle];
    const RayInstance instance = gRayInstances[found.instance];
    const float3 n = cross(t.edge1, t.edge2);
    hit.distance = found.distance;
    hit.position = origin + direction * found.distance;
    hit.normal = normalize(instance.toObject[0].xyz * n.x + instance.toObject[1].xyz * n.y + instance.toObject[2].xyz * n.z);
    hit.uv = cornerUv(t.uv0) * (1.0 - found.at.x - found.at.y) + cornerUv(t.uv1) * found.at.x + cornerUv(t.uv2) * found.at.y;
    hit.material = instance.material;
    return true;
}
#endif

bool occludedRay(float3 origin, float3 direction, float maxDistance, uint mask = kRaysShadow) {
    return blockerDistance(origin, direction, maxDistance, mask) >= 0.0;
}
