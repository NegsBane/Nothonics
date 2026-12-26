#pragma once

// The render mesh format: separate vertex streams, a 32-bit triangle index list and submeshes
// (index ranges with a material each). Processing works on streams; interleave() packs them for
// the GPU in any layout.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Vector.h>

namespace nt::geometry {

inline constexpr u32 kNone = 0xFFFFFFFFu;

struct Submesh {
    u32 firstIndex = 0;
    u32 indexCount = 0;
    u32 material = 0;
};

// Up to four skinning joints of a vertex.
struct JointIndices {
    u16 index[4] = {};
};

// A triangle mesh. Positions are required; every other stream is either empty or has one entry
// per vertex.
struct Mesh {
    Array<Vec3> positions;
    Array<Vec3> normals;
    Array<Vec4> tangents; // xyz, w: bitangent sign (cross(normal, tangent) * w)
    Array<Vec2> uvs;      // texture coordinates
    Array<Vec2> uvs2;     // second set (lightmaps)
    Array<Vec4> colors;   // linear RGBA
    Array<JointIndices> joints;
    Array<Vec4> weights;
    Array<u32> indices;       // triangle list
    Array<Submesh> submeshes; // empty: one submesh (material 0) covering every index

    u32 vertexCount() const { return positions.size(); }
    u32 triangleCount() const { return indices.size() / 3; }

    // Stream sizes, index ranges and submesh ranges; the first problem goes to `error`.
    bool validate(String* error = nullptr) const;
    Aabb bounds() const;
    Sphere boundingSphere() const; // Ritter's sphere: close to minimal, fast
    f32 surfaceArea() const;
    f32 volume() const; // signed volume of a closed mesh (positive for outward-facing triangles)

    void clear();
    // Transforms positions, normals (by the inverse transpose) and tangents.
    void transform(const Mat4& matrix);
    // Appends a mesh (transformed). Streams either mesh lacks are filled with defaults; its
    // submeshes are appended with their materials.
    void append(const Mesh& other, const Mat4& matrix = Mat4::identity());
    // Appends one vertex copied from `source` (all streams present in this mesh).
    u32 copyVertex(const Mesh& source, u32 vertex);
    // The submesh list, with the implicit single submesh made explicit.
    Array<Submesh> resolvedSubmeshes() const;
};

// --- Normals, tangents, welding ---------------------------------------------------------------------

// Smooth normals, weighted by corner angle. Faces meeting at more than creaseAngle (radians) keep
// separate normals, which splits their shared vertices.
void generateNormals(Mesh& mesh, f32 creaseAngle = 3.2f);
// Flat normals: every triangle gets its own vertices.
void generateFlatNormals(Mesh& mesh);
// Tangents from normals and UVs (per-vertex accumulation, Gram-Schmidt orthogonalization, the
// handedness in w). False without normals or UVs.
bool generateTangents(Mesh& mesh);
// Merges vertices that are identical in every stream; returns the new vertex count.
u32 deduplicateVertices(Mesh& mesh);
// Gives every triangle corner its own vertex.
void unweld(Mesh& mesh);
// One submesh for each material, in the order in which they first appear.
void mergeSubmeshes(Mesh& mesh);
// Drops vertices no triangle uses (keeping order); returns the new vertex count.
u32 removeUnusedVertices(Mesh& mesh);

// --- Interleaved vertex buffers -------------------------------------------------------------------

enum class VertexAttribute : u8 { Position, Normal, Tangent, Uv, Uv2, Color, Joints, Weights };
enum class VertexFormat : u8 {
    Float32x2,
    Float32x3,
    Float32x4,
    Float16x2,
    Float16x4,
    Unorm8x4,
    Snorm8x4,
    Uint8x4,
    Uint16x4,
    Unorm16x2,
    Unorm16x4,
    Snorm16x4,
};
u32 vertexFormatSize(VertexFormat format);

struct VertexElement {
    VertexAttribute attribute = VertexAttribute::Position;
    VertexFormat format = VertexFormat::Float32x3;
    u32 offset = 0;
};

struct VertexLayout {
    static constexpr u32 kMaxElements = 8;
    VertexElement elements[kMaxElements];
    u32 count = 0;
    u32 stride = 0;

    // Appends an element at the next offset (4-byte aligned).
    VertexLayout& add(VertexAttribute attribute, VertexFormat format);
    // Position float32x3, normal snorm8x4, tangent snorm8x4, uv float32x2 (24 bytes).
    static VertexLayout compact();
};

// Packs the streams into interleaved vertices; streams the mesh lacks become zeros.
void interleave(const Mesh& mesh, const VertexLayout& layout, Array<u8>& out);

} // namespace nt::geometry
