#pragma once

#include "EntityTable.h"

#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/UI/UiRenderer.h>
#include <Nothonics/UI/View.h>

namespace nt::runtime {

// Makes what the components with assets stand for (Assets.h), and again when the assets change.
class AssetSync {
public:
    // Null: headless
    AssetSync(ecs::World& world, render::Renderer* renderer, render::Scene* scene, render::SpriteBatch* sprites, render::ParticleEffects* effects, ui::UiRenderer* ui, rhi::Device* device);
    ~AssetSync();
    // After AssetManager::update. `fixedSteps`: how many there have been.
    void update(u64 fixedSteps);
    // The world is about to go.
    void stop();

    render::Renderer* renderer() const { return m_renderer; }
    render::Scene* scene() const { return m_scene; }
    render::SpriteBatch* sprites() const { return m_sprites; }
    render::ParticleEffects* effects() const { return m_effectSystem; }
    ui::UiRenderer* ui() const { return m_ui; } // null without a GPU or an interface
    rhi::Device* device() const { return m_device; }
    ui::View* layoutOf(Entity entity);

    // What an asset leaves behind when it is unloaded: used until the entities have changed.
    void retire(physics::ShapeData&& shape);
    void retireMaterial(render::MaterialId id);
    void retireShader(render::MaterialShaderId id); // when the last material that uses it is gone

private:
    struct Record {
        Entity entity;
        const void* asset = nullptr; // what it was made from
        const void* second = nullptr;
        u32 version = 0;
        u32 tick = 0; // of the component's last change
        UniquePtr<GroundAsset> terrain;
        UniquePtr<ui::View> view;
        const void* shownAsset = nullptr; // what the view was loaded from
        u32 shownVersion = 0;
    };
    struct SharedMesh {
        PrimitiveShape shape;
        Vec3 size;
        render::MeshId mesh;
    };
    struct Retired {
        UniquePtr<physics::ShapeData> shape;
        UniquePtr<GroundAsset> terrain;
        render::MaterialId material = render::kInvalidId;
        u32 updates = 0;
        u64 fixedSteps = 0;
    };
    template <typename Component>
    struct Table {
        ecs::Query query;
        EntityTable<Record> records;
    };
    // make(entity, component, record) for each entity whose component or assets are new; versions(component, record)
    // says whether everything is there, and puts it into the record.
    template <typename Component, typename Find, typename Make, typename Release>
    void sync(Table<Component>& table, Find&& find, Make&& make, Release&& release);
    render::MeshId meshOf(const Primitive& primitive);

    ecs::World* m_world;
    render::Renderer* m_renderer;
    render::Scene* m_scene;
    render::SpriteBatch* m_sprites;
    render::ParticleEffects* m_effectSystem;
    ui::UiRenderer* m_ui;
    rhi::Device* m_device;
    Table<Primitive> m_primitives;
    Table<SpriteAsset> m_spriteAssets;
    Table<ColliderAsset> m_colliders;
    Table<AnimationAsset> m_animations;
    Table<TerrainAsset> m_terrains;
    Table<EffectAsset> m_effects;
    Table<NavMeshAsset> m_navMeshes;
    Table<UiLayoutAsset> m_layouts;
    Array<SharedMesh> m_meshes; // kept: there are few
    render::MaterialId m_gray = render::kInvalidId;
    Array<Retired> m_retired;
    Array<render::MaterialShaderId> m_retiredShaders;
    u64 m_fixedSteps = 0;
};

// `sync` must outlive the assets.
void registerLoaders(asset::AssetManager& assets, AssetSync& sync);

} // namespace nt::runtime
