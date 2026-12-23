#include <Game/PhysicsDemo.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/DebugDraw.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using physics::JointDesc;
using physics::Shape;

namespace {
constexpr u32 kColors[] = {0xE4572E, 0x17BEBB, 0xFFC914, 0x2E86AB, 0x76B041, 0xA23B72};
constexpr StringView kStacks[] = {"Wall", "Pyramid", "Tower", "Dominoes"};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
} // namespace

bool PhysicsDemo::build() {
    camera.place({0.0f, 5.5f, 15.0f}, {0.0f, 1.5f, 0.0f});
    m_fire = button("fire", platform::Key::Space, platform::GamepadButton::A);
    m_blast = button("blast", platform::Key::B, platform::GamepadButton::B);
    m_again = button("again", platform::Key::R, platform::GamepadButton::Y);
    takes = true;
    ground(60.0f);
    buildShapes();
    buildJoints();
    buildStack();
    return true;
}

void PhysicsDemo::buildShapes() {
    // One of each, dropped onto a ramp
    block({-9.0f, 1.0f, 2.0f}, {4.0f, 0.3f, 7.0f}, paint(0x6B7280), 0.0f, about({1, 0, 0}, 0.35f));
    for (u32 round = 0; round < 3; ++round) {
        const f32 y = 4.0f + 1.6f * static_cast<f32>(round);
        const auto color = [&](u32 i) { return paint(kColors[(i + round) % 6], 0.45f); };
        m_loose.push(block({-10.3f, y, 0.0f}, {0.8f, 0.8f, 0.8f}, color(0), 40.0f, about(normalize(Vec3{1, 1, 0}), 0.4f)));
        m_loose.push(ball({-9.3f, y, 0.0f}, 0.45f, color(1), 40.0f));
        m_loose.push(pill({-8.3f, y, 0.0f}, 0.28f, 0.4f, color(2), 40.0f, about({0, 0, 1}, 1.2f)));

        // Any convex body: here a gem
        static physics::ConvexHullData gem = [] {
            Array<Vec3> points;
            for (u32 i = 0; i < 6; ++i) {
                const f32 a = kTwoPi * static_cast<f32>(i) / 6.0f;
                points.push({cos(a) * 0.5f, 0.12f, sin(a) * 0.5f});
                points.push({cos(a) * 0.3f, 0.35f, sin(a) * 0.3f});
            }
            points.push({0, -0.55f, 0});
            physics::ConvexHullData hull;
            hull.build(points);
            return hull;
        }();
        static const geometry::Mesh gemMesh = [] {
            geometry::Mesh mesh;
            const auto ring = [](u32 i, f32 r, f32 y) { return Vec3{cos(kTwoPi * static_cast<f32>(i % 6) / 6.0f) * r, y, sin(kTwoPi * static_cast<f32>(i % 6) / 6.0f) * r}; };
            const auto add = [&](Vec3 a, Vec3 b, Vec3 c) {
                if (dot(cross(b - a, c - a), a + b + c) < 0.0f) swap(b, c);
                mesh.indices.pushAll(mesh.positions.size(), mesh.positions.size() + 1, mesh.positions.size() + 2);
                mesh.positions.pushAll(a, b, c);
            };
            for (u32 i = 0; i < 6; ++i) {
                add(ring(i, 0.5f, 0.12f), ring(i + 1, 0.5f, 0.12f), {0, -0.55f, 0});
                add(ring(i, 0.5f, 0.12f), ring(i, 0.3f, 0.35f), ring(i + 1, 0.3f, 0.35f));
                add(ring(i, 0.5f, 0.12f), ring(i + 1, 0.3f, 0.35f), ring(i + 1, 0.5f, 0.12f));
                add(ring(i, 0.3f, 0.35f), {0, 0.35f, 0}, ring(i + 1, 0.3f, 0.35f));
            }
            geometry::generateFlatNormals(mesh);
            return mesh;
        }();
        m_loose.push(thing({-10.0f, y + 0.8f, -0.6f}, Shape::makeConvexHull(gem), engine().scene().addMesh(gemMesh), color(3), 30.0f));

        // Several shapes in one body
        static physics::CompoundData cross = [] {
            physics::CompoundData data;
            data.add(Shape::makeBox({0.6f, 0.12f, 0.12f}));
            data.add(Shape::makeBox({0.12f, 0.6f, 0.12f}));
            data.add(Shape::makeBox({0.12f, 0.12f, 0.6f}));
            data.finish();
            return data;
        }();
        const Entity jack = m_loose.push(thing({-8.6f, y + 0.8f, -0.6f}, Shape::makeCompound(cross), cube({1.2f, 0.24f, 0.24f}), color(4), 30.0f));
        const Vec3 others[] = {{0.24f, 1.2f, 0.24f}, {0.24f, 0.24f, 1.2f}};
        for (const Vec3 size : others) ecs::setParent(world(), decor({}, cube(size), color(4)), jack);
    }
}

void PhysicsDemo::joint(Entity a, Entity b, JointDesc desc) {
    BodyJoint joint;
    joint.a = a;
    joint.b = b;
    joint.desc = move(desc);
    world().create(LocalTransform{}, move(joint));
}

void PhysicsDemo::buildJoints() {
    const render::MaterialId wood = paint(0x9C6B3C, 0.75f), iron = paint(0x8A8F98, 0.35f, 1.0f), red = paint(0xC8402B, 0.4f);

    // Hinges: a wheel with a motor, and a door that falls shut
    const Entity stand = block({6.0f, 1.6f, -3.0f}, {0.3f, 3.2f, 0.3f}, iron);
    m_motor = block({6.0f, 3.0f, -2.6f}, {3.4f, 0.35f, 0.25f}, red, 60.0f);
    JointDesc wheel = JointDesc::hinge({}, {}, {6.0f, 3.0f, -2.6f}, {0, 0, 1});
    wheel.angular[0].free().drive(1.6f, 900.0f);
    joint(stand, m_motor, wheel);
    const Entity post = block({9.0f, 1.2f, -3.0f}, {0.2f, 2.4f, 0.2f}, iron), door = block({9.75f, 1.2f, -3.0f}, {1.2f, 2.2f, 0.1f}, wood, 25.0f);
    JointDesc hinge = JointDesc::hinge({}, {}, {9.12f, 1.2f, -3.0f}, {0, 1, 0});
    hinge.angular[0].limit(-1.9f, 1.9f).spring(0.0f, 0.5f, 0.3f, 60.0f);
    joint(post, door, hinge);

    // Balls and sockets: a chain with a heavy end
    Entity before = block({3.0f, 5.0f, -3.0f}, {0.4f, 0.2f, 0.4f}, iron);
    for (u32 i = 0; i < 9; ++i) {
        const f32 x = 3.0f + 0.4f * static_cast<f32>(i);
        const bool last = i == 8;
        const Entity link = last ? ball({x + 0.35f, 5.0f, -3.0f}, 0.42f, iron, 120.0f) : pill({x + 0.2f, 5.0f, -3.0f}, 0.07f, 0.13f, iron, 4.0f, about({0, 0, 1}, kPi * 0.5f));
        joint(before, link, JointDesc::ballAndSocket({}, {}, {x, 5.0f, -3.0f}));
        before = link;
    }

    // Distances: Newton's cradle
    for (u32 i = 0; i < 5; ++i) {
        const f32 x = 5.2f + 0.505f * static_cast<f32>(i);
        const bool raised = i == 0;
        const Vec3 hook{x, 2.6f, 3.0f}, at = raised ? hook + Vec3{-1.2f, -1.27f, 0.0f} : hook + Vec3{0, -1.75f, 0};
        const Entity bob = ball(at, 0.25f, iron, 10.0f);
        Collider& steel = *world().getMut<Collider>(bob);
        steel.material.restitution = 1.0f;
        steel.material.friction = 0.0f;
        RigidBody& body = *world().getMut<RigidBody>(bob);
        body.angularDamping = body.linearDamping = 0.0f;
        constexpr f32 kSides[] = {-0.6f, 0.6f};
        for (const f32 z : kSides) joint(Entity::null(), bob, JointDesc::distance({}, {}, hook + Vec3{0, 0, z}, at));
    }
    block({6.2f, 2.65f, 2.4f}, {3.0f, 0.08f, 0.08f}, iron);
    block({6.2f, 2.65f, 3.6f}, {3.0f, 0.08f, 0.08f}, iron);

    // A bridge of planks, and a slider with a spring that carries a load
    const Entity left = block({-3.0f, 1.0f, 6.0f}, {1.0f, 2.0f, 1.6f}, paint(0x6B7280)), right = block({4.0f, 1.0f, 6.0f}, {1.0f, 2.0f, 1.6f}, paint(0x6B7280));
    before = left;
    for (u32 i = 0; i <= 10; ++i) {
        const f32 x = -2.5f + 0.6f * static_cast<f32>(i);
        const Entity plank = i < 10 ? block({x + 0.3f, 1.95f, 6.0f}, {0.56f, 0.1f, 1.5f}, wood, 12.0f) : right;
        constexpr f32 kEdges[] = {-0.7f, 0.7f};
        for (const f32 z : kEdges) joint(before, plank, JointDesc::ballAndSocket({}, {}, {x, 1.95f, 6.0f + z}));
        before = plank;
    }
    const Entity lift = block({9.0f, 1.0f, 3.0f}, {1.6f, 0.2f, 1.6f}, red, 40.0f);
    JointDesc slider = JointDesc::slider({}, {}, {9.0f, 1.0f, 3.0f}, {0, 1, 0});
    slider.linear[0].limit(-0.8f, 2.0f).spring(0.6f, 1.2f, 0.25f);
    joint(Entity::null(), lift, slider);
    m_loose.push(block({9.0f, 1.8f, 3.0f}, Vec3{0.6f}, wood, 20.0f));
}

void PhysicsDemo::buildStack() {
    for (const Entity e : m_stack) {
        if (world().alive(e)) world().destroyRecursive(e);
    }
    m_stack.clear();
    forgetShots();
    const auto add = [&](Vec3 at, Vec3 size) { m_stack.push(block(at + Vec3{0, 0, -6.0f}, size, paint(kColors[m_stack.size() % 6], 0.55f), size.x * size.y * size.z * 500.0f)); };
    if (m_stackKind == 0) {
        for (u32 y = 0; y < 8; ++y) {
            for (u32 x = 0; x < 9 - y % 2; ++x) add({(static_cast<f32>(x) - 4.0f + 0.5f * static_cast<f32>(y % 2)) * 0.82f, 0.2f + 0.4f * static_cast<f32>(y), 0}, {0.8f, 0.4f, 0.4f});
        }
    } else if (m_stackKind == 1) {
        for (u32 y = 0; y < 12; ++y) {
            for (u32 x = 0; x < 12 - y; ++x) add({(static_cast<f32>(x) - 0.5f * static_cast<f32>(11 - y)) * 0.52f, 0.25f + 0.5f * static_cast<f32>(y), 0}, Vec3{0.5f});
        }
    } else if (m_stackKind == 2) {
        for (u32 y = 0; y < 14; ++y) {
            for (u32 i = 0; i < 3; ++i) {
                const f32 o = (static_cast<f32>(i) - 1.0f) * 0.42f;
                add(y % 2 ? Vec3{o, 0.15f + 0.3f * static_cast<f32>(y), 0} : Vec3{0, 0.15f + 0.3f * static_cast<f32>(y), o}, y % 2 ? Vec3{0.4f, 0.3f, 1.26f} : Vec3{1.26f, 0.3f, 0.4f});
            }
        }
    } else {
        for (u32 i = 0; i < 48; ++i) {
            const f32 a = static_cast<f32>(i) * 0.105f, r = 3.6f;
            add({cos(a) * r, 0.5f, sin(a) * r * 0.7f}, {0.5f, 1.0f, 0.12f});
            world().getMut<LocalTransform>(m_stack.back())->value.rotation = about({0, 1, 0}, atan2(-sin(a), cos(a) * 0.7f));
        }
    }
}

void PhysicsDemo::frame(f32) {
    if (m_again->pressed()) buildStack();
    if (m_fire->pressed() || (unattended() && frames() % 40 == 20)) fire();
    if (m_blast->pressed() && points) blast(pointed.position);
    engine().drawPhysics = m_drawing;
    engine().setTimeScale(m_slow ? 0.2 : 1.0);
    render::DebugDraw& draw = engine().debugDraw();
    if (!m_probe) return;
    // A fan of rays from a turning beacon, and a ball that is pushed forward until it touches something
    const Vec3 from{0, 1.0f, 2.0f};
    for (u32 i = 0; i < 48; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 48.0f + seconds() * 0.3f;
        const Vec3 direction{cos(a), 0, sin(a)};
        physics::RayHit hit;
        const bool found = physics().raycast(from, direction, 12.0f, hit);
        draw.line(from, found ? hit.position : from + direction * 12.0f, found ? LinearColor{1, 0.3f, 0.1f, 1} : LinearColor{0.2f, 0.6f, 0.3f, 1});
        if (found) draw.arrow(hit.position, hit.position + hit.normal * 0.4f, {1, 1, 0.2f, 1}, 0.1f);
    }
    const Vec3 way = Vec3{cos(seconds() * 0.4f), 0, sin(seconds() * 0.4f)} * 12.0f;
    physics::ShapeHit hit;
    const f32 part = physics().shapeCast(Shape::makeSphere(0.5f), physics::Pose{from, {}}, way, hit) ? hit.fraction : 1.0f;
    draw.sphere(from + way * part, 0.5f, {0.2f, 0.8f, 1, 1});
}

void PhysicsDemo::widgets(ui::Context& ui) {
    const physics::World::Statistics& stats = physics().statistics();
    ui.labelFormat("%u bodies, %u awake, %u joints", physics().bodyCount(), physics().awakeBodyCount(), physics().jointCount());
    ui.labelFormat("%u contacts in %u pairs", static_cast<u32>(physics().contacts().size()), stats.pairs);
    if (points) ui.labelFormat("Mouse: %.1f m away, %.0f kg", pointed.distance, physics().body(pointed.body).mass());
    else ui.label("Mouse: nothing");
    if (ui.combo("Stack", m_stackKind, kStacks)) buildStack();
    if (ui.slider("Gravity", m_gravity, 0.0f, 25.0f, "%.1f m/s2")) physics().setGravity({0, -m_gravity, 0});
    ui.checkbox("Rays", m_probe);
    ui.sameLine(16);
    ui.checkbox("Colliders", m_drawing);
    ui.sameLine(16);
    ui.checkbox("Slow", m_slow);
    if (ui.primaryButton("Fire")) fire();
    ui.sameLine();
    if (ui.button("Start over")) buildStack();
    ui.paragraph("Left mouse button: take something. Space: fire. B: a blast under the mouse. R: start over. WASD, Q, E and the right mouse button: fly.");
}

} // namespace sandbox
