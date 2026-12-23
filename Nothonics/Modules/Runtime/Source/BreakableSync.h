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
    void show(f32 alpha); // everything between the last two steps,
    void restore();       // and back
    bool shownAt(Entity entity, f32 alpha, Transform& out) const;
    Entity pieceOf(Entity whole, u32 index) const; // null before it is broken
    u32 mend(Entity whole, Span<const u32> pieces, Span<const render::MaterialId> materials);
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
        Transform written, saved;
        bool shown = false;
    };
    void breakUp(Record& record);
    Entity makePiece(const Record& record, u32 index, Span<const render::MaterialId> materials);
    void place(Entity entity, const Transform& world);

    ecs::World& m_world;
    physics::World& m_physics;
    EntityTable<Record> m_records;
    ecs::Query m_all, m_changed;
};

} // namespace nt::runtime
