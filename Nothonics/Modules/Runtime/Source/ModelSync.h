#pragma once

#include "EntityTable.h"

#include <Nothonics/Core/Function.h>
#include <Nothonics/Runtime/Assets.h>

namespace nt::runtime {

// Keeps the entities of ModelAssets in step with the assets.
class ModelSync {
public:
    ModelSync(ecs::World& world, render::Scene* scene);
    render::Scene* scene() const { return m_scene; } // null: headless
    void update();
    // Destroys all entities that were made from the model.
    void forget(const Model& model);
    // The world is about to go.
    void stop();
    Entity rootOf(Entity entity) const;
    Delegate<void(const Model&)> forgotten; // others that show models without entities

private:
    struct Record {
        Entity entity;
        Entity root;
        const Model* model = nullptr;
        Name animation;
        bool loops = true;
        f32 speed = 1.0f;
        Array<render::MaterialId> materials; // from the component
    };
    void removeRoot(Record& record);
    void applyMaterials(Record& record, const ModelAsset& asset, bool spawned);

    ecs::World* m_world;
    render::Scene* m_scene;
    ecs::Query m_assets, m_instances;
    EntityTable<Record> m_records;
};

// `models` must outlive the assets.
void registerLoaders(asset::AssetManager& assets, ModelSync& models);

} // namespace nt::runtime
