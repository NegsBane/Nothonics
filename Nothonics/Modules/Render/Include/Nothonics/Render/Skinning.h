#pragma once

// GPU mesh deformation: skinned meshes (linear blend or dual quaternion skinning, up to four joints per
// vertex) and morph targets. Each deformable mesh is an ordinary scene instance whose vertices a compute pass
// rewrites every frame from the rest pose, before culling and drawing; every render path, shadows
// and the screen-space effects see the deformed mesh.
//
//   SkinningSystem skinning;
//   skinning.initialize(renderer, scene);
//   renderer.addFeature(&skinning);
//   DeformableId body = skinning.add(mesh, morphShapes, material, transform);
//   each frame: skinning.setJointMatrices(body, matrices); skinning.setMorphWeights(body, weights);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Geometry/Model.h>
#include <Nothonics/Math/DualQuaternion.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/Render/Scene.h>
#include <Nothonics/RHI/TlsfAllocator.h>

namespace nt::render {

class Renderer;

using DeformableId = u32;
inline constexpr DeformableId kInvalidDeformable = 0xFFFFFFFFu;

class SkinningSystem : public RenderFeature {
public:
    struct Desc {
        u32 maxSkinnedVertices = 1u << 20;
        u32 maxMorphDeltas = 1u << 22; // target vertices (each a position and a normal delta)
        u32 maxJointsPerFrame = 1u << 14;
        u32 maxMorphWeightsPerFrame = 1u << 12;
    };

    bool initialize(Renderer& renderer, Scene& scene, const Desc& desc);
    bool initialize(Renderer& renderer, Scene& scene) { return initialize(renderer, scene, Desc{}); }
    void shutdown();

    // Adds `mesh` (rest pose, with joints and weights if it is skinned) and its morph shapes as an instance
    // of the scene. boundsScale enlarges the culling sphere to cover animated poses.
    DeformableId add(const geometry::Mesh& mesh, Span<const geometry::MorphShape> morphs, Span<const MaterialId> materials, const Mat4& transform,
                     f32 boundsScale = 2.0f, Span<const geometry::MeshLod> lods = {}, bool castShadows = true);
    DeformableId add(const geometry::Mesh& mesh, Span<const geometry::MorphShape> morphs, MaterialId material, const Mat4& transform,
                     f32 boundsScale = 2.0f) {
        return add(mesh, morphs, Span<const MaterialId>(&material, 1), transform, boundsScale);
    }
    void remove(DeformableId id);

    // Meshes whose shape the program makes itself, each frame if it likes: cloth, soft bodies. Placed in the world.
    DeformableId addShaped(const geometry::Mesh& mesh, Span<const MaterialId> materials, bool castShadows = true);
    // One position and normal for each vertex.
    void setShape(DeformableId id, Span<const Vec3> positions, Span<const Vec3> normals);

    // Skinning matrices in object space (joint transform times inverse bind matrix), one per joint.
    void setJointMatrices(DeformableId id, Span<const Mat4> matrices);
    // The same as dual quaternions: twisting joints keep their volume, but cannot scale. The last of the
    // two calls decides how the mesh is skinned.
    void setJointDualQuats(DeformableId id, Span<const DualQuat> joints);
    void setMorphWeights(DeformableId id, Span<const f32> weights);
    InstanceId instance(DeformableId id) const { return m_items[id].instance; }
    u32 count() const { return m_count; }

    void prepare(FeatureContext& context) override;

private:
    // What bodies of the same shape have in common: the vertices at rest and their weights. A crowd of guards has them once
    struct Source {
        u64 key = 0;
        u32 users = 0;
        MeshId rest = kInvalidMesh;
        rhi::TlsfAllocator::Allocation skin;
    };
    void letGo(u32 source);
    struct Item {
        bool used = false;
        u32 source = 0xFFFFFFFFu; // of m_sources; none: the rest pose and the weights are its own
        MeshId rest = kInvalidMesh;
        MeshId drawn = kInvalidMesh;
        InstanceId instance = kInvalidId;
        u32 vertexCount = 0;
        rhi::TlsfAllocator::Allocation skin;
        rhi::TlsfAllocator::Allocation morphs;
        u32 morphCount = 0;
        Array<Mat4> joints; // or dual quaternions in the first two columns
        bool dualQuaternions = false;
        Array<f32> morphWeights;
        Array<Vec3> restPositions, restNormals; // of shaped ones
        Array<Vec4> shape;                      // what to add to them, not yet on the GPU
    };

    Array<Source> m_sources;
    rhi::Device* m_device = nullptr;
    Scene* m_scene = nullptr;
    Desc m_desc;
    rhi::BindGroupLayout* m_layout = nullptr;
    rhi::PipelineLayout* m_pipelineLayout = nullptr;
    rhi::ShaderModule* m_shader = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    rhi::Buffer* m_skinBuffer = nullptr;
    rhi::Buffer* m_morphBuffer = nullptr;
    rhi::TlsfAllocator m_skinRanges;
    rhi::TlsfAllocator m_morphRanges;
    Array<Item> m_items;
    Array<DeformableId> m_free;
    u32 m_count = 0;
    u64 m_frame = ~0ull;
};

} // namespace nt::render
