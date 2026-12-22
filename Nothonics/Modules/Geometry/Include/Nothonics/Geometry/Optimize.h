#pragma once

// GPU-oriented mesh optimization: triangle order for the post-transform vertex cache, vertex order
// for fetch locality, and meshlets (small clusters for mesh shaders and cluster culling).

#include <Nothonics/Geometry/Mesh.h>

namespace nt::geometry {

// Reorders triangles for vertex cache reuse (Forsyth's linear-speed algorithm), per submesh.
void optimizeVertexCache(Mesh& mesh);
void optimizeVertexCache(Span<u32> indices, u32 vertexCount);
// Reorders vertices by first use and drops unused ones; returns the vertex count.
u32 optimizeVertexFetch(Mesh& mesh);
// Average cache miss ratio (vertex shader invocations per triangle) for a FIFO cache.
f32 averageCacheMissRatio(Span<const u32> indices, u32 vertexCount, u32 cacheSize = 16);

struct Meshlet {
    u32 vertexOffset = 0;   // into Meshlets::vertices
    u32 triangleOffset = 0; // into Meshlets::triangles (3 bytes per triangle)
    u32 vertexCount = 0;
    u32 triangleCount = 0;
    Vec4 sphere;            // bounds: center, radius
    Vec4 cone;              // normal cone axis, cutoff (sin of the cone angle); w > 1: no cone
};

struct Meshlets {
    Array<Meshlet> meshlets;
    Array<u32> vertices; // mesh vertex indices
    Array<u8> triangles; // meshlet-local vertex indices, 3 per triangle
};

// Greedy clustering: grows each meshlet through neighboring triangles, preferring ones that add
// no new vertices and stay close to the meshlet.
void buildMeshlets(Span<const u32> indices, Span<const Vec3> positions, Meshlets& out, u32 maxVertices = 64, u32 maxTriangles = 124);

} // namespace nt::geometry
