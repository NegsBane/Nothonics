#pragma once

#include "BreakableSync.h"
#include "EntityTable.h"
#include "PhysicsSync.h"

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/Sailing.h>

namespace nt::runtime {

// The SailingVessels: from the step on in which their bodies are there.
class VesselSync {
public:
    VesselSync(ecs::World& world, physics::World& physics, PhysicsSync& bodies, BreakableSync& breakables);

    void step(f32 dt); // before the bodies'
    void afterStep();  // holes where planks are gone
    physics::Vessel* find(Entity entity);
    // Where the insides of the ships are now (or are shown, while that is so).
    Span<const DryPlace> dry();

private:
    struct Record {
        Entity entity;
        physics::BodyId body;
        const physics::VesselDesc* desc = nullptr;
        UniquePtr<physics::Vessel> vessel;
        Array<bool> lost; // by piece
        u32 version = 0;
    };
    ecs::World& m_world;
    physics::World& m_physics;
    PhysicsSync& m_bodies;
    BreakableSync& m_breakables;
    EntityTable<Record> m_records;
    Array<DryPlace> m_dry;
    ecs::Query m_all;
};

} // namespace nt::runtime
