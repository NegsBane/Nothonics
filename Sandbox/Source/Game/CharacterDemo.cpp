#include <Game/CharacterDemo.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using input::Control;
using physics::Shape;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
constexpr Vec3 kStart{0, 0, 6};
}

bool CharacterDemo::build() {
    free = false;
    ground(70.0f);
    buildCourse();
    m_kit.make(engine(), {});
    m_person.create(engine(), m_kit, kStart, 0.0f);

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_run = button("run", Key::LeftShift, GamepadButton::LeftShoulder);
    m_jump = button("jump", Key::Space, GamepadButton::A);
    m_crouch = button("crouch", Key::C, GamepadButton::B);
    m_view = button("view", Key::V, GamepadButton::Y);
    m_again = button("again", Key::R);
    m_follow.distance = 3.6f;
    m_follow.pivot = {0, 1.5f, 0};
    m_follow.shoulder = {0.35f, 0, 0};
    m_follow.jump(kStart);
    m_eyes.bobHeight = 0.015f;
    m_eyes.jump(kStart);
    captureMouse(true);
    return true;
}

void CharacterDemo::buildCourse() {
    const render::MaterialId stone = paint(0x8D99A6, 0.8f), warm = paint(0xD08C4A, 0.7f), blue = paint(0x3E7CB1, 0.5f), red = paint(0xC8402B, 0.5f), wood = paint(0x9C6B3C, 0.8f);

    // Stairs up to a deck, and a slope down again
    for (u32 i = 0; i < 9; ++i) {
        const f32 top = 0.18f * static_cast<f32>(i + 1);
        block({0, top * 0.5f, 2.0f - 0.32f * static_cast<f32>(i)}, {3.0f, top, 0.32f}, stone);
    }
    block({0, 0.81f, -2.7f}, {3.0f, 1.62f, 3.6f}, stone);
    const f32 slope = 0.42f, run = 1.62f / sin(slope);
    block({-1.5f - cos(slope) * run * 0.5f - sin(slope) * 0.1f, 0.81f - cos(slope) * 0.1f, -3.5f}, {run, 0.2f, 2.0f}, warm, 0.0f, about({0, 0, 1}, slope));
    // Too steep to walk up
    block({5.0f, 0.9f, -1.0f}, {3.4f, 0.2f, 2.5f}, red, 0.0f, about({0, 0, 1}, 1.05f));

    // Platforms: across, up and down, and a turntable
    const auto platform = [&](Vec3 from, Vec3 to, Vec3 size, f32 seconds, f32 turn) {
        const Entity e = block(from, size, blue, 1.0f);
        world().getMut<RigidBody>(e)->type = physics::BodyType::Kinematic;
        m_platforms.push(Platform{e, from, to, seconds, turn});
    };
    platform({0, 1.52f, -5.7f}, {0, 1.52f, -11.5f}, {2.2f, 0.2f, 2.2f}, 6.0f, 0.0f);
    block({0, 0.81f, -14.7f}, {4.0f, 1.62f, 4.0f}, stone);
    platform({4.0f, 0.1f, -14.7f}, {4.0f, 3.9f, -14.7f}, {2.0f, 0.2f, 2.0f}, 7.0f, 0.0f);
    block({8.0f, 2.0f, -14.7f}, {4.0f, 4.0f, 4.0f}, stone);
    platform({-7.0f, 0.12f, -9.0f}, {-7.0f, 0.12f, -9.0f}, {4.0f, 0.24f, 4.0f}, 8.0f, 0.6f);

    // Steps to jump on
    for (u32 i = 0; i < 6; ++i) {
        const f32 h = 0.6f + 0.55f * static_cast<f32>(i);
        block({9.5f - 0.6f * static_cast<f32>(i % 2), h * 0.5f, 3.0f - 2.0f * static_cast<f32>(i)}, {1.4f, h, 1.4f}, warm);
    }
    // Bumps, for the feet
    for (u32 i = 0; i < 40; ++i) {
        const f32 x = static_cast<f32>(i % 5), z = static_cast<f32>(i / 5), h = 0.06f + 0.17f * static_cast<f32>((i * 7 + i / 3) % 5) / 4.0f;
        block({-6.0f + x * 0.6f, h * 0.5f, 6.0f - z * 0.6f}, {0.6f, h, 0.6f}, i % 2 ? stone : warm);
    }
    // A low passage
    block({-9.0f, 1.55f, 1.0f}, {2.2f, 0.7f, 5.0f}, stone);
    block({-10.2f, 0.95f, 1.0f}, {0.3f, 1.9f, 5.0f}, stone);
    block({-7.8f, 0.95f, 1.0f}, {0.3f, 1.9f, 5.0f}, stone);

    // Things to push, and doors that swing both ways
    for (u32 i = 0; i < 10; ++i) block({4.0f + 0.62f * static_cast<f32>(i % 4) + 0.31f * static_cast<f32>(i / 4), 0.3f + 0.6f * static_cast<f32>(i / 4), 6.5f}, Vec3{0.58f}, wood, 12.0f);
    ball({3.0f, 0.5f, 5.0f}, 0.5f, red, 10.0f);
    for (u32 side = 0; side < 2; ++side) {
        const f32 m = side ? 1.0f : -1.0f;
        const Entity post = block({m * 1.15f, 1.15f, 9.5f}, {0.16f, 2.3f, 0.2f}, stone), leaf = block({m * 0.55f, 1.15f, 9.5f}, {1.0f, 2.0f, 0.06f}, wood, 15.0f);
        BodyJoint hinge;
        hinge.a = post, hinge.b = leaf;
        hinge.desc = physics::JointDesc::hinge({}, {}, {m * 1.06f, 1.15f, 9.5f}, {0, 1, 0});
        hinge.desc.angular[0].limit(-1.8f, 1.8f).spring(0.0f, 0.7f, 0.35f, 60.0f);
        world().create(LocalTransform{}, move(hinge));
    }
}

void CharacterDemo::frame(f32 dt) {
    m_wantsJump = m_wantsJump || m_jump->pressed();
    if (m_view->pressed()) m_firstPerson = !m_firstPerson;
    if (m_again->pressed()) m_person.teleport(kStart, 0.0f), m_follow.jump(kStart), m_eyes.jump(kStart);
    m_person.crouch(m_crouch->down());
    const Vec2 turn = lookInput(dt);
    m_follow.rotate(turn);
    m_eyes.angles = m_follow.angles;
    m_eyes.angles.lowest = -1.5f, m_eyes.angles.highest = 1.5f;
    engine().drawPhysics = m_drawing;
    if (m_person.feet().y < -10.0f) m_person.teleport(kStart, 0.0f);
}

void CharacterDemo::step(f32 dt) {
    for (const Platform& p : m_platforms) {
        const f32 t = 0.5f - 0.5f * cos(seconds() * kTwoPi / p.seconds);
        Transform& at = world().getMut<LocalTransform>(p.entity)->value;
        at.translation = lerp(p.from, p.to, saturate(t * 1.2f - 0.1f));
        if (p.turn != 0.0f) at.rotation = about({0, 1, 0}, seconds() * p.turn);
    }

    const Vec2 stick = m_move->vector();
    Vec3 wanted = (m_follow.ahead() * stick.y + m_follow.right() * stick.x) * (m_crouch->down() ? 1.3f : m_run->down() ? 5.6f : 3.0f);
    if (unattended()) {
        static constexpr Vec3 kWay[] = {{0, 0, 2.5f}, {0, 1.6f, -2.0f}, {-1.2f, 1.6f, -3.5f}, {-6.5f, 0, -3.5f}, {-5.0f, 0, 7.0f}, {0, 0, 6}, {3.0f, 0, 5.5f}};
        const Vec3 to = kWay[m_waypoint] - m_person.feet();
        if (length(Vec3{to.x, 0, to.z}) < 0.4f) m_waypoint = (m_waypoint + 1) % 7;
        wanted = normalize(Vec3{to.x, 0, to.z}) * (m_waypoint == 4 ? 5.6f : 1.8f);
    }
    if (m_firstPerson) m_person.yaw = m_follow.angles.yaw;
    else if (length(wanted) > 0.1f) m_person.turn(atan2(-wanted.x, -wanted.z), 12.0f, dt);
    if (m_wantsJump) m_person.jump();
    m_wantsJump = false;
    m_person.walk(wanted, dt);
}

void CharacterDemo::follow(f32 dt) {
    const Vec3 feet = m_person.shownFeet();
    world().getMut<SkinnedMeshRenderer>(m_person.body)->visible = !m_firstPerson;
    m_eyes.eyeHeight = m_crouch->down() ? 1.1f : 1.68f;
    m_eyes.update(dt, feet, m_person.grounded() ? length(m_person.velocity()) : 0.0f);
    m_follow.pivot.y = m_crouch->down() ? 1.0f : 1.5f;
    const physics::BodyId own = m_person.controller() ? m_person.controller()->body() : physics::BodyId{};
    m_follow.update(dt, feet, [&](Vec3 from, Vec3 to, f32 radius) {
        physics::ShapeHit hit;
        physics::QueryFilter filter;
        filter.dynamics = false;
        filter.ignore = own;
        return physics().shapeCast(Shape::makeSphere(radius), physics::Pose{from, {}}, to - from, hit, filter) ? hit.fraction : 1.0f;
    });
    look = (m_firstPerson ? m_eyes.pose() : m_follow.pose()).transform();
}

void CharacterDemo::widgets(ui::Context& ui) {
    const Vec3 v = m_person.velocity();
    ui.labelFormat("%.1f m/s, %s", length(v), m_person.grounded() ? "on the ground" : "in the air");
    if (physics::CharacterController* const walker = m_person.controller()) ui.labelFormat("Slope: %.0f degrees", acos(clamp(walker->groundNormal().y, -1.0f, 1.0f)) * kRadiansToDegrees);
    ui.checkbox("Through the eyes (V)", m_firstPerson);
    ui.checkbox("Colliders", m_drawing);
    ui.paragraph("WASD: walk. Shift: run. Space: jump. C: crouch. V: over the shoulder or through the eyes. R: start again. Tab: free the mouse.");
}

} // namespace sandbox
