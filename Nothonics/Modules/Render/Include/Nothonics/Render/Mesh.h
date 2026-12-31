#pragma once

// Meshes in GPU memory: the vertex layout and the pool every draw pulls vertices from. Mesh data comes
// from the Geometry module.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Geometry/Simplify.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/RHI/TlsfAllocator.h>

namespace nt::render {

// The vertex layout in GPU memory (shaders read it from a storage buffer).
struct alignas(16) Vertex {
    Vec3 position;
    f32 u;
    Vec3 normal;
    f32 v;
    u32 tangent; // two 16-bit octahedral coordinates
    // The highest bit: the bitangent is turned around. Below it, ten bits each for red, green and blue: what the color of the
    // vertex takes away, 1 - sqrt(color). 0: white. The bit between them is kRodVertex
    u32 tint;
    Vec2 lightmapUv; // of a rod: see markRods in Mesh.cpp
};
inline constexpr u32 kRodVertex = 1u << 30; // part of something long and thin, which PixelArt keeps a square wide
static_assert(sizeof(Vertex) == 48, "Must match Vertex in Common.slang");

u32 packTint(Vec3 color, bool turned);
// The vertices of a mesh in this layout (smooth normals and tangents are generated when missing).
void packVertices(const geometry::Mesh& mesh, Array<Vertex>& out);

struct alignas(16) Meshlet {
    u32 vertexOffset;   // into the meshlet vertex list (indices of mesh vertices)
    u32 triangleOffset; // into the meshlet triangle list (one u32 per triangle: 3 x 8-bit local indices)
    u32 vertexCount;
    u32 triangleCount;
    Vec4 sphere; // bounds: center, radius (mesh space)
    Vec4 cone;   // normal cone: axis, sine of the half angle; w > 1 disables cone culling
};
static_assert(sizeof(Meshlet) == 48, "Must match Meshlet in SceneData.slang");

// The record shaders read: one for each part (submesh) of a mesh, and for each level of detail of a part.
struct alignas(16) GpuMesh {
    u32 firstIndex;
    u32 indexCount;
    u32 vertexOffset;
    u32 meshletOffset;
    Vec4 sphere; // mesh-space bounds
    u32 meshletCount;
    u32 vertexCount;
    u32 nextLod;  // the record of the next coarser level, kInvalidMesh for none
    f32 lodError; // how far this level is from the full mesh, in mesh units
};
static_assert(sizeof(GpuMesh) == 48, "Must match GpuMesh in SceneData.slang");

using MeshId = u32;
inline constexpr MeshId kInvalidMesh = 0xFFFFFFFFu;

// All meshes in shared GPU buffers: one vertex buffer, one index buffer, one mesh table and the
// meshlet lists. Draws pull vertices by index, so every mesh uses the same pipeline state.
//
// A mesh with several submeshes is a chain of parts that share its vertices, linked by nextPart(). Its id
// is that of the first part.
class MeshPool {
public:
    struct Desc {
        u32 maxVertices = 1u << 21;
        u32 maxIndices = 1u << 23;
        u32 maxMeshes = 16384; // parts and levels of detail count too
        u32 maxMeshlets = 1u << 17;
        bool meshlets = false; // build meshlets (mesh shader path)
        // Room for the triangles of simplified copies of the meshes, for rays without ray tracing hardware: global
        // illumination needs it then. 48 to 80 bytes each; a mesh takes up to 4096. 0: none.
        u32 maxRayTriangles = 0;
    };

    bool initialize(rhi::Device* device, const Desc& desc);
    void shutdown();

    // Levels of detail (geometry::generateLods), finest first, are chosen by their error on screen.
    MeshId add(const geometry::Mesh& mesh, const char* name = nullptr, Span<const geometry::MeshLod> lods = {});
    // Removes all parts. The id and its memory are reused once the frames that may still draw the mesh have finished.
    void remove(MeshId mesh);
    const GpuMesh& mesh(MeshId id) const { return m_meshes[id]; }
    MeshId nextPart(MeshId id) const { return m_slots[id].nextPart; } // kInvalidMesh after the last
    u32 materialSlot(MeshId part) const { return m_slots[part].materialSlot; } // Submesh::material
    f32 uvDensity(MeshId part) const { return m_slots[part].uvDensity; } // widths of the texture per meter, on average
    // Replaces the culling sphere of all parts (deformed meshes cover more than their rest pose).
    // Instances pick it up when added or moved.
    void setBounds(MeshId id, const Sphere& sphere);
    // Identifies the contents of a mesh id: unique across pools, and different once the id is reused.
    u64 version(MeshId id) const { return m_slots[id].version; }
    // For features that rewrite a mesh's vertices on the GPU: call once per rewrite.
    void markDeformed(MeshId id) {
        for (; id != kInvalidMesh; id = m_slots[id].nextPart) ++m_slots[id].deformations;
    }
    u32 deformations(MeshId id) const { return m_slots[id].deformations; }
    u32 meshCapacity() const { return m_desc.maxMeshes; }
    struct Usage {
        u32 vertices, indices, meshes;
    };
    Usage used() const;
    // What fills the pool, by the names that add() was given: how many meshes of that name (parts and levels are not counted),
    // and their vertices. For finding what is never taken back.
    struct Share {
        Name name;
        u32 meshes = 0, vertices = 0;
    };
    Array<Share> census() const; // the most vertices first

    rhi::Buffer* vertexBuffer() const { return m_vertexBuffer; }
    rhi::Buffer* indexBuffer() const { return m_indexBuffer; }
    rhi::Buffer* meshBuffer() const { return m_meshBuffer; }
    rhi::Buffer* meshletBuffer() const { return m_meshletBuffer; }
    rhi::Buffer* meshletVertexBuffer() const { return m_meshletVertexBuffer; }
    rhi::Buffer* meshletTriangleBuffer() const { return m_meshletTriangleBuffer; }
    bool hasMeshlets() const { return m_desc.meshlets; }
    rhi::Buffer* rayNodeBuffer() const { return m_rayNodeBuffer; }
    rhi::Buffer* rayTriangleBuffer() const { return m_rayTriangleBuffer; }
    // The hierarchy over a part's simplified copy. False: it has none.
    bool rayMesh(MeshId part, u32& root, Aabb& bounds) const {
        root = static_cast<u32>(m_slots[part].rayNodes.offset);
        bounds = m_slots[part].rayBounds;
        return m_slots[part].rayNodes.valid();
    }

private:
    struct Slot {
        rhi::TlsfAllocator::Allocation vertices, indices, meshlets, meshletVertices, meshletTriangles, rayNodes, rayTriangles;
        Aabb rayBounds{};
        u64 version = 0;
        u32 deformations = 0;
        u32 materialSlot = 0;
        f32 uvDensity = 0.0f;
        MeshId nextPart = kInvalidMesh;
        Name name; // of the first part
        bool used = false;
    };
    struct Removed {
        Slot slot;
        MeshId id = kInvalidMesh;
        u64 frame = 0;
    };
    void releaseRemoved();
    void release(const Slot& slot, MeshId id);
    void addRayMesh(MeshId part, const geometry::Mesh& mesh, Span<const u32> indices);
    MeshId addRecord(const geometry::Mesh& mesh, Span<const u32> indices, u32 vertexOffset);

    rhi::Device* m_device = nullptr;
    Desc m_desc;
    rhi::Buffer* m_vertexBuffer = nullptr;
    rhi::Buffer* m_indexBuffer = nullptr;
    rhi::Buffer* m_meshBuffer = nullptr;
    rhi::Buffer* m_meshletBuffer = nullptr;
    rhi::Buffer* m_meshletVertexBuffer = nullptr;
    rhi::Buffer* m_meshletTriangleBuffer = nullptr;
    rhi::Buffer* m_rayNodeBuffer = nullptr;
    rhi::Buffer* m_rayTriangleBuffer = nullptr;
    rhi::TlsfAllocator m_rayNodeRanges, m_rayTriangleRanges;
    rhi::TlsfAllocator m_vertexRanges, m_indexRanges, m_meshletRanges, m_meshletVertexRanges, m_meshletTriangleRanges;
    Array<GpuMesh> m_meshes;
    Array<Slot> m_slots;
    Array<MeshId> m_freeIds;
    Array<Removed> m_removed; // oldest first
};

} // namespace nt::render
