#pragma once

#include "EntityTable.h"

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Keeps the ground's colliders and renderers in step with the TerrainSurfaces.
class TerrainSync {
public:
    // Without a renderer: only colliders.
    TerrainSync(ecs::World& world, physics::World& physics, render::Renderer* renderer, const render::Scene* scene);
    ~TerrainSync();

    void update();
    void shiftOrigin(Vec3 offset); // of the heightfields
    Entity entityOf(physics::BodyId body) const;

private:
    struct Record {
        Entity entity;
        physics::BodyId body;
        render::TerrainRenderer* surface = nullptr;
    };
    void rebuild(Record& record, const TerrainSurface& terrain);
    void refresh(Record& record, const TerrainSurface& terrain);
    void release(Record& record);
    void setShape(Record& record, const TerrainSurface& terrain);

    ecs::World& m_world;
    physics::World& m_physics;
    render::Renderer* m_renderer;
    const render::Scene* m_scene;
    EntityTable<Record> m_records;
    Array<f32> m_heights; // scratch
    ecs::Query m_all, m_changed;
};

} // namespace nt::runtime
