#pragma once

#include "EntityTable.h"

#include <Nothonics/Physics/ForceFields.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Runtime/Sailing.h>

namespace nt::runtime {

// The WaterSurfaces: a fluid for the bodies and the picture of it, with the same waves at the same time.
class WaterSync {
public:
    // Without a renderer things only swim.
    WaterSync(ecs::World& world, physics::ForceFields& fields, render::Renderer* renderer, const render::Scene* scene);
    ~WaterSync();

    void step(f32 dt);                        // before the bodies'
    void foam(const FoamRing& ring);
    void ring(const WaterRipple& ripple);
    // Between the last two steps, but for the insides of ships, where they are shown.
    void show(f32 alpha, f32 stepSeconds, Span<const DryPlace> dry);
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
    void leaveWakes(f32 dt);

    struct Mark { // of foam: a line, from its older to its newer end
        Vec2 from, to;
        f32 width, spreads, strength, seconds;
        f32 ageFrom = 0.0f, ageTo = 0.0f;
        bool hollow = false;
    };
    struct Trail {
        Entity entity;
        u32 mark = ~0u; // that still grows
        Vec2 at{};
    };
    void forgetMark(u32 index);

    ecs::World& m_world;
    physics::ForceFields& m_fields;
    render::Renderer* m_renderer;
    const render::Scene* m_scene; // whose materials may be water
    render::WaterRenderer m_water; // from the first water on
    bool m_ready = false, m_failed = false;
    Vec3 m_origin{};
    EntityTable<Record> m_records;
    ecs::Query m_all, m_wakes;
    Array<Mark> m_marks;
    struct Ripple {
        WaterRipple what;
        f32 age = 0.0f;
    };
    Array<Ripple> m_ripples;
    EntityTable<Trail> m_trails;
};

} // namespace nt::runtime
