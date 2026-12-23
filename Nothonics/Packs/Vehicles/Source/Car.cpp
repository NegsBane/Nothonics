#include <Nothonics/Packs/Vehicles/Car.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Sounds.h>

namespace nt::packs::vehicles {

using namespace runtime;
using physics::Shape;

namespace {
constexpr Vec3 kUp{0, 1, 0};
struct Springs {
    f32 length, frequency; // m, Hz
    constexpr f32 rest() const { return length - 9.81f / ((kTwoPi * frequency) * (kTwoPi * frequency)); } // with the car on them
};
constexpr Springs kSoft{0.38f, 1.6f}, kSport{0.13f, 2.4f}; // sport: its wheels stay below the fenders
constexpr f32 kHubs = -kSoft.rest(); // where the wheels' centers are when the car stands, from its middle
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

// The parts of a model, by how their names begin. The first one that fits counts.
enum class Finish : u8 { Paint, Glass, Lens, Lamp, BrakeLamp, Screen, Solid };
struct PartFinish {
    StringView name;
    Finish finish;
    u32 color = 0;
    f32 roughness = 0.5f, metallic = 0.0f;
};
constexpr u32 kCarbon = 0x1D1F22;
constexpr PartFinish kFinishes[] = {
    {"body", Finish::Paint}, {"door_handle", Finish::Paint}, {"mirror_housing", Finish::Paint},
    {"windshield_frame", Finish::Solid, 0x101113, 0.35f}, {"side_window_frame", Finish::Solid, 0x101113, 0.35f},
    {"windshield", Finish::Glass}, {"side_window", Finish::Glass}, {"rear_window", Finish::Glass},
    {"headlight_lens", Finish::Lens}, {"headlight_strip", Finish::Lamp}, {"headlight_lamp", Finish::Solid, 0xAEB6C0, 0.2f, 1.0f},
    {"tail_light_strip", Finish::BrakeLamp}, {"display", Finish::Screen},
    {"tire", Finish::Solid, 0x17181A, 0.9f}, {"rim", Finish::Solid, 0x3A3C40, 0.3f, 0.9f}, {"brake_disc", Finish::Solid, 0x8A8D91, 0.35f, 1.0f}, {"brake_caliper", Finish::Solid, 0xD21F1F, 0.35f},
    {"exhaust", Finish::Solid, 0xC9C2B5, 0.25f, 1.0f}, {"drivetrain", Finish::Solid, 0xA89F92, 0.45f, 0.9f}, {"mirror_glass", Finish::Solid, 0xAEB9C4, 0.05f, 1.0f},
    {"diffuser", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"engine_cover", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"front_blade", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"front_trim", Finish::Solid, kCarbon, 0.32f, 0.2f},
    {"hood_panel", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"rear_bumper", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"rear_recess", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"roof_panel", Finish::Solid, kCarbon, 0.32f, 0.2f},
    {"side_skirt", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"side_vent_slat", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"splitter", Finish::Solid, kCarbon, 0.32f, 0.2f}, {"wing", Finish::Solid, kCarbon, 0.32f, 0.2f},
    {"seat_stripe", Finish::Solid, 0x2A55A8, 0.7f}, {"seat", Finish::Solid, 0x2C2F33, 0.75f}, {"dashboard", Finish::Solid, 0x2C2F34, 0.7f}, {"cabin", Finish::Solid, 0x24262A, 0.85f}, {"steering", Finish::Solid, 0x1E2023, 0.6f},
    {"license", Finish::Solid, 0x4A4F57, 0.5f},
    {"", Finish::Solid, 0x141517, 0.65f}, // grilles, ducts, gaps
};
const PartFinish& finishOf(StringView name) {
    u32 i = 0;
    while (!name.startsWith(kFinishes[i].name)) ++i;
    return kFinishes[i];
}
} // namespace

void Car::repaint(u32 color) {
    if (!m_engine) return;
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(color), desc.roughness = 0.25f, desc.metallic = 0.3f;
    m_engine->scene().setMaterial(m_paint, desc);
}

void Car::dress(WorldBuilder& build, const Model& model, WheeledVehicle& car, Vec3 lift) {
    ecs::World& world = m_engine->world();
    const Transform turned{lift, about(kUp, kPi), Vec3{1.0f}}; // it comes looking the other way
    const Entity root = model.spawn(world, turned);
    ecs::setParent(world, root, chassis);
    m_red = build.glow(0xFF1A10, 9000.0f), m_dark = build.glow(0xB01008, 500.0f);
    const Array<Entity> nodes = world.get<ModelInstance>(root)->nodes;
    for (const Entity node : nodes) {
        const EntityName* const named = world.get<EntityName>(node);
        if (!named) continue;
        const StringView name = named->name.view();
        MeshRenderer* const shown = world.getMut<MeshRenderer>(node);
        if (!shown) continue;
        const PartFinish& finish = finishOf(name);
        render::MaterialId material = m_paint;
        switch (finish.finish) {
        case Finish::Paint: break;
        case Finish::Glass: material = m_glass; break;
        case Finish::Lens: material = m_lens; break;
        case Finish::Lamp: material = build.glow(0xF4F8FF, 9000.0f); break;
        case Finish::BrakeLamp: material = m_dark, m_brakeLights.push(node); break;
        case Finish::Screen: material = build.glow(0x6FB4E8, 250.0f); break;
        case Finish::Solid: material = build.paint(finish.color, finish.roughness, finish.metallic); break;
        }
        for (render::MaterialId& each : shown->materials) each = material;
        const bool caliper = name.startsWith("brake_caliper");
        if (!caliper && !name.startsWith("tire") && !name.startsWith("rim") && !name.startsWith("brake_disc")) continue;
        // To the wheel that it is nearest to
        Transform place = turned * world.get<LocalTransform>(node)->value;
        const auto middle = [&](u32 wheel) { return Vec3{car.wheels[wheel].mount.x, kHubs, car.wheels[wheel].mount.z}; };
        u32 nearest = 0;
        for (u32 i = 1; i < kWheels; ++i) {
            if (length(place.translation - middle(i)) < length(place.translation - middle(nearest))) nearest = i;
        }
        place.translation -= middle(nearest);
        world.getMut<LocalTransform>(node)->value = place;
        ecs::setParent(world, node, caliper ? chassis : car.shown[nearest]);
        if (caliper) m_calipers.push({node, nearest, place});
    }
}

void Car::create(Engine& engine, WorldBuilder& build, const Transform& at, const CarLook& look) {
    destroy();
    if (m_paint == render::kInvalidId) {
        render::MaterialDesc desc;
        m_paint = engine.scene().addMaterial(desc);
        desc.baseColor = {0.012f, 0.016f, 0.02f, 0.62f}, desc.roughness = 0.04f, desc.transparent = true;
        m_glass = engine.scene().addMaterial(desc);
        desc.baseColor = {0.6f, 0.68f, 0.78f, 0.16f};
        m_lens = engine.scene().addMaterial(desc);
    }
    m_engine = &engine;
    repaint(look.color);
    ecs::World& world = engine.world();
    const render::MaterialId body = m_paint, glass = build.paint(0x11161C, 0.08f), tire = build.paint(0x17181A, 0.9f), rim = build.paint(0xB9BEC6, 0.3f, 1.0f);
    m_dark = build.paint(0x5A1010, 0.4f);
    m_red = build.glow(0xFF1A10, 6000.0f);
    m_shape = {};
    // Where the wheels are, and how large
    Vec3 hubs[kWheels] = {{-0.8f, 0, -1.32f}, {0.8f, 0, -1.32f}, {-0.8f, 0, 1.32f}, {0.8f, 0, 1.32f}};
    f32 radius = 0.34f;
    Vec3 half{0.86f, 0.26f, 2.05f};
    if (look.model) {
        look.model->forEachNode([&](StringView name, const Transform& at_) {
            if (!name.startsWith("tire")) return;
            const Vec3 hub = about(kUp, kPi).rotate(at_.translation);
            hubs[(hub.z > 0.0f ? 2 : 0) + (hub.x > 0.0f ? 1 : 0)] = {hub.x, 0, hub.z};
            radius = hub.y; // it stands on the ground
        });
        const Aabb box = look.model->bounds();
        half.x = 0.93f * box.max.x, half.z = 0.5f * (box.max.z - box.min.z) - 0.1f;
    }
    m_shape.add(Shape::makeBox(half), {{0, -0.06f, 0}, {}});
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
    if (!look.model) {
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
            m_brakeLights.push(part({x, 0.02f, 2.05f}, {0.34f, 0.1f, 0.06f}, m_dark));
        }
    }
    WheeledVehicle car;
    car.desc.engineTorque = look.torque;
    car.desc.antiRoll = 9000.0f;
    for (u32 i = 0; i < kWheels; ++i) {
        const bool front = i < 2;
        physics::WheelDesc& wheel = car.wheels.emplace();
        const Springs springs = look.model ? kSport : kSoft;
        wheel.mount = hubs[i] + Vec3{0, kHubs + springs.rest(), 0};
        wheel.radius = radius;
        wheel.suspensionLength = springs.length;
        wheel.suspensionFrequency = springs.frequency;
        wheel.grip = look.grip * (front ? 1.0f : 1.05f);
        wheel.steered = front;
        wheel.driven = !front || look.allWheels;
        wheel.handbraked = !front;
        const Entity shown = car.shown.push(world.create(LocalTransform{}));
        ecs::setParent(world, shown, chassis);
        const Quat across = about({0, 0, 1}, kPi * 0.5f);
        if (!look.model) {
            ecs::setParent(world, build.decor({}, build.cylinder(0.34f, 0.24f), tire, across), shown);
            ecs::setParent(world, build.decor({}, build.cylinder(0.21f, 0.26f), rim, across), shown);
        }
        for (u32 s = 0; s < 3 && !look.model; ++s) ecs::setParent(world, build.decor({}, build.cube({0.27f, 0.4f, 0.05f}), rim, about({1, 0, 0}, kPi / 3.0f * static_cast<f32>(s))), shown);
        ParticleEmitter smoke;
        smoke.emitter = {.radius = 0.12f, .spread = 1.0f, .speedMin = 0.2f, .speedMax = 0.9f, .drag = 1.0f, .rate = 45.0f, .lifetimeMin = 0.6f, .lifetimeMax = 1.6f, .sizeStart = 0.25f, .sizeEnd = 1.4f,
                         .colorStart = {0.7f, 0.7f, 0.72f, 0.28f}, .colorEnd = {0.7f, 0.7f, 0.72f, 0.0f}, .intensity = 1.0f, .gravity = {0, 0.4f, 0}, .additive = false, .lit = true, .enabled = false, .capacity = 256};
        m_smoke[i] = world.create(LocalTransform{}, nt::move(smoke));
    }
    if (look.model) dress(build, *look.model, car, {0, kHubs - radius, 0});
    world.add(chassis, nt::move(car));
    AudioSource hum(basics::makeEngine(), true);
    hum.voice.volume = 0.35f;
    world.add(chassis, nt::move(hum));
    driver.reset();
    m_slip = 0.0f;
}

void Car::destroy() {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    if (world.alive(chassis)) world.destroyRecursive(chassis);
    for (const Entity smoke : m_smoke) {
        if (world.alive(smoke)) world.destroy(smoke);
    }
    m_brakeLights.clear(), m_calipers.clear();
    m_engine = nullptr;
}

void Car::drive(const Driver::Controls& controls, f32 dt) {
    ecs::World& world = m_engine->world();
    WheeledVehicle& car = *world.getMut<WheeledVehicle>(chassis);
    driver.drive(car.input, controls, speed(), dt);
    const physics::Vehicle* const wheels = vehicle();
    AudioSource& hum = *world.getMut<AudioSource>(chassis);
    hum.voice.pitch = 0.6f + (wheels ? wheels->rpm() : 900.0f) / 3500.0f;
    hum.voice.volume = 0.22f + 0.25f * car.input.throttle;
    const render::MaterialId light = car.input.brake > 0.05f || car.input.handbrake ? m_red : m_dark;
    for (const Entity lamp : m_brakeLights) {
        for (render::MaterialId& each : world.getMut<MeshRenderer>(lamp)->materials) each = light;
    }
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
    for (const Caliper& caliper : m_calipers) {
        const Transform wheel = world.get<LocalTransform>(world.get<WheeledVehicle>(chassis)->shown[caliper.wheel])->value;
        const Vec3 axle = wheel.rotation.rotate({1, 0, 0});
        world.getMut<LocalTransform>(caliper.entity)->value = Transform{wheel.translation, about(kUp, atan2(-axle.z, axle.x)), Vec3{1.0f}} * caliper.place;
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
