#include <Nothonics/Physics/Hands.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::physics {

bool Grab::take(const World& world, BodyId body, Vec3 at) {
    if (!world.alive(body) || world.body(body).type != BodyType::Dynamic) return false;
    const Pose pose = world.pose(body);
    m_body = body;
    m_grip = conjugate(pose.rotation).rotate(at - pose.position);
    goal = at;
    return true;
}

Vec3 Grab::place(const World& world) const {
    const Pose pose = world.pose(m_body);
    return pose.position + pose.rotation.rotate(m_grip);
}

void Grab::pull(World& world) {
    if (!holds(world)) return;
    const Pose pose = world.pose(m_body);
    const Vec3 arm = pose.rotation.rotate(m_grip), at = pose.position + arm;
    const Vec3 speed = world.velocity(m_body) + cross(world.angularVelocity(m_body), arm);
    const Vec3 force = (goal - at) * stiffness - speed * damping - world.gravity();
    world.applyForceAt(m_body, force * world.body(m_body).mass(), at);
}

void blast(World& world, Vec3 at, const BlastDesc& desc) {
    QueryFilter filter = desc.filter;
    filter.statics = filter.kinematics = false;
    world.overlap(
        Shape::makeSphere(desc.radius), Pose{at, {}},
        [&](const OverlapHit& hit) {
            const Vec3 away = world.position(hit.body) - at + Vec3{0, desc.lift, 0};
            const f32 strength = saturate(1.0f - length(away) / (desc.radius + 1.0f)) * desc.speed;
            world.applyImpulseAt(hit.body, normalize(away) * (strength * world.body(hit.body).mass()), hit.position);
        },
        filter);
}

} // namespace nt::physics
