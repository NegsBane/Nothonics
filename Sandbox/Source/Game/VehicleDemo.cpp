#include <Game/VehicleDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Geometry/ConvexHull.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Game.h>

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
#ifdef NT_SANDBOX_ASSETS
constexpr const char* kFolder = NT_SANDBOX_ASSETS;
#else
constexpr const char* kFolder = nullptr;
#endif
constexpr StringView kCars[] = {"Classic", "Coupe"};
constexpr StringView kPaints[] = {"Blue", "Red", "Yellow", "Green", "White", "Silver", "Black"};
constexpr u32 kColors[] = {0x1F5FD0, 0xC1272D, 0xF0B400, 0x1E7A46, 0xEDEFF2, 0xA9B0B8, 0x101216};

CVar<i32> gCar("sandbox.car", 0, "Vehicle demo: the car at the start. 0: classic, 1: coupe");
CVar<String> gCarView("sandbox.carView", "", "Unattended runs of the Vehicle demo: the car stands still, seen as \"yaw distance height\", with a height of the middle and a place along the car after that");
} // namespace

bool VehicleDemo::build() {
    free = false;
    buildGround();
    m_paint = 1; // the classic car is red
    m_car.create(engine(), *this, Transform::fromTranslation(kStart), {.color = kColors[m_paint], .allWheels = m_allWheels});
    if (mountGameAssets(engine().assets(), "Sandbox.ntpak", kFolder)) m_coupe = engine().assets().load<Model>("Models/Coupe.glb");
    if (gCar.get() == 1) m_choice = 1, m_paint = 0;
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
    m_other = button("other", Key::C, GamepadButton::RightShoulder);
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

static bool outside(Vec3 at) { return at.y < -2.0f || max(abs(at.x), abs(at.z)) > kFence + 1.0f; }

void VehicleDemo::putUpright() {
    m_lain = 0.0f;
    if (outside(world().get<LocalTransform>(m_car.chassis)->value.translation) || !m_car.putUpright()) m_car.move(Transform::fromTranslation(kStart));
}

void VehicleDemo::startOver() {
    for (const Loose& thing : m_loose) {
        world().getMut<LocalTransform>(thing.entity)->value = thing.start;
        const physics::BodyId body = engine().bodyOf(thing.entity);
        if (!body.valid()) continue;
        physics().setVelocity(body, {});
        physics().setAngularVelocity(body, {});
    }
    m_car.move(Transform::fromTranslation(kStart));
    m_lain = 0.0f;
    m_follow.jump(kStart);
}

void VehicleDemo::swapCar() {
    const Model* const coupe = m_coupe.get();
    if (m_choice == 1 && !coupe) return;
    if (m_choice == m_shown && (m_choice == 0 || m_version == m_coupe.version())) return;
    // Where the other one is, but level, and higher if that one lies on its side or roof
    Transform at = world().get<LocalTransform>(m_car.chassis)->value;
    const Vec3 ahead = at.rotation.rotate({0, 0, -1});
    const f32 lift = at.rotation.rotate({0, 1, 0}).y > 0.9f ? 0.08f : 0.6f;
    at = {at.translation + Vec3{0, lift, 0}, about({0, 1, 0}, atan2(-ahead.x, -ahead.z)), Vec3{1.0f}};
    packs::vehicles::CarLook dress{.color = kColors[m_paint], .allWheels = m_allWheels};
    if (m_choice == 1) dress.model = coupe, dress.torque = 400.0f, dress.grip = 1.3f, m_version = m_coupe.version();
    m_car.create(engine(), *this, at, dress);
    m_shown = m_choice;
    m_lain = 0.0f;
}

void VehicleDemo::frame(f32 dt) {
    if (m_other->pressed()) m_choice = 1 - m_choice, m_paint = m_choice ? 0 : 1;
    swapCar();
    if (m_again->pressed()) startOver();
    else if (m_upright->pressed() || outside(world().get<LocalTransform>(m_car.chassis)->value.translation)) putUpright();
    const physics::Vehicle* const wheels = m_car.vehicle();
    m_lain = wheels && wheels->overturned() && length(physics().velocity(engine().bodyOf(m_car.chassis))) < 2.0f ? m_lain + dt : 0.0f;
    engine().drawPhysics = m_drawing;
    m_follow.rotate(lookInput(dt));
    Driver::Controls controls{m_pedals->value(), m_steer->value(), m_handbrake->down()};
    if (unattended()) {
        const Vec3 at = world().get<LocalTransform>(m_car.chassis)->value.translation;
        controls.pedal = m_car.speed() < 14.0f ? 1.0f : 0.0f;
        controls.steer = at.z > 0.0f ? clamp(at.x * 0.05f, -0.3f, 0.3f) : 0.5f;
        controls.handbrake = seconds() > 3.0f && modulo(seconds(), 4.0f) < 0.6f;
        if (!gCarView.get().empty()) controls = {0.0f, 0.0f, true};
    }
    m_car.drive(controls, dt);
}

void VehicleDemo::follow(f32 dt) {
    m_car.follow();
    const Vec3 shown = world().get<WorldTransform>(m_car.chassis)->matrix.translation();
    m_follow.distance = 6.0f + min(abs(m_car.speed()) * 0.04f, 2.0f);
    m_follow.update(dt, shown, [&](Vec3 from, Vec3 to, f32 radius) { return engine().cameraBlocked(from, to, radius, m_car.chassis); });
    look = m_follow.pose().transform();
    lens().fovY = 1.0f + min(abs(m_car.speed()) * 0.006f, 0.25f);
    if (unattended() && !gCarView.get().empty()) view(shown);
}

void VehicleDemo::view(Vec3 shown) {
    f32 numbers[5] = {0, 6, 1.5f, 0, 0};
    const StringView text = gCarView.get();
    usize at = 0;
    for (u32 i = 0; i < 5 && at < text.size(); ++i, ++at) {
        const usize from = at;
        while (at < text.size() && text[at] != ' ') ++at;
        static_cast<void>(parseF32(StringView(text.data() + from, at - from), numbers[i]));
    }
    const Vec3 middle = shown + Vec3{0, numbers[3], numbers[4]};
    look.translation = middle + about({0, 1, 0}, numbers[0]).rotate({0, 0, numbers[1]}) + Vec3{0, numbers[2], 0};
    look.rotation = Quat::lookRotation(middle - look.translation);
    lens().fovY = 0.7f;
}

void VehicleDemo::overlay(ui::Context& ui) {
    if (m_lain > 0.7f) write(ui, {screenSize().x * 0.5f, screenSize().y * 0.3f}, 44.0f, "Press R to put the car back on its wheels");
}

void VehicleDemo::widgets(ui::Context& ui) {
    const physics::Vehicle* const wheels = m_car.vehicle();
    if (!wheels) return ui.label("...");
    if (ui.combo("Car", m_choice, kCars)) m_paint = m_choice ? 0 : 1;
    if (ui.combo("Paint", m_paint, kPaints)) m_car.repaint(kColors[m_paint]);
    if (m_coupe.state() == asset::AssetState::Failed || !m_coupe) ui.label("The coupe's file cannot be loaded: see the log.", ui.style().warning);
    else if (m_choice == 1 && m_shown == 0) ui.label("Loading the coupe...");
    const i32 gear = wheels->gear();
    ui.labelFormat("%.0f km/h, %s%d, %.0f turns a minute", abs(m_car.speed()) * 3.6f, gear < 0 ? "reverse " : "gear ", abs(gear), wheels->rpm());
    ui.progress(wheels->rpm() / m_car.maxRpm());
    u32 grounded = 0;
    f32 load = 0.0f;
    for (const physics::Vehicle::Wheel& wheel : wheels->wheels()) grounded += wheel.grounded, load += wheel.grounded ? wheel.load : 0.0f;
    ui.labelFormat("%u wheels on the ground, %.0f kN, sliding %.1f m/s", grounded, load / 1000.0f, m_car.sliding());
    if (ui.checkbox("All wheels drive", m_allWheels)) m_car.setAllWheels(m_allWheels);
    ui.checkbox("Colliders", m_drawing);
    if (ui.button("Back on its wheels")) putUpright();
    ui.sameLine();
    if (ui.button("Start over")) startOver();
    ui.paragraph("W and S: go and brake, or back. A and D: steer. Space: handbrake. C: the other car. R: back on the wheels. Backspace: start over. Right mouse button: look around.");
}

} // namespace sandbox
