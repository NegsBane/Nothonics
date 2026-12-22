#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/DebugDraw.h>
#include <Nothonics/Physics/World.h>

#include "Collision.h"

namespace nt::physics {

namespace {

void drawArc(DebugDrawer& drawer, Vec3 center, Vec3 x, Vec3 y, f32 angle, u32 segments, Vec4 color) {
    Vec3 previous = center + x;
    for (u32 i = 1; i <= segments; ++i) {
        f32 s, c;
        sinCos(angle * static_cast<f32>(i) / static_cast<f32>(segments), s, c);
        const Vec3 next = center + x * c + y * s;
        drawer.line(previous, next, color);
        previous = next;
    }
}

void drawBox(DebugDrawer& drawer, const Aabb& box, const Pose& pose, Vec4 color) {
    constexpr u8 kEdges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    Vec3 corners[8];
    for (u32 i = 0; i < 8; ++i) corners[i] = pose.toWorld(Vec3{(i & 1) ? box.max.x : box.min.x, (i & 2) ? box.max.y : box.min.y, (i & 4) ? box.max.z : box.min.z});
    for (const u8(&e)[2] : kEdges) drawer.line(corners[e[0]], corners[e[1]], color);
}

} // namespace

void drawShape(DebugDrawer& drawer, const Shape& shape, const Pose& pose, Vec4 color, const Aabb& detail) {
    const Vec3 x = pose.rotation.rotate(Vec3{1, 0, 0}), y = pose.rotation.rotate(Vec3{0, 1, 0}), z = pose.rotation.rotate(Vec3{0, 0, 1});
    auto triangle = [&](const Vec3(&p)[3]) {
        const Vec3 a = pose.toWorld(p[0]), b = pose.toWorld(p[1]), c = pose.toWorld(p[2]);
        drawer.line(a, b, color);
        drawer.line(b, c, color);
        drawer.line(c, a, color);
    };
    auto localDetail = [&] {
        if (detail.max.x == kMaxF32) return detail;
        const Obb box = Obb::fromAabb(detail);
        Aabb local = Aabb::empty();
        for (u32 i = 0; i < 8; ++i) {
            local.expand(pose.toLocal(box.toWorld(Vec3{(i & 1) ? box.halfExtents.x : -box.halfExtents.x, (i & 2) ? box.halfExtents.y : -box.halfExtents.y,
                                                       (i & 4) ? box.halfExtents.z : -box.halfExtents.z})));
        }
        return local;
    };
    switch (shape.type) {
    case Shape::Type::Sphere: {
        const f32 r = shape.sphere.radius;
        drawArc(drawer, pose.position, x * r, y * r, kTwoPi, 24, color);
        drawArc(drawer, pose.position, y * r, z * r, kTwoPi, 24, color);
        drawArc(drawer, pose.position, z * r, x * r, kTwoPi, 24, color);
        return;
    }
    case Shape::Type::Box:
        drawBox(drawer, Aabb::fromCenterExtents({}, shape.box.halfExtents), pose, color);
        return;
    case Shape::Type::Capsule: {
        const f32 r = shape.capsule.radius;
        const Vec3 top = pose.position + y * shape.capsule.halfHeight, bottom = pose.position - y * shape.capsule.halfHeight;
        const Vec3 sides[4] = {x * r, z * r, -x * r, -z * r};
        for (const Vec3& side : sides) drawer.line(top + side, bottom + side, color);
        drawArc(drawer, top, x * r, z * r, kTwoPi, 24, color);
        drawArc(drawer, bottom, x * r, z * r, kTwoPi, 24, color);
        drawArc(drawer, top, x * r, y * r, kPi, 12, color);
        drawArc(drawer, top, z * r, y * r, kPi, 12, color);
        drawArc(drawer, bottom, x * r, y * -r, kPi, 12, color);
        drawArc(drawer, bottom, z * r, y * -r, kPi, 12, color);
        return;
    }
    case Shape::Type::ConvexHull:
        for (const HullEdge& e : shape.hull->edges()) drawer.line(pose.toWorld(shape.hull->vertices()[e.v0]), pose.toWorld(shape.hull->vertices()[e.v1]), color);
        return;
    case Shape::Type::TriangleMesh: {
        auto visit = [&](u32 t) {
            Vec3 p[3];
            shape.mesh->triangle(t, p);
            triangle(p);
        };
        shape.mesh->bvh().query(localDetail(), visit);
        return;
    }
    case Shape::Type::Heightfield: {
        auto visit = [&](const Vec3(&p)[3], u8) { triangle(p); };
        collision::heightfieldTriangles(shape.heightfield, localDetail(), visit);
        return;
    }
    case Shape::Type::Compound:
        for (const CompoundData::Child& child : shape.compound->children()) drawShape(drawer, child.shape, pose * child.pose, color, detail);
        return;
    }
}

void World::debugDraw(DebugDrawer& drawer, const DebugDrawOptions& options) const {
    const Aabb detail = Aabb::fromCenterExtents(options.viewer, Vec3{options.detailDistance});
    constexpr Vec4 kRed{1, 0.1f, 0.1f, 1}, kGreen{0.1f, 1, 0.1f, 1}, kBlue{0.2f, 0.3f, 1, 1}, kWhite{1, 1, 1, 1};
    auto cross3 = [&](Vec3 p, f32 size, Vec4 color) {
        drawer.line(p - Vec3{size, 0, 0}, p + Vec3{size, 0, 0}, color);
        drawer.line(p - Vec3{0, size, 0}, p + Vec3{0, size, 0}, color);
        drawer.line(p - Vec3{0, 0, size}, p + Vec3{0, 0, size}, color);
    };
    for (const Body& body : m_bodies) {
        if (!body.alive) continue;
        if (options.shapes) {
            Vec4 color{0.5f, 0.5f, 0.5f, 1};
            if (body.trigger) color = Vec4{1, 0.9f, 0.1f, 1};
            else if (body.type == BodyType::Kinematic) color = Vec4{0.2f, 0.5f, 1, 1};
            else if (body.type == BodyType::Dynamic) color = body.awake ? Vec4{0.2f, 0.9f, 0.3f, 1} : Vec4{0.1f, 0.3f, 0.15f, 1};
            drawShape(drawer, body.shape, body.pose(), color, detail);
        }
        if (options.bounds) drawBox(drawer, body.bounds, Pose{}, Vec4{0.6f, 0.2f, 0.7f, 1});
        const Vec3 center = body.centerOfMass();
        if (options.centers && body.type == BodyType::Dynamic) {
            drawer.line(center, center + body.rotation.rotate(Vec3{0.2f, 0, 0}), kRed);
            drawer.line(center, center + body.rotation.rotate(Vec3{0, 0.2f, 0}), kGreen);
            drawer.line(center, center + body.rotation.rotate(Vec3{0, 0, 0.2f}), kBlue);
        }
        if (options.velocities && body.velocity != Vec3{}) drawer.line(center, center + body.velocity * 0.2f, Vec4{0.1f, 0.9f, 0.9f, 1});
    }
    if (options.contacts) {
        for (const Contact& contact : m_contacts) {
            const f32 each = contact.impulse / static_cast<f32>(max(contact.pointCount, 1u));
            for (u32 i = 0; i < contact.pointCount; ++i) {
                cross3(contact.points[i], 0.03f, kRed);
                drawer.line(contact.points[i], contact.points[i] + contact.normal * (0.05f + each * options.impulseScale), Vec4{1, 0.5f, 0.1f, 1});
            }
        }
    }
    if (!options.joints) return;
    for (const Joint& joint : m_joints) {
        if (!joint.alive) continue;
        auto center = [&](BodyId id) { return id.valid() ? Pose{m_bodies[id.index].centerOfMass(), m_bodies[id.index].rotation} : Pose{}; };
        const Pose bodyA = center(joint.desc.a), bodyB = center(joint.desc.b);
        const Pose a = bodyA * joint.localFrameA, b = bodyB * joint.localFrameB;
        if (joint.desc.a.valid()) drawer.line(bodyA.position, a.position, Vec4{0.4f, 0.6f, 0.9f, 1});
        drawer.line(bodyB.position, b.position, Vec4{0.4f, 0.6f, 0.9f, 1});
        drawer.line(a.position, b.position, joint.desc.type == JointType::Distance ? kWhite : kRed); // red: the joint's error
        if (joint.desc.type != JointType::Distance && joint.desc.type != JointType::BallAndSocket) {
            drawer.line(a.position, a.position + a.rotation.rotate(Vec3{0.25f, 0, 0}), Vec4{1, 0.8f, 0.2f, 1});
        }
        if (joint.desc.cone) { // the swing cone, 0.25 m long
            Vec3 previous{};
            for (u32 i = 0; i <= 16; ++i) {
                f32 s, c;
                sinCos(kTwoPi * static_cast<f32>(i) / 16.0f, s, c);
                const Vec3 swing{0, c * joint.desc.angular[1].upper, s * joint.desc.angular[2].upper};
                const f32 angle = length(swing);
                const Vec3 tip = a.position + a.rotation.rotate(Quat::fromAxisAngle(angle > 0.0f ? swing / angle : Vec3{0, 1, 0}, angle).rotate(Vec3{0.25f, 0, 0}));
                if (i > 0) drawer.line(previous, tip, Vec4{0.8f, 0.6f, 0.2f, 1});
                if (i % 4 == 0) drawer.line(a.position, tip, Vec4{0.8f, 0.6f, 0.2f, 1});
                previous = tip;
            }
        }
    }
}

} // namespace nt::physics
