#include <Nothonics/Packs/Vehicles/Car.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Sounds.h>

namespace nt::packs::vehicles {

using namespace runtime;
using physics::Shape;

namespace {
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
} // namespace

void Car::create(Engine& engine, WorldBuilder& build, const Transform& at, const CarLook& look) {
    m_engine = &engine;
    ecs::World& world = engine.world();
    const render::MaterialId body = build.paint(look.color, 0.25f, 0.3f), glass = build.paint(0x11161C, 0.08f), tire = build.paint(0x17181A, 0.9f), rim = build.paint(0xB9BEC6, 0.3f, 1.0f);
    m_dark = build.paint(0x5A1010, 0.4f);
    m_red = build.glow(0xFF1A10, 6000.0f);
    m_shape = {};
    m_shape.add(Shape::makeBox({0.86f, 0.26f, 2.05f}), {{0, -0.06f, 0}, {}});
    // Windows and roof: solid, but light
    const Vec3 cabin[] = {{-0.71f, 0.18f, -0.93f}, {0.71f, 0.18f, -0.93f}, {-0.71f, 0.18f, 1.48f}, {0.71f, 0.18f, 1.48f}, {-0.69f, 0.63f, -0.4f}, {0.69f, 0.63f, -0.4f}, {-0.69f, 0.63f, 1.0f}, {0.69f, 0.63f, 1.0f}};
    m_cabin.build(cabin);
    m_shape.add(Shape::makeConvexHull(m_cabin), {}, 0.05f);
    m_shape.finish();
    chassis = world.create(LocalTransform{at}, Collider{Shape::makeCompound(m_shape), {}, {}, false});
    world.getMut<Collider>(chassis)->material.friction = 0.3f;
    RigidBody rigid;
    rigid.mass = 1250.0f;
    rigid.angularDamping = 0.15f;
    rigid.allowSleeping = false;
    world.add(chassis, nt::move(rigid));
    const auto part = [&](Vec3 place, Vec3 size, render::MaterialId material, f32 pitch = 0.0f) {
        const Entity e = build.decor(place, build.cube(size), material, about({1, 0, 0}, pitch));
        ecs::setParent(world, e, chassis);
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
        part({x, 0.0f, -2.05f}, {0.3f, 0.12f, 0.06f}, build.glow(0xFFF6E0, 9000.0f));
        m_brakeLights[i] = part({x, 0.02f, 2.05f}, {0.34f, 0.1f, 0.06f}, m_dark);
    }
    WheeledVehicle car;
    car.desc.engineTorque = look.torque;
    car.desc.antiRoll = 9000.0f;
    for (u32 i = 0; i < kWheels; ++i) {
        const bool front = i < 2, right = i % 2 != 0;
        physics::WheelDesc& wheel = car.wheels.emplace();
        wheel.mount = {right ? 0.8f : -0.8f, 0.0f, front ? -1.32f : 1.32f};
        wheel.radius = 0.34f;
        wheel.suspensionLength = 0.38f;
        wheel.grip = front ? 1.0f : 1.05f;
        wheel.steered = front;
        wheel.driven = !front || look.allWheels;
        wheel.handbraked = !front;
        const Entity shown = car.shown.push(world.create(LocalTransform{}));
        ecs::setParent(world, shown, chassis);
        const Quat across = about({0, 0, 1}, kPi * 0.5f);
        ecs::setParent(world, build.decor({}, build.cylinder(0.34f, 0.24f), tire, across), shown);
        ecs::setParent(world, build.decor({}, build.cylinder(0.21f, 0.26f), rim, across), shown);
        for (u32 s = 0; s < 3; ++s) ecs::setParent(world, build.decor({}, build.cube({0.27f, 0.4f, 0.05f}), rim, about({1, 0, 0}, kPi / 3.0f * static_cast<f32>(s))), shown);
        ParticleEmitter smoke;
        smoke.emitter = {.radius = 0.12f, .spread = 1.0f, .speedMin = 0.2f, .speedMax = 0.9f, .drag = 1.0f, .rate = 45.0f, .lifetimeMin = 0.6f, .lifetimeMax = 1.6f, .sizeStart = 0.25f, .sizeEnd = 1.4f,
                         .colorStart = {0.7f, 0.7f, 0.72f, 0.28f}, .colorEnd = {0.7f, 0.7f, 0.72f, 0.0f}, .intensity = 1.0f, .gravity = {0, 0.4f, 0}, .additive = false, .lit = true, .enabled = false, .capacity = 256};
        m_smoke[i] = world.create(LocalTransform{}, nt::move(smoke));
    }
    world.add(chassis, nt::move(car));
    AudioSource hum(basics::makeEngine(), true);
    hum.voice.volume = 0.35f;
    world.add(chassis, nt::move(hum));
    driver.reset();
    m_slip = 0.0f;
}

void Car::drive(const Driver::Controls& controls, f32 dt) {
    ecs::World& world = m_engine->world();
    WheeledVehicle& car = *world.getMut<WheeledVehicle>(chassis);
    driver.drive(car.input, controls, speed(), dt);
    const physics::Vehicle* const wheels = vehicle();
    AudioSource& hum = *world.getMut<AudioSource>(chassis);
    hum.voice.pitch = 0.6f + (wheels ? wheels->rpm() : 900.0f) / 3500.0f;
    hum.voice.volume = 0.22f + 0.25f * car.input.throttle;
    for (const Entity light : m_brakeLights) world.getMut<MeshRenderer>(light)->materials[0] = car.input.brake > 0.05f || car.input.handbrake ? m_red : m_dark;
}

void Car::follow() {
    m_slip = 0.0f;
    const physics::Vehicle* const wheels = vehicle();
    if (!wheels) return;
    ecs::World& world = m_engine->world();
    for (u32 i = 0; i < kWheels; ++i) {
        const physics::Vehicle::Wheel& wheel = wheels->wheels()[i];
        m_slip = max(m_slip, wheel.grounded ? wheel.slip : 0.0f);
        world.getMut<ParticleEmitter>(m_smoke[i])->emitter.enabled = wheel.grounded && wheel.slip > 2.5f;
        world.getMut<LocalTransform>(m_smoke[i])->value.translation = wheel.contact;
    }
}

void Car::move(const Transform& at) {
    const physics::BodyId body = m_engine->bodyOf(chassis);
    if (!body.valid()) return;
    m_engine->world().getMut<LocalTransform>(chassis)->value = at;
    m_engine->physics().setVelocity(body, {});
    m_engine->physics().setAngularVelocity(body, {});
    if (physics::Vehicle* const wheels = vehicle()) wheels->reset();
    driver.reset();
}

bool Car::putUpright() {
    const physics::Vehicle* const wheels = vehicle();
    physics::Pose pose;
    if (!wheels || !wheels->findUpright(pose)) return false;
    move({pose.position, pose.rotation, Vec3{1.0f}});
    return true;
}

void Car::setAllWheels(bool all) {
    WheeledVehicle& car = *m_engine->world().getMut<WheeledVehicle>(chassis);
    for (u32 i = 0; i < 2; ++i) car.wheels[i].driven = all;
    ++car.version;
}

f32 Car::speed() const {
    const physics::Vehicle* const wheels = vehicle();
    return wheels ? wheels->forwardSpeed() : 0.0f;
}
const physics::VehicleInput& Car::input() const { return m_engine->world().get<WheeledVehicle>(chassis)->input; }
f32 Car::maxRpm() const { return m_engine->world().get<WheeledVehicle>(chassis)->desc.maxRpm; }

} // namespace nt::packs::vehicles
