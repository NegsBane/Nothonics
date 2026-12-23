#include <Game/SkywardGame.h>
#include <Game/Sounds.h>
#include <Game/Storage.h>
#include <Game/TerrainDemo.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Random.h>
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
constexpr f32 kRun = 5.6f, kJump = 6.6f, kBall = 0.55f;
constexpr const char* kNames[] = {"The Low Islands", "The Windward Chain", "The High Watch"};
Vec3 ahead(f32 heading) { return {-sin(heading), 0, -cos(heading)}; }
Vec3 aside(f32 heading) { return {cos(heading), 0, -sin(heading)}; } // to the right
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

void triangle(geometry::Mesh& mesh, Vec3 a, Vec3 b, Vec3 c) {
    const u32 first = mesh.positions.size();
    mesh.positions.pushAll(a, b, c);
    mesh.indices.pushAll(first, first + 1, first + 2);
}
// Pointed in all directions, around a ball
geometry::Mesh makeSpiked(f32 radius) {
    geometry::Mesh mesh = geometry::makeIcoSphere(radius * 0.78f, 2).toMesh();
    const geometry::Mesh ends = geometry::makeIcoSphere(1.0f, 1).toMesh();
    Array<Vec3> done;
    geometry::Mesh spikes;
    for (const Vec3 at : ends.positions) {
        const Vec3 d = normalize(at);
        bool twice = false;
        for (const Vec3 other : done) twice = twice || dot(other, d) > 0.99f;
        if (twice) continue;
        done.push(d);
        const Vec3 u = normalize(abs(d.y) < 0.9f ? cross(d, Vec3{0, 1, 0}) : cross(d, Vec3{1, 0, 0})) * (radius * 0.17f), v = cross(d, u);
        const Vec3 base = d * (radius * 0.7f), tip = d * (radius * 1.12f);
        const Vec3 corners[] = {base + u, base + v, base - u, base - v};
        for (u32 i = 0; i < 4; ++i) triangle(spikes, corners[i], corners[(i + 1) % 4], tip);
    }
    geometry::generateFlatNormals(spikes);
    mesh.append(spikes, Mat4::identity());
    return mesh;
}
geometry::Mesh makeCrystal() {
    geometry::Mesh mesh;
    for (u32 i = 0; i < 6; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 6.0f, b = kTwoPi * static_cast<f32>(i + 1) / 6.0f;
        const Vec3 p{cos(a) * 0.2f, 0.1f, sin(a) * 0.2f}, q{cos(b) * 0.2f, 0.1f, sin(b) * 0.2f};
        triangle(mesh, q, p, {0, 0.42f, 0});
        triangle(mesh, p, q, {0, -0.42f, 0});
    }
    geometry::generateFlatNormals(mesh);
    return mesh;
}
} // namespace

Span<const SkywardGame::Plan> SkywardGame::planOf(u32 level) {
    static constexpr Plan kLow[] = {
        {0, 0, 0, 5.5f, Way::Jump, "cctt"}, {25, 2.0f, 0.3f, 4.0f, Way::Jump, "ct"}, {-50, 2.6f, 0.6f, 4.5f, Way::Jump, "cht"}, {-30, 6.0f, 0.5f, 6.0f, Way::Bridge, "ccrt"},
        {70, 2.8f, -0.8f, 3.5f, Way::Jump, "h"}, {20, 7.0f, 1.5f, 5.0f, Way::Ferry, "cct"}, {-60, 2.5f, 0.4f, 6.5f, Way::Jump, "ccRtt"}, {-30, 5.0f, 0.8f, 5.0f, Way::Bridge, "Pt"},
    };
    static constexpr Plan kChain[] = {
        {0, 0, 0, 5.0f, Way::Jump, "ctt"}, {-40, 3.0f, 0.9f, 3.0f, Way::Jump, "h"}, {50, 3.0f, 0.9f, 3.0f, Way::Jump, "c"}, {40, 9.0f, 0.0f, 6.5f, Way::Ferry, "ccst"}, {-70, 3.2f, -0.6f, 4.5f, Way::Jump, "crt"},
        {-20, 8.0f, 1.0f, 6.0f, Way::Bridge, "ccRt"}, {60, 3.0f, 1.1f, 2.6f, Way::Jump, "h"}, {20, 3.0f, 1.1f, 2.6f, Way::Jump, "c"}, {-50, 8.0f, 2.5f, 7.0f, Way::Ferry, "ccsrt"}, {40, 3.0f, 0.5f, 5.0f, Way::Jump, "Ptt"},
    };
    static constexpr Plan kWatch[] = {
        {0, 0, 0, 5.0f, Way::Jump, "ctt"}, {30, 3.4f, 1.1f, 2.4f, Way::Jump, "c"}, {-60, 3.4f, 1.1f, 2.4f, Way::Jump, "h"}, {40, 7.0f, 0.6f, 7.0f, Way::Bridge, "ccsRt"}, {60, 9.0f, 2.0f, 4.5f, Way::Ferry, "cr"},
        {-80, 3.3f, 0.9f, 2.4f, Way::Jump, "h"}, {-30, 3.3f, 0.9f, 6.5f, Way::Jump, "ccssct"}, {50, 10.0f, 3.0f, 3.5f, Way::Ferry, "h"}, {30, 6.0f, -0.6f, 6.5f, Way::Bridge, "cchrRt"}, {-60, 3.2f, 1.0f, 2.6f, Way::Jump, "c"}, {-40, 9.0f, 2.0f, 6.5f, Way::Ferry, "Pstt"},
    };
    if (level == 0) return kLow;
    if (level == 1) return kChain;
    return kWatch;
}

bool SkywardGame::build() {
    free = false;
    render::Scene& scene = engine().scene();
    m_crystalMesh = scene.addMesh(makeCrystal());
    m_ballMesh = scene.addMesh(makeSpiked(kBall));
    m_portalMesh = scene.addMesh(geometry::makeTorus(1.25f, 0.16f, 48, 16).toMesh());
    m_pine = scene.addMesh(makeTree(true));
    m_oak = scene.addMesh(makeTree(false));
    scene.fog.enabled = true; // a sea of mist below
    scene.fog.density = 0.09f, scene.fog.heightFalloff = 0.45f, scene.fog.baseHeight = -11.0f;
    scene.fog.color = {5000.0f, 6000.0f, 7600.0f, 1};

    const u32 colors[] = {0, 0x5A3018, 0, 0x2E7D86, 0x4A4238, 0, 0, 0xD9A441};
    m_kit.make(engine(), {}, colors);

    using namespace render;
    EffectEmitter& sparkle = m_sparkle.emitters.emplace();
    sparkle.bursts.push({0.0f, 36}), sparkle.shape = EffectShape::Sphere, sparkle.extent = {0.15f, 0, 0}, sparkle.speed = {1.5f, 4.0f}, sparkle.lifetime = {0.4f, 0.9f}, sparkle.size = {0.05f, 0.01f}, sparkle.drag = 2.0f, sparkle.gravity = {0, -2.0f, 0};
    sparkle.color = {LinearColor{0.35f, 0.9f, 1, 1}, LinearColor{0.8f, 0.4f, 1, 0}}, sparkle.intensity = 60000.0f, sparkle.draw = EffectDraw::Streaks, sparkle.stretch = 0.05f;
    EffectEmitter& burst = m_burst.emitters.emplace();
    burst.bursts.push({0.0f, 46}), burst.shape = EffectShape::Sphere, burst.extent = {0.3f, 0, 0}, burst.speed = {1.0f, 5.0f}, burst.lifetime = {0.4f, 1.0f}, burst.size = {0.09f, 0.02f}, burst.drag = 1.5f;
    burst.color = {LinearColor{1, 0.3f, 0.1f, 1}, LinearColor{0.6f, 0.02f, 0.02f, 0}}, burst.intensity = 40000.0f;
    m_swirl.loops = true;
    EffectEmitter& swirl = m_swirl.emitters.emplace();
    swirl.rate = 60.0f, swirl.duration = 3.0f, swirl.shape = EffectShape::Sphere, swirl.extent = {1.0f, 0, 0}, swirl.speed = {-0.8f, -0.2f}, swirl.lifetime = {0.6f, 1.2f}, swirl.size = {0.06f, 0.0f}, swirl.gravity = {}, swirl.turbulence = 5.0f;
    swirl.color = {LinearColor{0.4f, 0.8f, 1, 0.9f}, LinearColor{0.7f, 0.3f, 1, 0}}, swirl.intensity = 50000.0f;

    m_jumpSound = makeWhoosh(0.22f, 5);
    m_crystalSound = makePing(1180.0f);
    m_hurtSound = makeSlide(420.0f, 90.0f, 0.5f);
    m_shotSound = makeSlide(900.0f, 300.0f, 0.25f);
    m_openSound = makePing(520.0f);
    m_winSound = makePing(780.0f);
    m_music = makeMusic(0);
    engine().audio().play(m_music, {.volume = 0.22f, .loop = true});

    input::InputContext& c = controls();
    m_move = &c.addAction("run", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_jump = button("jump", Key::Space, GamepadButton::A);
    m_pause = button("pause", Key::P, GamepadButton::Start);
    m_follow.distance = 6.2f;
    m_follow.pivot = {0, 1.5f, 0};
    m_follow.shoulder = {};
    m_follow.alignAfter = 1.2f;
    if (!parseF32(loadText("Skyward.best"), m_best)) m_best = 0.0f;
    m_state = State::Title;
    m_lives = 3, m_hurts = 0, m_time = 0.0f;
    start(0);
    return true;
}

void SkywardGame::play(const audio::Sound& sound, f32 volume, f32 pitch) { engine().audio().play(sound, {.volume = volume, .pitch = pitch}); }

void SkywardGame::clear() {
    m_person.destroy();
    m_all.clear(), m_ground.clear(), m_groundBefore.clear(), m_islands.clear(), m_crystals.clear(), m_rollers.clear(), m_towers.clear(), m_shots.clear(), m_ferries.clear();
    m_sparkle = m_burst = m_swirl = {};
}

void SkywardGame::leave() {
    m_person.destroy();
    for (const Entity e : m_all) {
        if (world().alive(e)) world().destroyRecursive(e);
    }
    for (const Shot& shot : m_shots) world().destroyRecursive(shot.entity);
    m_groundBefore = move(m_ground); // until its bodies are gone, after the next step
    m_ground.clear();
    m_all.clear(), m_islands.clear(), m_crystals.clear(), m_rollers.clear(), m_towers.clear(), m_shots.clear(), m_ferries.clear();
}

void SkywardGame::addIsland(u32 index, f32 radius, Vec3 at) {
    constexpr u32 kSides = 30, kRings = 6;
    Pcg32 random(index * 77 + m_level * 1000 + 5);
    f32 wave[4];
    for (f32& w : wave) w = random.nextFloat() * kTwoPi;
    const auto rim = [&](u32 side, f32 rough) {
        const f32 a = kTwoPi * static_cast<f32>(side % kSides) / static_cast<f32>(kSides);
        return 1.0f + rough * (0.5f * sin(a * 2.0f + wave[0]) + 0.35f * sin(a * 3.0f + wave[1]) + 0.3f * sin(a * 5.0f + wave[2]) + 0.25f * sin(a * 7.0f + wave[3]));
    };
    // How wide and how deep the rings are, as parts of the radius; the first two are grass
    const f32 wide[kRings] = {1.0f, 1.02f, 0.9f, 0.66f, 0.36f, 0.12f}, deep[kRings] = {0.0f, 0.07f, 0.22f, 0.55f, 0.95f, 1.35f};
    Vec3 points[kRings][kSides];
    for (u32 r = 0; r < kRings; ++r) {
        for (u32 s = 0; s < kSides; ++s) {
            const f32 a = kTwoPi * static_cast<f32>(s) / static_cast<f32>(kSides), w = radius * wide[r] * rim(s, r < 2 ? 0.05f : 0.05f + 0.06f * static_cast<f32>(r)) * (r < 2 ? 1.0f : 0.9f + 0.2f * random.nextFloat());
            points[r][s] = {cos(a) * w, -radius * deep[r] * (r < 2 ? 1.0f : 0.88f + 0.24f * random.nextFloat()), sin(a) * w};
        }
    }
    geometry::Mesh grass, rock;
    for (u32 s = 0; s < kSides; ++s) {
        const u32 t = (s + 1) % kSides;
        triangle(grass, {0, 0, 0}, points[0][t], points[0][s]);
        for (u32 r = 0; r + 1 < kRings; ++r) {
            geometry::Mesh& mesh = r == 0 ? grass : rock;
            triangle(mesh, points[r][s], points[r][t], points[r + 1][t]);
            triangle(mesh, points[r][s], points[r + 1][t], points[r + 1][s]);
        }
        triangle(rock, points[kRings - 1][s], points[kRings - 1][t], {0, -radius * 1.5f, 0});
    }
    geometry::generateFlatNormals(grass);
    geometry::generateFlatNormals(rock);
    const u32 greens[] = {0x6DAA45, 0x7FA64A, 0x5E9A5A};
    const Entity top = keep(decor(at, engine().scene().addMesh(grass), paint(greens[m_level], 0.95f)));
    keep(decor(at, engine().scene().addMesh(rock), paint(0x8A7D70, 0.95f)));
    grass.append(rock, Mat4::identity());
    UniquePtr<physics::TriangleMeshData>& data = m_ground.emplace(makeUnique<physics::TriangleMeshData>());
    data->build(grass.positions, grass.indices);
    world().add(top, Collider{Shape::makeTriangleMesh(*data), {}, {}, false});
}

void SkywardGame::start(u32 level) {
    leave();
    m_level = level;
    m_taken = 0, m_here = 0, m_levelTime = 0.0f, m_open = false, m_crossing = false;
    const f32 suns[][2] = {{0.85f, 0.7f}, {0.5f, 2.2f}, {0.2f, -0.6f}};
    const u32 sunColors[] = {0xFFFAF2, 0xFFF0D8, 0xFFC890};
    setSun(suns[level][0], suns[level][1], level == 2 ? 60000.0f : 100000.0f, sunColors[level]);

    const render::MaterialId crystal = glow(0x46C8FF, 45000.0f), iron = paint(0x4A4F58, 0.35f, 1.0f), stone = paint(0x9AA0A8, 0.85f), wood = paint(0x9C6B3C, 0.8f), red = glow(0xFF4A20, 20000.0f), gold = paint(0xD9A441, 0.3f, 1.0f);
    const Span<const Plan> plans = planOf(level);
    Vec3 at{0, 0, 0};
    f32 heading = 0.0f;
    for (u32 i = 0; i < plans.size(); ++i) {
        const Plan& plan = plans[i];
        const Vec3 before = at;
        if (i > 0) {
            heading += plan.turn * kDegreesToRadians;
            at += ahead(heading) * (m_islands[i - 1].radius + plan.gap + plan.radius) + Vec3{0, plan.rise, 0};
        }
        Island& island = m_islands.push(Island{at, plan.radius, heading, plan.way, 0});
        addIsland(i, plan.radius, at);
        const Vec3 f = ahead(heading), s = aside(heading);
        if (i > 0 && plan.way == Way::Bridge) {
            const Vec3 a = before + f * (m_islands[i - 1].radius - 0.5f), b = at - f * (plan.radius - 0.5f), d = b - a;
            const u32 planks = static_cast<u32>(length(d) / 0.5f);
            const Quat turned = about({0, 1, 0}, heading) * about({1, 0, 0}, atan2(d.y, length(Vec3{d.x, 0, d.z})));
            const Entity floor = keep(world().create(LocalTransform{Transform{(a + b) * 0.5f - Vec3{0, 0.08f, 0}, turned, Vec3{1.0f}}}));
            world().add(floor, Collider{Shape::makeBox({0.85f, 0.07f, length(d) * 0.5f}), {}, {}, false});
            for (u32 k = 0; k < planks; ++k) {
                const f32 t = (static_cast<f32>(k) + 0.5f) / static_cast<f32>(planks);
                keep(decor(lerp(a, b, t) - Vec3{0, 0.05f, 0}, cube({1.7f, 0.08f, 0.42f}), wood, turned * about({0, 1, 0}, 0.05f * sin(static_cast<f32>(k * 5)))));
                if (k % 3 != 0) continue;
                constexpr f32 kPosts[] = {-0.82f, 0.82f};
                for (const f32 side : kPosts) keep(decor(lerp(a, b, t) + s * side + Vec3{0, 0.35f, 0}, cube({0.08f, 0.8f, 0.08f}), wood, turned));
            }
        } else if (i > 0 && plan.way == Way::Ferry) {
            const Vec3 a = before + f * (m_islands[i - 1].radius + 1.35f) - Vec3{0, 0.12f, 0}, b = at - f * (plan.radius + 1.35f) - Vec3{0, 0.12f, 0};
            const Entity raft = keep(block(a, {2.4f, 0.24f, 2.4f}, gold, 1.0f, about({0, 1, 0}, heading)));
            world().getMut<RigidBody>(raft)->type = physics::BodyType::Kinematic;
            m_ferries.push(Ferry{raft, a, b, 9.0f});
            island.ferry = m_ferries.size() - 1;
        }

        u32 crystals = 0, trees = 0, towers = 0, balls = 0;
        for (const char* thing = plan.things; *thing; ++thing) {
            if (*thing == 'c' || *thing == 'h') {
                const f32 angle = 1.0f - 2.0f * static_cast<f32>(crystals % 2) + 0.7f * static_cast<f32>(crystals / 2);
                const Vec3 place = *thing == 'h' ? at + Vec3{0, 2.5f, 0} : at + (f * cos(angle) + s * sin(angle)) * (plan.radius * (i == 0 ? 0.75f : plan.radius < 3.1f ? 0.2f : 0.58f)) + Vec3{0, 0.85f, 0};
                if (*thing == 'c') ++crystals;
                m_crystals.push(Crystal{keep(decor(place, m_crystalMesh, crystal)), place, i});
                if (*thing == 'h') keep(block(at + Vec3{0, 0.3f, 0}, {1.3f, 0.6f, 1.3f}, stone));
            } else if (*thing == 'r' || *thing == 'R') {
                m_rollers.push(Roller{keep(decor(at, m_ballMesh, iron)), i, *thing == 'R', static_cast<f32>(balls++) * 2.0f, at});
            } else if (*thing == 's') {
                const Vec3 foot = at + s * (plan.radius * (towers++ % 2 ? -0.72f : 0.72f));
                keep(WorldDemo::thing(foot + Vec3{0, 1.0f, 0}, Shape::makeBox({0.38f, 1.0f, 0.38f}), cylinder(0.42f, 2.0f), stone, 0.0f));
                keep(decor(foot + Vec3{0, 2.05f, 0}, cylinder(0.56f, 0.18f), stone));
                m_towers.push(Tower{keep(decor(foot + Vec3{0, 2.5f, 0}, sphere(0.3f), red)), foot + Vec3{0, 2.5f, 0}, 1.0f + 0.7f * static_cast<f32>(towers)});
            } else if (*thing == 't') {
                const f32 angle = 2.4f + 1.45f * static_cast<f32>(trees++);
                const Vec3 place = at + (f * cos(angle) + s * sin(angle)) * (plan.radius * 0.78f);
                const bool pine = (i + trees) % 2 == 0;
                MeshRenderer look(pine ? m_pine : m_oak, paint(0x5B4330, 0.9f));
                look.materials.push(pine ? paint(0x2F5130, 0.9f) : paint(0x557A33, 0.9f));
                const Entity tree = keep(world().create(LocalTransform{Transform{place - Vec3{0, 0.1f, 0}, about({0, 1, 0}, angle), Vec3{0.62f}}}, move(look)));
                world().add(tree, Collider{Shape::makeBox({0.3f, 3.0f, 0.3f}), {}, {}, false});
            } else if (*thing == 'P') {
                m_portalAt = at + f * (plan.radius * 0.4f) + Vec3{0, 1.45f, 0};
                m_portal = keep(decor(m_portalAt, m_portalMesh, stone, about({0, 1, 0}, heading) * about({1, 0, 0}, kPi * 0.5f)));
                keep(block(m_portalAt - Vec3{0, 1.38f, 0}, {2.2f, 0.16f, 1.2f}, stone, 0.0f, about({0, 1, 0}, heading)));
            }
        }
    }
    m_person.create(engine(), m_kit, {0, 0.05f, 0}, 0.0f);
    m_person.agility = 34.0f;
    m_follow.angles.pitch = -0.3f;
    arrive(0);
}

void SkywardGame::arrive(u32 island) {
    const Island& to = m_islands[island];
    // Not onto what is in the middle
    const Vec3 feet = to.at - ahead(to.heading) * (to.radius * 0.55f) + Vec3{0, 0.03f, 0};
    m_person.teleport(feet, to.heading);
    m_follow.angles.yaw = to.heading;
    m_follow.jump(feet);
    m_safe = 1.6f;
    m_crossing = false;
    for (const Shot& shot : m_shots) world().destroy(shot.entity);
    m_shots.clear();
}

void SkywardGame::setState(State state) {
    m_state = state;
    if (state == State::Playing || state == State::Dying || state == State::Cleared) captureMouse(true);
    else showMouse();
}

void SkywardGame::hurt() {
    if (m_state != State::Playing || m_safe > 0.0f) return;
    const Vec3 feet = m_person.feet();
    engine().effects().play(m_burst, feet + Vec3{0, 0.9f, 0});
    play(m_hurtSound);
    ++m_hurts;
    if (unattended()) NT_LOG_INFO("Skyward", "Hurt between island %u and the next, at %.1f %.1f %.1f", m_here, static_cast<f64>(feet.x), static_cast<f64>(feet.y), static_cast<f64>(feet.z));
    else --m_lives;
    m_wait = 0.9f;
    setState(State::Dying);
}

Vec3 SkywardGame::ferryAt(const Ferry& ferry, f32 time) const {
    // Rests at both ends
    const f32 t = 0.5f - 0.5f * cos(time * kTwoPi / ferry.seconds);
    return lerp(ferry.from, ferry.to, smoothstep(0.12f, 0.88f, t));
}

bool SkywardGame::overIsland(Vec3 at, u32& island) const {
    for (u32 i = 0; i < m_islands.size(); ++i) {
        const Vec3 d = at - m_islands[i].at;
        if (d.x * d.x + d.z * d.z < m_islands[i].radius * m_islands[i].radius && d.y > -0.5f && d.y < 1.2f) {
            island = i;
            return true;
        }
    }
    return false;
}

// For demonstrations and tests: takes the crystals of an island, then goes on to the next.
Vec3 SkywardGame::bot(bool& jump) {
    const Vec3 feet = m_person.feet();
    const bool grounded = m_person.grounded();
    const auto towards = [&](Vec3 to, f32 near) {
        Vec3 d = to - feet;
        d.y = 0.0f;
        const f32 distance = length(d);
        return distance < near ? Vec3{} : d * (min(distance * 3.0f, kRun) / distance);
    };
    for (const Roller& roller : m_rollers) {
        const Vec3 d = roller.at - feet;
        if (abs(d.y) < 1.5f && length(Vec3{d.x, 0, d.z}) < 2.1f) jump = grounded;
    }
    for (const Shot& shot : m_shots) {
        if (length(shot.at - feet - Vec3{0, 0.9f, 0}) < 2.0f) jump = grounded;
    }
    if (!m_crossing) {
        const Crystal* next = nullptr;
        for (const Crystal& crystal : m_crystals) {
            if (!crystal.taken && crystal.island == m_here && (!next || length(crystal.at - feet) < length(next->at - feet))) next = &crystal;
        }
        if (next) {
            if (next->at.y - feet.y > 1.6f && length(Vec3{next->at.x - feet.x, 0, next->at.z - feet.z}) < 1.6f) jump = grounded;
            return towards(next->at, 0.1f);
        }
        if (m_here + 1 >= m_islands.size()) return towards(m_portalAt, 0.1f);
        m_crossing = true;
    }
    const Island &from = m_islands[m_here], &to = m_islands[min(m_here + 1, m_islands.size() - 1)];
    const Vec3 f = ahead(to.heading), edge = from.at + f * (from.radius - 0.7f), entry = to.at - f * max(to.radius - 1.2f, 0.4f);
    const f32 along = dot(feet - from.at, f), off = dot(feet - from.at, aside(to.heading));
    if (along < from.radius - 1.0f && abs(off) > 0.35f) return towards(edge - f * 1.1f, 0.2f); // first in line with the way across
    if (to.way == Way::Bridge) return towards(along < from.radius - 1.0f ? edge : entry, 0.1f);
    if (to.way == Way::Jump) {
        if (grounded && along > from.radius - 0.75f && along < from.radius + 1.0f) jump = m_leaping = true;
        else if (grounded) m_leaping = false;
        return towards(grounded || m_leaping ? entry : edge - f * 0.4f, 0.1f);
    }
    const Ferry& ferry = m_ferries[to.ferry];
    const Vec3 raft = world().get<LocalTransform>(ferry.entity)->value.translation;
    const bool aboard = length(Vec3{raft.x - feet.x, 0, raft.z - feet.z}) < 1.6f && along > from.radius;
    if (aboard && length(raft - ferry.to) < 0.6f) return towards(entry, 0.1f);
    if (aboard || length(raft - ferry.from) < 0.4f) return towards(raft, 0.15f);
    if (along > from.radius + 2.0f) return towards(entry, 0.1f);
    return towards(edge - f * 0.6f, 0.2f);
}

void SkywardGame::step(f32 dt) {
    m_levelTime += dt;
    for (const Ferry& ferry : m_ferries) world().getMut<LocalTransform>(ferry.entity)->value.translation = ferryAt(ferry, m_levelTime);
    if (!m_person.exists() || !m_person.controller()) return;
    if (m_state != State::Playing) return m_person.walk({}, dt);

    const Vec2 stick = m_move->vector();
    Vec3 wanted = (m_follow.ahead() * stick.y + m_follow.right() * stick.x) * kRun;
    bool jump = m_wanted < 0.13f;
    if (unattended()) {
        wanted = bot(jump);
        const Vec3 v = m_person.controller()->velocity();
        m_stuck = length(wanted) > 1.0f && length(Vec3{v.x, 0, v.z}) < 0.6f ? m_stuck + dt : 0.0f;
        if (m_stuck > 0.3f) jump = true, m_stuck = 0.0f; // something is in the way
    }
    m_wanted += dt;
    if (length(wanted) > 0.1f) m_person.turn(atan2(-wanted.x, -wanted.z), 13.0f, dt);
    if (jump && m_person.grounded()) {
        m_person.jump(kJump);
        play(m_jumpSound, 0.35f);
        m_wanted = 1.0f;
    }
    m_person.walk(wanted, dt);

    const Vec3 feet = m_person.feet(), chest = feet + Vec3{0, 0.95f, 0};
    u32 island = 0;
    if (m_person.grounded() && overIsland(feet, island)) {
        if (island != m_here) m_crossing = false;
        m_here = island;
    }
    if (feet.y < min(m_islands[m_here].at.y, m_islands[min(m_here + 1, m_islands.size() - 1)].at.y) - 7.0f) m_safe = 0.0f, hurt();
    const auto touches = [&](Vec3 at, f32 radius) { return length(at - Vec3{feet.x, clamp(at.y, feet.y + 0.25f, feet.y + 1.6f), feet.z}) < radius + 0.24f; };

    for (Roller& roller : m_rollers) {
        const Island& on = m_islands[roller.island];
        const f32 reach = on.radius * (roller.around ? 0.62f : 0.8f), t = m_levelTime + roller.phase;
        Vec3 place;
        if (roller.around) place = ahead(t * 2.6f / reach) * reach;
        else place = aside(on.heading) * (reach * sin(t * 3.2f / reach)) + ahead(on.heading) * (on.radius * 0.1f);
        place += on.at + Vec3{0, kBall, 0};
        const Vec3 moved = place - roller.at;
        roller.at = place;
        Transform& shown = world().getMut<LocalTransform>(roller.entity)->value;
        shown.translation = place;
        if (const f32 way = length(moved); way > 1e-4f && way < 1.0f) shown.rotation = normalize(about(normalize(cross(Vec3{0, 1, 0}, moved)), way / kBall) * shown.rotation);
        if (touches(place, kBall)) return hurt();
    }
    for (Tower& tower : m_towers) {
        tower.wait -= dt;
        const Vec3 to = chest - tower.at;
        if (tower.wait > 0.0f || length(to) > 13.0f) continue;
        tower.wait = m_level == 2 ? 1.9f : 2.5f;
        const Entity ball = decor(tower.at, sphere(0.16f), glow(0xFF7A30, 30000.0f));
        LightSource light;
        light.light.color = {1, 0.4f, 0.15f, 1}, light.light.intensity = 9000.0f, light.light.range = 5.0f;
        world().add(ball, light);
        m_shots.push(Shot{ball, tower.at, normalize(to) * 6.5f, 3.2f});
        engine().audio().play(m_shotSound, {.volume = 0.8f, .spatial = true, .position = tower.at, .minDistance = 3.0f});
    }
    bool hit = false;
    m_shots.removeIf([&](Shot& shot) {
        shot.at += shot.velocity * dt;
        shot.left -= dt;
        world().getMut<LocalTransform>(shot.entity)->value.translation = shot.at;
        const bool here = touches(shot.at, 0.16f);
        hit = hit || here;
        if (shot.left > 0.0f && !here) return false;
        world().destroy(shot.entity);
        return true;
    });
    if (hit) hurt();
}

void SkywardGame::frame(f32 dt) {
    if (m_jump->pressed()) m_wanted = 0.0f;
    if (m_pause->pressed() && (m_state == State::Playing || m_state == State::Paused)) setState(m_state == State::Playing ? State::Paused : State::Playing);
    engine().setPaused(m_state == State::Paused);
    if (unattended() && m_state == State::Title && frames() > 40) setState(State::Playing);
    if (m_state == State::Paused) return;
    m_safe = max(m_safe - dt, 0.0f);
    m_follow.rotate(lookInput(dt));

    const Vec3 chest = m_person.feet() + Vec3{0, 0.95f, 0};
    for (Crystal& crystal : m_crystals) {
        if (crystal.taken) continue;
        Transform& shown = world().getMut<LocalTransform>(crystal.entity)->value;
        shown.translation = crystal.at + Vec3{0, 0.1f * sin(seconds() * 2.2f + crystal.at.x), 0};
        shown.rotation = about({0, 1, 0}, seconds() * 1.6f + crystal.at.z);
        if (m_state != State::Playing || length((crystal.at - chest) * Vec3{1, 0.75f, 1}) > 0.95f) continue;
        crystal.taken = true;
        ++m_taken;
        world().getMut<MeshRenderer>(crystal.entity)->visible = false;
        engine().effects().play(m_sparkle, crystal.at);
        play(m_crystalSound, 0.5f, 1.0f + 0.06f * static_cast<f32>(m_taken % 8));
    }
    if (!m_open && m_taken == m_crystals.size()) {
        m_open = true;
        play(m_openSound, 0.9f);
        world().getMut<MeshRenderer>(m_portal)->materials[0] = glow(0x8A6CFF, 16000.0f);
        LightSource light;
        light.light.color = {0.6f, 0.5f, 1, 1}, light.light.intensity = 40000.0f, light.light.range = 10.0f;
        m_portalLight = keep(world().create(LocalTransform{Transform::fromTranslation(m_portalAt)}, light, EffectPlayer{&m_swirl}));
    }

    if (m_state == State::Playing) {
        m_time += dt;
        if (m_open && length(m_portalAt - chest) < 1.1f) {
            play(m_winSound, 0.9f);
            const bool won = m_level + 1 == kLevels;
            NT_LOG_INFO("Skyward", "Level %u is done after %s, hurt %u times", m_level + 1, timeText(m_time).cStr(), m_hurts);
            if (won && !unattended() && (m_best <= 0.0f || m_time < m_best)) m_best = m_time, saveText("Skyward.best", String::format("%.2f", static_cast<f64>(m_time)));
            m_wait = 1.4f;
            setState(won ? State::Won : State::Cleared);
        }
    } else if (m_state == State::Dying) {
        m_wait -= dt;
        if (m_wait <= 0.0f) {
            arrive(m_here);
            setState(m_lives > 0 ? State::Playing : State::Over);
        }
    } else if (m_state == State::Cleared) {
        m_wait -= dt;
        if (m_wait <= 0.0f) start(m_level + 1), setState(State::Playing);
    }
}

void SkywardGame::follow(f32 dt) {
    if (!m_person.exists()) return;
    if (m_state == State::Title) { // around the first island
        const f32 a = seconds() * 0.12f + 0.4f;
        const Vec3 eye{sin(a) * 15.0f, 5.5f, cos(a) * 15.0f};
        look = {eye, about({0, 1, 0}, a) * about({1, 0, 0}, -0.22f), Vec3{1.0f}};
        return;
    }
    const Vec3 feet = m_person.shownFeet();
    world().getMut<SkinnedMeshRenderer>(m_person.body)->visible = m_state != State::Dying && (m_safe <= 0.0f || modulo(m_safe * 8.0f, 1.0f) < 0.65f);
    const physics::BodyId own = m_person.controller() ? m_person.controller()->body() : physics::BodyId{};
    if (unattended()) m_follow.angles.yaw += wrapAngle(m_person.yaw - m_follow.angles.yaw) * (1.0f - exp(-1.5f * dt));
    if (m_state != State::Dying) {
        m_follow.update(dt, feet, [&](Vec3 from, Vec3 to, f32 radius) {
            physics::ShapeHit hit;
            physics::QueryFilter filter;
            filter.dynamics = false;
            filter.ignore = own;
            return physics().shapeCast(Shape::makeSphere(radius), physics::Pose{from, {}}, to - from, hit, filter) ? hit.fraction : 1.0f;
        });
    }
    look = m_follow.pose().transform();
}

void SkywardGame::overlay(ui::Context& ui) {
    const Vec2 screen = screenSize();
    const f32 unit = screen.y / 1080.0f;
    if (m_state != State::Title) {
        hearts(ui, m_lives, 3);
        write(ui, Vec2{36.0f, 100.0f} * unit, 34.0f, m_open ? String("The portal is open") : String::format("%u of %u crystals", m_taken, m_crystals.size()), ui::Color::hex(0x7FDBFF), ui::TextAlign::Left);
        write(ui, {screen.x - 36.0f * unit, 46.0f * unit}, 36.0f, timeText(m_time), kWhite, ui::TextAlign::Right);
        write(ui, {screen.x * 0.5f, 44.0f * unit}, 28.0f, kNames[m_level], kWhite);
        if (m_open && m_state == State::Playing) writeAt(ui, m_portalAt + Vec3{0, 1.9f, 0}, 30.0f, String::format("%.0f m", static_cast<f64>(length(m_portalAt - m_person.feet()))), ui::Color::hex(0xCDBBFF));
    }
    u32 chosen = 0;
    const auto again = [&] {
        m_lives = 3, m_hurts = 0, m_time = 0.0f;
        start(0);
        setState(State::Playing);
        m_wanted = 1.0f;
    };
    const String best = m_best > 0.0f ? String::format("Best time: %s.", timeText(m_best).cStr()) : String();
    if (m_state == State::Title) {
        const String text = String::format("Collect all crystals to open the portal at the end of the islands. Stay away from spiked balls and glowing shots. Mouse: look. WASD: run. Space: jump. P: pause. Tab: free the mouse. %s", best.cStr());
        const char* const choices[] = {"Play", "Back to the Sandbox"};
        if (menu(ui, "Skyward", text, choices, chosen, m_jump->pressed())) chosen ? leaveDemo() : again();
    } else if (m_state == State::Paused) {
        const char* const choices[] = {"Go on", "From the beginning", "Back to the Sandbox"};
        if (menu(ui, "Pause", kNames[m_level], choices, chosen, m_jump->pressed())) {
            if (chosen == 0) setState(State::Playing), m_wanted = 1.0f;
            else if (chosen == 1) again();
            else leaveDemo();
        }
    } else if (m_state == State::Cleared) {
        write(ui, screen * Vec2{0.5f, 0.3f}, 84.0f, "Onward!", ui::Color::hex(0xFFD23F));
    } else if (m_state == State::Over || m_state == State::Won) {
        const bool won = m_state == State::Won;
        const String text = won ? String::format("Through all of the portals in %s. %s", timeText(m_time).cStr(), best.cStr()) : String::format("%s were too much this time.", kNames[m_level]);
        const char* const choices[] = {"Play again", "Back to the Sandbox"};
        if (menu(ui, won ? "You made it!" : "Lost in the mist", text, choices, chosen, m_jump->pressed())) chosen ? leaveDemo() : again();
    }
}

} // namespace sandbox
