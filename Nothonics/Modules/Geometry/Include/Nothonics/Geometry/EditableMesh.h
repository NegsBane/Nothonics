#pragma once

// Editable polygon mesh with half-edge connectivity, for modeling. Faces are polygons of any size
// with a UV per corner, a material and a smoothing flag. Each face corner is a half-edge (from the
// corner's vertex to the next corner's): the half-edges of a face are contiguous, so next and prev
// are implicit, and twins and vertex links are rebuilt after topology edits. Queries rebuild
// lazily; editing and querying the same mesh from several threads at once is not supported.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Geometry/Mesh.h>

namespace nt::geometry {

class EditableMesh {
public:
    // --- Building
    void clear();
    u32 addVertex(Vec3 position);
    // A polygon of 3 or more distinct vertices, counter-clockwise seen from its front. `uvs`: one
    // per corner, or empty. Returns the face index (kNone if rejected).
    u32 addFace(Span<const u32> vertices, Span<const Vec2> uvs = {}, u32 material = 0, bool smooth = true);
    void removeFaces(Span<const u32> faces);
    // Drops vertices no face uses (renumbering the rest); returns the new vertex count.
    u32 removeUnusedVertices();
    void transform(const Mat4& matrix);
    void flipFaces(); // reverses every face's winding
    void append(const EditableMesh& other);

    // Triangles of `mesh` become faces; positions at the same place are welded when `weld`.
    static EditableMesh fromMesh(const Mesh& mesh, bool weld = true);
    // Triangulates (ear clipping, concave polygons included) into a render mesh: smooth faces get
    // normals averaged over neighbors within smoothingAngle, flat faces their face normal; UVs per
    // corner; tangents; one submesh per material.
    Mesh toMesh(f32 smoothingAngle = 3.2f) const;

    // --- Elements
    u32 vertexCount() const { return m_positions.size(); }
    u32 faceCount() const { return m_faceMaterial.size(); }
    u32 halfEdgeCount() const { return m_cornerVertex.size(); }
    Vec3 position(u32 vertex) const { return m_positions[vertex]; }
    void setPosition(u32 vertex, Vec3 position) { m_positions[vertex] = position; }
    Span<const Vec3> positions() const { return m_positions.span(); }

    u32 faceSize(u32 face) const { return m_faceFirst[face + 1] - m_faceFirst[face]; }
    u32 faceHalfEdge(u32 face) const { return m_faceFirst[face]; } // its first corner
    u32 faceVertex(u32 face, u32 corner) const { return m_cornerVertex[m_faceFirst[face] + corner]; }
    void faceVertices(u32 face, Array<u32>& out) const;
    u32 faceMaterial(u32 face) const { return m_faceMaterial[face]; }
    bool faceSmooth(u32 face) const { return m_faceSmooth[face] != 0; }
    void setFaceMaterial(u32 face, u32 material) { m_faceMaterial[face] = material; }
    void setFaceSmooth(u32 face, bool smooth) { m_faceSmooth[face] = smooth ? 1 : 0; }
    Vec3 faceNormal(u32 face) const; // Newell's method (unit)
    Vec3 faceCenter(u32 face) const;
    f32 faceArea(u32 face) const;

    // --- Half-edges (corners)
    u32 origin(u32 h) const { return m_cornerVertex[h]; }
    u32 target(u32 h) const { return m_cornerVertex[next(h)]; }
    u32 face(u32 h) const { return m_cornerFace[h]; }
    u32 next(u32 h) const;
    u32 prev(u32 h) const;
    u32 twin(u32 h) const; // kNone on a boundary (or a non-manifold edge)
    Vec2 uv(u32 h) const { return m_cornerUv[h]; }
    void setUv(u32 h, Vec2 uv) { m_cornerUv[h] = uv; }
    bool isBoundaryEdge(u32 h) const { return twin(h) == kNone; }
    // The half-edge from a to b, or kNone.
    u32 findHalfEdge(u32 a, u32 b) const;

    // --- Vertices
    u32 vertexHalfEdge(u32 vertex) const; // an outgoing half-edge (a boundary one if any), kNone if unused
    // Outgoing half-edges around the vertex, rotating from face to face (from a boundary if any).
    void outgoing(u32 vertex, Array<u32>& out) const;
    bool isBoundaryVertex(u32 vertex) const;
    u32 valence(u32 vertex) const;

    // --- Whole mesh
    u32 edgeCount() const;                  // undirected edges
    bool isClosed() const;                  // no boundary edges
    bool isManifold() const;                // every edge has at most two faces, consistently oriented
    i32 eulerCharacteristic() const { return static_cast<i32>(vertexCount()) - static_cast<i32>(edgeCount()) + static_cast<i32>(faceCount()); }
    Aabb bounds() const;
    f32 volume() const; // of a closed mesh

private:
    void ensureConnectivity() const;
    void markDirty() { m_dirty = true; }

    Array<Vec3> m_positions;
    Array<u32> m_faceFirst{}; // face -> first corner; one extra entry (the corner count)
    Array<u32> m_faceMaterial;
    Array<u8> m_faceSmooth;
    Array<u32> m_cornerVertex;
    Array<Vec2> m_cornerUv;
    Array<u32> m_cornerFace;
    // Connectivity, rebuilt lazily.
    mutable Array<u32> m_twin;
    mutable Array<u32> m_vertexHalfEdge;
    mutable bool m_manifold = true;
    mutable bool m_dirty = true;
};

// Triangulates a simple polygon (ear clipping in its best-fit plane); writes indices into `points`.
void triangulatePolygon(Span<const Vec3> points, Array<u32>& triangles);

} // namespace nt::geometry
