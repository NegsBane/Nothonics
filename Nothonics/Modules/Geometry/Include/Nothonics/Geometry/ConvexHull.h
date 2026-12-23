#pragma once

// Convex hulls (quickhull) and approximate convex decomposition (voxel-based, recursive plane
// splits chosen to reduce concavity), for physics colliders.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Vector.h>

namespace nt::geometry {

struct ConvexHull {
    Array<Vec3> vertices;
    Array<u32> indices; // outward-facing triangles

    f32 volume() const;
    Vec3 centroid() const; // of the solid
    // True if p is inside or within `tolerance` of the surface.
    bool contains(Vec3 p, f32 tolerance = 1e-5f) const;
};

// False when the points do not span a volume. `epsilon` 0: relative to the points' extent.
bool computeConvexHull(Span<const Vec3> points, ConvexHull& out, f32 epsilon = 0.0f);
// To be drawn, with flat faces: ramps, rocks, gems, and what a collider looks like. No texture coordinates.
Mesh toFlatMesh(const ConvexHull& hull);

struct ConvexDecompositionSettings {
    u32 resolution = 40;        // voxels along the longest side
    u32 maxHulls = 16;
    f32 maxConcavity = 0.03f;   // a part is accepted when its hull adds at most this fraction of the volume
    u32 maxVerticesPerHull = 64; // hulls with more vertices are reduced (0: unlimited)
};

// Decomposes a closed triangle mesh into convex hulls covering it.
void decomposeConvex(Span<const Vec3> positions, Span<const u32> indices, const ConvexDecompositionSettings& settings, Array<ConvexHull>& hulls);

} // namespace nt::geometry
