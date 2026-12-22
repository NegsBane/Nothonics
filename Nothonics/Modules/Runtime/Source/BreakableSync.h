#pragma once

#include "EntityTable.h"

#include <Nothonics/Runtime/Breakable.h>

namespace nt::runtime {

// Bodies and pieces of Breakable entities.
class BreakableSync {
public:
    BreakableSync(ecs::World& world, physics::World& physics);

    void beforeStep();
    void afterStep(f32 dt);
    void show(f32 alpha); // pieces between the last two steps
    void shiftOrigin(Vec3 offset);
    physics::Destructible* find(Entity entity);
    Entity entityOf(physics::BodyId body) const;

private:
    struct Piece {
        Entity entity;
        Transform previous, current;
    };
    struct Record {
        Entity entity;
        const BreakableModel* model = nullptr;
        UniquePtr<physics::Destructible> thing;
        Array<Piece> pieces; // once it is broken
        Transform previous, current; // of the whole
        Transform written;
    };
    void breakUp(Record& record);
    void place(Entity entity, const Transform& world);

    ecs::World& m_world;
    physics::World& m_physics;
    EntityTable<Record> m_records;
    ecs::Query m_all, m_changed;
};

} // namespace nt::runtime
