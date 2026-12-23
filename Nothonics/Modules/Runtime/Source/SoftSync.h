#pragma once

#include "EntityTable.h"

#include <Nothonics/Render/Skinning.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Steps and draws the cloth and soft bodies of the entities.
class SoftSync {
public:
    // Without a renderer they only move.
    SoftSync(ecs::World& world, physics::World& physics, render::Scene* scene, render::SkinningSystem* skinning);
    ~SoftSync();

    void step(f32 dt);
    void show(f32 alpha); // between the last two steps
    void shiftOrigin(Vec3 offset);

private:
    struct Record {
        Entity entity;
        const physics::Deformable* body = nullptr;
        const geometry::Mesh* mesh = nullptr;
        u32 version = 0; // of the body
        bool castShadows = true;
        render::DeformableId drawn = render::kInvalidDeformable;
        geometry::Mesh own;   // if the entity has none
        Array<Vec3> previous; // positions before the last step
    };
    void release(Record& record);

    ecs::World& m_world;
    physics::World& m_physics;
    render::Scene* m_scene;
    render::SkinningSystem* m_skinning;
    EntityTable<Record> m_records;
    ecs::Query m_all;
    Array<Vec3> m_positions, m_normals, m_particles;
};

} // namespace nt::runtime
