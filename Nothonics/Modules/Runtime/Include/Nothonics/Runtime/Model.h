#pragma once

// An imported model (glTF, OBJ) ready for use: its meshes, materials and textures are on the GPU, its
// skeletons and animations prepared. spawn() makes entities of its nodes, any number of times.
//
//   geometry::ModelData data;
//   geometry::importGltf(bytes, loader, data);
//   Model robot;
//   robot.create(data, &engine.scene(), loader);
//   Entity entity = robot.spawn(engine.world(), Transform::fromTranslation({0, 0, -5}));
//   robot.play(engine.world(), entity, robot.findAnimation("Walk"));

#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Geometry/Simplify.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

struct RenderMaterial; // Assets.h

struct ModelSettings {
    bool levelsOfDetail = true;       // makes coarser versions of the meshes for the distance
    f32 emissiveIntensity = 1000.0f;  // nits of an emissive color of 1
};

// The slow part of creating a model, which needs neither the GPU nor the main thread.
struct ModelPreparation {
    // By ModelData::textures: an image, or a texture that is ready for the GPU (from .dds and .ktx2 files and cooked
    // packages). Both are empty if it could not be read.
    Array<asset::Image> images;
    Array<asset::Texture> textures;
    Array<Array<geometry::MeshLod>> lods; // by ModelData::meshes
    String name; // of its file: what MeshPool::census() calls its meshes
};
// `load` reads textures in files of their own.
void prepareModel(const geometry::ModelData& data, geometry::ResourceLoader load, const ModelSettings& settings, ModelPreparation& out);

class Model {
public:
    Model() = default;
    ~Model() { destroy(); }
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    // Without a scene (headless) the entities have no renderers. Textures that cannot be read are left out with a
    // warning.
    bool create(const geometry::ModelData& data, render::Scene* scene, geometry::ResourceLoader load = &geometry::noResources,
                const ModelSettings& settings = {});
    bool create(const geometry::ModelData& data, render::Scene* scene, const ModelPreparation& prepared, const ModelSettings& settings = {});
    // The entities must be gone, or at least their renderers.
    void destroy();

    // A root entity with the nodes below it, by name (EntityName) and place.
    Entity spawn(ecs::World& world, const Transform& at = {}) const;

    static constexpr u32 kNoAnimation = 0xFFFFFFFFu;
    u32 animationCount() const { return m_animations.size(); }
    StringView animationName(u32 animation) const { return m_animations[animation].view(); }
    u32 findAnimation(StringView name) const; // kNoAnimation if there is none
    // Plays an animation on everything that spawn() returned `root` for; kNoAnimation stops at the rest pose.
    void play(ecs::World& world, Entity root, u32 animation, bool loops = true, f32 speed = 1.0f) const;

    // For Animators and JointAttachments: one skeleton per skin, and its animations.
    u32 skinCount() const { return m_skinCount; }
    const animation::Skeleton& skeleton(u32 skin) const { return m_rigs[skin]->skeleton; }
    const animation::Clip& clip(u32 skin, u32 animation) const { return *m_rigs[skin]->clips[animation]; }

    u32 materialCount() const { return m_materials.size(); }
    render::MaterialId material(u32 index) const { return m_materials[index]; }
    StringView materialName(u32 index) const { return index < m_materialNames.size() ? m_materialNames[index].view() : StringView(); }
    // Materials in files of their own (geometry::MaterialInfo::file), which ModelAsset uses; others are empty.
    asset::AssetHandle<RenderMaterial> materialFile(u32 index) const;
    Aabb bounds() const { return m_bounds; } // of the rest pose
    // Every node with its name and its place in the model, in the rest pose.
    void forEachNode(FunctionRef<void(StringView name, const Transform& place)> each) const;
    // The meshes that a skin deforms, with the names of their nodes, and their materials by Submesh::material.
    void forEachSkinnedPart(FunctionRef<void(StringView name, u32 skin, const geometry::Mesh& mesh, Span<const render::MaterialId> materials)> each) const;
    // The parts that are not deformed, for showing the model without entities: many times, for example. `place` is where the
    // part stands in the model.
    void forEachRigidPart(FunctionRef<void(render::MeshId mesh, Span<const render::MaterialId> materials, const Mat4& place)> each) const;

private:
    friend struct ModelLoader;
    // Something that plays animations: a skin, the nodes, or a mesh with morph targets.
    struct Rig {
        animation::Skeleton skeleton;
        Array<animation::KeyframeClip*> clips, onceClips; // looping, and not
    };
    struct Part {
        i32 node = -1;
        i32 rig = -1;                        // -1: rigid
        render::MeshId mesh = render::kInvalidMesh; // rigid
        const geometry::Mesh* deformed = nullptr;
        const geometry::MeshMorphs* morphs = nullptr;
        bool skinned = false;
        Array<render::MaterialId> materials;
    };
    struct Node {
        Name name;
        i32 parent = -1;
        Transform local;
    };
    bool addRig(const geometry::ModelData& data, i32 skin, i32 morphNode, Array<u32>* joints);

    render::Scene* m_scene = nullptr;
    Array<Node> m_nodes; // parents first
    Array<Part> m_parts;
    Array<Rig*> m_rigs; // the skins', then others
    u32 m_skinCount = 0;
    i32 m_nodeRig = -1; // moves the nodes
    Array<i32> m_nodeOfJoint;
    Array<String> m_animations;
    Array<geometry::Mesh*> m_deformed;
    Array<geometry::MeshMorphs*> m_morphs;
    Array<render::MeshId> m_meshes;
    Array<render::MaterialId> m_materials;
    Array<Name> m_materialNames;
    Array<asset::AssetHandle<RenderMaterial>> m_materialFiles;
    Array<render::TextureId> m_textures;
    Aabb m_bounds = Aabb::empty();
    // From a job, for create() on the main thread
    struct Import {
        geometry::ModelData data;
        ModelPreparation prepared;
    };
    UniquePtr<Import> m_import;
};

// On the root of a spawned model.
struct ModelInstance {
    const Model* model = nullptr;
    Array<Entity> nodes; // by the model's node numbers; parents first
    Array<Entity> rigs;  // the entities with the AnimationPlayers
};

// The entity with this EntityName at or below `root`, or null.
Entity findByName(const ecs::World& world, Entity root, StringView name);

} // namespace nt::runtime
