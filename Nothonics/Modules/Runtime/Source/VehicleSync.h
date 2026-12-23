#pragma once

#include "EntityTable.h"
#include "PhysicsSync.h"

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/Driving.h>

namespace nt::runtime {

// The WheeledVehicles: from the step after the one in which their bodies are made.
class VehicleSync {
public:
    VehicleSync(ecs::World& world, physics::World& physics, const PhysicsSync& bodies);

    void step(f32 dt); // before the bodies'
    void show();       // the wheels
    physics::Vehicle* find(Entity entity);

private:
    struct Record {
        Entity entity;
        physics::BodyId body;
        u32 version = 0;
        UniquePtr<physics::Vehicle> vehicle;
    };
    ecs::World& m_world;
    physics::World& m_physics;
    const PhysicsSync& m_bodies;
    EntityTable<Record> m_records;
    ecs::Query m_all;
};

} // namespace nt::runtime
