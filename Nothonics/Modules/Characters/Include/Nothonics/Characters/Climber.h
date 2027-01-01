#pragma once

#include <Nothonics/Characters/Humanoid.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::characters {

// Hands and feet of somebody on a runtime::Ladder that says where its rungs are. Each goes from one rung to the next as the body
// comes past it, hand over hand, and stays on it in between, also when they stop half way. Above the last rung the hands hold the
// rails, as far up as those stand, and let go as the body steps past them; the feet go onto the floor.
class Climber {
public:
    Lengths built; // whose arms and legs they are
    void reset() {
        const Lengths whose = built;
        *this = {}, built = whose;
    }
    // Each frame. ladder: null when they are on none. place: from the ladder's space into that of the body, which is a grown human's with
    // the feet at the origin; size: how large they are in truth. over: between ladder and floor, on their feet. shown: the joints
    // as last drawn, from which the hands set out.
    void update(f32 dt, const runtime::Ladder* ladder, const Transform& place, f32 size, bool over, Span<const Transform> shown);
    // The whole body, over the pose of somebody who stands or walks
    void pose(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model);
    // Only arms and legs again, after others have changed the pose
    void holdOn(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;

    f32 hands() const { return max(m_limbs[0].weight, m_limbs[1].weight); } // 0 to 1: how much they are on the ladder
    bool climbs() const { return m_body > 0.0f || hands() > 0.0f || m_limbs[2].weight > 0.0f; }
    // Limbs: the left and the right hand, the left and the right foot. True while it bears weight: `at`, where, from the body
    bool holds(u32 limb, Vec3& at) const;

private:
    enum class On : u8 { Rung, Rail, Ground }; // ground: also the floor above
    struct Hold {
        Vec3 at{}; // in the ladder's space
        On on = On::Rung;
    };
    struct Limb {
        i32 index = 0;          // of the rung; those beyond the last one count on along the rails
        Vec3 from{};            // in the ladder's space
        On was = On::Rung;
        f32 t = 1.0f, lasts = 0.2f, weight = 0.0f;
        bool holds = false;
        Vec3 at{};              // now, from the body
        Hold to;
    };
    Hold holdOf(u32 limb, i32 index, Vec3 feet, f32 size) const;
    Vec3 onRails(f32 y) const { return m_ladder.rung + m_ladder.next * ((y - m_ladder.rung.y) / m_ladder.next.y); }

    runtime::Ladder m_ladder;
    Transform m_place;          // from its space into the body's
    Vec3 m_ahead{0, 0, -1};     // which way one looks on it, in its space
    f32 m_size = 1.0f, m_height = 0.0f, m_body = 0.0f, m_bend = 0.0f, m_phase = 0.0f, m_follows = 1.0f;
    bool m_started = false;
    Limb m_limbs[4];
};

} // namespace nt::characters
