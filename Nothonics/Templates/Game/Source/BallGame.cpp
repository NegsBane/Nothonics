#include "BallGame.h"

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/GameModule.h>

using namespace nt;
using namespace nt::runtime;
using input::Control;
using platform::Key;

namespace {

constexpr f32 kBallRadius = 0.4f;
constexpr f32 kPush = 14.0f; // m/s²
const Vec3 kCameraOffset{0.0f, 9.0f, 7.0f};

LocalTransform at(Vec3 position) { return LocalTransform{Transform::fromTranslation(position)}; }

} // namespace

bool BallGame::onStart(Engine& engine) {
    m_engine = &engine;

    input::InputContext& controls = engine.input().addContext("game");
    m_move = &controls.addAction("move", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindComposite2D(Control::key(Key::Up), Control::key(Key::Down), Control::key(Key::Left), Control::key(Key::Right));
    m_move->bindStick(Control::gamepadAxis(platform::GamepadAxis::LeftX), Control::gamepadAxis(platform::GamepadAxis::LeftY));
    m_restart = &controls.addAction("restart", input::ActionType::Button);
    m_restart->bind(Control::key(Key::R));
    m_restart->bind(Control::gamepadButton(platform::GamepadButton::Start));

    m_levelFile = engine.assets().load<asset::Blob>("Levels/First.txt");
    m_groundTexture = engine.assets().load<ColorTexture>("Textures/Ground.png");
    m_coinSound = engine.assets().load<audio::Sound>("Sounds/Coin.wav");

    render::Scene& scene = engine.scene();
    const auto look = [&](LinearColor color, f32 metallic, f32 roughness) {
        render::MaterialDesc desc;
        desc.baseColor = color;
        desc.metallic = metallic;
        desc.roughness = roughness;
        return scene.addMaterial(desc);
    };
    m_ballLook = look({0.85f, 0.12f, 0.08f, 1}, 0.0f, 0.25f);
    m_wallLook = look({0.16f, 0.3f, 0.5f, 1}, 0.0f, 0.6f);
    m_coinLook = look({1.0f, 0.76f, 0.3f, 1}, 1.0f, 0.25f);
    m_groundLook = look({1, 1, 1, 1}, 0.0f, 0.8f);
    m_ballMesh = scene.addMesh(geometry::makeUvSphere(kBallRadius, 48, 24).toMesh());
    m_wallMesh = scene.addMesh(geometry::makeCube(Vec3{1.0f}).toMesh(0.6f));
    m_coinMesh = scene.addMesh(geometry::makeCylinder(0.3f, 0.08f, 32).toMesh(0.6f));
    m_groundMesh = scene.addMesh(geometry::makePlane({1, 1}, 1, 1).toMesh());

    Transform sun;
    sun.rotation = Quat::fromAxisAngle({0, 1, 0}, 0.6f) * Quat::fromAxisAngle({1, 0, 0}, -0.9f);
    engine.world().create(LocalTransform{sun}, SunLight{});
    m_camera = engine.world().create(at(kCameraOffset), CameraView{});

    engine.fixedSystems.add(ecs::SystemDesc("push", [](ecs::SystemContext& c) { static_cast<BallGame*>(c.user)->push(); }, this).setExclusive().onMainThread());
    engine.frameSystems.add(ecs::SystemDesc("collect", [](ecs::SystemContext& c) { static_cast<BallGame*>(c.user)->collect(); }, this).setExclusive().onMainThread());
    engine.lateSystems.add(ecs::SystemDesc("follow", [](ecs::SystemContext& c) { static_cast<BallGame*>(c.user)->follow(); }, this).setExclusive().onMainThread());
    return true;
}

Entity BallGame::add(Vec3 position, render::MeshId mesh, render::MaterialId material) {
    const Entity entity = m_engine->world().create(at(position), MeshRenderer(mesh, material));
    m_level.push(entity);
    return entity;
}

void BallGame::onUpdate(Engine& engine, f64) {
    // Files arrive a little after the start, and again whenever they change.
    if (const asset::Blob* level = m_levelFile.get(); level && (m_levelVersion != m_levelFile.version() || m_restart->pressed())) {
        m_levelVersion = m_levelFile.version();
        buildLevel(level->text());
    }
    if (const ColorTexture* texture = m_groundTexture.get()) {
        render::MaterialDesc desc = engine.scene().material(m_groundLook);
        if (desc.baseColorTexture != texture->id) {
            desc.baseColorTexture = texture->id;
            engine.scene().setMaterial(m_groundLook, desc);
        }
    }
}

void BallGame::buildLevel(StringView text) {
    ecs::World& world = m_engine->world();
    for (const Entity entity : m_level) world.destroy(entity);
    m_level.clear();
    m_coins.clear();
    m_ball = {};

    Vec3 place{0.5f, 0.0f, 0.5f};
    Vec2 size;
    for (const char c : text) {
        if (c == '\n') {
            place = {0.5f, 0.0f, place.z + 1.0f};
            continue;
        }
        if (c == '#') {
            const Entity wall = add(place + Vec3{0, 0.5f, 0}, m_wallMesh, m_wallLook);
            world.add(wall, Collider{physics::Shape::makeBox(Vec3{0.5f}), {}, {}, false});
        } else if (c == 'o') {
            m_coins.push(add(place + Vec3{0, 0.5f, 0}, m_coinMesh, m_coinLook));
        } else if (c == '@') {
            m_start = place + Vec3{0, kBallRadius, 0};
            m_ball = add(m_start, m_ballMesh, m_ballLook);
            world.add(m_ball, Collider{physics::Shape::makeSphere(kBallRadius), {}, {}, false});
            RigidBody body;
            body.linearDamping = 0.6f;
            body.angularDamping = 0.6f;
            world.add(m_ball, move(body));
        }
        size = {max(size.x, place.x + 0.5f), max(size.y, place.z + 0.5f)};
        place.x += 1.0f;
    }
    m_total = m_coins.size();

    const Entity ground = add({size.x * 0.5f, 0, size.y * 0.5f}, m_groundMesh, m_groundLook);
    world.getMut<LocalTransform>(ground)->value.scale = {size.x, 1, size.y};
    const Entity floor = world.create(at({size.x * 0.5f, -0.5f, size.y * 0.5f}), Collider{physics::Shape::makeBox({size.x * 0.5f, 0.5f, size.y * 0.5f}), {}, {}, false});
    m_level.push(floor);
}

void BallGame::push() {
    const physics::BodyId ball = m_engine->bodyOf(m_ball);
    if (!ball.valid()) return;
    const Vec2 wanted = m_move->vector();
    const f32 step = static_cast<f32>(m_engine->time().fixedStep);
    m_engine->physics().applyImpulse(ball, Vec3{wanted.x, 0, -wanted.y} * (kPush * step)); // the ball weighs 1 kg
}

void BallGame::collect() {
    ecs::World& world = m_engine->world();
    if (!world.alive(m_ball)) return;
    const Vec3 ball = world.get<LocalTransform>(m_ball)->value.translation;
    const f32 turn = static_cast<f32>(m_engine->time().elapsed) * 2.0f;
    for (u32 i = 0; i < m_coins.size();) {
        Transform& coin = world.getMut<LocalTransform>(m_coins[i])->value;
        coin.rotation = Quat::fromAxisAngle({0, 1, 0}, turn) * Quat::fromAxisAngle({1, 0, 0}, kPi * 0.5f);
        if (length(coin.translation - ball) > kBallRadius + 0.3f) {
            ++i;
            continue;
        }
        if (const audio::Sound* sound = m_coinSound.get()) m_engine->audio().play(*sound, {.volume = 0.6f});
        world.getMut<MeshRenderer>(m_coins[i])->visible = false;
        m_coins.removeAtSwap(i);
    }
}

void BallGame::follow() {
    ecs::World& world = m_engine->world();
    Vec3 target{8, 0, 6};
    if (const WorldTransform* ball = world.alive(m_ball) ? world.get<WorldTransform>(m_ball) : nullptr) target = ball->matrix.translation();
    Transform& camera = world.getMut<LocalTransform>(m_camera)->value;
    camera.translation = target + kCameraOffset;
    camera.rotation = Quat::fromAxisAngle({1, 0, 0}, -atan2(kCameraOffset.y, kCameraOffset.z));
}

void BallGame::onUi(Engine&, ui::Context& ui) {
    ui::WindowDesc window;
    window.position = {16, 16};
    window.anchored = true;
    window.titleBar = false;
    window.input = false;
    if (ui.beginWindow("Score", window)) {
        if (m_total > 0 && m_coins.empty()) ui.label("All coins collected! R: again");
        else ui.label(String::format("Coins: %u of %u", m_total - m_coins.size(), m_total));
    }
    ui.endWindow();
}

NT_GAME(BallGame)
