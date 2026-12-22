#pragma once

// Mesh simplification by quadric error metrics (Garland-Heckbert) with half-edge collapses: a
// vertex moves onto a neighbor, so every remaining vertex keeps its attributes. Attribute seams
// (positions shared by several vertices) are locked, open borders only collapse along themselves,
// and collapses that would flip a triangle are rejected.

#include <Nothonics/Geometry/Mesh.h>

namespace nt::geometry {

struct SimplifySettings {
    u32 targetTriangles = 0; // stop at or below this many triangles
    f32 maxError = 0.01f;    // and never exceed this error (relative to the mesh's size)
    bool lockBorders = false;
};

struct SimplifyResult {
    u32 triangles = 0;
    f32 error = 0.0f; // largest collapse error, relative to the mesh's size
};

// Rewrites the indices (and submesh ranges); vertices are not removed (see removeUnusedVertices).
SimplifyResult simplify(Mesh& mesh, const SimplifySettings& settings);

// Levels of detail: each level keeps `ratio` of the previous level's triangles (level 0 is a copy
// of the input). Levels stop early when the error bound is reached. Unused vertices are removed.
void generateLods(const Mesh& mesh, u32 levels, f32 ratio, f32 maxError, Array<Mesh>& out);

// A coarser version of a mesh that shares its vertices.
struct MeshLod {
    Array<u32> indices;
    Array<Submesh> submeshes; // the mesh's submeshes, in the same order; some may be empty
    f32 error = 0.0f;         // how far the surface moved, in mesh units
};
// Up to `levels` coarser versions (the mesh itself is not among them), each with `ratio` of the triangles
// before it. Stops when nothing can be removed within maxError (relative to the mesh's size).
void generateLods(const Mesh& mesh, u32 levels, f32 ratio, f32 maxError, Array<MeshLod>& out);

} // namespace nt::geometry
