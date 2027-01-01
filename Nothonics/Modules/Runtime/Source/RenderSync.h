#pragma once

#include "AnimationSync.h"

#include <Nothonics/Render/Effects.h>
#include <Nothonics/Render/Skinning.h>

namespace nt::runtime {

// Keeps the renderer's scene in step with the entities, and draws their cameras' pictures.
class RenderSync {
public:
    struct Systems {
        render::Renderer& renderer;
        render::Scene& scene;
        render::SkinningSystem& skinning;
        render::ParticleSystem& particles;
        render::ParticleEffects& effects;
        render::SpriteBatch& sprites;
        render::Lighting2D& lighting2D;
    };
    RenderSync(ecs::World& world, const Systems& systems, const AnimationSync& animations);
    ~RenderSync();

    // From the components and WorldTransforms to the scene.
    void update();
    // Probes, cameras, then sprites. The target is in `state` before and after.
    void render(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state, LinearColor clearColor, f64 dt);

    render::InstanceId instanceOf(Entity entity) const;
    render::ViewId viewOf(Entity camera) const;

private:
    struct MeshRecord {
        Entity entity;
        render::InstanceId instance = render::kInvalidId;
        render::MeshId mesh = render::kInvalidMesh;
        bool castShadows = true;
    };
    struct SkinnedRecord {
        Entity entity;
        render::DeformableId deformable = render::kInvalidDeformable;
        const geometry::Mesh* mesh = nullptr;
        bool castShadows = true;
        f32 boundsScale = 0.0f;
        u32 revision = 0;
    };
    struct LightRecord {
        Entity entity;
        render::LightId light = render::kInvalidId;
    };
    struct DecalRecord {
        Entity entity;
        render::DecalId decal = render::kInvalidId;
    };
    struct EmitterRecord {
        Entity entity;
        render::EmitterId emitter = render::kInvalidEmitter;
        u32 capacity = 0;
    };
    struct EffectRecord {
        Entity entity;
        render::EffectId effect = render::kInvalidEffect;
        const render::EffectDesc* desc = nullptr;
        bool playing = false;
    };
    struct CameraRecord {
        Entity entity;
        render::ViewId view = render::kInvalidId;
    };
    struct ProbeRecord {
        Entity entity;
    };

    void updateMeshes();
    void updateSkinned();
    void updateLights();
    void updateDecals();
    void updateEmitters();
    void updateEffects();
    void updateProbes();
    void updateCameras();
    void drawSprites(rhi::CommandList* commands, rhi::Texture* target, bool clear, LinearColor clearColor);

    ecs::World& m_world;
    Systems m_systems;
    const AnimationSync& m_animations;
    EntityTable<MeshRecord> m_meshes;
    EntityTable<SkinnedRecord> m_skinned;
    EntityTable<LightRecord> m_lights;
    EntityTable<DecalRecord> m_decals;
    EntityTable<EmitterRecord> m_emitters;
    EntityTable<EffectRecord> m_effects;
    EntityTable<ProbeRecord> m_probes;
    EntityTable<CameraRecord> m_cameras;
    ecs::Query m_allMeshes, m_changedMeshes, m_movedMeshes;
    ecs::Query m_allSkinned, m_changedSkinned;
    ecs::Query m_allLights, m_changedLights, m_movedLights, m_suns;
    ecs::Query m_allDecals, m_changedDecals, m_movedDecals;
    ecs::Query m_allEmitters, m_changedEmitters, m_movedEmitters;
    ecs::Query m_allEffects;
    ecs::Query m_allProbes, m_allCameras, m_sprites, m_cameras2D;
    ecs::Query m_tiles, m_lights2D, m_casters2D;
    f64 m_time = 0.0;
    Array<render::RenderView> m_views;
    Array<DualQuat> m_dualQuats;
};

} // namespace nt::runtime
