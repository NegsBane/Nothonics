#include <Game/DungeonDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Surfaces.h>
#include <Nothonics/Packs/Medieval/Arms.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::packs::basics;
using namespace nt::packs::medieval;
using input::Control;
using physics::Shape;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
CVar<f32> gYaw("sandbox.dungeonYaw", 0.0f, "Unattended runs of the Dungeon demo: turns the camera around the knight, radians");

CVar<String> gFirst("sandbox.dungeonFirst", "", "Unattended runs of the Dungeon demo: what the knight smashes first, such as \"wall, chest\"");

constexpr f32 kHigh = 4.4f, kLow = 3.4f; // ceilings
constexpr f32 kWall = 0.5f;
constexpr f32 kGateHigh = 3.0f;
constexpr Vec3 kLamp{0, 4.3f, -1.6f}, kWinchAt{-4.2f, 1.3f, -2.2f};
constexpr Vec3 kWeightAt{6.75f, 2.75f, -5.15f};
constexpr f32 kPulley = 4.18f;

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
Vec3 level(Vec3 v) { return {v.x, 0, v.z}; }
Vec3 unit(Vec3 v, Vec3 otherwise = {0, 0, -1}) {
    const f32 size = length(v);
    return size > 1e-4f ? v * (1.0f / size) : otherwise;
}

// Where the gears are, and the angle at which each meets the one before.
struct GearPlace {
    Kind kind;
    Vec3 at;
    f32 toNext;
};
constexpr GearPlace kGears[] = {{Kind::GearLarge, {3.25f, 1.5f, -5.84f}, -0.3f}, {Kind::GearMiddle, {4.6113f, 1.0789f, -5.84f}, 1.1f}, {Kind::GearSmall, {5.0195f, 1.881f, -5.84f}, 0.0f}};
} // namespace

// --- The place ----------------------------------------------------------------------------------------------------------------------

bool DungeonDemo::build() {
    free = false;
    panel = {16, 60};
    setSun(0.5f, 0.0f, 0.0f);
    // No sky in here: a little light from everywhere, that has found its way around many corners
    dimSky({6.05f, 6.05f, 7.04f}, {3.3f, 3.3f, 3.84f});
    render::RenderSettings& settings = engine().renderer().settings;
    settings.autoExposure = false;
    settings.manualEv100 = 6.1f;
    settings.exposureCompensation = 0.0f;
    settings.maxShadowedLights = 6;

    if (!m_medieval.make(engine())) return false;
    m_walls = addMaterial(engine().scene(), makeStones(1024, 4, 7, colorFromHex(0x9C9384), colorFromHex(0x5E574D)));
    m_floor = addMaterial(engine().scene(), makeStones(512, 3, 3, colorFromHex(0x857D70), colorFromHex(0x4A443C)));
    buildRooms();
    buildMechanism();
    m_glitter = makeGlitter();

    wardrobe().dress(knightLook(Knight::Crimson), 21, m_kit);
    m_gear = makeSwordAndShield(engine());
    m_colors = paint(knightColor(Knight::Crimson), 0.55f);

    m_coins = makeCoins(72);
    m_tick = makeKnock(1.9f, 12);
    m_whoosh[0] = makeWhoosh(0.24f, 8), m_whoosh[1] = makeWhoosh(0.34f, 9);
    m_thud = makeThud(6);
    m_steps[0] = makeStep(1), m_steps[1] = makeStep(2);
    m_noises.swing = &m_whoosh[0], m_noises.greatSwing = &m_whoosh[1];
    m_noises.steps[0] = &m_steps[0], m_noises.steps[1] = &m_steps[1];

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_run = button("run", Key::LeftShift, GamepadButton::LeftShoulder);
    m_attack = button("attack", Key::J, GamepadButton::X);
    m_attack->bind(Control::mouse(input::MouseControl::Left));
    m_heavy = button("heavy blow", Key::K, GamepadButton::Y);
    m_heavy->bind(Control::mouse(input::MouseControl::Right));
    m_thrust = button("thrust", Key::F, GamepadButton::RightShoulder);
    m_dodge = button("dodge", Key::Space, GamepadButton::B);
    m_again = button("again", Key::R);
    m_follow.distance = 3.2f;
    m_follow.pivot = {0, 1.5f, 0};
    m_follow.shoulder = {0.55f, 0.2f, 0};
    m_follow.lag = 0.09f;
    m_shake.angles = {0.012f, 0.012f, 0.02f};
    newGame();
    captureMouse(true);
    return true;
}

ecs::Entity DungeonDemo::slab(Vec3 low, Vec3 high, render::MaterialId material, f32 repeats, bool solid, Vec3 up) {
    const Vec3 middle = (low + high) * 0.5f, size = high - low;
    const Entity e = decor(middle, engine().scene().addMesh(makeSlab(size, repeats, up, {fract(low.x * 0.37f + low.z * 0.21f), low.y * repeats})), material);
    if (solid) world().add(e, Collider{Shape::makeBox(size * 0.5f), {}, {}, false});
    return e;
}

void DungeonDemo::buildRooms() {
    const auto wall = [&](f32 x0, f32 x1, f32 z0, f32 z1, f32 y0, f32 y1) { slab({x0, y0, z0}, {x1, y1, z1}, m_walls, 0.5f); };
    // The hall, with openings to the north (the gate), the west (behind bricks) and the east (a door)
    wall(-8.5f, -1.5f, -6.5f, -6.0f, 0, kHigh), wall(1.5f, 8.5f, -6.5f, -6.0f, 0, kHigh), wall(-1.5f, 1.5f, -6.5f, -6.0f, kGateHigh, kHigh);
    wall(-8.5f, 8.5f, 6.0f, 6.5f, 0, kHigh);
    wall(-8.5f, -8.0f, -6.0f, -1.5f, 0, kHigh), wall(-8.5f, -8.0f, 1.5f, 6.0f, 0, kHigh), wall(-8.5f, -8.0f, -1.5f, 1.5f, 2.6f, kHigh);
    wall(8.0f, 8.5f, -6.0f, -0.85f, 0, kHigh), wall(8.0f, 8.5f, 0.85f, 6.0f, 0, kHigh), wall(8.0f, 8.5f, -0.85f, 0.85f, 2.5f, kHigh);
    // The rooms to the west and the east
    constexpr f32 kSides[] = {-1.0f, 1.0f};
    for (const f32 side : kSides) {
        const f32 a = side < 0.0f ? -14.5f : 8.5f, b = side < 0.0f ? -8.5f : 14.5f, end = side * 14.5f;
        wall(a, b, -4.0f - kWall, -4.0f, 0, kLow), wall(a, b, 4.0f, 4.0f + kWall, 0, kLow);
        wall(min(end, end + side * kWall), max(end, end + side * kWall), -4.5f, 4.5f, 0, kLow);
        slab({a - 0.01f, kLow, -4.5f}, {b + 0.01f, kLow + 0.3f, 4.5f}, m_floor, 0.5f);
        for (u32 i = 0; i < 2; ++i) slab({a, kLow - 0.24f, -1.6f + 3.0f * static_cast<f32>(i)}, {b, kLow, -1.4f + 3.0f * static_cast<f32>(i)}, m_medieval.models.wood, 1.0f, false, {1, 0, 0});
    }
    // The crypt to the north
    wall(-6.0f, -5.5f, -14.5f, -6.5f, 0, kHigh), wall(5.5f, 6.0f, -14.5f, -6.5f, 0, kHigh), wall(-6.0f, 6.0f, -15.0f, -14.5f, 0, kHigh);
    slab({-6.0f, kHigh, -15.0f}, {6.0f, kHigh + 0.3f, -6.0f}, m_floor, 0.5f);
    slab({-8.5f, kHigh, -6.0f}, {8.5f, kHigh + 0.3f, 6.5f}, m_floor, 0.5f);
    slab({-15.0f, -0.5f, -15.0f}, {15.0f, 0.0f, 6.5f}, m_floor, 0.5f);

    // Pillars and beams carry the ceiling
    for (const f32 x : kSides) {
        for (const f32 z : kSides) {
            const Vec3 at{x * 4.2f, 0, z * 2.6f};
            slab(at + Vec3{-0.36f, 0, -0.36f}, at + Vec3{0.36f, kHigh, 0.36f}, m_walls, 0.7f);
            slab(at + Vec3{-0.47f, 0, -0.47f}, at + Vec3{0.47f, 0.28f, 0.47f}, m_medieval.models.stone, 1.0f);
            slab(at + Vec3{-0.47f, 3.5f, -0.47f}, at + Vec3{0.47f, 3.8f, 0.47f}, m_medieval.models.stone, 1.0f, false);
        }
        slab({-8.0f, 3.8f, x * 2.6f - 0.17f}, {8.0f, kHigh - 0.25f, x * 2.6f + 0.17f}, m_medieval.models.wood, 1.0f, false, {1, 0, 0});
    }
    for (u32 i = 0; i < 6; ++i) {
        const f32 x = -6.6f + 2.64f * static_cast<f32>(i);
        slab({x - 0.12f, kHigh - 0.25f, -6.0f}, {x + 0.12f, kHigh, 6.0f}, m_medieval.models.wood, 1.0f, false, {0, 0, 1});
        if (abs(x) < 5.0f) slab({x - 0.12f, kHigh - 0.25f, -14.5f}, {x + 0.12f, kHigh, -6.5f}, m_medieval.models.wood, 1.0f, false, {0, 0, 1});
    }
    // A carpet, and stones to put something on
    decor({0, 0.006f, 0.1f}, cube({2.1f, 0.012f, 11.4f}), paint(0x5C1A1C, 0.95f));
    decor({0, 0.005f, 0.1f}, cube({2.4f, 0.01f, 11.6f}), paint(0x9A7431, 0.9f));
    decor({0, 0.006f, -10.4f}, cube({2.1f, 0.012f, 6.6f}), paint(0x5C1A1C, 0.95f));
}

void DungeonDemo::buildMechanism() {
    const render::MaterialId iron = m_medieval.models.iron;
    // What the gears turn on
    slab({2.2f, 0.35f, -6.0f}, {5.7f, 0.55f, -5.95f}, m_medieval.models.wood, 1.0f, false, {1, 0, 0});
    slab({2.2f, 2.5f, -6.0f}, {5.7f, 2.7f, -5.95f}, m_medieval.models.wood, 1.0f, false, {1, 0, 0});
    for (const GearPlace& gear : kGears) {
        beam(gear.at - Vec3{0, 0, 0.16f}, gear.at + Vec3{0, 0, 0.11f}, 0.05f, iron);
        slab({gear.at.x - 0.1f, 0.5f, -6.0f}, {gear.at.x + 0.1f, 2.55f, -5.945f}, m_medieval.models.wood, 1.0f, false);
    }
    // Pulleys, and the chain from the last gear to the weight
    beam({kGears[2].at.x, kPulley, -5.95f}, {kGears[2].at.x, kPulley, -5.7f}, 0.11f, iron);
    beam({kWeightAt.x, kPulley, -5.35f}, {kWeightAt.x, kPulley, -4.95f}, 0.11f, iron);
}

void DungeonDemo::clear() {
    m_knight.destroy();
    m_things.clear();
    m_loose.clear();
    m_links.clear();
    m_bars = m_weight = {};
}

u32 DungeonDemo::roomOf(Vec3 at) { return at.x < -8.6f ? 2 : at.x > 8.6f ? 1 : at.z < -6.5f ? 3 : 0; }

u32 DungeonDemo::place(Kind kind, Vec3 at, f32 yaw, Aabb anchors) {
    Thing thing;
    thing.kind = kind;
    thing.home = at;
    thing.room = roomOf(at);
    thing.entity = m_medieval.place(kind, at, yaw, anchors);
    // What has been hit shows for a moment how much of it is left
    const f32 blows = static_cast<f32>(infoOf(kind).blows);
    HealthBar bar;
    bar.offset = {0, max(m_medieval.models.bounds(kind).max.y, 0.2f) + 0.25f, 0};
    bar.width = 0.6f, bar.seconds = 1.8f, bar.whenHurt = true;
    world().add(thing.entity, Health{blows, blows});
    world().add(thing.entity, move(bar));
    if (const Entity light = world().get<Smashable>(thing.entity)->light; !light.isNull()) m_loose.push(light);
    m_things.push(thing);
    return m_things.size() - 1;
}

void DungeonDemo::newGame() {
    for (const Thing& thing : m_things) world().destroyRecursive(thing.entity);
    for (const Entity e : m_loose) {
        if (world().alive(e)) world().destroyRecursive(e);
    }
    m_knight.destroy();
    m_things.clear(), m_loose.clear(), m_links.clear();
    engine().overlay().clear();
    m_random = Pcg32(7);
    m_broken = 0;
    m_target = kNobody;
    m_won = 0.0f;
    m_gate = Gate::Shut;
    m_turn = m_ticks = m_lift = m_fallen = 0.0f, m_spin = 0.55f;
    m_lampFalls = false;

    // --- The hall
    constexpr f32 kEast = -kHalfPi, kWest = kHalfPi; // things on these walls look into the hall
    const Aabb behind{{-1, -1, -1}, {1, 1, 0.004f}}, foot{{-3, -1, -3}, {3, 0.03f, 3}};
    place(Kind::Torch, {-3.0f, 1.75f, -6.0f}, 0.0f, behind), place(Kind::Torch, {7.5f, 1.75f, -6.0f}, 0.0f, behind);
    place(Kind::Torch, {-3.2f, 1.75f, 6.0f}, kPi, behind), place(Kind::Torch, {3.2f, 1.75f, 6.0f}, kPi, behind);
    place(Kind::Torch, {-8.0f, 1.75f, -2.6f}, kWest, behind), place(Kind::Torch, {-8.0f, 1.75f, 2.6f}, kWest, behind);
    place(Kind::Torch, {8.0f, 1.75f, -2.4f}, kEast, behind), place(Kind::Torch, {8.0f, 1.75f, 2.4f}, kEast, behind);
    place(Kind::Brazier, {-2.1f, 0, 3.0f}, 0.3f), place(Kind::Brazier, {2.1f, 0, 3.0f}, 0.9f);
    place(Kind::Crate, {1.75f, 0, 0.9f}, 0.35f), place(Kind::Barrel, {-1.9f, 0, 0.75f}, 0.2f);
    place(Kind::Crate, {7.2f, 0, 5.2f}, 0.05f), place(Kind::Crate, {6.15f, 0, 5.3f}, -0.08f), place(Kind::Crate, {6.75f, 0.862f, 5.25f}, 0.3f);
    place(Kind::Box, {7.3f, 0, 4.2f}, 0.4f), place(Kind::Box, {5.3f, 0, 5.4f}, 0.2f), place(Kind::Box, {5.35f, 0.552f, 5.4f}, 0.7f);
    place(Kind::Barrel, {-7.3f, 0, 5.3f}), place(Kind::Barrel, {-6.5f, 0, 5.4f}, 1.0f), place(Kind::Barrel, {-7.2f, 0, 4.5f}, 2.0f);
    place(Kind::Shelf, {-6.3f, 0, -5.8f}), place(Kind::Urn, {-4.9f, 0, -5.4f}), place(Kind::Vase, {-4.3f, 0, -5.55f}, 1.0f), place(Kind::Urn, {-2.05f, 0, -5.4f}, 2.0f);
    place(Kind::Urn, {7.45f, 0, 1.45f}), place(Kind::Urn, {7.45f, 0, -1.45f}, 1.0f), place(Kind::Vase, {7.5f, 0, -3.4f}, 0.4f), place(Kind::Vase, {7.35f, 0, -4.0f}, 1.4f);
    place(Kind::Vase, {-7.5f, 0, -3.6f}), place(Kind::Vase, {-7.45f, 0, 3.5f}, 0.7f);
    place(Kind::Table, {kLamp.x, 0, kLamp.z});
    constexpr Vec3 kStools[] = {{-0.55f, 0, 0.85f}, {0.6f, 0, 0.8f}, {-0.5f, 0, -0.85f}, {0.55f, 0, -0.8f}}, kJugs[] = {{-0.7f, 0.802f, 0.1f}, {0.05f, 0.802f, -0.2f}, {0.3f, 0.802f, 0.22f}, {0.75f, 0.802f, -0.1f}};
    for (const Vec3 at : kStools) place(Kind::Stool, level(kLamp) + at, at.x * 3.0f);
    for (const Vec3 at : kJugs) place(Kind::Jug, level(kLamp) + at, at.z * 9.0f);
    m_door = place(Kind::Door, {8.25f, 0, 0}, kEast, {{-0.9f, 0, -1}, {-0.84f, 3, 1}});
    m_wall = place(Kind::Wall, {-8.25f, 0, 0}, kWest, foot);

    // --- The chandelier hangs on a rope that ends at the winch
    m_chandelier = place(Kind::Chandelier, kLamp, 0.2f, {{-0.2f, -0.04f, -0.2f}, {0.2f, 0.1f, 0.2f}});
    m_winch = place(Kind::Winch, kWinchAt, 0.0f, behind);
    const render::MaterialId rope = paint(0xB49A6A, 0.95f);
    const Vec3 corner{kWinchAt.x, kLamp.y + 0.03f, kWinchAt.z + 0.17f};
    m_ropes[0] = beam(kLamp + Vec3{0, 0.03f, 0}, corner, 0.014f, rope);
    m_ropes[1] = beam(corner, kWinchAt + Vec3{0, 0.08f, 0.24f}, 0.014f, rope);
    for (const Entity e : m_ropes) m_loose.push(e);
    for (u32 i = 0; i < kCandles; ++i) {
        LightSource light;
        light.light.color = {1, 0.7f, 0.45f, 1}, light.light.intensity = 620.0f, light.light.range = 11.0f, light.light.castShadows = true;
        const LocalTransform at{Transform::fromTranslation(kLamp + candleAt(i))};
        m_flames[i] = i == 0 ? world().create(LocalTransform{Transform::fromTranslation(kLamp - Vec3{0, 1.0f, 0})}, light) : world().create(at, EffectPlayer{&m_medieval.candle});
        m_loose.push(m_flames[i]);
    }

    // --- The gate, the gears that keep it shut, and the weight that would open it
    for (u32 i = 0; i < 3; ++i) m_gears[i] = place(kGears[i].kind, kGears[i].at, 0.0f, {{-0.03f, -0.03f, -1}, {0.03f, 0.03f, 1}});
    geometry::Mesh bars;
    for (u32 i = 0; i < 9; ++i) bars.append(geometry::makeCylinder(0.032f, kGateHigh, 10).toMesh(0.6f), Mat4::translation({-1.32f + 0.33f * static_cast<f32>(i), 0, 0}));
    for (u32 i = 0; i < 5; ++i) bars.append(geometry::makeCube({3.0f, 0.07f, 0.035f}).toMesh(0.6f), Mat4::translation({0, -1.2f + 0.6f * static_cast<f32>(i), 0}));
    m_bars = decor({0, kGateHigh * 0.5f, -6.25f}, engine().scene().addMesh(bars), m_medieval.models.iron);
    world().add(m_bars, Collider{Shape::makeBox({1.5f, kGateHigh * 0.5f, 0.05f}), {}, {}, false});
    RigidBody lifted;
    lifted.type = physics::BodyType::Kinematic;
    world().add(m_bars, lifted);
    m_weight = decor(kWeightAt, engine().scene().addMesh(makeSlab({0.78f, 0.7f, 0.78f}, 0.9f)), m_medieval.models.stone);
    world().add(m_weight, Collider{Shape::makeBox({0.39f, 0.35f, 0.39f}), {}, {}, false});
    m_loose.pushAll(m_bars, m_weight);
    const render::MeshId link = engine().scene().addMesh(geometry::makeTorus(0.036f, 0.01f, 12, 6).toMesh());
    for (u32 i = 0; i < 130; ++i) m_links.push(decor({0, -5, 0}, link, m_medieval.models.iron)), m_loose.push(m_links.back());
    place(Kind::Crate, {kWeightAt.x, 0, kWeightAt.z}, 0.1f), place(Kind::Barrel, {5.75f, 0, -5.4f}, 0.4f);

    // --- Behind the door
    place(Kind::Torch, {11.5f, 1.75f, -4.0f}, 0.0f, behind), place(Kind::Torch, {11.5f, 1.75f, 4.0f}, kPi, behind);
    place(Kind::Crate, {13.9f, 0, -3.4f}, 0.1f), place(Kind::Crate, {12.9f, 0, -3.45f}, -0.05f), place(Kind::Crate, {13.45f, 0.862f, -3.4f}, 0.2f), place(Kind::Box, {13.9f, 0, -2.5f}, 0.5f);
    place(Kind::Shelf, {14.3f, 0, 0.0f}, kEast);
    place(Kind::Barrel, {13.9f, 0, 3.4f}), place(Kind::Barrel, {13.1f, 0, 3.5f}, 0.7f), place(Kind::Barrel, {13.95f, 0, 2.6f}, 1.3f), place(Kind::Barrel, {12.3f, 0, 3.45f}, 2.0f);
    place(Kind::Table, {10.4f, 0, 3.35f}), place(Kind::Vase, {9.8f, 0.802f, 3.4f}), place(Kind::Jug, {10.4f, 0.802f, 3.3f}), place(Kind::Vase, {11.0f, 0.802f, 3.35f}, 1.0f);
    place(Kind::Box, {9.2f, 0, -3.5f}, 0.2f), place(Kind::Box, {9.9f, 0, -3.55f}, 0.6f), place(Kind::Box, {9.5f, 0.552f, -3.5f}, 0.1f);

    // --- Behind the bricks
    place(Kind::Brazier, {-11.5f, 0, 0}, 0.2f), place(Kind::Torch, {-14.5f, 1.75f, 0.0f}, kWest, behind);
    place(Kind::Chest, {-13.9f, 0, -1.6f}, kWest), place(Kind::Chest, {-13.9f, 0, 1.6f}, kWest), place(Kind::Chest, {-11.5f, 0, -3.5f}, 0.0f), place(Kind::Chest, {-11.5f, 0, 3.5f}, kPi);
    place(Kind::Urn, {-14.0f, 0, -3.4f}), place(Kind::Urn, {-14.0f, 0, 3.4f}, 1.0f), place(Kind::Vase, {-9.0f, 0, -3.5f}), place(Kind::Vase, {-9.6f, 0, -3.6f}, 1.0f), place(Kind::Vase, {-9.1f, 0, 3.5f}, 2.0f);

    // --- Behind the gate
    place(Kind::Idol, {0, 0, -13.3f}), place(Kind::Brazier, {-1.7f, 0, -12.9f}, 0.5f), place(Kind::Brazier, {1.7f, 0, -12.9f});
    for (u32 i = 0; i < 4; ++i) place(Kind::Column, {i % 2 ? 2.7f : -2.7f, 0, i / 2 ? -11.2f : -8.6f}, 0.4f * static_cast<f32>(i), {{-1, -1, -1}, {1, 0.03f, 1}});
    place(Kind::Torch, {-5.5f, 1.75f, -9.9f}, kWest, behind), place(Kind::Torch, {5.5f, 1.75f, -9.9f}, kEast, behind);
    for (u32 i = 0; i < 3; ++i) place(Kind::Urn, {-4.9f, 0, -13.8f + 1.0f * static_cast<f32>(i)}, static_cast<f32>(i)), place(Kind::Urn, {4.9f, 0, -13.8f + 1.0f * static_cast<f32>(i)}, 3.0f + static_cast<f32>(i));
    place(Kind::Vase, {-3.9f, 0, -14.0f}), place(Kind::Vase, {3.9f, 0, -14.0f}, 1.0f), place(Kind::Chest, {-4.9f, 0, -7.4f}, kWest), place(Kind::Chest, {4.9f, 0, -7.4f}, kEast);
    m_all = m_things.size();

    m_knight.create(engine(), m_kit, m_gear, m_colors, {0, 0.02f, 4.6f}, 0.0f);
    Character& character = *world().getMut<Character>(m_knight.person.entity);
    character.desc.kickLayers = MedievalKit::kDebrisLayer;
    m_blade.hold(engine(), m_knight);
    m_blade.masonry = &m_medieval.masonry;
    m_follow.angles.yaw = 0.0f;
    m_follow.angles.pitch = -0.2f;
    m_follow.jump(m_knight.person.feet());
}

// --- What comes of a blow -----------------------------------------------------------------------------------------------------------

void DungeonDemo::hearSmashes() {
    world().read(m_smashes, [&](const SmashEvent& event) {
        for (u32 i = 0; i < m_things.size(); ++i) {
            if (m_things[i].entity != event.entity) continue;
            for (const u32 gear : m_gears) {
                if (gear != i || !event.struck) continue;
                engine().effects().play(m_medieval.burst, event.at);
                m_spin *= 0.4f; // it grinds
            }
            if (event.ruined) ruined(i, event.at);
            return;
        }
    });
}

void DungeonDemo::ruined(u32 index, Vec3 at) {
    const Thing& thing = m_things[index];
    ++m_broken;
    if (thing.kind == Kind::Chest) {
        engine().effects().play(m_glitter, at);
        engine().playAt(at, m_coins, 0.8f);
        note(at + Vec3{0, 0.5f, 0}, "Gold!");
    }
    if (thing.kind == Kind::Wall) m_shake.add(0.8f), note({-8.2f, 1.9f, 0}, "A hidden room");
    if (thing.kind == Kind::Barrel || thing.kind == Kind::Crate) m_slow = max(m_slow, 0.06f);
    if (index == m_winch && !m_lampFalls) {
        m_lampFalls = true;
        for (const Entity rope : m_ropes) world().getMut<MeshRenderer>(rope)->visible = false;
        if (physics::Destructible* const lamp = engine().destructibleOf(m_things[m_chandelier].entity)) lamp->release();
    }
    if (m_broken == m_all) m_won = 6.0f;
    if (unattended()) NT_LOG_INFO("Dungeon", "%u of %u: the %s after %u blows, at %.1f s", m_broken, m_all, infoOf(thing.kind).name, smashable(index).taken, static_cast<f64>(seconds()));
}

// --- The gate -----------------------------------------------------------------------------------------------------------------------

void DungeonDemo::mechanism(f32 dt) {
    bool whole = true;
    u32 blows = 0;
    for (const u32 gear : m_gears) whole = whole && !gone(gear), blows += smashable(gear).taken;
    if (m_gate == Gate::Shut && (!whole || blows >= 3)) {
        m_gate = Gate::Falling;
        RigidBody body;
        body.mass = 520.0f;
        body.continuous = true;
        world().add(m_weight, body);
        engine().playAt(kGears[1].at, m_medieval.clang[0], 1.0f, 0.55f);
        note(kGears[1].at + Vec3{0, 1.3f, 0.3f}, "It gives way!");
        m_slow = max(m_slow, 0.35f);
        if (unattended()) NT_LOG_INFO("Dungeon", "The gears have given way after %u blows", blows);
    }
    // The falling weight drives what is left of the gears, then they run down
    const f32 fallen = max(kWeightAt.y - world().get<LocalTransform>(m_weight)->value.translation.y, 0.0f);
    const f32 falls = dt > 0.0f ? (fallen - m_fallen) / dt : 0.0f;
    if (m_gate == Gate::Shut) m_spin += (0.55f - m_spin) * (1.0f - exp(-1.5f * dt));
    else m_spin += (clamp(falls * -3.0f, -14.0f, 0.0f) - m_spin) * (1.0f - exp((falls > 0.3f ? -9.0f : -1.1f) * dt));
    if (m_gate == Gate::Falling && fallen > 0.6f && falls < 0.2f && m_fallen > 0.6f) {
        m_gate = Gate::Open;
        const Vec3 at = level(kWeightAt) + Vec3{0, 0.4f, 0};
        engine().effects().play(m_medieval.cloud, at);
        engine().playAt(at, m_medieval.crumble[1], 1.0f, 0.7f), engine().playAt(at, m_thud, 1.0f, 0.6f);
        m_shake.add(1.0f);
        note({0, 2.2f, -5.8f}, "The gate is open");
    }
    m_fallen = max(m_fallen, fallen);
    const f32 goal = min(m_fallen * 1.35f, kGateHigh - 0.12f);
    m_lift = m_lift + clamp(goal - m_lift, 0.0f, 3.2f * dt);
    world().getMut<LocalTransform>(m_bars)->value.translation.y = kGateHigh * 0.5f + m_lift;

    m_turn += m_spin * dt;
    m_ticks += abs(m_spin) * dt * static_cast<f32>(gearOf(Kind::GearLarge).teeth) / kTwoPi;
    if (m_ticks > 1.0f) {
        m_ticks = fract(m_ticks);
        engine().playAt(kGears[0].at, m_tick, 0.16f, 0.9f + 0.2f * m_random.nextFloat());
    }
    f32 angle = m_turn;
    for (u32 i = 0; i < 3; ++i) {
        const Thing& gear = m_things[m_gears[i]];
        if (smashable(m_gears[i]).taken == 0 && !gone(m_gears[i])) world().getMut<LocalTransform>(gear.entity)->value.rotation = about({0, 0, 1}, angle);
        if (i == 2) break;
        // A tooth of this one is where the next has a gap
        const f32 mine = kTwoPi / static_cast<f32>(gearOf(kGears[i].kind).teeth), its = kTwoPi / static_cast<f32>(gearOf(kGears[i + 1].kind).teeth);
        angle = kGears[i].toNext + kPi - its * (0.5f - (kGears[i].toNext - angle) / mine);
    }

    // The chain: up from the last gear, over both pulleys and down to the weight
    const Vec3 weight = world().get<LocalTransform>(m_weight)->value.translation;
    const Vec3 way[] = {kGears[2].at + Vec3{0.05f, 0, 0.13f}, {kGears[2].at.x + 0.05f, kPulley + 0.11f, -5.71f}, {kWeightAt.x, kPulley + 0.11f, kWeightAt.z}, {kWeightAt.x, weight.y + 0.35f, kWeightAt.z}};
    u32 used = 0;
    f32 along = modulo(m_fallen, 0.12f);
    for (u32 part = m_gate == Gate::Shut ? 0 : 1; part < 3; ++part) {
        const f32 size = distance(way[part], way[part + 1]);
        const Vec3 direction = unit(way[part + 1] - way[part]);
        const Quat turned = Quat::fromTo({0, 0, 1}, direction);
        for (; along < size && used < m_links.size(); along += 0.06f, ++used) {
            Transform& at = world().getMut<LocalTransform>(m_links[used])->value;
            at.translation = way[part] + direction * along;
            at.rotation = turned * about({0, 0, 1}, used % 2 ? kHalfPi : 0.0f);
            at.scale = {0.75f, 1.0f, 1.0f};
        }
        along -= size;
        along = max(along, 0.0f);
    }
    for (; used < m_links.size(); ++used) world().getMut<LocalTransform>(m_links[used])->value.translation = {0, -5, 0};
}

// --- What the knight does -----------------------------------------------------------------------------------------------------------

Command DungeonDemo::player() {
    Command command;
    const Vec2 stick = m_move->vector();
    command.move = m_follow.ahead() * stick.y + m_follow.right() * stick.x;
    if (const f32 size = length(command.move); size > 1.0f) command.move *= 1.0f / size;
    command.run = m_run->down();
    command.attack = m_attack->pressed();
    command.heavy = m_heavy->pressed();
    command.thrust = m_thrust->pressed();
    command.dodge = m_dodge->pressed();
    // Toward what is near where the knight goes, or where the camera looks
    command.face = m_follow.ahead();
    command.aim = clamp((m_follow.angles.pitch + 0.2f) * 2.4f, -1.0f, 1.0f);
    m_blade.aim(command, m_follow.ahead());
    return command;
}

Command DungeonDemo::wander(f32 dt) {
    Command command;
    const Vec3 feet = m_knight.person.feet();
    const u32 room = roomOf(feet);
    for (Thing& thing : m_things) thing.skipped = max(thing.skipped - dt, 0.0f);
    if (m_target != kNobody && (gone(m_target) || (m_patience -= dt) < 0.0f)) {
        if (!gone(m_target)) m_things[m_target].skipped = 25.0f;
        m_target = kNobody;
    }
    if (m_target == kNobody) {
        f32 least = 1e9f;
        for (u32 i = 0; i < m_things.size(); ++i) {
            const Thing& thing = m_things[i];
            if (gone(i) || thing.skipped > 0.0f || (thing.room == 3 && m_gate != Gate::Open)) continue;
            if (thing.room != 0 && thing.room != 3 && !gone(thing.room == 1 ? m_door : m_wall)) continue;
            const Vec3 near = engine().smashing().nearestOn(thing.entity, feet + Vec3{0, 1.1f, 0});
            if (near.y > 2.1f) continue;
            // First of all what is in this room, and the things that hold others early on
            const bool early = i == m_winch || i == m_gears[1] || thing.kind == Kind::Wall || thing.kind == Kind::Door;
            const f32 cost = length(level(near - feet)) + (thing.room == room ? 0.0f : 30.0f) - (early ? 2.5f : 0.0f) - (StringView(gFirst.get()).contains(infoOf(thing.kind).name) ? 100.0f : 0.0f);
            if (cost < least) least = cost, m_target = i;
        }
        m_patience = 9.0f;
        if (m_target == kNobody) return command;
    }
    const Thing& thing = m_things[m_target];
    const bool wide = thing.kind == Kind::Wall || thing.kind == Kind::Door || thing.kind == Kind::Shelf;
    Vec3 goal = wide ? thing.home : engine().smashing().nearestOn(thing.entity, feet + Vec3{0, 1.1f, 0});
    if (thing.room != room) {
        // Through the openings, straight
        constexpr Vec3 kInside[] = {{0, 0, 0}, {9.6f, 0, 0}, {-9.6f, 0, 0}, {0, 0, -7.6f}}, kOutside[] = {{0, 0, 0}, {6.9f, 0, 0}, {-6.9f, 0, 0}, {0, 0, -4.6f}};
        const u32 side = room == 0 ? thing.room : room;
        const Vec3 in = kInside[side], out = kOutside[side];
        const f32 across = side == 3 ? abs(feet.x) : abs(feet.z);
        const bool before = dot(level(feet - out), unit(in - out)) > -0.4f; // the opening, or in it
        goal = room == 0 ? (across < 0.5f && before ? in : out) : (across < 0.5f ? out : in);
    }
    const Vec3 to = level(goal - feet);
    const f32 away = length(to);
    if (thing.room == room && away < 1.15f) {
        m_blade.aimAt(command, thing.entity);
        m_rest -= dt;
        if (m_knight.act() == Fighter::Act::Ready && m_rest <= 0.0f) {
            const f32 which = m_random.nextFloat();
            command.heavy = which > 0.8f && infoOf(thing.kind).blows > 2, command.thrust = which < 0.08f, command.attack = !command.heavy && !command.thrust;
            m_rest = 0.12f + 0.3f * m_random.nextFloat();
        }
        if (away > 0.7f) command.move = unit(to) * 0.5f;
        return command;
    }
    // Around what stands in the way
    constexpr f32 kTries[] = {0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f, 2.1f, -2.1f};
    physics::QueryFilter filter;
    filter.layers = ~MedievalKit::kDebrisLayer;
    filter.ignore = engine().bodyOf(m_knight.person.entity);
    f32 widest = 0.0f;
    for (const f32 turn : kTries) {
        const Vec3 way = about({0, 1, 0}, turn).rotate(unit(to));
        physics::ShapeHit hit;
        const f32 far = min(1.1f, away);
        if (physics().shapeCast(Shape::makeCapsule(0.3f, 0.27f), physics::Pose{feet + Vec3{0, 1.0f, 0}, {}}, way * far, hit, filter) && engine().entityOf(hit.body) != thing.entity) {
            if (hit.fraction > widest) widest = hit.fraction, command.move = way;
            continue;
        }
        command.move = way, widest = 1.0f;
        break;
    }
    if (widest < 0.05f) command.move = unit(level(Vec3{room == 1 ? 11.5f : room == 2 ? -11.5f : 0.0f, 0, room == 3 ? -10.0f : 0.0f} - feet), unit(to)); // stuck: back to the middle
    command.run = away > 4.0f;
    return command;
}

void DungeonDemo::note(Vec3 at, StringView text) { engine().overlay().note(at, text, {.color = ui::Color::hex(0xFFD98A), .size = 36.0f, .seconds = 2.2f, .rise = 0.25f}); }

void DungeonDemo::frame(f32 dt) {
    m_medieval.update();
    m_slow = max(m_slow - dt, 0.0f);
    const f32 pace = (m_slowMotion ? 0.25f : 1.0f) * (m_slow > 0.0f ? 0.35f : 1.0f), scaled = dt * pace;
    engine().setTimeScale(static_cast<f64>(pace));
    engine().drawPhysics = m_bodies;
    if (m_again->pressed()) newGame();
    m_follow.rotate(lookInput(dt));
    m_shake.update(dt);
    m_won = max(m_won - dt, 0.0f);

    const Command command = unattended() ? wander(scaled) : player();
    m_knight.update(scaled, command, m_knight.person.feet() + m_knight.facing() * 3.0f, false);
    if (m_knight.stamina < 60.0f) m_knight.stamina = 60.0f; // nobody hits back: no need to rest
    m_noises.play(engine(), m_knight);
    if (m_lampFalls) {
        // The flames go along until the crown breaks
        const physics::Destructible* const lamp = engine().destructibleOf(m_things[m_chandelier].entity);
        const bool burns = lamp && lamp->intact();
        const Transform at = engine().shownTransform(m_things[m_chandelier].entity);
        for (u32 i = 0; i < kCandles; ++i) {
            if (burns) world().getMut<LocalTransform>(m_flames[i])->value.translation = i ? at.transformPoint(candleAt(i)) : at.translation;
            else if (i) world().getMut<EffectPlayer>(m_flames[i])->playing = false;
        }
        f32& intensity = world().getMut<LightSource>(m_flames[0])->light.intensity;
        if (!burns) intensity = max(intensity - intensity * 9.0f * scaled - 1.0f * scaled, 0.0f);
    }
    m_blade.ruins = m_oneBlow;
    hearSmashes();
}

void DungeonDemo::step(f32 dt) {
    m_knight.step(dt);
    mechanism(dt);
}

void DungeonDemo::follow(f32 dt) {
    m_knight.place(nullptr);
    for (const SmashingBlade::Landed& landed : m_blade.land()) {
        if (!landed.debris) m_shake.add(landed.entity.isNull() ? 0.2f : landed.ruined ? 0.42f : 0.3f);
    }
    const Vec3 feet = m_knight.person.shownFeet();
    if (unattended()) {
        const f32 off = wrapAngle(m_knight.person.yaw + gYaw.get() - m_follow.angles.yaw);
        m_follow.angles.yaw += off * (1.0f - exp(-1.6f * dt));
    }
    m_follow.update(dt, feet, [&](Vec3 from, Vec3 to, f32 radius) { return engine().cameraBlocked(from, to, radius, m_knight.person.entity); });
    look = m_shake.apply(m_follow.pose()).transform();
}

// --- What is written ---------------------------------------------------------------------------------------------------------------

void DungeonDemo::overlay(ui::Context& ui) {
    const Vec2 screen = screenSize();
    write(ui, {screen.x * 0.5f, screen.y * 0.05f}, 34.0f, String::format("%u of %u smashed", m_broken, m_all), ui::Color::hex(0xF1DDB4));
    if (m_won > 0.0f) write(ui, screen * Vec2{0.5f, 0.3f}, 80.0f, "Nothing is left standing", ui::Color::hex(0xFFD23F));
    if (seconds() < 16.0f && !unattended()) write(ui, {screen.x * 0.5f, screen.y * 0.93f}, 28.0f, "Left mouse: strike, again for more    Right mouse: heavy blow    F: thrust    Shift: run    Space: dodge    R: put everything back");
}

void DungeonDemo::widgets(ui::Context& ui) {
    u32 awake = 0, bodies = 0;
    physics().forEachBody([&](physics::BodyId, const physics::Body& body) {
        if (body.type != physics::BodyType::Dynamic) return;
        ++bodies;
        awake += body.awake ? 1 : 0;
    });
    ui.checkbox("Slow motion", m_slowMotion);
    ui.checkbox("One blow is enough", m_oneBlow);
    ui.checkbox("Show the bodies", m_bodies);
    ui.checkbox("Bars over what is hit", engine().overlay().bars);
    ui.label(String::format("%u loose bodies, %u of them moving", bodies, awake));
    if (ui.button("Put everything back (R)")) newGame();
    ui.paragraph("Most things take two or three blows, and lose parts with each. Try the winch on the pillar, the gears beside the gate, and the bricks across from the door. WASD: move. Mouse: look around. Tab or left Alt: free the mouse.");
}

} // namespace sandbox
