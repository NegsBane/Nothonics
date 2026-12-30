#pragma once

#include <Nothonics/Runtime/Engine.h>

// Leads somebody somewhere: a row of soft lights along the ground, around all walls, with a light over the end of it. Where the end
// is far away in open country, a pillar of light stands there instead, which is seen from afar.
//
//   Guide guide;  guide.create(engine);
//   guide.lead(goal, 1.8f);                              // or guide.point(goal, 12.0f): the pillar
//   each frame:   if (guide.update(dt, feet, way, floor)) ...; // they are there: it has ended by itself
//
// It asks for the way again as they walk, and where the ground has changed. A light burns brighter now and then, one after the
// other, so that one sees which way it goes.
namespace nt::packs::places {

class Guide {
public:
    static constexpr f32 kApart = 1.5f;  // m from one light to the next
    static constexpr f32 kShows = 30.0f; // m of the way that are shown
    static constexpr f32 kSeen = 420.0f; // m: a pillar that is farther stands this far away, in its direction
    static constexpr u32 kMost = static_cast<u32>(kShows / kApart) + 1;
    // The points of the way from one place to another, from turn to turn, with both ends. False: there is none
    using Way = FunctionRef<bool(Vec3 from, Vec3 to, Array<Vec3>& points)>;
    using Floor = FunctionRef<f32(Vec3 at)>; // how high the ground is there

    void create(runtime::Engine& engine);
    void lead(Vec3 to, f32 reach);  // reach: so near to it they are there, m
    void point(Vec3 to, f32 reach); // only the pillar
    void end();                     // its lights go out
    void clear();                   // and are gone at once: for another level
    bool leads() const { return m_leads; }
    Vec3 goal() const { return m_to; }
    // True once: when they have got there
    bool update(f32 dt, Vec3 feet, Way way, Floor floor);

    u32 color = 0xFFB02E; // sRGB
    f32 snow = 0.0f;      // 0 to 1: how white the ground is. The lights have more color on it, or nobody would see them
    struct Light {
        i32 index = 0;     // from the end of the way: while that stays the same, a light stands still
        Vec3 at{};
        f32 bright = 0.0f; // 0 to 1
        bool wanted = false;
    };
    Span<const Light> lights() const { return m_lights.span(); }
    bool blocked() const { return m_blocked; } // there is no way: only the light over the end is shown

private:
    void show(f32 dt, Vec3 feet);

    runtime::Engine* m_engine = nullptr;
    render::EffectId m_effect = render::kInvalidEffect;
    Array<Light> m_lights;
    Array<Vec3> m_way;
    Vec3 m_to{}, m_asked{}, m_shown{}; // m_shown: where the light of the end stands
    f32 m_reach = 1.8f, m_due = 0.0f, m_time = 0.0f, m_long = 0.0f, m_end = 0.0f; // m_end: how much of the light over the end is there
    bool m_leads = false, m_far = false, m_blocked = false;
};

} // namespace nt::packs::places
