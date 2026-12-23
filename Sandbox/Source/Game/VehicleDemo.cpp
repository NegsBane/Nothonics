#include <Game/Sounds.h>
#include <Game/VehicleDemo.h>

#include <Nothonics/Geometry/ConvexHull.h>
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
constexpr Vec3 kStart{0, 0.9f, 20};
constexpr f32 kFence = 73.0f; // meters from the middle
} // namespace

bool VehicleDemo::build() {
    free = false;
    buildGround();
    buildCar();
    input::InputContext& c = controls();
    m_steer = &c.addAction("steer", input::ActionType::Axis);
    m_steer->bindComposite1D(Control::key(Key::A), Control::key(Key::D));
    m_steer->bindComposite1D(Control::key(Key::Left), Control::key(Key::Right));
    m_steer->bind(Control::gamepadAxis(GamepadAxis::LeftX)).process(input::Processor::deadZone(0.12f)).process(input::Processor::curve(1.5f));
    m_pedals = &c.addAction("pedals", input::ActionType::Axis);
    m_pedals->bindComposite1D(Control::key(Key::S), Control::key(Key::W));
    m_pedals->bindComposite1D(Control::key(Key::Down), Control::key(Key::Up));
    m_pedals->bindComposite1D(Control::gamepadAxis(GamepadAxis::LeftTrigger), Control::gamepadAxis(GamepadAxis::RightTrigger));
    m_handbrake = button("handbrake", Key::Space, GamepadButton::A);
    m_upright = button("upright", Key::R, GamepadButton::Y);
    m_again = button("again", Key::Backspace, GamepadButton::X);
    m_follow.pivot = {0, 1.3f, 0};
    m_follow.shoulder = {};
    m_follow.distance = 6.5f;
    m_follow.angles.pitch = -0.2f;
    m_follow.alignAfter = 1.2f;
    m_follow.alignSpeed = 2.6f;
    m_follow.lag = 0.06f;
    m_follow.jump(kStart);
    return true;
}

void VehicleDemo::buildGround() {
    ground(320.0f, 0x7F8A7A, 0x6E796A);
    const render::MaterialId road = paint(0x4A4E55, 0.95f), warm = paint(0xD08C4A, 0.7f), stone = paint(0x8D99A6, 0.8f), white = paint(0xE8E8E8, 0.6f), orange = paint(0xF2641C, 0.5f), wood = paint(0x9C6B3C, 0.8f);
    // A road all around, only painted
    // and a fence that cars do not fly over: posts, ropes, and something solid that is higher than what is seen
    const render::MaterialId post = paint(0x3C4654, 0.5f, 0.6f), rope = paint(0xB9BEC6, 0.4f, 0.9f);
    for (u32 side = 0; side < 4; ++side) {
        const Quat turn = about({0, 1, 0}, kPi * 0.5f * static_cast<f32>(side));
        decor(turn.rotate({0, 0.012f, 60}), cube({132.0f, 0.02f, 12.0f}), road, turn);
        for (u32 i = 0; i < 16; ++i) decor(turn.rotate({-56.0f + 7.5f * static_cast<f32>(i), 0.02f, 60}), cube({3.0f, 0.02f, 0.2f}), white, turn);
        for (u32 i = 0; i < 22; ++i) block(turn.rotate({-73.5f + 7.0f * static_cast<f32>(i), 0.35f, 73}), {6.0f, 0.7f, 0.4f}, i % 2 ? white : paint(0xC8402B, 0.5f), 0.0f, turn);
        for (u32 i = 0; i < 22; ++i) decor(turn.rotate({-kFence + 7.0f * static_cast<f32>(i), 2.5f, kFence + 0.3f}), cylinder(0.09f, 5.0f), post, turn);
        for (u32 i = 0; i < 7; ++i) decor(turn.rotate({0, 1.2f + 0.6f * static_cast<f32>(i), kFence + 0.3f}), cube({2.0f * kFence, 0.035f, 0.035f}), rope, turn);
        world().create(LocalTransform{Transform{turn.rotate({0, 15.0f, kFence + 1.2f}), turn, Vec3{1.0f}}}, Collider{Shape::makeBox({kFence + 2.0f, 15.0f, 1.0f}), {}, {}, false});
    }
    // A ramp to jump from, and a roof to land on, which those can drive over who are too slow. Solid, or cars get stuck below
    const Vec3 ramp[] = {{-3, -0.05f, 5.5f}, {3, -0.05f, 5.5f}, {-3, -0.05f, -5.5f}, {3, -0.05f, -5.5f}, {-3, 2.0f, -5.5f}, {3, 2.0f, -5.5f}};
    const Vec3 roof[] = {{-4, -0.05f, 7}, {4, -0.05f, 7}, {-4, -0.05f, -11}, {4, -0.05f, -11}, {-4, 1.9f, 0}, {4, 1.9f, 0}};
    const Span<const Vec3> corners[] = {ramp, roof};
    const Vec3 places[] = {{0, 0, -8.4f}, {0, 0, -32}};
    for (u32 i = 0; i < 2; ++i) {
        geometry::ConvexHull hull;
        m_ramps[i].build(corners[i]);
        geometry::computeConvexHull(corners[i], hull);
        thing(places[i], Shape::makeConvexHull(m_ramps[i]), engine().scene().addMesh(geometry::toFlatMesh(hull)), warm, 0.0f);
    }
    // Bumps on one side at a time
    for (u32 i = 0; i < 16; ++i) thing({-16.0f + (i % 2 ? 1.0f : -1.0f), -0.12f, 12.0f - 2.0f * static_cast<f32>(i)}, Shape::makeCapsule(0.9f, 0.25f), capsule(0.25f, 0.9f), stone, 0.0f, about({0, 0, 1}, kPi * 0.5f));
    // A bank to drive along at an angle
    block({-32, 1.6f, -8}, {10.0f, 0.5f, 44.0f}, stone, 0.0f, about({0, 0, 1}, -0.42f));
    // Cones, and a wall of boxes
    m_loose.clear();
    const auto loose = [&](Entity entity) { m_loose.push({entity, world().get<LocalTransform>(entity)->value}); };
    for (u32 i = 0; i < 12; ++i) {
        const Entity cone = thing({18.0f + (i % 2 ? 1.6f : -1.6f), 0.36f, 24.0f - 8.0f * static_cast<f32>(i)}, Shape::makeBox({0.17f, 0.35f, 0.17f}), cylinder(0.12f, 0.7f), orange, 3.0f);
        ecs::setParent(world(), decor({0, -0.33f, 0}, cube({0.42f, 0.05f, 0.42f}), orange), cone);
        ecs::setParent(world(), decor({0, 0.1f, 0}, cylinder(0.125f, 0.14f), white), cone);
        loose(cone);
    }
    for (u32 i = 0; i < 30; ++i) loose(block({34.0f + 1.05f * static_cast<f32>(i % 6), 0.5f + static_cast<f32>(i / 6), -20.0f}, Vec3{1.0f}, i % 3 ? wood : warm, 25.0f));
    // A plank on an axle
    const Entity plank = block({32.0f, 1.0f, 14.0f}, {4.0f, 0.2f, 12.0f}, wood, 600.0f);
    loose(plank);
    block({32.0f, 0.4f, 14.0f}, {3.0f, 0.8f, 0.5f}, stone);
    BodyJoint axle;
    axle.b = plank;
    axle.desc = physics::JointDesc::hinge({}, {}, {32.0f, 1.0f, 14.0f}, {1, 0, 0});
    world().create(LocalTransform{}, move(axle));
}

void VehicleDemo::buildCar() {
    const render::MaterialId body = paint(0xC1272D, 0.25f, 0.3f), glass = paint(0x11161C, 0.08f), tire = paint(0x17181A, 0.9f), rim = paint(0xB9BEC6, 0.3f, 1.0f);
    m_dark = paint(0x5A1010, 0.4f);
    m_red = glow(0xFF1A10, 6000.0f);
    m_shape = {};
    m_shape.add(Shape::makeBox({0.86f, 0.26f, 2.05f}), {{0, -0.06f, 0}, {}});
    // Windows and roof: solid, but light
    const Vec3 cabin[] = {{-0.71f, 0.18f, -0.93f}, {0.71f, 0.18f, -0.93f}, {-0.71f, 0.18f, 1.48f}, {0.71f, 0.18f, 1.48f}, {-0.69f, 0.63f, -0.4f}, {0.69f, 0.63f, -0.4f}, {-0.69f, 0.63f, 1.0f}, {0.69f, 0.63f, 1.0f}};
    m_cabin.build(cabin);
    m_shape.add(Shape::makeConvexHull(m_cabin), {}, 0.05f);
    m_shape.finish();
    m_chassis = world().create(LocalTransform{Transform::fromTranslation(kStart)}, Collider{Shape::makeCompound(m_shape), {}, {}, false});
    world().getMut<Collider>(m_chassis)->material.friction = 0.3f;
    RigidBody rigid;
    rigid.mass = 1250.0f;
    rigid.angularDamping = 0.15f;
    rigid.allowSleeping = false;
    world().add(m_chassis, move(rigid));
    const auto part = [&](Vec3 at, Vec3 size, render::MaterialId material, f32 pitch = 0.0f) {
        const Entity e = decor(at, cube(size), material, about({1, 0, 0}, pitch));
        ecs::setParent(world(), e, m_chassis);
        return e;
    };
    part({0, -0.1f, 0}, {1.72f, 0.4f, 4.1f}, body);
    part({0, 0.13f, -1.25f}, {1.6f, 0.12f, 1.5f}, body, 0.05f);
    part({0, 0.12f, 1.55f}, {1.62f, 0.16f, 0.9f}, body);
    part({0, 0.36f, 0.3f}, {1.42f, 0.46f, 1.6f}, glass);
    part({0, 0.33f, -0.6f}, {1.4f, 0.04f, 0.66f}, glass, -0.62f);
    part({0, 0.32f, 1.2f}, {1.4f, 0.04f, 0.6f}, glass, 0.7f);
    part({0, 0.6f, 0.3f}, {1.36f, 0.06f, 1.35f}, body);
    part({0, -0.24f, -2.08f}, {1.7f, 0.16f, 0.12f}, tire);
    part({0, -0.24f, 2.08f}, {1.7f, 0.16f, 0.12f}, tire);
    for (u32 i = 0; i < 2; ++i) {
        const f32 x = i ? 0.62f : -0.62f;
        part({x, 0.0f, -2.05f}, {0.3f, 0.12f, 0.06f}, glow(0xFFF6E0, 9000.0f));
        m_brakeLights[i] = part({x, 0.02f, 2.05f}, {0.34f, 0.1f, 0.06f}, m_dark);
    }
    m_desc = {};
    m_desc.engineTorque = 340.0f;
    m_desc.antiRoll = 9000.0f;
    for (u32 i = 0; i < kWheels; ++i) {
        const bool front = i < 2, right = i % 2 != 0;
        physics::WheelDesc& wheel = m_wheelDescs[i];
        wheel = {};
        wheel.mount = {right ? 0.8f : -0.8f, 0.0f, front ? -1.32f : 1.32f};
        wheel.radius = 0.34f;
        wheel.suspensionLength = 0.38f;
        wheel.grip = front ? 1.0f : 1.05f;
        wheel.steered = front;
        wheel.driven = !front || m_allWheels;
        wheel.handbraked = !front;
        m_wheels[i] = world().create(LocalTransform{});
        ecs::setParent(world(), m_wheels[i], m_chassis);
        const Quat across = about({0, 0, 1}, kPi * 0.5f);
        ecs::setParent(world(), decor({}, cylinder(0.34f, 0.24f), tire, across), m_wheels[i]);
        ecs::setParent(world(), decor({}, cylinder(0.21f, 0.26f), rim, across), m_wheels[i]);
        for (u32 s = 0; s < 3; ++s) ecs::setParent(world(), decor({}, cube({0.27f, 0.4f, 0.05f}), rim, about({1, 0, 0}, kPi / 3.0f * static_cast<f32>(s))), m_wheels[i]);
        ParticleEmitter smoke;
        smoke.emitter = {.radius = 0.12f, .spread = 1.0f, .speedMin = 0.2f, .speedMax = 0.9f, .drag = 1.0f, .rate = 45.0f, .lifetimeMin = 0.6f, .lifetimeMax = 1.6f, .sizeStart = 0.25f, .sizeEnd = 1.4f,
                         .colorStart = {0.7f, 0.7f, 0.72f, 0.28f}, .colorEnd = {0.7f, 0.7f, 0.72f, 0.0f}, .intensity = 1.0f, .gravity = {0, 0.4f, 0}, .additive = false, .lit = true, .enabled = false, .capacity = 256};
        m_smoke[i] = world().create(LocalTransform{}, move(smoke));
    }
    AudioSource hum(makeEngine(), true);
    hum.voice.volume = 0.35f;
    world().add(m_chassis, move(hum));
}

static bool outside(Vec3 at) { return at.y < -2.0f || max(abs(at.x), abs(at.z)) > kFence + 1.0f; }

void VehicleDemo::moveCar(const Transform& at) {
    const physics::BodyId body = engine().bodyOf(m_chassis);
    if (!body.valid() || !m_vehicle) return;
    world().getMut<LocalTransform>(m_chassis)->value = at;
    physics().setVelocity(body, {});
    physics().setAngularVelocity(body, {});
    m_vehicle->reset();
    m_steering = m_lain = 0.0f;
}

void VehicleDemo::putUpright() {
    physics::Pose pose;
    const bool found = m_vehicle && !outside(world().get<LocalTransform>(m_chassis)->value.translation) && m_vehicle->findUpright(pose);
    moveCar(found ? Transform{pose.position, pose.rotation, Vec3{1.0f}} : Transform::fromTranslation(kStart));
}

void VehicleDemo::startOver() {
    for (const Loose& thing : m_loose) {
        world().getMut<LocalTransform>(thing.entity)->value = thing.start;
        const physics::BodyId body = engine().bodyOf(thing.entity);
        if (!body.valid()) continue;
        physics().setVelocity(body, {});
        physics().setAngularVelocity(body, {});
    }
    moveCar(Transform::fromTranslation(kStart));
    m_follow.jump(kStart);
}

void VehicleDemo::frame(f32 dt) {
    if (m_again->pressed()) startOver();
    else if (m_upright->pressed() || outside(world().get<LocalTransform>(m_chassis)->value.translation)) putUpright();
    m_lain = m_vehicle && m_vehicle->overturned() && length(physics().velocity(engine().bodyOf(m_chassis))) < 2.0f ? m_lain + dt : 0.0f;
    engine().drawPhysics = m_drawing;
    m_follow.rotate(lookInput(dt));
    const f32 speed = m_vehicle ? m_vehicle->forwardSpeed() : 0.0f;
    f32 pedal = m_pedals->value(), steer = m_steer->value();
    if (unattended()) {
        const Transform& at = world().get<LocalTransform>(m_chassis)->value;
        pedal = speed < 14.0f ? 1.0f : 0.0f;
        steer = at.translation.z > 0.0f ? clamp(at.translation.x * 0.05f, -0.3f, 0.3f) : 0.5f;
        m_drive.handbrake = seconds() > 3.0f && modulo(seconds(), 4.0f) < 0.6f;
    } else {
        m_drive.handbrake = m_handbrake->down();
    }
    // The pedal that points the other way brakes until the car stands.
    const bool back = pedal < 0.0f ? speed < 0.8f : speed < -0.8f && pedal <= 0.0f;
    m_drive.reverse = back;
    m_drive.throttle = back ? max(-pedal, 0.0f) : max(pedal, 0.0f);
    m_drive.brake = back ? max(pedal, 0.0f) : max(-pedal, 0.0f);
    // Fast cars turn their wheels less, and nobody turns them at once.
    const f32 most = 1.0f / (1.0f + abs(speed) * 0.045f);
    m_steering += clamp(steer * most - m_steering, -dt * 3.5f, dt * 3.5f);
    m_drive.steer = m_steering;

    AudioSource& hum = *world().getMut<AudioSource>(m_chassis);
    hum.voice.pitch = 0.6f + (m_vehicle ? m_vehicle->rpm() : 900.0f) / 3500.0f;
    hum.voice.volume = 0.22f + 0.25f * m_drive.throttle;
    for (const Entity light : m_brakeLights) world().getMut<MeshRenderer>(light)->materials[0] = m_drive.brake > 0.05f || m_drive.handbrake ? m_red : m_dark;
}

void VehicleDemo::step(f32 dt) {
    const physics::BodyId body = engine().bodyOf(m_chassis);
    if (!body.valid()) return;
    if (!m_vehicle) {
        m_desc.chassis = body;
        m_vehicle.emplace(physics(), m_desc, Span<const physics::WheelDesc>(m_wheelDescs, kWheels));
    }
    m_vehicle->update(m_drive, dt);
}

void VehicleDemo::follow(f32 dt) {
    if (!m_vehicle) return;
    const physics::Pose pose = physics().pose(engine().bodyOf(m_chassis));
    m_slip = 0.0f;
    for (u32 i = 0; i < kWheels; ++i) {
        const physics::Vehicle::Wheel& wheel = m_vehicle->wheels()[i];
        const physics::Pose at = m_vehicle->wheelPose(i);
        const Quat back = conjugate(pose.rotation);
        world().getMut<LocalTransform>(m_wheels[i])->value = Transform{back.rotate(at.position - pose.position), back * at.rotation, Vec3{1.0f}};
        m_slip = max(m_slip, wheel.grounded ? wheel.slip : 0.0f);
        world().getMut<ParticleEmitter>(m_smoke[i])->emitter.enabled = wheel.grounded && wheel.slip > 2.5f;
        world().getMut<LocalTransform>(m_smoke[i])->value.translation = wheel.contact;
    }
    const Vec3 shown = world().get<WorldTransform>(m_chassis)->matrix.translation();
    m_follow.distance = 6.0f + min(abs(m_vehicle->forwardSpeed()) * 0.04f, 2.0f);
    m_follow.update(dt, shown, [&](Vec3 from, Vec3 to, f32 radius) { return engine().cameraBlocked(from, to, radius, m_chassis); });
    look = m_follow.pose().transform();
    lens().fovY = 1.0f + min(abs(m_vehicle->forwardSpeed()) * 0.006f, 0.25f);
}

void VehicleDemo::overlay(ui::Context& ui) {
    if (m_lain > 0.7f) write(ui, {screenSize().x * 0.5f, screenSize().y * 0.3f}, 44.0f, "Press R to put the car back on its wheels");
}

void VehicleDemo::widgets(ui::Context& ui) {
    if (!m_vehicle) return ui.label("...");
    const i32 gear = m_vehicle->gear();
    ui.labelFormat("%.0f km/h, %s%d, %.0f turns a minute", abs(m_vehicle->forwardSpeed()) * 3.6f, gear < 0 ? "reverse " : "gear ", abs(gear), m_vehicle->rpm());
    ui.progress(m_vehicle->rpm() / m_desc.maxRpm);
    u32 grounded = 0;
    f32 load = 0.0f;
    for (const physics::Vehicle::Wheel& wheel : m_vehicle->wheels()) grounded += wheel.grounded, load += wheel.grounded ? wheel.load : 0.0f;
    ui.labelFormat("%u wheels on the ground, %.0f kN, sliding %.1f m/s", grounded, load / 1000.0f, m_slip);
    if (ui.checkbox("All wheels drive", m_allWheels)) {
        for (u32 i = 0; i < 2; ++i) m_wheelDescs[i].driven = m_allWheels;
        m_vehicle.reset();
    }
    ui.checkbox("Colliders", m_drawing);
    if (ui.button("Back on its wheels")) putUpright();
    ui.sameLine();
    if (ui.button("Start over")) startOver();
    ui.paragraph("W and S: go and brake, or back. A and D: steer. Space: handbrake. R: back on the wheels. Backspace: start over. Right mouse button: look around.");
}

} // namespace sandbox
