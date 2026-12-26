#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Geometry/Optimize.h>
#include <Nothonics/Math/Packing.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Mesh.h>

namespace nt::render {

namespace {

// Limits of the mesh shader (Meshlet.slang).
constexpr u32 kMeshletVertices = 64;
constexpr u32 kMeshletTriangles = 124;
// Of the simplified copies for rays.
constexpr u32 kRayTriangles = 4096;

struct RayTriangle { // must match RayTriangle in RayScene.slang
    Vec3 corner;
    u32 uv0;
    Vec3 edge1;
    u32 uv1;
    Vec3 edge2;
    u32 uv2;
};
static_assert(sizeof(RayTriangle) == 48, "Must match RayTriangle in RayScene.slang");

// Merges the corners in each cell of a grid into one, and leaves out the triangles that this folds up. `corners`: the
// original ones of each triangle that is left; `positions`: where they are now.
void mergeInGrid(const geometry::Mesh& mesh, Span<const u32> indices, u32 cells, Array<u32>& corners, Array<Vec3>& positions) {
    Aabb box = Aabb::empty();
    for (u32 i : indices) {
        box.min = min(box.min, mesh.positions[i]);
        box.max = max(box.max, mesh.positions[i]);
    }
    const Vec3 size = box.max - box.min;
    const f32 cell = max(max(size.x, max(size.y, size.z)) / static_cast<f32>(cells), 1e-20f);
    struct Cell {
        Vec3 sum{};
        u32 count = 0;
    };
    Array<Cell> merged;
    HashMap<u64, u32> cellAt;
    Array<u32> ofCorner;
    ofCorner.resize(static_cast<u32>(indices.size()));
    for (u32 i = 0; i < ofCorner.size(); ++i) {
        const Vec3 p = mesh.positions[indices[i]];
        const Vec3 at = (p - box.min) / cell;
        const u64 key = static_cast<u64>(at.x) | (static_cast<u64>(at.y) << 20) | (static_cast<u64>(at.z) << 40);
        u32* found = cellAt.find(key);
        if (!found) {
            cellAt.set(key, merged.size());
            merged.push(Cell{});
            found = cellAt.find(key);
        }
        ofCorner[i] = *found;
        merged[*found].sum += p;
        ++merged[*found].count;
    }
    corners.clear();
    positions.clear();
    HashMap<u64, u32> seen; // triangles between the same three cells
    for (u32 i = 0; i + 2 < ofCorner.size(); i += 3) {
        const u32 a = ofCorner[i], b = ofCorner[i + 1], c = ofCorner[i + 2];
        if (a == b || b == c || a == c) continue;
        const u32 low = min(a, min(b, c)), high = max(a, max(b, c));
        const u64 key = static_cast<u64>(low) | (static_cast<u64>(a + b + c - low - high) << 21) | (static_cast<u64>(high) << 42);
        if (seen.find(key)) continue;
        seen.set(key, i);
        for (u32 k = 0; k < 3; ++k) {
            corners.push(indices[i + k]);
            const Cell& m = merged[ofCorner[i + k]];
            positions.push(m.sum / static_cast<f32>(m.count));
        }
    }
}

u32 packTangent(Vec3 t) { // as in Common.slang
    t = t / max(abs(t.x) + abs(t.y) + abs(t.z), 1e-20f);
    Vec2 e{t.x, t.y};
    if (t.z < 0.0f) e = Vec2{(1.0f - abs(t.y)) * (t.x >= 0.0f ? 1.0f : -1.0f), (1.0f - abs(t.x)) * (t.y >= 0.0f ? 1.0f : -1.0f)};
    const auto unorm = [](f32 v) { return static_cast<u32>(saturate(v * 0.5f + 0.5f) * 65535.0f + 0.5f); };
    return unorm(e.x) | (unorm(e.y) << 16);
}

Vec4 boundsOf(const geometry::Mesh& mesh, Span<const u32> indices) {
    Aabb box = Aabb::empty();
    for (u32 i : indices) {
        box.min = min(box.min, mesh.positions[i]);
        box.max = max(box.max, mesh.positions[i]);
    }
    const Vec3 center = (box.min + box.max) * 0.5f;
    f32 radius = 0.0f;
    for (u32 i : indices) radius = max(radius, lengthSquared(mesh.positions[i] - center));
    return Vec4{center, sqrt(radius)};
}

} // namespace

u32 packTint(Vec3 color, bool turned) {
    const auto taken = [](f32 c) { return static_cast<u32>((1.0f - sqrt(saturate(c))) * 1023.0f + 0.5f); };
    return taken(color.x) | taken(color.y) << 10 | taken(color.z) << 20 | (turned ? 1u << 31 : 0u);
}

void packVertices(const geometry::Mesh& source, Array<Vertex>& out) {
    const u32 count = source.vertexCount();
    const geometry::Mesh* mesh = &source;
    geometry::Mesh complete;
    if (source.normals.size() != count || source.tangents.size() != count) {
        complete = source;
        if (complete.normals.size() != count) geometry::generateNormals(complete);
        if (complete.uvs.size() != count) complete.uvs.resize(count);
        if (complete.tangents.size() != count) geometry::generateTangents(complete);
        mesh = &complete;
    }
    const bool uvs = mesh->uvs.size() == count, uvs2 = mesh->uvs2.size() == count, colors = mesh->colors.size() == count;
    out.resize(count);
    for (u32 v = 0; v < count; ++v) {
        out[v] = Vertex{mesh->positions[v], uvs ? mesh->uvs[v].x : 0.0f, mesh->normals[v], uvs ? mesh->uvs[v].y : 0.0f,
                        packTangent(mesh->tangents[v].xyz()), packTint(colors ? mesh->colors[v].xyz() : Vec3{1.0f}, mesh->tangents[v].w < 0.0f), uvs2 ? mesh->uvs2[v] : Vec2{}};
    }
}

// --- MeshPool ------------------------------------------------------------------------------------

bool MeshPool::initialize(rhi::Device* device, const Desc& desc) {
    m_device = device;
    m_desc = desc;
    auto buffer = [&](u64 size, rhi::BufferUsage usage, const char* name) {
        rhi::BufferDesc d;
        d.size = size;
        d.usage = usage;
        d.debugName = name;
        return rhi::createBuffer(device, d);
    };
    using U = rhi::BufferUsage;
    const U rtInput = rhi::deviceFeatures(device).rayQuery ? U::AccelerationStructureInput : U::None;
    m_vertexBuffer = buffer(static_cast<u64>(desc.maxVertices) * sizeof(Vertex), U::Storage | U::Vertex | rtInput, "Mesh vertices");
    m_indexBuffer = buffer(static_cast<u64>(desc.maxIndices) * 4, U::Index | U::Storage | rtInput, "Mesh indices");
    m_meshBuffer = buffer(static_cast<u64>(desc.maxMeshes) * sizeof(GpuMesh), U::Storage, "Mesh table");
    m_vertexRanges.reset(desc.maxVertices);
    m_indexRanges.reset(desc.maxIndices);
    m_meshes.resize(desc.maxMeshes);
    m_slots.resize(desc.maxMeshes);
    for (u32 i = desc.maxMeshes; i > 0; --i) m_freeIds.push(i - 1);
    if (desc.maxRayTriangles > 0) {
        m_rayNodeBuffer = buffer(static_cast<u64>(desc.maxRayTriangles) * sizeof(geometry::BvhNode), U::Storage, "Ray nodes");
        m_rayTriangleBuffer = buffer(static_cast<u64>(desc.maxRayTriangles) * sizeof(RayTriangle), U::Storage, "Ray triangles");
        m_rayNodeRanges.reset(desc.maxRayTriangles);
        m_rayTriangleRanges.reset(desc.maxRayTriangles);
        if (!m_rayNodeBuffer || !m_rayTriangleBuffer) return false;
    }
    if (desc.meshlets) {
        m_meshletBuffer = buffer(static_cast<u64>(desc.maxMeshlets) * sizeof(Meshlet), U::Storage, "Meshlets");
        m_meshletVertexBuffer = buffer(static_cast<u64>(desc.maxMeshlets) * kMeshletVertices * 4, U::Storage, "Meshlet vertices");
        m_meshletTriangleBuffer = buffer(static_cast<u64>(desc.maxMeshlets) * kMeshletTriangles * 4, U::Storage, "Meshlet triangles");
        m_meshletRanges.reset(desc.maxMeshlets);
        m_meshletVertexRanges.reset(static_cast<u64>(desc.maxMeshlets) * kMeshletVertices);
        m_meshletTriangleRanges.reset(static_cast<u64>(desc.maxMeshlets) * kMeshletTriangles);
    }
    return m_vertexBuffer && m_indexBuffer && m_meshBuffer;
}

void MeshPool::shutdown() {
    if (!m_device) return;
    rhi::Buffer* const buffers[] = {m_vertexBuffer, m_indexBuffer, m_meshBuffer, m_meshletBuffer, m_meshletVertexBuffer, m_meshletTriangleBuffer, m_rayNodeBuffer, m_rayTriangleBuffer};
    for (rhi::Buffer* b : buffers) {
        if (b) rhi::destroyBuffer(m_device, b);
    }
    m_device = nullptr;
}

void MeshPool::setBounds(MeshId id, const Sphere& sphere) {
    for (; id != kInvalidMesh; id = m_slots[id].nextPart) {
        for (MeshId level = id; level != kInvalidMesh; level = m_meshes[level].nextLod) {
            GpuMesh& record = m_meshes[level];
            record.sphere = Vec4{sphere.center, sphere.radius};
            rhi::uploadBuffer(m_device, m_meshBuffer, static_cast<u64>(level) * sizeof(GpuMesh), &record, sizeof(GpuMesh));
        }
    }
}

// A record with its own indices and meshlets; the caller links and uploads it.
MeshId MeshPool::addRecord(const geometry::Mesh& mesh, Span<const u32> indices, u32 vertexOffset) {
    if (m_freeIds.empty()) {
        NT_LOG_ERROR("Render", "Mesh pool full (%u meshes)", m_desc.maxMeshes);
        return kInvalidMesh;
    }
    Slot slot;
    slot.indices = m_indexRanges.allocate(indices.size());
    if (!slot.indices.valid()) return kInvalidMesh;
    const MeshId id = m_freeIds.back();
    m_freeIds.pop();
    rhi::uploadBuffer(m_device, m_indexBuffer, slot.indices.offset * 4, indices.data(), indices.size() * 4);

    GpuMesh& record = m_meshes[id];
    record = GpuMesh{};
    record.firstIndex = static_cast<u32>(slot.indices.offset);
    record.indexCount = static_cast<u32>(indices.size());
    record.vertexOffset = vertexOffset;
    record.vertexCount = mesh.vertexCount();
    record.nextLod = kInvalidMesh;
    record.sphere = boundsOf(mesh, indices);
    if (mesh.uvs.size() == mesh.positions.size()) {
        f64 area = 0.0, uvArea = 0.0;
        for (usize i = 0; i + 2 < indices.size(); i += 3) {
            const u32 a = indices[i], b = indices[i + 1], c = indices[i + 2];
            area += static_cast<f64>(length(cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a])));
            const Vec2 u = mesh.uvs[b] - mesh.uvs[a], v = mesh.uvs[c] - mesh.uvs[a];
            uvArea += static_cast<f64>(abs(u.x * v.y - u.y * v.x));
        }
        slot.uvDensity = area > 0.0 ? static_cast<f32>(sqrt(uvArea / area)) : 0.0f;
    }

    if (m_desc.meshlets) {
        geometry::Meshlets built;
        geometry::buildMeshlets(indices, mesh.positions.span(), built, kMeshletVertices, kMeshletTriangles);
        const u32 triangleCount = built.triangles.size() / 3;
        slot.meshlets = m_meshletRanges.allocate(built.meshlets.size());
        slot.meshletVertices = m_meshletVertexRanges.allocate(built.vertices.size());
        slot.meshletTriangles = m_meshletTriangleRanges.allocate(triangleCount);
        if (slot.meshlets.valid() && slot.meshletVertices.valid() && slot.meshletTriangles.valid()) {
            Array<Meshlet> meshlets;
            for (const geometry::Meshlet& m : built.meshlets) {
                meshlets.push(Meshlet{m.vertexOffset + static_cast<u32>(slot.meshletVertices.offset),
                                      m.triangleOffset + static_cast<u32>(slot.meshletTriangles.offset), m.vertexCount, m.triangleCount, m.sphere, m.cone});
            }
            Array<u32> triangles;
            triangles.resize(triangleCount);
            for (u32 t = 0; t < triangleCount; ++t) {
                const u8* k = built.triangles.data() + t * 3;
                triangles[t] = static_cast<u32>(k[0]) | (static_cast<u32>(k[1]) << 8) | (static_cast<u32>(k[2]) << 16);
            }
            rhi::uploadBuffer(m_device, m_meshletBuffer, slot.meshlets.offset * sizeof(Meshlet), meshlets.data(), meshlets.size() * sizeof(Meshlet));
            rhi::uploadBuffer(m_device, m_meshletVertexBuffer, slot.meshletVertices.offset * 4, built.vertices.data(), built.vertices.size() * 4);
            rhi::uploadBuffer(m_device, m_meshletTriangleBuffer, slot.meshletTriangles.offset * 4, triangles.data(), triangles.size() * 4);
            record.meshletOffset = static_cast<u32>(slot.meshlets.offset);
            record.meshletCount = meshlets.size();
        }
    }
    static Atomic<u64> versions{0};
    slot.version = versions.fetchAdd(1) + 1;
    slot.used = true;
    m_slots[id] = slot;
    return id;
}

// The hierarchy that rays without hardware search (RayScene.slang).
void MeshPool::addRayMesh(MeshId part, const geometry::Mesh& mesh, Span<const u32> indices) {
    Array<u32> corners;
    Array<Vec3> positions;
    for (u32 i : indices) {
        corners.push(i);
        positions.push(mesh.positions[i]);
    }
    for (u32 cells = 64; corners.size() > kRayTriangles * 3 && cells >= 4; cells = cells * 3 / 4) mergeInGrid(mesh, indices, cells, corners, positions);
    const u32 triangles = corners.size() / 3;
    if (triangles == 0) return;
    Array<Aabb> boxes;
    for (u32 t = 0; t < triangles; ++t) {
        const Vec3 a = positions[t * 3], b = positions[t * 3 + 1], c = positions[t * 3 + 2];
        boxes.push(Aabb{min(a, min(b, c)), max(a, max(b, c))});
    }
    geometry::Bvh bvh;
    bvh.build(boxes.span());
    Slot& slot = m_slots[part];
    slot.rayTriangles = m_rayTriangleRanges.allocate(triangles);
    slot.rayNodes = m_rayNodeRanges.allocate(bvh.nodes().size());
    if (!slot.rayTriangles.valid() || !slot.rayNodes.valid()) {
        NT_LOG_WARNING("Render", "No room for a mesh in the copies for rays (MeshPool::Desc::maxRayTriangles)");
        if (slot.rayTriangles.valid()) m_rayTriangleRanges.free(slot.rayTriangles);
        if (slot.rayNodes.valid()) m_rayNodeRanges.free(slot.rayNodes);
        slot.rayTriangles = slot.rayNodes = {};
        return;
    }
    const bool uvs = mesh.uvs.size() == mesh.positions.size();
    Array<RayTriangle> packed;
    packed.reserve(triangles);
    for (u32 t : bvh.primitives()) {
        const Vec3 a = positions[t * 3];
        u32 uv[3] = {};
        // Near 0, where halves are precise. All corners move by the same whole numbers.
        const Vec2 whole = uvs ? Vec2{floor(mesh.uvs[corners[t * 3]].x), floor(mesh.uvs[corners[t * 3]].y)} : Vec2{};
        for (u32 k = 0; k < 3 && uvs; ++k) {
            const Vec2 at = mesh.uvs[corners[t * 3 + k]] - whole;
            uv[k] = static_cast<u32>(floatToHalf(at.x)) | (static_cast<u32>(floatToHalf(at.y)) << 16);
        }
        packed.push(RayTriangle{a, uv[0], positions[t * 3 + 1] - a, uv[1], positions[t * 3 + 2] - a, uv[2]});
    }
    Array<geometry::BvhNode> nodes;
    for (const geometry::BvhNode& n : bvh.nodes()) nodes.push(n);
    const u32 firstNode = static_cast<u32>(slot.rayNodes.offset), firstTriangle = static_cast<u32>(slot.rayTriangles.offset);
    slot.rayBounds = Aabb{nodes[0].min, nodes[0].max};
    for (geometry::BvhNode& n : nodes) n.leftOrFirst += n.leaf() ? firstTriangle : firstNode;
    rhi::uploadBuffer(m_device, m_rayNodeBuffer, static_cast<u64>(firstNode) * sizeof(nodes[0]), nodes.data(), nodes.size() * sizeof(nodes[0]));
    rhi::uploadBuffer(m_device, m_rayTriangleBuffer, static_cast<u64>(firstTriangle) * sizeof(RayTriangle), packed.data(), packed.size() * sizeof(RayTriangle));
}

MeshId MeshPool::add(const geometry::Mesh& mesh, const char* name, Span<const geometry::MeshLod> lods) {
    releaseRemoved();
    if (mesh.indices.empty()) {
        NT_LOG_ERROR("Render", "%s has no triangles", name ? name : "A mesh");
        return kInvalidMesh;
    }
    Array<Vertex> vertices;
    packVertices(mesh, vertices);
    const rhi::TlsfAllocator::Allocation vertexRange = m_vertexRanges.allocate(vertices.size());
    const u32 vertexOffset = static_cast<u32>(vertexRange.offset);
    MeshId first = kInvalidMesh, last = kInvalidMesh;
    bool ok = vertexRange.valid();
    const Array<geometry::Submesh> submeshes = mesh.resolvedSubmeshes();
    for (u32 s = 0; s < submeshes.size() && ok; ++s) {
        const geometry::Submesh& submesh = submeshes[s];
        if (submesh.indexCount == 0) continue;
        const MeshId part = addRecord(mesh, {mesh.indices.data() + submesh.firstIndex, submesh.indexCount}, vertexOffset);
        ok = part != kInvalidMesh;
        if (!ok) break;
        m_slots[part].materialSlot = submesh.material;
        if (first == kInvalidMesh) first = part;
        else m_slots[last].nextPart = part;
        last = part;
        MeshId finer = part;
        Span<const u32> forRays{mesh.indices.data() + submesh.firstIndex, submesh.indexCount};
        for (const geometry::MeshLod& lod : lods) {
            // Without submeshes, all of it belongs to the only one.
            geometry::Submesh range{0, 0, 0};
            if (s < lod.submeshes.size()) range = lod.submeshes[s];
            else if (lod.submeshes.empty() && submeshes.size() == 1) range.indexCount = lod.indices.size();
            if (range.indexCount == 0) break;
            const MeshId level = addRecord(mesh, {lod.indices.data() + range.firstIndex, range.indexCount}, vertexOffset);
            ok = level != kInvalidMesh;
            if (!ok) break;
            m_meshes[level].lodError = max(lod.error, m_meshes[finer].lodError);
            m_meshes[finer].nextLod = level;
            finer = level;
            if (forRays.size() > kRayTriangles * 3) forRays = {lod.indices.data() + range.firstIndex, range.indexCount};
        }
        if (ok && m_desc.maxRayTriangles > 0) addRayMesh(part, mesh, forRays);
    }
    if (first == kInvalidMesh) ok = false;
    if (!ok) {
        const Usage usage = used();
        NT_LOG_ERROR("Render", "Mesh pool out of space for %s: %u of %u vertices, %u of %u indices, %u of %u meshes are used (MeshPool::Desc)", name ? name : "a mesh", usage.vertices, m_desc.maxVertices, usage.indices, m_desc.maxIndices,
                     usage.meshes, m_desc.maxMeshes);
        if (first == kInvalidMesh) {
            if (vertexRange.valid()) m_vertexRanges.free(vertexRange);
        } else {
            m_slots[first].vertices = vertexRange;
            remove(first);
        }
        return kInvalidMesh;
    }
    m_slots[first].vertices = vertexRange;
    rhi::uploadBuffer(m_device, m_vertexBuffer, vertexRange.offset * sizeof(Vertex), vertices.data(), vertices.size() * sizeof(Vertex));
    for (MeshId part = first; part != kInvalidMesh; part = m_slots[part].nextPart) {
        for (MeshId level = part; level != kInvalidMesh; level = m_meshes[level].nextLod) {
            m_meshes[level].sphere = m_meshes[part].sphere; // culling must not depend on the level
            rhi::uploadBuffer(m_device, m_meshBuffer, static_cast<u64>(level) * sizeof(GpuMesh), &m_meshes[level], sizeof(GpuMesh));
        }
    }
    return first;
}

MeshPool::Usage MeshPool::used() const {
    return {m_desc.maxVertices - static_cast<u32>(m_vertexRanges.freeBytes()), m_desc.maxIndices - static_cast<u32>(m_indexRanges.freeBytes()), m_desc.maxMeshes - m_freeIds.size()};
}

void MeshPool::remove(MeshId id) {
    if (id >= m_slots.size() || !m_slots[id].used) return;
    const u64 frame = rhi::frameNumber(m_device);
    while (id != kInvalidMesh) {
        const MeshId next = m_slots[id].nextPart;
        for (MeshId level = id; level != kInvalidMesh; level = m_meshes[level].nextLod) {
            m_removed.push(Removed{m_slots[level], level, frame});
            m_slots[level] = Slot{};
        }
        id = next;
    }
}

void MeshPool::release(const Slot& slot, MeshId id) {
    if (slot.vertices.valid()) m_vertexRanges.free(slot.vertices);
    if (slot.indices.valid()) m_indexRanges.free(slot.indices);
    if (slot.meshlets.valid()) m_meshletRanges.free(slot.meshlets);
    if (slot.meshletVertices.valid()) m_meshletVertexRanges.free(slot.meshletVertices);
    if (slot.meshletTriangles.valid()) m_meshletTriangleRanges.free(slot.meshletTriangles);
    if (slot.rayNodes.valid()) m_rayNodeRanges.free(slot.rayNodes);
    if (slot.rayTriangles.valid()) m_rayTriangleRanges.free(slot.rayTriangles);
    m_freeIds.push(id);
}

void MeshPool::releaseRemoved() {
    const u64 frame = rhi::frameNumber(m_device);
    u32 count = 0;
    while (count < m_removed.size() && frame >= m_removed[count].frame + rhi::kMaxFramesInFlight) {
        release(m_removed[count].slot, m_removed[count].id);
        ++count;
    }
    if (count == 0) return;
    for (u32 i = count; i < m_removed.size(); ++i) m_removed[i - count] = m_removed[i];
    m_removed.resize(m_removed.size() - count);
}

} // namespace nt::render
