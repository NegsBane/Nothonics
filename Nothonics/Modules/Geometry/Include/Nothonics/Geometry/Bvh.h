#pragma once

// Bounding volume hierarchy over axis-aligned boxes: binned SAH build, refit (for deforming
// content), box queries and nearest-hit ray casts; plus helpers for triangle meshes.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Geometry.h>

namespace nt::geometry {

struct BvhNode {
    Vec3 min;
    u32 leftOrFirst; // inner: left child (the right child follows it); leaf: first primitive slot
    Vec3 max;
    u32 count;       // primitives in a leaf; 0 for inner nodes
    bool leaf() const { return count > 0; }
};
static_assert(sizeof(BvhNode) == 32, "Nodes are 32 bytes");

class Bvh {
public:
    void build(Span<const Aabb> bounds, u32 maxLeafSize = 4);
    // Recomputes node bounds for moved primitives (same count); the tree shape stays.
    void refit(Span<const Aabb> bounds);
    void clear();
    // Takes nodes() and primitives() of another one, such as from a file. False if they do not fit together.
    bool restore(Array<BvhNode>&& nodes, Array<u32>&& primitives);

    Span<const BvhNode> nodes() const { return m_nodes.span(); }
    // Primitive indices in leaf order (leaves refer to ranges of this list).
    Span<const u32> primitives() const { return m_primitives.span(); }
    u32 depth() const;

    // Calls `visit` for every primitive whose box overlaps `box`.
    void query(const Aabb& box, FunctionRef<void(u32 primitive)> visit) const;
    // Nearest hit: `intersect(primitive, tMax)` returns the hit distance, or a value >= tMax for a
    // miss. Returns false when nothing is hit before maxT.
    bool raycast(Vec3 origin, Vec3 direction, f32 maxT, FunctionRef<f32(u32 primitive, f32 tMax)> intersect, f32& hitT, u32& hitPrimitive) const;

private:
    Array<BvhNode> m_nodes;
    Array<u32> m_primitives;
};

// --- Triangle meshes --------------------------------------------------------------------------------------

void buildTriangleBvh(Bvh& bvh, Span<const Vec3> positions, Span<const u32> indices, u32 maxLeafSize = 4);

struct RayHit {
    f32 t = 0.0f;
    u32 triangle = 0;
    f32 u = 0.0f, v = 0.0f; // barycentrics of corners 1 and 2
};

// Möller-Trumbore against the triangles (both sides).
bool raycastTriangles(const Bvh& bvh, Span<const Vec3> positions, Span<const u32> indices, Vec3 origin, Vec3 direction, f32 maxT, RayHit& hit);

} // namespace nt::geometry
