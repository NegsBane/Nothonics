#pragma once

#include "EntityTable.h"

#include <Nothonics/Physics/ForceFields.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// The WaterSurfaces: a fluid for the bodies and the picture of it, with the same waves at the same time.
class WaterSync {
public:
    // Without a renderer things only swim.
    WaterSync(ecs::World& world, physics::ForceFields& fields, render::Renderer* renderer);
    ~WaterSync();

    void step();                              // before the bodies'
    void show(f32 alpha, f32 stepSeconds);    // between the last two steps
    void shiftOrigin(Vec3 offset);

private:
    struct Record {
        Entity entity;
        SeaState sea;
        WaterWave waves[kMaxWaves];
        bool made = false; // the waves, of `sea`
        u32 field = ~0u, drawn = ~0u;
    };
    Record& recordOf(Entity entity, const WaterSurface& water);
    void sweep();

    ecs::World& m_world;
    physics::ForceFields& m_fields;
    render::Renderer* m_renderer;
    render::WaterRenderer m_water; // from the first water on
    bool m_ready = false, m_failed = false;
    Vec3 m_origin{};
    EntityTable<Record> m_records;
    ecs::Query m_all;
};

} // namespace nt::runtime
