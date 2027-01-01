#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/Skinning.h>

#include "FeatureCommon.h"
#include "Skinning.deformVertices.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
u32 align16(u32 value) { return (value + 15) & ~15u; }
constexpr u32 kNone = 0xFFFFFFFFu;

u64 mixed(u64 key, const void* data, u64 bytes) {
    const u8* const from = static_cast<const u8*>(data);
    for (u64 i = 0; i + 8 <= bytes; i += 8) {
        u64 word;
        __builtin_memcpy(&word, from + i, 8);
        key = (key ^ word) * 0x9E3779B97F4A7C15ull, key ^= key >> 29;
    }
    if (const u64 rest = bytes % 8; rest > 0) {
        u64 word = 0;
        __builtin_memcpy(&word, from + bytes - rest, rest);
        key = (key ^ word) * 0x9E3779B97F4A7C15ull, key ^= key >> 29;
    }
    return key;
}
// All that the pass reads of a body: two with the same number are the same. It copies whole vertices from the rest pose, so the
// pictures on them and their colors count too, and the triangles, from which come tangents that the mesh does not have.
u64 shapeOf(const geometry::Mesh& mesh) {
    u64 key = mesh.vertexCount();
    const auto mix = [&](const auto& stream) { key = mixed(key ^ stream.size(), stream.data(), stream.size() * sizeof(stream[0])); };
    mix(mesh.positions), mix(mesh.normals), mix(mesh.tangents), mix(mesh.uvs), mix(mesh.uvs2), mix(mesh.colors), mix(mesh.joints), mix(mesh.weights), mix(mesh.indices);
    return key;
}

struct SkinPush {
    u32 sourceVertex;
    u32 destVertex;
    u32 vertexCount;
    u32 skinOffset;
    u32 jointOffset;
    u32 morphOffset;
    u32 morphCount;
    u32 weightOffset;
};
} // namespace

bool SkinningSystem::initialize(Renderer& renderer, Scene& scene, const Desc& desc) {
    m_device = renderer.device();
    m_scene = &scene;
    m_desc = desc;
    const BindGroupLayoutEntry entries[] = {
        bufferBinding(0, BindingType::StorageBuffer),         bufferBinding(1, BindingType::ReadOnlyStorageBuffer),
        bufferBinding(2, BindingType::ReadOnlyStorageBuffer), bufferBinding(3, BindingType::ReadOnlyStorageBuffer),
        bufferBinding(4, BindingType::ReadOnlyStorageBuffer),
    };
    m_layout = createBindGroupLayout(m_device, {entries, "Skinning"});
    BindGroupLayout* groups[] = {m_layout};
    m_pipelineLayout = createPipelineLayout(m_device, {groups, sizeof(SkinPush), "Skinning"});
    m_shader = createShaderModule(m_device, kSkinning_deformVertices, "deformVertices");
    m_pipeline = createComputePipeline(m_device, {m_pipelineLayout, m_shader, "Deform vertices"});
    BufferDesc buffer;
    buffer.usage = BufferUsage::Storage | BufferUsage::CopyDest;
    buffer.size = static_cast<u64>(max(desc.maxSkinnedVertices, 1u)) * 16;
    buffer.debugName = "Skin weights";
    m_skinBuffer = createBuffer(m_device, buffer);
    buffer.size = static_cast<u64>(max(desc.maxMorphDeltas, 1u)) * 32;
    buffer.debugName = "Morph deltas";
    m_morphBuffer = createBuffer(m_device, buffer);
    m_skinRanges.reset(desc.maxSkinnedVertices);
    m_morphRanges.reset(desc.maxMorphDeltas);
    if (!m_pipeline || !m_skinBuffer || !m_morphBuffer) {
        NT_LOG_ERROR("Render", "Skinning: GPU objects could not be created");
        shutdown();
        return false;
    }
    return true;
}

void SkinningSystem::shutdown() {
    if (!m_device) return;
    for (u32 i = 0; i < m_items.size(); ++i) {
        if (m_items[i].used) remove(i);
    }
    if (m_pipeline) destroyPipeline(m_device, m_pipeline);
    if (m_pipelineLayout) destroyPipelineLayout(m_device, m_pipelineLayout);
    if (m_layout) destroyBindGroupLayout(m_device, m_layout);
    if (m_shader) destroyShaderModule(m_device, m_shader);
    if (m_skinBuffer) destroyBuffer(m_device, m_skinBuffer);
    if (m_morphBuffer) destroyBuffer(m_device, m_morphBuffer);
    m_pipeline = nullptr;
    m_pipelineLayout = nullptr;
    m_layout = nullptr;
    m_shader = nullptr;
    m_skinBuffer = m_morphBuffer = nullptr;
    m_items.clear();
    m_sources.clear();
    m_free.clear();
    m_count = 0;
    m_device = nullptr;
}

DeformableId SkinningSystem::add(const geometry::Mesh& mesh, Span<const geometry::MorphShape> morphTargets, Span<const MaterialId> materials,
                                 const Mat4& transform, f32 boundsScale, Span<const geometry::MeshLod> lods, bool castShadows) {
    const u32 vertices = mesh.vertexCount();
    const bool skin = !mesh.joints.empty();
    if (skin && (mesh.joints.size() != vertices || mesh.weights.size() != vertices)) {
        NT_LOG_ERROR("Render", "Skinning: the mesh needs joints and weights for every vertex");
        return kInvalidDeformable;
    }
    Item item;
    if (skin && morphTargets.empty()) {
        const u64 key = shapeOf(mesh);
        u32 free = kNone;
        for (u32 i = 0; i < m_sources.size(); ++i) {
            if (m_sources[i].users == 0) free = i;
            else if (m_sources[i].key == key) item.source = i;
        }
        if (item.source != kNone) {
            Source& known = m_sources[item.source];
            ++known.users, item.rest = known.rest, item.skin = known.skin;
        } else {
            if (free == kNone) free = m_sources.size(), m_sources.emplace();
            m_sources[free].key = key; // in use once all of it is there
            item.source = free;
        }
    }
    const bool shared = item.rest != kInvalidMesh;
    if (skin && !shared) {
        item.skin = m_skinRanges.allocate(vertices);
        if (!item.skin.valid()) {
            NT_LOG_ERROR("Render", "Skinning: no room for the weights of %u more vertices, see SkinningSystem::Desc", vertices);
            return kInvalidDeformable;
        }
        // Pack: joints as 4 x 16 bits, weights normalized to 4 x unorm16.
        Array<u32> packed;
        packed.resize(vertices * 4);
        for (u32 v = 0; v < vertices; ++v) {
            const u16* j = mesh.joints[v].index;
            const f32 w[4] = {mesh.weights[v].x, mesh.weights[v].y, mesh.weights[v].z, mesh.weights[v].w};
            const f32 total = w[0] + w[1] + w[2] + w[3];
            const f32 scale = total > 0.0f ? 1.0f / total : 0.0f;
            u32 q[4];
            for (u32 k = 0; k < 4; ++k) q[k] = static_cast<u32>(clamp(w[k] * scale, 0.0f, 1.0f) * 65535.0f + 0.5f);
            if (total <= 0.0f) q[0] = 65535; // unweighted: follows joint 0
            packed[v * 4 + 0] = static_cast<u32>(j[0]) | (static_cast<u32>(j[1]) << 16);
            packed[v * 4 + 1] = q[0] | (q[1] << 16);
            packed[v * 4 + 2] = q[2] | (q[3] << 16);
            packed[v * 4 + 3] = static_cast<u32>(j[2]) | (static_cast<u32>(j[3]) << 16);
        }
        uploadBuffer(m_device, m_skinBuffer, item.skin.offset * 16, packed.data(), packed.size() * 4);
    }
    if (!morphTargets.empty()) {
        item.morphs = m_morphRanges.allocate(static_cast<u64>(vertices) * morphTargets.size());
        if (!item.morphs.valid()) {
            NT_LOG_ERROR("Render", "Skinning: out of morph target space");
            if (item.skin.valid()) m_skinRanges.free(item.skin);
            return kInvalidDeformable;
        }
        Array<Vec4> deltas;
        deltas.resize(vertices * morphTargets.size() * 2);
        for (u32 t = 0; t < morphTargets.size(); ++t) {
            const geometry::MorphShape& target = morphTargets[t];
            for (u32 v = 0; v < vertices; ++v) {
                const Vec3 p = v < target.positions.size() ? target.positions[v] : Vec3{};
                const Vec3 n = v < target.normals.size() ? target.normals[v] : Vec3{};
                deltas[(t * vertices + v) * 2 + 0] = Vec4{p, 0.0f};
                deltas[(t * vertices + v) * 2 + 1] = Vec4{n, 0.0f};
            }
        }
        uploadBuffer(m_device, m_morphBuffer, item.morphs.offset * 32, deltas.data(), deltas.size() * sizeof(Vec4));
        item.morphCount = morphTargets.size();
        item.morphWeights.resize(item.morphCount);
        for (f32& w : item.morphWeights) w = 0.0f;
    }
    // The rest pose (never drawn) and the copy the compute pass rewrites.
    MeshPool& pool = m_scene->meshes();
    if (!shared) item.rest = pool.add(mesh, "Deformable rest pose");
    item.drawn = pool.add(mesh, "Deformable", lods);
    if (item.rest == kInvalidMesh || item.drawn == kInvalidMesh) {
        if (item.drawn != kInvalidMesh) pool.remove(item.drawn);
        if (shared) {
            letGo(item.source);
        } else {
            if (item.rest != kInvalidMesh) pool.remove(item.rest);
            if (item.skin.valid()) m_skinRanges.free(item.skin);
        }
        if (item.morphs.valid()) m_morphRanges.free(item.morphs);
        return kInvalidDeformable;
    }
    if (!shared && item.source != kNone) m_sources[item.source].users = 1, m_sources[item.source].rest = item.rest, m_sources[item.source].skin = item.skin;
    Sphere bounds = mesh.boundingSphere();
    bounds.radius *= boundsScale;
    pool.setBounds(item.drawn, bounds);
    item.instance = m_scene->addInstance(item.drawn, materials, transform, castShadows);
    if (skin) m_scene->setFigure(item.instance);
    item.vertexCount = vertices;
    item.used = true;
    if (skin) {
        item.joints.resize(1);
        item.joints[0] = Mat4::identity();
    }
    DeformableId id;
    if (!m_free.empty()) {
        id = m_free.back();
        m_free.pop();
        m_items[id] = static_cast<Item&&>(item);
    } else {
        id = m_items.size();
        m_items.push(static_cast<Item&&>(item));
    }
    ++m_count;
    return id;
}

void SkinningSystem::letGo(u32 source) {
    Source& s = m_sources[source];
    if (s.users == 0 || --s.users > 0) return;
    m_scene->meshes().remove(s.rest);
    if (s.skin.valid()) m_skinRanges.free(s.skin);
    s = Source{};
}

void SkinningSystem::remove(DeformableId id) {
    if (id >= m_items.size() || !m_items[id].used) return;
    Item& item = m_items[id];
    m_scene->removeInstance(item.instance);
    m_scene->meshes().remove(item.drawn);
    if (item.source != kNone) {
        letGo(item.source);
    } else {
        m_scene->meshes().remove(item.rest);
        if (item.skin.valid()) m_skinRanges.free(item.skin);
    }
    if (item.morphs.valid()) m_morphRanges.free(item.morphs);
    item = Item{};
    m_free.push(id);
    --m_count;
}

DeformableId SkinningSystem::addShaped(const geometry::Mesh& mesh, Span<const MaterialId> materials, bool castShadows) {
    if (mesh.normals.size() != mesh.positions.size()) {
        NT_LOG_ERROR("Render", "Skinning: a shaped mesh needs normals");
        return kInvalidDeformable;
    }
    // One morph target, that says how the shape differs from the first one
    const geometry::MorphShape none{};
    const DeformableId id = add(mesh, Span<const geometry::MorphShape>(&none, 1), materials, Mat4::identity(), 1.0f, {}, castShadows);
    if (id == kInvalidDeformable) return id;
    Item& item = m_items[id];
    item.restPositions = mesh.positions;
    item.restNormals = mesh.normals;
    item.morphWeights[0] = 1.0f;
    return id;
}

void SkinningSystem::setShape(DeformableId id, Span<const Vec3> positions, Span<const Vec3> normals) {
    Item& item = m_items[id];
    if (item.restPositions.empty() || positions.size() != item.vertexCount || normals.size() != item.vertexCount) return;
    item.shape.resize(item.vertexCount * 2);
    Aabb box = Aabb::empty();
    for (u32 v = 0; v < item.vertexCount; ++v) {
        item.shape[v * 2] = Vec4{positions[v] - item.restPositions[v], 0.0f};
        item.shape[v * 2 + 1] = Vec4{normals[v] - item.restNormals[v], 0.0f};
        box.min = min(box.min, positions[v]);
        box.max = max(box.max, positions[v]);
    }
    m_scene->meshes().setBounds(item.drawn, Sphere{(box.min + box.max) * 0.5f, length(box.max - box.min) * 0.5f});
    m_scene->setTransform(item.instance, Mat4::identity()); // takes the bounds along
}

void SkinningSystem::setJointMatrices(DeformableId id, Span<const Mat4> matrices) {
    Item& item = m_items[id];
    const u32 count = static_cast<u32>(matrices.size());
    item.joints.resize(count);
    for (u32 i = 0; i < count; ++i) item.joints[i] = matrices[i];
    item.dualQuaternions = false;
}

void SkinningSystem::setJointDualQuats(DeformableId id, Span<const DualQuat> joints) {
    Item& item = m_items[id];
    const u32 count = static_cast<u32>(joints.size());
    item.joints.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const Quat &real = joints[i].real, &dual = joints[i].dual;
        item.joints[i].columns[0] = Vec4{real.x, real.y, real.z, real.w};
        item.joints[i].columns[1] = Vec4{dual.x, dual.y, dual.z, dual.w};
    }
    item.dualQuaternions = true;
}

void SkinningSystem::setMorphWeights(DeformableId id, Span<const f32> weights) {
    Item& item = m_items[id];
    for (u32 i = 0; i < item.morphWeights.size(); ++i) item.morphWeights[i] = i < weights.size() ? weights[i] : 0.0f;
}

void SkinningSystem::prepare(FeatureContext& context) {
    if (m_count == 0 || context.frameIndex == m_frame) return; // once for all views
    m_frame = context.frameIndex;
    // This frame's joint matrices and morph weights, then one dispatch per mesh.
    u32 joints = 0, weights = 0;
    for (Item& item : m_items) {
        if (!item.used) continue;
        if (!item.shape.empty()) {
            uploadBuffer(m_device, m_morphBuffer, item.morphs.offset * 32, item.shape.data(), item.shape.size() * sizeof(Vec4));
            item.shape.clear();
        }
        joints += item.joints.size();
        weights += item.morphWeights.size();
    }
    joints = min(max(joints, 1u), m_desc.maxJointsPerFrame);
    weights = min(max(weights, 1u), m_desc.maxMorphWeightsPerFrame);
    const TransientAllocation jointData = allocateTransient(m_device, joints * sizeof(Mat4), 256);
    const TransientAllocation weightData = allocateTransient(m_device, align16(weights * 4), 256);
    if (!jointData.cpu || !weightData.cpu) return;
    Mat4* jointOut = static_cast<Mat4*>(jointData.cpu);
    f32* weightOut = static_cast<f32*>(weightData.cpu);
    jointOut[0] = Mat4::identity();
    weightOut[0] = 0.0f;

    MeshPool& pool = m_scene->meshes();
    const BindGroupEntry entries[] = {
        bufferEntry(0, pool.vertexBuffer()),
        bufferEntry(1, m_skinBuffer),
        bufferEntry(2, m_morphBuffer),
        bufferEntry(3, jointData.buffer, jointData.offset, joints * sizeof(Mat4)),
        bufferEntry(4, weightData.buffer, weightData.offset, align16(weights * 4)),
    };
    BindGroup* group = createBindGroup(m_device, {m_layout, entries, "Skinning"});
    CommandList* cmd = context.commands;
    cmdBeginMarker(cmd, "Skinning");
    cmdBarrier(cmd, BufferBarrier{pool.vertexBuffer(), ResourceState::ShaderRead, ResourceState::ShaderReadWrite});
    cmdBindPipeline(cmd, m_pipeline);
    cmdBindGroup(cmd, 0, group);
    u32 jointCursor = 0, weightCursor = 0;
    for (const Item& item : m_items) {
        if (!item.used) continue;
        const bool skinned = item.skin.valid() && jointCursor + item.joints.size() <= joints;
        const bool morphed = item.morphCount > 0 && weightCursor + item.morphCount <= weights;
        SkinPush push{pool.mesh(item.rest).vertexOffset,
                      pool.mesh(item.drawn).vertexOffset,
                      item.vertexCount,
                      skinned ? static_cast<u32>(item.skin.offset) : 0xFFFFFFFFu,
                      jointCursor,
                      static_cast<u32>(item.morphs.offset) * 2,
                      (morphed ? item.morphCount : 0u) | (item.dualQuaternions ? 0x80000000u : 0u),
                      weightCursor};
        if (skinned) {
            for (u32 i = 0; i < item.joints.size(); ++i) jointOut[jointCursor + i] = item.joints[i];
            jointCursor += item.joints.size();
        }
        if (morphed) {
            for (u32 i = 0; i < item.morphCount; ++i) weightOut[weightCursor + i] = item.morphWeights[i];
            weightCursor += item.morphCount;
        }
        cmdPushConstants(cmd, push);
        cmdDispatch(cmd, (item.vertexCount + 63) / 64);
        pool.markDeformed(item.drawn);
    }
    cmdBarrier(cmd, BufferBarrier{pool.vertexBuffer(), ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
    cmdEndMarker(cmd);
    destroyBindGroup(m_device, group); // deferred until the GPU is done with it
}

} // namespace nt::render
