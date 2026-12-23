#pragma once

// Modeling operations on editable meshes. Faces are selected by index, edges by a half-edge (either
// direction). Operations keep face indices of untouched and edited faces where stated and append
// the faces they create; vertex indices of existing vertices stay valid unless stated otherwise.

#include <Nothonics/Geometry/EditableMesh.h>

namespace nt::geometry {

// Extrudes a region of faces along its vertex normals by `distance`, joining it to the rest of
// the mesh with side quads. Returns the extruded faces (their indices are unchanged).
Array<u32> extrudeFaces(EditableMesh& mesh, Span<const u32> faces, f32 distance);

// Insets each face by `thickness` within its plane (and moves the inner face by `depth` along its
// normal), surrounding it with a ring of quads. Returns the inner faces (the original indices).
Array<u32> insetFaces(EditableMesh& mesh, Span<const u32> faces, f32 thickness, f32 depth = 0.0f);

// Bevels (chamfers) interior edges: each edge becomes a quad of width about 2 * `width`, corners
// where three or more beveled edges meet get a cap polygon. Edges touching the mesh boundary are
// left as they are.
void bevelEdges(EditableMesh& mesh, Span<const u32> halfEdges, f32 width);

// Cuts the ring of quads through the edge of `halfEdge` with a new edge loop at fraction `t` along
// the ring's edges. Stops at boundaries and non-quads (which get the new vertex inserted). Returns
// the number of quads cut.
u32 loopCut(EditableMesh& mesh, u32 halfEdge, f32 t = 0.5f);

// The mesh's boundary loops, each as vertices in the order of the faces' edges along it.
void boundaryLoops(const EditableMesh& mesh, Array<Array<u32>>& loops);

// Joins two boundary loops (as returned by boundaryLoops, equal length) with a band of quads,
// aligned to minimize the total length of the connecting edges.
bool bridgeLoops(EditableMesh& mesh, Span<const u32> loopA, Span<const u32> loopB);
// Removes two faces with the same number of vertices and bridges the holes (a tunnel or handle).
bool bridgeFaces(EditableMesh& mesh, u32 faceA, u32 faceB);

// Merges vertices closer than `distance` (degenerate faces are removed and unused vertices
// dropped: vertex indices change). Returns the number of vertices merged away.
u32 weldVertices(EditableMesh& mesh, f32 distance);
// Merges the vertices into one at their centroid (vertex indices change).
void mergeVertices(EditableMesh& mesh, Span<const u32> vertices);

// Adds a mirror image across the plane dot(normal, p) = distance; vertices on the plane are welded
// to their mirror so the halves join.
void mirror(EditableMesh& mesh, Vec3 normal, f32 distance = 0.0f, bool weld = true, f32 weldDistance = 1e-4f);

// Pulls a quad out of each boundary edge: copies of its vertices, moved away from its face by `distance` within the face's
// plane. Neighbors stay joined. Returns the new faces; the copies are their last two vertices.
Array<u32> extrudeEdges(EditableMesh& mesh, Span<const u32> halfEdges, f32 distance);
// A polygon in the hole that this boundary edge belongs to. kNone: it is not at one.
u32 fillHole(EditableMesh& mesh, u32 halfEdge);
// A polygon with these vertices, in the order around their middle. It faces as its neighbors do; without any, `toward`.
u32 makeFace(EditableMesh& mesh, Span<const u32> vertices, Vec3 toward = {0, 1, 0});
// Turns these faces around. Together with their neighbors they are no surface anymore, unless whole parts are turned.
void flipFaces(EditableMesh& mesh, Span<const u32> faces);
// Removes edges by making one polygon of the two at each; vertices left in the middle of a straight edge go too (vertex and
// face indices change). Returns how many edges were removed.
u32 dissolveEdges(EditableMesh& mesh, Span<const u32> halfEdges);

// --- Parts and loops
// These faces as a mesh of their own
EditableMesh copyFaces(const EditableMesh& mesh, Span<const u32> faces);
// All faces that hang together with these through shared vertices, sorted
Array<u32> connectedFaces(const EditableMesh& mesh, Span<const u32> faces);
// The edges that go straight on from this one: through vertices with four edges, or along the boundary.
Array<u32> edgeLoop(const EditableMesh& mesh, u32 halfEdge);
// The edges beside this one across quads, which loopCut would cut.
Array<u32> edgeRing(const EditableMesh& mesh, u32 halfEdge);

} // namespace nt::geometry
