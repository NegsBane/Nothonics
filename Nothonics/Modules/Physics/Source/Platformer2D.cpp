#include <Nothonics/Physics/Platformer2D.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::physics {

bool Platformer2D::standsOn(const World2D& world, BodyId body, RayHit2D* hit) const {
    RayHit2D found;
    QueryFilter filter;
    filter.ignore = body;
    const bool stands = world.shapeCast(Shape2D::makeCircle(settings.footRadius, settings.foot), Pose2D{world.position(body), {1, 0}}, {0, -settings.depth}, found, filter) && found.normal.y > settings.steepest;
    if (stands && hit) *hit = found;
    return stands;
}

Platformer2D::Happened Platformer2D::update(World2D& world, BodyId body, f32 run, bool held, f32 dt) {
    Happened now;
    Vec2 v = world.velocity(body);
    const bool before = m_grounded;
    RayHit2D hit;
    // Not while they go up through a plank
    m_grounded = v.y < 3.0f && standsOn(world, body, &hit);
    m_ground = m_grounded ? hit.body : BodyId{};
    m_since = m_grounded ? 0.0f : m_since + dt;
    now.landed = m_grounded && !before;
    const f32 carried = m_ground.valid() && world.body(m_ground).type == BodyType::Kinematic ? world.velocity(m_ground).x : 0.0f;
    const f32 goal = clamp(run, -1.0f, 1.0f) * settings.speed + carried, change = (m_since < 0.05f ? settings.acceleration : settings.inAir) * dt;
    v.x += clamp(goal - v.x, -change, change);
    if (m_wanted < settings.beforeGround && m_since < settings.afterEdge) {
        v.y = settings.jump;
        m_since = m_wanted = 1e6f;
        m_rising = now.jumped = true;
    }
    m_wanted += dt;
    if (m_rising && !held && v.y > settings.released) v.y = settings.released;
    if (v.y <= settings.released) m_rising = false;
    v.y = max(v.y, -settings.fastestFall);
    world.setVelocity(body, v, 0.0f);
    return now;
}

void Platformer2D::bounce(World2D& world, BodyId body, f32 up) {
    world.setVelocity(body, {world.velocity(body).x, up}, 0.0f);
    m_rising = false;
}

void Platformer2D::reset() {
    m_since = m_wanted = 1e6f;
    m_grounded = m_rising = false;
    m_ground = {};
}

} // namespace nt::physics
