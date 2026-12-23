#pragma once

#include <Nothonics/Physics/World.h>

namespace nt::physics {

// Holds a body where it was taken and pulls it along, as a hand or a mouse does: like a spring with a damper, as strong as
// the thing is heavy, so that it still hangs, swings and bumps into others.
//
//   if (pressed && world.raycast(eye, way, 100.0f, hit)) grab.take(world, hit.body, hit.position);
//   grab.goal = eye + way * hit.distance;   // each frame
//   grab.pull(world);                       // each fixed step, before the physics
class Grab {
public:
    bool take(const World& world, BodyId body, Vec3 at); // false: it is not dynamic
    void release() { m_body = {}; }
    bool holds(const World& world) const { return m_body.valid() && world.alive(m_body); }
    BodyId body() const { return m_body; }
    Vec3 place(const World& world) const; // where it is held now
    void pull(World& world);

    Vec3 goal{};           // where that place should be
    f32 stiffness = 90.0f; // 1/s^2
    f32 damping = 14.0f;   // 1/s

private:
    BodyId m_body;
    Vec3 m_grip{}; // on the body
};

struct BlastDesc {
    f32 radius = 5.0f;
    f32 speed = 11.0f; // that things get next to it, m/s, light and heavy ones alike
    f32 lift = 0.8f;   // it seems to come from this far below, so that things fly up
    QueryFilter filter{};
};
// An explosion: throws the dynamic bodies around away from it, less the farther they are.
void blast(World& world, Vec3 at, const BlastDesc& desc = {});

} // namespace nt::physics
