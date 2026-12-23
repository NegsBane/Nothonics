#include <Game/RangerDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Surfaces.h>
#include <Nothonics/Packs/Nature/Forest.h>
#include <Nothonics/Runtime/Game.h>
#include <Nothonics/Terrain/Generation.h>

namespace sandbox {

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;
using namespace nt::packs::basics;
using namespace nt::packs::medieval;
using input::Control;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
CVar<f32> gYaw("sandbox.rangerYaw", 0.0f, "Unattended runs of the Ranger demo: turns the camera around the ranger, radians");
CVar<f32> gDistance("sandbox.rangerDistance", 0.0f, "Unattended runs of the Ranger demo: how far the camera is, m; 0: over the shoulder");
CVar<f32> gHeight("sandbox.rangerHeight", 1.0f, "Unattended runs of the Ranger demo: how high the camera looks, m above the feet");
CVar<i32> gStands("sandbox.rangerStands", 0, "Unattended runs of the Ranger demo: 1: stands and rests, 2: stands and aims, 3: walks in a circle, 4: shoots every 4 seconds and rests in between");

#if defined(NT_SANDBOX_ASSETS)
constexpr const char* kFolder = NT_SANDBOX_ASSETS;
#else
constexpr const char* kFolder = nullptr;
#endif

CVar<f32> gSpin("sandbox.rangerSpin", 0.0f, "Unattended runs of the Ranger demo: the camera goes around that fast, radians per second");

constexpr u32 kArrowLayer = 4; // arrows that lie around stop nobody
constexpr Vec3 kUp{0, 1, 0};
constexpr f32 kClearing = 24.0f;
constexpr Vec2 kStart{0, 14};

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
// How far a place is from the clearing, which is long along z
f32 outside(f32 x, f32 z) { return sqrt(square(x) + square(z * 0.55f + 6.0f)) - kClearing; }
} // namespace

bool RangerDemo::build() {
    free = false;
    setSun(0.62f, 2.5f, 82000.0f, 0xFFE2B8);
    if (!m_medieval.make(engine())) return false;
    m_targets.make(engine());
    m_bow.make(engine());
    m_arrows.create(engine(), m_bow.gear);
    m_arrows.ignoreLayers = kArrowLayer | MedievalKit::kDebrisLayer;
    m_steps[0] = makeStep(1), m_steps[1] = makeStep(2);
    m_bell = makeKnock(2.6f, 4);
    m_straw = makeSplinters(colorFromHex(0xD9BC74), 14, 0.03f, 2.2f, 9000.0f);
    m_dirt = makeSplinters(colorFromHex(0x5A4632), 10, 0.02f, 1.8f, 3000.0f);
    buildLand();
    plant();
    buildRange();
    if (mountGameAssets(engine().assets(), "Sandbox.ntpak", kFolder)) m_model = engine().assets().load<Model>("Models/Ranger.glb");

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_run = button("run", Key::LeftShift, GamepadButton::LeftShoulder);
    m_jump = button("jump", Key::Space, GamepadButton::A);
    m_crouch = button("crouch", Key::C, GamepadButton::B);
    m_draw = button("draw", Key::F, GamepadButton::RightShoulder);
    m_draw->bind(Control::mouse(input::MouseControl::Left));
    m_aim = button("aim", Key::E, GamepadButton::X);
    m_aim->bind(Control::mouse(input::MouseControl::Right));
    m_again = button("again", Key::R);
    m_follow.distance = 3.0f;
    m_follow.pivot = {0, 1.5f, 0};
    m_follow.lag = 0.07f;
    m_shake.angles = {0.006f, 0.004f, 0.008f};
    newGame();
    captureMouse(true);
    return true;
}

// --- The forest ---------------------------------------------------------------------------------------------------------------------

void RangerDemo::buildLand() {
    // Haze between the trees
    render::FogDesc& haze = engine().scene().fog;
    haze.enabled = true, haze.density = 0.0045f, haze.heightFalloff = 0.07f, haze.maxOpacity = 0.8f;
    haze.color = {1500.0f, 1900.0f, 1750.0f, 1};
    constexpr u32 kSide = 257;
    constexpr f32 kSpacing = 0.75f, kHalf = kSpacing * (kSide - 1) * 0.5f;
    m_field.resize(kSide, kSide, kSpacing, {-kHalf, -10.0f, -kHalf});
    const terrain::NoiseLayer hills{.frequency = 1.0f / 34.0f, .octaves = 4, .seed = 12}, bumps{.frequency = 1.0f / 6.0f, .octaves = 2, .seed = 5};
    for (u32 z = 0; z < kSide; ++z) {
        for (u32 x = 0; x < kSide; ++x) {
            const Vec2 at{-kHalf + kSpacing * static_cast<f32>(x), -kHalf + kSpacing * static_cast<f32>(z)};
            const f32 out = smoothstep(-6.0f, 40.0f, outside(at.x, at.y));
            m_field.setHeight(x, z, 10.0f + 0.16f * terrain::evaluateLayer(bumps, at) + 0.5f * terrain::evaluateLayer(hills, at) + out * (3.0f + 8.0f * terrain::evaluateLayer(hills, at)));
        }
    }
    m_layers.clear();
    const auto layer = [&](const char* name, u32 color) -> terrain::MaterialLayer& {
        terrain::MaterialLayer& l = m_layers.emplace();
        l.name = name, l.color = colorFromHex(color), l.roughness = 0.95f;
        return l;
    };
    layer("grass", 0x35461F).maxSlope = 0.9f;
    layer("leaves", 0x4A3A25).minSlope = 0.85f;
    m_splat.resize(kSide, kSide, 2);
    terrain::computeAutoMaterial(m_field, m_layers.span(), m_splat);
    TerrainSurface surface;
    surface.field = &m_field, surface.splat = &m_splat;
    surface.lowest = 0.0f, surface.highest = 40.0f;
    for (u32 i = 0; i < 2; ++i) surface.look.layers[i].color = m_layers[i].color, surface.look.layers[i].roughness = m_layers[i].roughness;
    world().create(LocalTransform{}, move(surface));
}

void RangerDemo::plant() {
    using namespace packs::nature;
    render::Scene& scene = engine().scene();
    const auto leafy = [&](u32 color, f32 roughness = 0.7f) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color), desc.roughness = roughness, desc.doubleSided = true;
        return scene.addMaterial(desc);
    };
    const render::MaterialId bark = addMaterial(scene, makeBark(1024, colorFromHex(0x85745E), colorFromHex(0x2E241B)), 0.8f), cut = paint(0xB08E62, 0.9f), moss = leafy(0x5F7A2C, 0.9f), stone = addMaterial(scene, makeHammered(256, 6, colorFromHex(0x8A897F), colorFromHex(0x4E5145)), 3.0f);
    {
        render::MaterialDesc rough = scene.material(stone);
        rough.metalRoughTexture = render::kNoTexture, rough.metallic = 0.0f, rough.roughness = 0.92f;
        scene.setMaterial(stone, rough);
    }
    const render::MaterialId crowns[] = {leafy(0x5E7F2E), leafy(0x74872F), leafy(0x4C7034)}, fern = leafy(0x5C7F35);
    render::MaterialDesc shine;
    shine.baseColor = colorFromHex(0x58DCCB), shine.roughness = 0.4f, shine.emissive = colorFromHex(0x58DCCB), shine.emissiveIntensity = 3600.0f;
    const render::MaterialId cap = scene.addMaterial(shine), stem = paint(0xBFD8CC, 0.6f);

    render::MeshId trees[4], ferns[3], mushrooms[4], boulders[3], logs[2];
    geometry::Mesh rocks[3], trunks[2];
    for (u32 i = 0; i < 4; ++i) trees[i] = scene.addMesh(makeOldTree(i + 1));
    for (u32 i = 0; i < 3; ++i) ferns[i] = scene.addMesh(makeFern(i + 1)), rocks[i] = makeBoulder(1.0f, i + 1), boulders[i] = scene.addMesh(rocks[i]);
    for (u32 i = 0; i < 4; ++i) mushrooms[i] = scene.addMesh(makeMushrooms(i + 1));
    for (u32 i = 0; i < 2; ++i) trunks[i] = makeLog(i + 1), logs[i] = scene.addMesh(trunks[i]);
    Pcg32 random(77);
    const auto put = [&](render::MeshId mesh, Vec3 at, f32 size, const auto&... materials) {
        MeshRenderer shape;
        shape.mesh = mesh;
        shape.materials.pushAll(materials...);
        return world().create(LocalTransform{Transform{at, about(kUp, random.nextFloat() * kTwoPi), Vec3{size}}}, move(shape));
    };
    // What one can bump into, as large as it is shown. Moss (material 2) is soft.
    const auto solid = [&](Entity entity, physics::ConvexHullData& hull, const geometry::Mesh& mesh, f32 size) {
        Array<Vec3> points;
        for (const geometry::Submesh& part : mesh.resolvedSubmeshes()) {
            for (u32 i = 0; i < part.indexCount && part.material < 2; ++i) points.push(mesh.positions[mesh.indices[part.firstIndex + i]] * size);
        }
        if (!hull.build(points.span())) return;
        Collider collider;
        collider.shape = physics::Shape::makeConvexHull(hull);
        world().add(entity, move(collider));
    };
    // Trees around the clearing, close to each other but not too close
    Array<Vec2> stand;
    for (u32 i = 0; i < 6000 && stand.size() < 210; ++i) {
        const Vec2 at{random.nextFloat() * 170.0f - 85.0f, random.nextFloat() * 170.0f - 85.0f};
        if (outside(at.x, at.y) < 0.5f) continue;
        bool room = true;
        for (const Vec2 other : stand) room = room && length(other - at) > 4.6f;
        if (!room) continue;
        stand.push(at);
        const f32 size = 0.85f + 0.5f * random.nextFloat();
        const Entity tree = put(trees[random.nextU32() % 4], {at.x, landAt(at.x, at.y), at.y}, size, bark, crowns[random.nextU32() % 3]);
        Collider trunk;
        trunk.shape = physics::Shape::makeCapsule(3.0f, kOldTreeRadius * size);
        world().add(tree, move(trunk));
    }
    for (u32 i = 0; i < 9; ++i) {
        const f32 a = kTwoPi * (static_cast<f32>(i) + 0.6f * random.nextFloat()) / 9.0f, x = cos(a) * kClearing * 0.93f, z = (sin(a) * kClearing * 0.93f - 6.0f) / 0.55f, size = 0.5f + 0.9f * random.nextFloat();
        const Entity rock = put(boulders[i % 3], {x, landAt(x, z) + 0.2f * size, z}, size, stone);
        solid(rock, m_rocks[i], rocks[i % 3], size);
    }
    for (u32 i = 0; i < 420; ++i) {
        const f32 x = random.nextFloat() * 90.0f - 45.0f, z = random.nextFloat() * 120.0f - 70.0f, o = outside(x, z);
        if (o < -7.0f || (o < 0.0f && random.nextFloat() > 0.45f)) continue;
        if (i % 4 == 0) put(mushrooms[random.nextU32() % 4], {x, landAt(x, z), z}, 0.8f + 0.9f * random.nextFloat(), stem, cap);
        else put(ferns[random.nextU32() % 3], {x, landAt(x, z), z}, 0.7f + 0.8f * random.nextFloat(), fern);
    }
    // Rotten logs, with mushrooms on them that light the ground
    constexpr Vec3 kLogs[] = {{-7.0f, 0.4f, 8.5f}, {8.5f, 2.2f, 2.0f}};
    for (u32 i = 0; i < 2; ++i) {
        const Vec3 at{kLogs[i].x, landAt(kLogs[i].x, kLogs[i].z), kLogs[i].z};
        constexpr f32 kSize = 1.25f;
        const Entity log = put(logs[i], at, kSize, bark, cut, moss);
        const Quat turned = about(kUp, kLogs[i].y);
        world().getMut<LocalTransform>(log)->value.rotation = turned;
        solid(log, m_logs[i], trunks[i], kSize);
        for (u32 k = 0; k < 5; ++k) {
            const Vec3 on = at + turned.rotate({-1.9f + 0.9f * static_cast<f32>(k), k % 2 ? 0.62f : 0.0f, k % 2 ? 0.05f : 0.5f});
            put(mushrooms[(i + k) % 4], {on.x, k % 2 ? on.y : landAt(on.x, on.z), on.z}, 1.1f, stem, cap);
        }
        LightSource light;
        light.light.color = colorFromHex(0x58DCCB), light.light.intensity = 420.0f, light.light.range = 4.0f;
        world().create(LocalTransform{Transform::fromTranslation(at + turned.rotate({0, 0.45f, 0.75f}))}, light);
    }

    render::Renderer& renderer = engine().renderer();
    if (!m_grass.initialize(renderer, 1u << 18)) return;
    renderer.addFeature(&m_grass);
    m_grass.desc.bladeHeight = 0.26f, m_grass.desc.bladeWidth = 0.022f;
    m_grass.desc.maxDistance = 60.0f, m_grass.desc.thinningStart = 14.0f;
    m_grass.desc.baseColor = colorFromHex(0x24341A), m_grass.desc.tipColor = colorFromHex(0x66803A);
    m_grass.desc.windStrength = 0.12f;
    Array<render::FoliageInstance> blades;
    blades.reserve(1u << 18);
    const terrain::NoiseLayer tufts{.frequency = 1.0f / 5.0f, .octaves = 2, .seed = 41};
    for (u32 i = 0; i < 900000 && blades.size() < (1u << 18); ++i) {
        const f32 x = random.nextFloat() * 72.0f - 36.0f, z = random.nextFloat() * 110.0f - 66.0f, o = outside(x, z);
        if (o > 9.0f || random.nextFloat() < smoothstep(0.0f, 9.0f, o)) continue;
        const f32 thick = terrain::evaluateLayer(tufts, {x, z});
        if (random.nextFloat() > 0.25f + 1.1f * thick) continue;
        blades.push({.position = {x, landAt(x, z), z}, .yaw = random.nextFloat() * kTwoPi, .scale = (0.45f + 0.75f * random.nextFloat()) * (0.55f + thick), .variation = random.nextFloat()});
    }
    m_grass.setInstances(blades.span());
}

// --- What to shoot at ---------------------------------------------------------------------------------------------------------------

void RangerDemo::buildRange() {
    const render::MaterialId wood = m_medieval.models.wood;
    const auto post = [&](Vec3 from, Vec3 to, f32 radius) {
        Collider solid;
        solid.shape = physics::Shape::makeCapsule(max(length(to - from) * 0.5f - radius, 0.01f), radius);
        world().add(beam(from, to, radius, wood), move(solid));
    };
    // A frame that two rounds hang from
    const Vec3 at{9.5f, landAt(9.5f, -17.0f), -17.0f};
    post(at + Vec3{-2.6f, -0.3f, 0}, at + Vec3{-2.6f, 3.7f, 0}, 0.09f), post(at + Vec3{2.6f, -0.3f, 0}, at + Vec3{2.6f, 3.7f, 0}, 0.09f), post(at + Vec3{-2.9f, 3.5f, 0}, at + Vec3{2.9f, 3.5f, 0}, 0.08f);
    // The rail of the one that slides
    const f32 y = landAt(0, -34.0f);
    post({-7.0f, y + 0.35f, -34.35f}, {7.0f, y + 0.35f, -34.35f}, 0.06f);
    for (u32 i = 0; i < 5; ++i) post({-7.0f + 3.5f * static_cast<f32>(i), y - 0.5f, -34.35f}, {-7.0f + 3.5f * static_cast<f32>(i), y + 0.45f, -34.35f}, 0.07f);
}

void RangerDemo::newGame() {
    m_arrows.clear();
    for (const Entity thing : m_things) {
        if (world().alive(thing)) world().destroyRecursive(thing);
    }
    for (const Mark& mark : m_marks) {
        if (world().alive(mark.entity)) world().destroyRecursive(mark.entity);
    }
    m_things.clear(), m_marks.clear();
    engine().overlay().clear();
    m_score = m_hits = 0;

    const auto on = [&](f32 x, f32 z) { return Vec3{x, landAt(x, z), z}; };
    const auto facing = [&](Vec3 from) { return atan2(kStart.x - from.x, kStart.y - from.z); };
    constexpr Vec2 kStanding[] = {{-3.2f, 2.0f}, {3.4f, -6.0f}, {-8.0f, -14.0f}, {1.2f, -24.0f}};
    for (const Vec2 p : kStanding) {
        const Vec3 at = on(p.x, p.y);
        m_marks.push({m_targets.place(engine(), at, facing(at)), at, 0.0f});
    }
    for (u32 i = 0; i < 2; ++i) {
        // Each hangs from two ropes, which turn on the beam
        const Vec3 at = on(9.5f, -17.0f) + Vec3{i ? 1.2f : -1.2f, 2.0f, 0};
        const Entity round = m_targets.place(engine(), at, 0.0f, true);
        m_marks.push({round, at, 0.0f});
        for (u32 k = 0; k < 2; ++k) {
            const Vec3 side{k ? 0.4f : -0.4f, 0, 0}, top = at + side * 1.1f + Vec3{0, 1.5f, 0}, hold = at + side + Vec3{0, 0.45f, 0};
            BodyJoint joint;
            joint.b = round;
            joint.desc = physics::JointDesc::distance({}, {}, top, hold);
            m_things.push(world().create(LocalTransform{}, move(joint)));
            const Entity line = beam(hold, top, 0.012f, paint(0xB49A6A, 0.95f));
            const Transform place = world().get<LocalTransform>(round)->value;
            world().getMut<LocalTransform>(line)->value = inverse(place) * world().get<LocalTransform>(line)->value;
            ecs::setParent(world(), line, round);
        }
    }
    {
        const Vec3 at = on(0, -34.0f) + Vec3{0, 1.15f, 0};
        const Entity round = m_targets.place(engine(), at, 0.0f, true);
        world().getMut<RigidBody>(round)->type = physics::BodyType::Kinematic;
        m_marks.push({round, at, 5.5f});
    }
    // Pots on logs and crates, and a pile to shoot down
    const auto put = [&](Kind kind, Vec3 at, f32 yaw = 0.0f) { m_things.push(m_medieval.place(kind, at, yaw)); };
    const Vec3 table = on(-9.0f, -3.0f);
    put(Kind::Crate, table), put(Kind::Crate, on(-7.9f, -3.2f), 0.3f), put(Kind::Barrel, on(-10.2f, -3.3f), 0.8f);
    put(Kind::Jug, table + Vec3{-0.2f, 0.87f, 0.1f}), put(Kind::Jug, table + Vec3{0.25f, 0.87f, -0.1f}, 1.0f), put(Kind::Vase, on(-7.9f, -3.2f) + Vec3{0, 0.87f, 0}, 0.5f);
    const Vec3 pile = on(7.0f, -9.0f);
    put(Kind::Barrel, pile), put(Kind::Barrel, on(7.9f, -9.2f), 1.0f), put(Kind::Urn, on(6.1f, -8.6f)), put(Kind::Urn, on(8.8f, -8.7f), 2.0f), put(Kind::Vase, on(5.4f, -9.3f), 1.2f);

    const Vec3 start = on(kStart.x, kStart.y) + Vec3{0, 0.03f, 0};
    if (m_person.exists()) m_person.teleport(start, 0.0f);
    m_follow.angles.yaw = 0.0f, m_follow.angles.pitch = -0.08f;
    m_follow.jump(start);
}

bool RangerDemo::enter() {
    if (m_person.exists()) return true;
    const bool failed = !m_model || m_model.state() == asset::AssetState::Failed;
    if (!failed && !m_model.ready()) {
        if (!unattended()) return false;
        engine().assets().finishLoading();
        return false;
    }
    if (failed || !m_ranger.make(engine(), *m_model.get())) {
        NT_LOG_WARNING("Ranger", "The model cannot be used: somebody else comes instead");
        m_ranger.kit.make(engine(), {.beard = true}, {});
        m_failed = true;
    }
    m_person.create(engine(), m_ranger.kit, {kStart.x, landAt(kStart.x, kStart.y) + 0.03f, kStart.y}, 0.0f);
    world().getMut<Character>(m_person.entity)->desc.kickLayers = MedievalKit::kDebrisLayer | kArrowLayer;
    m_archer.create(engine(), m_person, m_bow.gear, m_failed ? Archer::Settings{.bowInRightHand = true} : Ranger::archer());
    return true;
}

void RangerDemo::clear() {
    m_arrows.clear();
    m_archer.destroy();
    m_person.destroy();
    m_things.clear(), m_marks.clear();
    engine().renderer().removeFeature(&m_grass);
    m_grass.shutdown();
}

ArrowEnd RangerDemo::met(const ArrowHit& hit) {
    const Vec3 way = normalize(hit.velocity);
    const auto say = [&](const char* text, u32 color, f32 size = 40.0f) { engine().overlay().note(hit.at + Vec3{0, 0.55f, 0}, text, {.color = ui::Color::hex(color), .size = size, .seconds = 1.6f}); };
    for (const Mark& mark : m_marks) {
        if (mark.entity != hit.entity) continue;
        engine().effects().play(m_straw, hit.at);
        const u32 points = StrawTarget::score(engine().shownTransform(mark.entity), hit.at);
        if (points == 0) return ArrowEnd::Sticks;
        const f32 away = length(hit.at - hit.from);
        // Far ones and those that move count more
        const u32 gained = points * (away > 40.0f || mark.slides > 0.0f ? 3 : away > 22.0f ? 2 : 1);
        m_score += gained, ++m_hits, m_best = max(m_best, m_score), m_flash = 0.35f;
        if (points == StrawTarget::kRings) engine().playAt(hit.at, m_bell, 0.8f, 1.0f, 12.0f);
        say(String::format(points == StrawTarget::kRings ? "Bullseye! +%u" : "+%u", gained).cStr(), points == StrawTarget::kRings ? 0xFFD75A : 0xFFFFFF, points == StrawTarget::kRings ? 54.0f : 40.0f);
        if (unattended()) NT_LOG_INFO("Ranger", "%u points from %.0f m, at %.1f s", points, static_cast<f64>(away), static_cast<f64>(seconds()));
        return ArrowEnd::Sticks;
    }
    if (!hit.entity.isNull() && world().get<Smashable>(hit.entity)) {
        const Kind kind = m_medieval.kindOf(hit.entity);
        const bool clay = infoOf(kind).stuff == Stuff::Clay;
        const bool last = engine().smashing().wouldRuin(hit.entity, clay ? 9 : 1);
        engine().smashing().strike(hit.entity, {.at = hit.at, .way = way, .weight = clay ? 9u : 1u, .ruins = clay});
        if (last) m_score += 2, m_flash = 0.35f, say("+2", 0xBFE9FF);
        return clay ? ArrowEnd::Breaks : last ? ArrowEnd::Falls : ArrowEnd::Sticks;
    }
    if (hit.normal.y > 0.7f) engine().effects().play(m_dirt, hit.at);
    return ArrowEnd::Sticks;
}

// --- Every frame --------------------------------------------------------------------------------------------------------------------

Vec3 RangerDemo::aimed() {
    const Vec3 from = look.translation, way = look.rotation.rotate({0, 0, -1});
    physics::QueryFilter filter;
    filter.ignore = engine().bodyOf(m_person.entity), filter.layers = ~kArrowLayer;
    physics::RayHit hit;
    // Only what lies in front of the archer
    const f32 skip = max(dot(m_person.shownFeet() - from, way), 0.0f) + 0.6f;
    return physics().raycast(from + way * skip, way, 120.0f, hit, filter) ? hit.position : from + way * 60.0f;
}

void RangerDemo::frame(f32 dt) {
    m_time += dt;
    m_flash = max(m_flash - dt, 0.0f);
    if (!enter()) return;
    if (!m_failed) m_ranger.glow(engine(), 5200.0f, m_time);
    if (m_again->pressed()) newGame();
    if (m_person.feet().y < -20.0f) m_person.teleport({kStart.x, landAt(kStart.x, kStart.y) + 0.1f, kStart.y}, 0.0f);
    m_wantsJump = m_wantsJump || m_jump->pressed();
    m_person.crouch(m_crouch->down());
    m_follow.rotate(lookInput(dt) * lerp(1.0f, 0.45f, m_zoom));

    Archer::Orders orders{.aim = m_aim->down(), .draw = m_draw->down(), .target = m_target};
    if (unattended()) {
        const i32 stands = gStands.get();
        orders = {.target = m_target};
        if (stands == 2) orders.aim = orders.draw = true;
        if (stands == 4) {
            const f32 t = modulo(m_time, 4.0f);
            orders.aim = t > 1.6f && t < 3.4f, orders.draw = t > 2.2f && t < 3.4f;
        }
        if (stands == 0) {
            // At one after the other
            const f32 t = modulo(m_time, 3.0f);
            const Mark& mark = m_marks[static_cast<u32>(m_time / 3.0f) % m_marks.size()];
            orders.target = engine().shownTransform(mark.entity).translation;
            orders.aim = true, orders.draw = t > 0.8f && t < 2.4f;
            const Vec3 to = orders.target - m_person.feet();
            m_follow.angles.yaw = atan2(-to.x, -to.z);
        }
    }
    Archer::Shot shot;
    if (m_archer.update(orders, dt, &shot)) {
        m_arrows.shoot(shot, m_person);
        m_shake.add(0.35f * shot.power);
    }
    m_arrows.update(dt, [&](const ArrowHit& hit) { return met(hit); });
    m_zoom += ((orders.aim || m_archer.drawn() > 0.3f ? 1.0f : 0.0f) - m_zoom) * (1.0f - exp(-8.0f * dt));
    m_shake.update(dt);
}

void RangerDemo::step(f32 dt) {
    for (const Mark& mark : m_marks) {
        if (mark.slides > 0.0f) world().getMut<LocalTransform>(mark.entity)->value.translation = mark.home + Vec3{sin(m_time * 0.55f) * mark.slides, 0, 0};
    }
    if (!m_person.exists()) return;
    const bool aims = m_archer.raised() > 0.3f;
    const Vec2 stick = m_move->vector();
    Vec3 wanted = (m_follow.ahead() * stick.y + m_follow.right() * stick.x) * (m_person.crouches() || aims ? 1.4f : m_run->down() ? 5.4f : 1.9f);
    if (unattended() && gStands.get() == 3) {
        m_walked += dt;
        const f32 a = m_walked * 0.45f;
        wanted = Vec3{-sin(a), 0, -cos(a)} * (modulo(m_walked, 10.0f) < 5.0f ? 1.7f : 5.2f);
    }
    // While they aim, they face what they aim at and walk sideways
    if (aims) {
        const Vec3 to = m_target - m_person.feet();
        m_person.turn(atan2(-to.x, -to.z) + m_archer.stance(), 9.0f, dt);
    } else if (length(wanted) > 0.1f) {
        m_person.turn(atan2(-wanted.x, -wanted.z), 9.0f, dt);
    }
    if (m_wantsJump) m_person.jump();
    m_wantsJump = false;
    m_person.walk(wanted, dt);
    if (m_person.grounded()) m_stride += length(Vec3{m_person.velocity().x, 0, m_person.velocity().z}) * dt;
    if (m_stride > 0.85f) m_stride = 0.0f, engine().playAt(m_person.feet(), m_steps[m_random.nextU32() % 2], 0.35f, 0.75f + 0.2f * m_random.nextFloat());
}

void RangerDemo::follow(f32 dt) {
    if (!m_person.exists()) {
        look = Transform{{kStart.x, landAt(kStart.x, kStart.y) + 1.6f, kStart.y + 3.0f}, Quat{}, Vec3{1.0f}};
        return;
    }
    const Vec3 feet = m_person.shownFeet();
    // Over the shoulder on the side of the string, closer when they aim
    m_follow.distance = lerp(3.1f, 1.75f, m_zoom), m_follow.shoulder = Vec3{lerp(0.45f, -0.62f, m_zoom), lerp(0.05f, 0.12f, m_zoom), 0};
    lens().fovY = lerp(1.02f, 0.72f, m_zoom);
    if (unattended()) {
        m_follow.angles.yaw += gYaw.get();
        if (gDistance.get() > 0.0f) m_follow.distance = gDistance.get(), m_follow.shoulder = {}, m_follow.pivot.y = gHeight.get(), lens().fovY = 0.7f, m_follow.angles.yaw = gYaw.get() + gSpin.get() * m_time;
    }
    m_follow.update(dt, feet, [&](Vec3 from, Vec3 to, f32 radius) { return engine().cameraBlocked(from, to, radius, m_person.entity); });
    look = m_shake.apply(m_follow.pose()).transform();
    if (unattended() && gDistance.get() <= 0.0f) m_follow.angles.yaw -= gYaw.get();
    // Pictures from all sides are of somebody who aims at the first target
    m_target = unattended() && gDistance.get() > 0.0f ? m_marks[0].home + Vec3{0, StrawTarget::kMiddle, 0} : aimed();
}

void RangerDemo::overlay(ui::Context& ui) {
    const Vec2 size = screenSize();
    if (!m_person.exists()) {
        write(ui, size * 0.5f, 34.0f, "The ranger is on the way ...");
        return;
    }
    write(ui, {size.x * 0.5f, size.y * 0.06f}, m_flash > 0.0f ? 58.0f : 50.0f, String::format("%u", m_score).view(), m_flash > 0.0f ? ui::Color::hex(0xFFD75A) : kWhite);
    write(ui, {size.x * 0.5f, size.y * 0.06f + 46.0f * size.y / 1080.0f}, 20.0f, String::format("%u hits with %u arrows", m_hits, m_archer.shots()).view(), ui::Color::hex(0xE6E2D2, 210));
    if (m_archer.raised() < 0.2f) return;
    // Four marks that come together while the bow is drawn
    const f32 unit = size.y / 1080.0f, open = lerp(34.0f, 9.0f, m_archer.drawn()) * unit, thick = 2.0f * unit, long_ = 11.0f * unit;
    const ui::Color color = m_archer.drawn() >= 1.0f ? ui::Color::hex(0xFFD75A) : ui::Color::hex(0xFFFFFF, m_archer.ready() ? 230 : 110);
    const Vec2 middle = size * 0.5f;
    constexpr Vec2 kWays[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const Vec2 way : kWays) ui.background().line(middle + way * open, middle + way * (open + long_), color, thick);
    ui.background().circle(middle, 1.6f * unit, color);
}

void RangerDemo::widgets(ui::Context& ui) {
    ui.labelFormat("Score %u, best %u", m_score, m_best);
    ui.labelFormat("Arrows in the air: %u", m_arrows.flying());
    ui.slider("Wind", m_arrows.wind.x, -12.0f, 12.0f, "%.0f m/s");
    if (ui.button("Start again (R)")) newGame();
    ui.paragraph("Hold the left mouse button to draw the bow, let go to shoot. Right button: aim. WASD: walk. Shift: run. Space: jump. C: crouch. R: start again. Tab or left Alt: free the mouse.");
    ui.paragraph("Far targets count double, and the one that slides three times.");
}

} // namespace sandbox
