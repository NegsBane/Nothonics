#include <Game/DungeonDemo.h>
#include <Game/Sounds.h>
#include <Game/Textures.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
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
CVar<f32> gYaw("sandbox.dungeonYaw", 0.0f, "Unattended runs of the Dungeon demo: turns the camera around the knight, radians");

CVar<String> gFirst("sandbox.dungeonFirst", "", "Unattended runs of the Dungeon demo: what the knight smashes first, such as \"wall, chest\"");

constexpr f32 kHigh = 4.4f, kLow = 3.4f; // ceilings
constexpr f32 kWall = 0.5f;
constexpr u32 kDebris = 2; // the layer of pieces that do not stop anybody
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
    asset::Image dim;
    dim.width = 64, dim.height = 32, dim.channels = 3, dim.type = asset::SampleType::F32;
    dim.pixels.resize(64 * 32 * 12);
    for (u32 y = 0; y < dim.height; ++y) {
        const f32 up = 1.0f - static_cast<f32>(y) / 31.0f;
        const Vec3 color = Vec3{5.5f, 5.5f, 6.4f} * (0.6f + 0.5f * up);
        for (u32 x = 0; x < dim.width; ++x) *reinterpret_cast<Vec3*>(dim.at(x, y)) = color;
    }
    engine().scene().setSkybox(dim);
    render::RenderSettings& settings = engine().renderer().settings;
    settings.autoExposure = false;
    settings.manualEv100 = 6.1f;
    settings.exposureCompensation = 0.0f;
    settings.maxShadowedLights = 6;

    if (!m_models.make(engine())) return false;
    const auto textured = [&](const SurfaceTextures& textures) {
        render::MaterialDesc desc;
        desc.roughness = 1.0f;
        desc.baseColorTexture = engine().scene().addTexture(textures.color, true);
        desc.normalTexture = engine().scene().addTexture(textures.normal, false);
        desc.metalRoughTexture = engine().scene().addTexture(textures.metalRough, false);
        return engine().scene().addMaterial(desc);
    };
    m_walls = textured(makeStones(1024, 4, 7, colorFromHex(0x9C9384), colorFromHex(0x5E574D)));
    m_floor = textured(makeStones(512, 3, 3, colorFromHex(0x857D70), colorFromHex(0x4A443C)));
    buildRooms();
    buildMechanism();
    describeEffects();

    const u32 colors[] = {0, 0x2A1B12, 0, 0x3C3A46, 0x34373E, 0, 0xC4C8CE, 0x7A1F22};
    m_kit.make(engine(), {.armor = true, .fists = true, .build = 1.03f}, colors);
    m_gear = Fighter::makeGear(engine());
    m_colors = paint(0x7A1F22, 0.55f);

    for (u32 i = 0; i < 3; ++i) {
        m_crack[i] = makeCrack(0.85f + 0.17f * static_cast<f32>(i), 40 + i);
        m_shatter[i] = makeShatter(0.8f + 0.2f * static_cast<f32>(i), 50 + i);
    }
    m_crumble[0] = makeCrumble(0.9f, 60), m_crumble[1] = makeCrumble(2.2f, 61);
    m_clang[0] = makeClang(0.6f, 70), m_clang[1] = makeClang(1.15f, 71);
    m_coins = makeCoins(72);
    m_knock = makeKnock(0.8f, 4);
    m_tick = makeKnock(1.9f, 12);
    m_whoosh[0] = makeWhoosh(0.24f, 8), m_whoosh[1] = makeWhoosh(0.34f, 9);
    m_thud = makeThud(6);
    m_steps[0] = makeStep(1), m_steps[1] = makeStep(2);
    m_burning = makeFire();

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

ecs::Entity DungeonDemo::beam(Vec3 from, Vec3 to, f32 radius, render::MaterialId material) {
    return decor((from + to) * 0.5f, cylinder(radius, distance(from, to)), material, Quat::fromTo({0, 1, 0}, unit(to - from)));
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
        for (u32 i = 0; i < 2; ++i) slab({a, kLow - 0.24f, -1.6f + 3.0f * static_cast<f32>(i)}, {b, kLow, -1.4f + 3.0f * static_cast<f32>(i)}, m_models.wood, 1.0f, false, {1, 0, 0});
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
            slab(at + Vec3{-0.47f, 0, -0.47f}, at + Vec3{0.47f, 0.28f, 0.47f}, m_models.stone, 1.0f);
            slab(at + Vec3{-0.47f, 3.5f, -0.47f}, at + Vec3{0.47f, 3.8f, 0.47f}, m_models.stone, 1.0f, false);
        }
        slab({-8.0f, 3.8f, x * 2.6f - 0.17f}, {8.0f, kHigh - 0.25f, x * 2.6f + 0.17f}, m_models.wood, 1.0f, false, {1, 0, 0});
    }
    for (u32 i = 0; i < 6; ++i) {
        const f32 x = -6.6f + 2.64f * static_cast<f32>(i);
        slab({x - 0.12f, kHigh - 0.25f, -6.0f}, {x + 0.12f, kHigh, 6.0f}, m_models.wood, 1.0f, false, {0, 0, 1});
        if (abs(x) < 5.0f) slab({x - 0.12f, kHigh - 0.25f, -14.5f}, {x + 0.12f, kHigh, -6.5f}, m_models.wood, 1.0f, false, {0, 0, 1});
    }
    // A carpet, and stones to put something on
    decor({0, 0.006f, 0.1f}, cube({2.1f, 0.012f, 11.4f}), paint(0x5C1A1C, 0.95f));
    decor({0, 0.005f, 0.1f}, cube({2.4f, 0.01f, 11.6f}), paint(0x9A7431, 0.9f));
    decor({0, 0.006f, -10.4f}, cube({2.1f, 0.012f, 6.6f}), paint(0x5C1A1C, 0.95f));
}

void DungeonDemo::buildMechanism() {
    const render::MaterialId iron = m_models.iron;
    // What the gears turn on
    slab({2.2f, 0.35f, -6.0f}, {5.7f, 0.55f, -5.95f}, m_models.wood, 1.0f, false, {1, 0, 0});
    slab({2.2f, 2.5f, -6.0f}, {5.7f, 2.7f, -5.95f}, m_models.wood, 1.0f, false, {1, 0, 0});
    for (const GearPlace& gear : kGears) {
        beam(gear.at - Vec3{0, 0, 0.16f}, gear.at + Vec3{0, 0, 0.11f}, 0.05f, iron);
        slab({gear.at.x - 0.1f, 0.5f, -6.0f}, {gear.at.x + 0.1f, 2.55f, -5.945f}, m_models.wood, 1.0f, false);
    }
    // Pulleys, and the chain from the last gear to the weight
    beam({kGears[2].at.x, kPulley, -5.95f}, {kGears[2].at.x, kPulley, -5.7f}, 0.11f, iron);
    beam({kWeightAt.x, kPulley, -5.35f}, {kWeightAt.x, kPulley, -4.95f}, 0.11f, iron);
}

void DungeonDemo::describeEffects() {
    using namespace render;
    using Colors = LifeCurve<LinearColor>::Key;
    using Sizes = LifeCurve<f32>::Key;
    m_flame = m_fire = m_candle = m_sparks = m_burst = m_splinters = m_shards = m_dust = m_cloud = m_glitter = {};
    const Colors burning[] = {{0, {1, 0.62f, 0.22f, 0}}, {0.12f, {1, 0.5f, 0.12f, 0.75f}}, {0.55f, {1, 0.2f, 0.02f, 0.45f}}, {1, {0.4f, 0.03f, 0, 0}}};
    const auto fire = [&](EffectDesc& effect, f32 wide, f32 size, f32 speed, f32 rate) {
        effect.loops = true;
        EffectEmitter& flame = effect.emitters.emplace();
        flame.rate = rate, flame.duration = 4.0f, flame.capacity = 64, flame.extent = {wide, 0, 0}, flame.spread = 0.18f, flame.lifetime = {0.35f, 0.7f}, flame.speed = {speed * 0.6f, speed}, flame.spin = {-1.5f, 1.5f}, flame.gravity = {0, 0.9f, 0}, flame.turbulence = 1.2f;
        const Sizes flames[] = {{0, size * 0.5f}, {0.25f, size}, {1, size * 0.2f}};
        flame.size.set(flames);
        flame.color.set(burning), flame.intensity = 900.0f;
        if (size < 0.1f) return;
        EffectEmitter& glow = effect.emitters.emplace(); // sparks that rise now and then
        glow.rate = rate * 0.12f, glow.duration = 4.0f, glow.capacity = 24, glow.extent = {wide, 0, 0}, glow.spread = 0.4f, glow.lifetime = {0.6f, 1.6f}, glow.speed = {0.6f, 1.5f}, glow.gravity = {0, 0.6f, 0}, glow.turbulence = 3.0f, glow.size = {0.012f, 0.004f};
        glow.color = {LinearColor{1, 0.6f, 0.2f, 1}, LinearColor{1, 0.2f, 0.03f, 0}}, glow.intensity = 2500.0f;
    };
    fire(m_flame, 0.045f, 0.21f, 1.0f, 30.0f);
    fire(m_fire, 0.16f, 0.4f, 1.5f, 34.0f);
    fire(m_candle, 0.004f, 0.045f, 0.16f, 14.0f);
    m_candle.emitters[0].turbulence = 0.1f, m_candle.emitters[0].attached = true, m_candle.emitters[0].gravity = {0, 0.1f, 0};

    const auto sparks = [&](EffectDesc& effect, u32 count, f32 fast, f32 life, bool bounce) {
        EffectEmitter& spark = effect.emitters.emplace();
        spark.bursts.push({0.0f, count}), spark.capacity = count, spark.shape = EffectShape::Sphere, spark.extent = {0.04f, 0, 0}, spark.speed = {fast * 0.25f, fast}, spark.lifetime = {life * 0.35f, life}, spark.size = {0.013f, 0.004f}, spark.drag = 0.8f;
        spark.draw = EffectDraw::Streaks, spark.stretch = 0.035f, spark.color = {LinearColor{1, 0.72f, 0.3f, 1}, LinearColor{1, 0.2f, 0.03f, 0}}, spark.intensity = 9000.0f;
        if (bounce) spark.collision = EffectCollision::World, spark.bounce = 0.45f, spark.friction = 0.3f;
    };
    sparks(m_sparks, 26, 5.0f, 0.45f, false);
    sparks(m_burst, 150, 6.0f, 1.6f, true);
    EffectEmitter& flash = m_burst.emitters.emplace();
    flash.bursts.push({0.0f, 7}), flash.capacity = 8, flash.shape = EffectShape::Sphere, flash.extent = {0.08f, 0, 0}, flash.speed = {0.3f, 1.4f}, flash.gravity = {0, 1.2f, 0}, flash.lifetime = {0.1f, 0.28f}, flash.size = {0.3f, 0.12f}, flash.color.set(burning), flash.intensity = 1100.0f;

    // Chips and dust do not glow. Nothing in here lights particles, so they bring what light they need.
    const auto chips = [&](EffectDesc& effect, LinearColor color, u32 count, f32 size, f32 fast) {
        EffectEmitter& chip = effect.emitters.emplace();
        chip.bursts.push({0.0f, count}), chip.capacity = count, chip.shape = EffectShape::Sphere, chip.extent = {0.07f, 0, 0}, chip.speed = {fast * 0.2f, fast}, chip.lifetime = {0.35f, 0.9f}, chip.size = {size, size * 0.6f}, chip.scale = {0.4f, 1.4f};
        chip.draw = EffectDraw::Streaks, chip.stretch = 0.012f, chip.additive = false, chip.intensity = 26.0f;
        chip.color = {color, LinearColor{color.r, color.g, color.b, 0}};
        chip.collision = EffectCollision::World, chip.bounce = 0.3f, chip.friction = 0.5f;
    };
    const auto puff = [&](EffectDesc& effect, LinearColor color, u32 count, f32 size, f32 wide, f32 life, f32 opacity) {
        EffectEmitter& dust = effect.emitters.emplace();
        dust.bursts.push({0.0f, count}), dust.capacity = count, dust.shape = EffectShape::Sphere, dust.extent = {wide, 0, 0}, dust.speed = {0.2f, 1.1f}, dust.lifetime = {life * 0.5f, life}, dust.size = {size * 0.4f, size}, dust.drag = 2.2f, dust.gravity = {0, 0.05f, 0}, dust.spin = {-0.8f, 0.8f};
        const Colors dusty[] = {{0, {color.r, color.g, color.b, 0}}, {0.12f, {color.r, color.g, color.b, opacity}}, {1, {color.r, color.g, color.b, 0}}};
        dust.color.set(dusty), dust.additive = false, dust.intensity = 9.0f;
    };
    const LinearColor wood{0.62f, 0.42f, 0.22f, 1}, clay{0.6f, 0.36f, 0.24f, 1}, stone{0.55f, 0.5f, 0.43f, 1};
    chips(m_splinters, wood, 34, 0.017f, 4.5f), puff(m_splinters, wood, 5, 0.4f, 0.12f, 0.9f, 0.13f);
    chips(m_shards, clay, 30, 0.013f, 4.0f), puff(m_shards, clay, 5, 0.4f, 0.12f, 0.9f, 0.14f);
    chips(m_dust, stone, 26, 0.018f, 3.5f), puff(m_dust, stone, 9, 0.8f, 0.2f, 1.6f, 0.2f);
    puff(m_cloud, stone, 26, 1.9f, 0.9f, 3.2f, 0.24f);
    EffectEmitter& glitter = m_glitter.emitters.emplace();
    glitter.bursts.push({0.0f, 60}), glitter.capacity = 60, glitter.extent = {0.2f, 0, 0}, glitter.spread = 0.8f, glitter.speed = {1.0f, 3.6f}, glitter.lifetime = {0.4f, 1.1f}, glitter.size = {0.02f, 0.006f}, glitter.color = {LinearColor{1, 0.8f, 0.3f, 1}, LinearColor{1, 0.6f, 0.1f, 0}}, glitter.intensity = 1500.0f;
}

void DungeonDemo::clear() {
    m_knight.destroy();
    m_things.clear();
    m_loose.clear();
    m_links.clear();
    m_notes.clear();
    m_blows.clear();
    m_struck.clear();
    m_bars = m_weight = {};
}

u32 DungeonDemo::roomOf(Vec3 at) { return at.x < -8.6f ? 2 : at.x > 8.6f ? 1 : at.z < -6.5f ? 3 : 0; }

u32 DungeonDemo::place(Kind kind, Vec3 at, f32 yaw, Aabb anchors) {
    const KindInfo& info = infoOf(kind);
    Breakable breakable;
    breakable.model = &m_models.model(kind);
    breakable.desc.density = info.density;
    breakable.desc.toughness = info.toughness;
    breakable.desc.anchors = anchors;
    breakable.desc.crackRadius = max(0.5f, 0.45f * length(m_models.bounds(kind).max - m_models.bounds(kind).min));
    breakable.desc.debrisMass = info.debrisMass;
    breakable.desc.debrisFilter.layers = kDebris;
    breakable.desc.material.friction = 0.6f;
    breakable.desc.material.restitution = info.stuff == Stuff::Metal ? 0.25f : 0.12f;
    Thing thing;
    thing.kind = kind;
    thing.home = at;
    thing.room = roomOf(at);
    thing.phase = static_cast<f32>(m_things.size()) * 1.7f;
    const Transform where{at, about({0, 1, 0}, yaw), Vec3{1.0f}};
    thing.entity = world().create(LocalTransform{where}, breakable);
    if (kind == Kind::Torch || kind == Kind::Brazier) {
        const bool torch = kind == Kind::Torch;
        const Vec3 fire = where.transformPoint(torch ? Vec3{0, 0.36f, 0.3f} : Vec3{0, 0.88f, 0});
        LightSource light;
        light.light.color = {1, 0.64f, 0.36f, 1};
        light.light.range = torch ? 8.5f : 10.0f;
        light.light.castShadows = !torch;
        thing.bright = torch ? 330.0f : 560.0f;
        light.light.intensity = thing.bright;
        AudioSource sound(m_burning, true);
        sound.voice.volume = torch ? 0.25f : 0.5f, sound.voice.pitch = 0.9f + 0.03f * static_cast<f32>(m_things.size() % 8), sound.voice.minDistance = 1.0f;
        // The light is a little off the wall, so that it does not burn a hole into it
        thing.light = world().create(LocalTransform{Transform::fromTranslation(fire)}, EffectPlayer{torch ? &m_flame : &m_fire}, light, move(sound));
        m_loose.push(thing.light);
    }
    m_things.push(thing);
    return m_things.size() - 1;
}

void DungeonDemo::newGame() {
    for (const Thing& thing : m_things) world().destroyRecursive(thing.entity);
    for (const Entity e : m_loose) {
        if (world().alive(e)) world().destroyRecursive(e);
    }
    m_knight.destroy();
    m_things.clear(), m_loose.clear(), m_links.clear(), m_notes.clear(), m_blows.clear(), m_struck.clear();
    m_random = Pcg32(7);
    m_broken = m_pieces = 0;
    m_target = m_aimed = kNobody;
    m_won = 0.0f;
    m_gate = Gate::Shut;
    m_gearBlows = 0, m_turn = m_ticks = m_lift = m_fallen = 0.0f, m_spin = 0.55f;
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
        m_flames[i] = i == 0 ? world().create(LocalTransform{Transform::fromTranslation(kLamp - Vec3{0, 1.0f, 0})}, light) : world().create(at, EffectPlayer{&m_candle});
        m_loose.push(m_flames[i]);
    }

    // --- The gate, the gears that keep it shut, and the weight that would open it
    for (u32 i = 0; i < 3; ++i) m_gears[i] = place(kGears[i].kind, kGears[i].at, 0.0f, {{-0.03f, -0.03f, -1}, {0.03f, 0.03f, 1}});
    geometry::Mesh bars;
    for (u32 i = 0; i < 9; ++i) bars.append(geometry::makeCylinder(0.032f, kGateHigh, 10).toMesh(0.6f), Mat4::translation({-1.32f + 0.33f * static_cast<f32>(i), 0, 0}));
    for (u32 i = 0; i < 5; ++i) bars.append(geometry::makeCube({3.0f, 0.07f, 0.035f}).toMesh(0.6f), Mat4::translation({0, -1.2f + 0.6f * static_cast<f32>(i), 0}));
    m_bars = decor({0, kGateHigh * 0.5f, -6.25f}, engine().scene().addMesh(bars), m_models.iron);
    world().add(m_bars, Collider{Shape::makeBox({1.5f, kGateHigh * 0.5f, 0.05f}), {}, {}, false});
    RigidBody lifted;
    lifted.type = physics::BodyType::Kinematic;
    world().add(m_bars, lifted);
    m_weight = decor(kWeightAt, engine().scene().addMesh(makeSlab({0.78f, 0.7f, 0.78f}, 0.9f)), m_models.stone);
    world().add(m_weight, Collider{Shape::makeBox({0.39f, 0.35f, 0.39f}), {}, {}, false});
    m_loose.pushAll(m_bars, m_weight);
    const render::MeshId link = engine().scene().addMesh(geometry::makeTorus(0.036f, 0.01f, 12, 6).toMesh());
    for (u32 i = 0; i < 130; ++i) m_links.push(decor({0, -5, 0}, link, m_models.iron)), m_loose.push(m_links.back());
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
    character.desc.kickLayers = kDebris;
    m_knight.meets = &DungeonDemo::meets;
    m_knight.meetsUser = this;
    m_attacksSeen = m_knight.attacks();
    m_stepsHeard = m_knight.person.gait.steps();
    m_follow.angles.yaw = 0.0f;
    m_follow.angles.pitch = -0.2f;
    m_follow.jump(m_knight.person.feet());
}

// --- What the blade meets -----------------------------------------------------------------------------------------------------------

namespace {
u32 largestOf(const physics::Destructible& parts) {
    u32 best = 0;
    for (u32 g = 1; g < parts.groupCount(); ++g) {
        if (parts.group(g).pieces.size() > parts.group(best).pieces.size()) best = g;
    }
    return best;
}
} // namespace

u32 DungeonDemo::thingOf(physics::BodyId body) const {
    if (!const_cast<DungeonDemo*>(this)->physics().alive(body)) return kNobody;
    const u64 owner = const_cast<DungeonDemo*>(this)->physics().body(body).userData;
    for (u32 i = 0; i < m_things.size(); ++i) {
        if (m_things[i].entity.bits() == owner) return i;
    }
    return kNobody;
}

void DungeonDemo::meets(void* user, const BladeHit& hit, BladePasses& passes) {
    DungeonDemo& demo = *static_cast<DungeonDemo*>(user);
    Blow blow;
    blow.hit = hit;
    blow.heavy = demo.m_knight.attack() == Attack::Overhead;
    blow.thing = demo.thingOf(hit.body);
    if (blow.thing == kNobody && demo.m_aimed != kNobody && !demo.m_things[demo.m_aimed].gone) {
        // The wall beside a torch: that was meant for the torch
        const Vec3 near = demo.nearestOn(demo.m_things[demo.m_aimed], hit.at);
        bool struck = distance(near, hit.at) > 1.3f;
        for (const u32 other : demo.m_struck) struck = struck || other == demo.m_aimed;
        if (!struck) {
            demo.m_struck.push(demo.m_aimed);
            const Thing& thing = demo.m_things[demo.m_aimed];
            blow.thing = demo.m_aimed;
            blow.hit.at = near;
            blow.last = demo.m_oneBlow || thing.blows + (blow.heavy ? 2 : 1) >= infoOf(thing.kind).blows;
            passes = BladePasses::Stops;
            demo.m_blows.push(blow);
            return;
        }
    }
    if (blow.thing == kNobody) {
        // Masonry throws the blade back, except where it stood in it already
        const physics::Body& body = demo.physics().body(hit.body);
        if (hit.first || (body.type == physics::BodyType::Dynamic && body.mass() < 100.0f)) return;
        passes = BladePasses::Stops;
        demo.m_blows.push(blow);
        return;
    }
    const Thing& thing = demo.m_things[blow.thing];
    const physics::Destructible* const parts = demo.engine().destructibleOf(thing.entity);
    if (!parts) return;
    // What came off lies in the way, but does not stop anything
    u32 group = 0;
    for (u32 g = 0; g < parts->groupCount(); ++g) {
        if (parts->group(g).body == hit.body) group = g;
    }
    blow.debris = thing.gone || (group != largestOf(*parts) && !parts->group(group).anchored);
    if (!blow.debris) {
        for (const u32 struck : demo.m_struck) {
            if (struck == blow.thing) return;
        }
        demo.m_struck.push(blow.thing);
        blow.last = demo.m_oneBlow || thing.blows + (blow.heavy ? 2 : 1) >= infoOf(thing.kind).blows;
        if (!blow.last) passes = BladePasses::Stops; // it takes another one
    }
    demo.m_blows.push(blow);
}

void DungeonDemo::resolve(const Blow& blow) {
    const Vec3 ahead = m_knight.facing(), at = blow.hit.at;
    const Vec3 way = unit(unit(blow.hit.velocity, ahead) + ahead * 0.9f + Vec3{0, 0.55f, 0}, ahead);
    if (blow.thing == kNobody) {
        engine().effects().play(m_sparks, at);
        playAt(at, m_clang[1], 0.4f, vary());
        m_shake.add(0.2f);
        return;
    }
    Thing& thing = m_things[blow.thing];
    physics::Destructible* const parts = engine().destructibleOf(thing.entity);
    if (!parts) return;
    const KindInfo& info = infoOf(thing.kind);
    physics::StrikeDesc strike;
    strike.point = at;
    strike.maxSpeed = info.speed * (blow.heavy ? 1.35f : 1.0f);
    strike.scatter = 0.8f;
    if (blow.debris) { // swept aside
        strike.radius = 0.35f;
        strike.impulse = way * 4.0f;
        parts->strike(strike);
        return;
    }
    thing.blows += blow.heavy ? 2 : 1;
    thing.sinceBlow = 0.0f;
    const u32 largest = parts->group(largestOf(*parts)).pieces.size();
    // As much comes off with each blow as is left for the ones to come. The harder it is thrown the more there is of it.
    const u32 left = blow.last ? 0 : info.blows - thing.blows;
    strike.pieces = blow.last ? 0 : max(largest * 7 / (10 * (left + 1)), 2u);
    strike.radius = blow.last ? 1.1f : 0.45f;
    strike.impulse = way * (60.0f + 1.2f * parts->data().volume() * info.density * (blow.last ? 2.0f : 1.0f));
    const u32 before = parts->groupCount();
    if (blow.last) {
        if (thing.kind == Kind::Wall || thing.kind == Kind::Door) parts->release();
        parts->shatter();
        // Bricks would stay on top of each other
        if (thing.kind == Kind::Wall) strike.radius = 3.2f, strike.point = nt::lerp(at, middleOf(thing), 0.6f);
    }
    parts->strike(strike);
    m_pieces += parts->groupCount() - before;
    m_shake.add(blow.last ? 0.42f : 0.3f);

    switch (info.stuff) {
    case Stuff::Wood:
        engine().effects().play(m_splinters, at);
        playAt(at, m_crack[m_random.nextU32() % 3], blow.last ? 0.95f : 0.7f, vary() * (blow.last ? 0.85f : 1.0f));
        playAt(at, m_knock, 0.5f, 0.7f * vary());
        break;
    case Stuff::Clay:
        engine().effects().play(m_shards, at);
        playAt(at, m_shatter[m_random.nextU32() % 3], blow.last ? 0.8f : 0.5f, vary() * (thing.kind == Kind::Urn ? 0.75f : thing.kind == Kind::Jug ? 1.25f : 1.0f));
        break;
    case Stuff::Stone:
        engine().effects().play(m_dust, at);
        engine().effects().play(m_sparks, at);
        playAt(at, m_crumble[blow.last ? 1 : 0], 0.9f, vary());
        playAt(at, m_clang[1], 0.25f, 0.8f * vary());
        if (blow.last) engine().effects().play(m_cloud, middleOf(thing));
        break;
    case Stuff::Metal:
        engine().effects().play(m_sparks, at);
        playAt(at, m_clang[0], 0.7f, vary() * (thing.kind == Kind::GearLarge ? 0.75f : 1.0f));
        break;
    }
    for (const u32 gear : m_gears) {
        if (gear != blow.thing) continue;
        engine().effects().play(m_burst, at);
        m_gearBlows += blow.heavy ? 2 : 1;
        m_spin *= 0.4f; // it grinds
    }
    if (blow.last) ruin(blow.thing, at);
}

void DungeonDemo::darken(Thing& thing, bool sparks) {
    if (thing.bright <= 0.0f) return;
    thing.bright = 0.0f;
    const Vec3 at = world().get<LocalTransform>(thing.light)->value.translation;
    if (sparks) engine().effects().play(m_burst, at);
    world().getMut<EffectPlayer>(thing.light)->playing = false;
    world().getMut<AudioSource>(thing.light)->playing = false;
}

void DungeonDemo::ruin(u32 index, Vec3 at) {
    Thing& thing = m_things[index];
    if (thing.gone) return;
    thing.gone = true;
    ++m_broken;
    if (thing.bright > 0.0f) {
        darken(thing, true);
        playAt(at, m_clang[1], 0.4f, 1.4f);
    }
    if (thing.kind == Kind::Chest) {
        engine().effects().play(m_glitter, at);
        playAt(at, m_coins, 0.8f);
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
    if (unattended()) NT_LOG_INFO("Dungeon", "%u of %u: the %s after %u blows, at %.1f s", m_broken, m_all, infoOf(thing.kind).name, thing.blows, static_cast<f64>(seconds()));
}

// Things also break by themselves: when they fall, or when something falls on them.
void DungeonDemo::hearBreaks() {
    world().read(m_breaks, [&](const BreakEvent& event) {
        for (u32 i = 0; i < m_things.size(); ++i) {
            Thing& thing = m_things[i];
            if (thing.entity != event.entity) continue;
            const physics::Destructible* const parts = engine().destructibleOf(thing.entity);
            if (!parts) return;
            const Stuff stuff = infoOf(thing.kind).stuff;
            const Vec3 at = middleOf(thing);
            if (thing.sinceBlow > 0.15f) {
                const f32 loud = event.first ? 0.7f : 0.35f;
                if (thing.sinceBlow > 0.3f || event.first) {
                    if (stuff == Stuff::Wood) playAt(at, m_crack[m_random.nextU32() % 3], loud, vary()), engine().effects().play(m_splinters, at);
                    if (stuff == Stuff::Clay) playAt(at, m_shatter[m_random.nextU32() % 3], loud, vary()), engine().effects().play(m_shards, at);
                    if (stuff == Stuff::Stone) playAt(at, m_crumble[0], loud, vary()), engine().effects().play(m_dust, at);
                    if (stuff == Stuff::Metal) playAt(at, m_clang[0], loud, 0.8f * vary()), engine().effects().play(m_sparks, at);
                }
                thing.sinceBlow = 0.16f;
            }
            if (parts->largestPart() < 0.75f) darken(thing, !thing.gone);
            if (!thing.gone && parts->largestPart() < 0.25f) ruin(i, at);
            return;
        }
    });
}

// --- The gate -----------------------------------------------------------------------------------------------------------------------

void DungeonDemo::mechanism(f32 dt) {
    bool whole = true;
    for (const u32 gear : m_gears) whole = whole && !m_things[gear].gone;
    if (m_gate == Gate::Shut && (!whole || m_gearBlows >= 3)) {
        m_gate = Gate::Falling;
        RigidBody body;
        body.mass = 520.0f;
        body.continuous = true;
        world().add(m_weight, body);
        playAt(kGears[1].at, m_clang[0], 1.0f, 0.55f);
        note(kGears[1].at + Vec3{0, 1.3f, 0.3f}, "It gives way!");
        m_slow = max(m_slow, 0.35f);
        if (unattended()) NT_LOG_INFO("Dungeon", "The gears have given way after %u blows", m_gearBlows);
    }
    // The falling weight drives what is left of the gears, then they run down
    const f32 fallen = max(kWeightAt.y - world().get<LocalTransform>(m_weight)->value.translation.y, 0.0f);
    const f32 falls = dt > 0.0f ? (fallen - m_fallen) / dt : 0.0f;
    if (m_gate == Gate::Shut) m_spin += (0.55f - m_spin) * (1.0f - exp(-1.5f * dt));
    else m_spin += (clamp(falls * -3.0f, -14.0f, 0.0f) - m_spin) * (1.0f - exp((falls > 0.3f ? -9.0f : -1.1f) * dt));
    if (m_gate == Gate::Falling && fallen > 0.6f && falls < 0.2f && m_fallen > 0.6f) {
        m_gate = Gate::Open;
        const Vec3 at = level(kWeightAt) + Vec3{0, 0.4f, 0};
        engine().effects().play(m_cloud, at);
        playAt(at, m_crumble[1], 1.0f, 0.7f), playAt(at, m_thud, 1.0f, 0.6f);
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
        playAt(kGears[0].at, m_tick, 0.16f, 0.9f + 0.2f * m_random.nextFloat());
    }
    f32 angle = m_turn;
    for (u32 i = 0; i < 3; ++i) {
        const Thing& gear = m_things[m_gears[i]];
        if (gear.blows == 0 && !gear.gone) world().getMut<LocalTransform>(gear.entity)->value.rotation = about({0, 0, 1}, angle);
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

Vec3 DungeonDemo::nearestOn(const Thing& thing, Vec3 to) const {
    const physics::Destructible* const parts = const_cast<DungeonDemo*>(this)->engine().destructibleOf(thing.entity);
    if (parts && !parts->intact()) {
        // On what is left of it
        Vec3 best = middleOf(thing);
        f32 least = 1e9f;
        for (const u32 piece : parts->group(largestOf(*parts)).pieces) {
            const physics::DestructibleData::Piece& data = parts->data().pieces()[piece];
            const physics::Pose pose = parts->piecePose(piece);
            const Vec3 near = pose.position + pose.rotation.rotate(min(max(conjugate(pose.rotation).rotate(to - pose.position), data.bounds.min - data.center), data.bounds.max - data.center));
            if (const f32 away = distance(near, to); away < least) least = away, best = near;
        }
        return best;
    }
    const Transform at = const_cast<DungeonDemo*>(this)->world().get<LocalTransform>(thing.entity)->value;
    const Aabb& box = m_models.bounds(thing.kind);
    return at.transformPoint(min(max(inverse(at).transformPoint(to), box.min), box.max));
}
Vec3 DungeonDemo::middleOf(const Thing& thing) const {
    const physics::Destructible* const parts = const_cast<DungeonDemo*>(this)->engine().destructibleOf(thing.entity);
    if (parts && !parts->intact()) return const_cast<DungeonDemo*>(this)->physics().body(parts->group(largestOf(*parts)).body).bounds.center();
    const Aabb& box = m_models.bounds(thing.kind);
    return const_cast<DungeonDemo*>(this)->world().get<LocalTransform>(thing.entity)->value.transformPoint(box.center());
}

u32 DungeonDemo::targetFor(Vec3 from, Vec3 ahead, f32 reach) const {
    u32 best = kNobody;
    f32 least = 1e9f;
    for (u32 i = 0; i < m_things.size(); ++i) {
        const Thing& thing = m_things[i];
        if (thing.gone) continue;
        const Vec3 near = nearestOn(thing, from + Vec3{0, 1.1f, 0}), to = level(near - from);
        const f32 away = length(to), with = away > 0.05f ? dot(to / away, ahead) : 1.0f;
        if (away > reach || near.y > 2.15f || with < 0.35f) continue;
        const f32 cost = away - 1.1f * with + 0.25f * max(near.y - 1.4f, 0.0f);
        if (cost < least) least = cost, best = i;
    }
    return best;
}

void DungeonDemo::aimAt(Command& command, u32 index) const {
    const Vec3 feet = m_knight.person.feet(), near = nearestOn(m_things[index], feet + Vec3{0, 1.1f, 0});
    Vec3 to = level(near - feet);
    if (length(to) < 0.1f) to = level(middleOf(m_things[index]) - feet);
    command.face = unit(to, m_knight.facing());
    // A blade at the height of the chest goes over a box
    command.aim = clamp((near.y - 0.06f - 1.1f) * 2.2f, -1.45f, 1.0f);
}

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
    // Toward what is near where the camera looks, or where the knight goes
    const Vec3 ahead = m_follow.ahead();
    command.face = ahead;
    u32 target = targetFor(m_knight.person.feet(), length(command.move) > 0.3f ? unit(command.move) : ahead, 1.9f);
    if (target == kNobody) target = targetFor(m_knight.person.feet(), ahead, 1.9f);
    m_aimed = target;
    if (target != kNobody) aimAt(command, target);
    else command.aim = clamp((m_follow.angles.pitch + 0.2f) * 2.4f, -1.0f, 1.0f);
    return command;
}

Command DungeonDemo::wander(f32 dt) {
    Command command;
    const Vec3 feet = m_knight.person.feet();
    const u32 room = roomOf(feet);
    for (Thing& thing : m_things) thing.skipped = max(thing.skipped - dt, 0.0f);
    if (m_target != kNobody && (m_things[m_target].gone || (m_patience -= dt) < 0.0f)) {
        if (!m_things[m_target].gone) m_things[m_target].skipped = 25.0f;
        m_target = kNobody;
    }
    if (m_target == kNobody) {
        f32 least = 1e9f;
        for (u32 i = 0; i < m_things.size(); ++i) {
            const Thing& thing = m_things[i];
            if (thing.gone || thing.skipped > 0.0f || (thing.room == 3 && m_gate != Gate::Open)) continue;
            if (thing.room != 0 && thing.room != 3 && !m_things[thing.room == 1 ? m_door : m_wall].gone) continue;
            const Vec3 near = nearestOn(thing, feet + Vec3{0, 1.1f, 0});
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
    Vec3 goal = wide ? thing.home : nearestOn(thing, feet + Vec3{0, 1.1f, 0});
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
        aimAt(command, m_target);
        m_aimed = m_target;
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
    filter.layers = ~kDebris;
    filter.ignore = engine().bodyOf(m_knight.person.entity);
    f32 widest = 0.0f;
    for (const f32 turn : kTries) {
        const Vec3 way = about({0, 1, 0}, turn).rotate(unit(to));
        physics::ShapeHit hit;
        const f32 far = min(1.1f, away);
        if (physics().shapeCast(Shape::makeCapsule(0.3f, 0.27f), physics::Pose{feet + Vec3{0, 1.0f, 0}, {}}, way * far, hit, filter) && thingOf(hit.body) != m_target) {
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

void DungeonDemo::playAt(Vec3 at, const audio::Sound& sound, f32 volume, f32 pitch) {
    engine().audio().play(sound, {.volume = volume, .pitch = pitch, .spatial = true, .position = at, .minDistance = 2.5f});
}

void DungeonDemo::note(Vec3 at, StringView text) {
    Note n;
    n.at = at, n.text = String(text);
    m_notes.push(move(n));
}

void DungeonDemo::frame(f32 dt) {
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
    if (m_knight.attacks() != m_attacksSeen && m_knight.striking()) {
        m_attacksSeen = m_knight.attacks();
        m_struck.clear();
        playAt(m_knight.chest(), m_whoosh[m_knight.attack() == Attack::Overhead ? 1 : 0], 0.45f, vary());
    }
    if (const u32 steps = m_knight.person.gait.steps(); steps != m_stepsHeard) {
        m_stepsHeard = steps;
        const f32 speed = length(m_knight.person.velocity());
        if (speed > 0.3f) playAt(m_knight.person.feet(), m_steps[steps % 2], min(0.12f + speed * 0.07f, 0.5f), vary());
    }

    for (Thing& thing : m_things) {
        thing.sinceBlow += scaled;
        if (thing.light.isNull()) continue;
        const f32 flicker = 1.0f + 0.13f * sin(seconds() * 11.0f + thing.phase) * sin(seconds() * 6.3f + thing.phase * 2.0f) + 0.05f * sin(seconds() * 23.0f + thing.phase);
        f32& intensity = world().getMut<LightSource>(thing.light)->light.intensity;
        const f32 goal = thing.bright * flicker;
        intensity = goal > 0.0f ? goal : max(intensity - intensity * 9.0f * scaled - 1.0f * scaled, 0.0f); // it takes a moment to die
    }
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
    hearBreaks();
    m_notes.removeIf([&](Note& n) { return (n.age += dt) > 2.4f; });
}

void DungeonDemo::step(f32 dt) {
    m_knight.step(dt);
    mechanism(dt);
}

void DungeonDemo::follow(f32 dt) {
    m_knight.place(nullptr);
    for (const Blow& blow : m_blows) resolve(blow);
    m_blows.clear();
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
    for (const Note& n : m_notes) writeAt(ui, n.at + Vec3{0, n.age * 0.25f, 0}, 36.0f, n.text, ui::Color::hex(0xFFD98A).faded(saturate(2.6f - n.age * 1.2f)));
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
    ui.label(String::format("%u loose bodies, %u of them moving", bodies, awake));
    if (ui.button("Put everything back (R)")) newGame();
    ui.paragraph("Most things take two or three blows, and lose parts with each. Try the winch on the pillar, the gears beside the gate, and the bricks across from the door. WASD: move. Mouse: look around. Tab or left Alt: free the mouse.");
}

} // namespace sandbox
