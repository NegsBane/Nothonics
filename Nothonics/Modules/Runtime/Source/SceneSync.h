#pragma once

#include "EntityTable.h"

#include <Nothonics/Core/Function.h>
#include <Nothonics/Runtime/SceneFile.h>

namespace nt::runtime {

// Keeps the entities of SceneAssets in step with the scenes.
class SceneSync {
public:
    SceneSync(ecs::World& world, const ComponentTypes& types);
    const ComponentTypes& types() const { return m_types; }
    void update();
    void stop(); // the world is about to go
    Entity rootOf(Entity entity) const;
    Delegate<void(Entity owner, Entity root)> made;

private:
    struct Record {
        Entity entity;
        Entity root;
        const SceneData* scene = nullptr;
        u32 version = 0;
    };
    ecs::World* m_world;
    const ComponentTypes& m_types;
    ecs::Query m_assets;
    EntityTable<Record> m_records;
};

// `scenes` must outlive the assets.
void registerLoaders(asset::AssetManager& assets, SceneSync& scenes);

} // namespace nt::runtime
