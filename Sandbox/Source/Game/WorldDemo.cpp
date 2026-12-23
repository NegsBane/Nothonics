#include <Game/Textures.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Crosshair.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using input::Control;
using input::MouseControl;
using input::Processor;
using input::TouchControl;
using physics::Shape;
using platform::GamepadAxis;

bool WorldDemo::onStart(DemoContext& context) {
    m_window = context.window;
    m_engine = makeUnique<Engine>();
    EngineDesc desc;
    desc.ui = false; // the Sandbox has one
    desc.renderer.outputColorSpace = rhi::swapchainColorSpace(context.device);
    describe(desc);
    if (Result<void> started = m_engine->initialize(context.device, desc); !started) {
        NT_LOG_ERROR(m_title, "%s", started.error().message);
        return false;
    }
    const rhi::DeviceInfo& device = rhi::deviceInfo(context.device);
    m_engine->renderer().settings = render::qualitySettings(device.tier == rhi::Tier::Desktop ? render::QualityPreset::High : render::QualityPreset::Medium, device);

    m_engine->renderer().settings.exposureCompensation = 0.5f;

    camera.initialize(m_engine->input());
    m_controls = &m_engine->input().addContext("demo", 1);
    m_turn = &m_controls->addAction("turn", input::ActionType::Vector2);
    m_turn->bindStick(Control::gamepadAxis(GamepadAxis::RightX), Control::gamepadAxis(GamepadAxis::RightY)).process(Processor::radialDeadZone(0.2f));

    m_take = &m_controls->addAction("take", input::ActionType::Button);
    m_take->bind(Control::mouse(MouseControl::Left));

    if (flat()) {
        free = false;
        m_eye = world().create(LocalTransform{}, Camera2DView{});
    } else {
        m_sun = world().create(LocalTransform{}, SunLight{});
        setSun(0.9f, 0.6f);
        m_eye = world().create(LocalTransform{}, CameraView{});
    }
    m_engine->fixedSystems.add(
        ecs::SystemDesc("demo step", [](ecs::SystemContext& c) {
                                                WorldDemo& demo = *static_cast<WorldDemo*>(c.user);
                                                demo.step(static_cast<f32>(c.deltaSeconds));
                                                demo.pull();
                                            }, this).setExclusive().onMainThread());
    m_engine->lateSystems.add(ecs::SystemDesc(
                                  "demo camera",
                                  [](ecs::SystemContext& c) {
                                      WorldDemo& demo = *static_cast<WorldDemo*>(c.user);
                                      demo.follow(static_cast<f32>(c.deltaSeconds));
                                      if (demo.flat()) {
                                          demo.world().getMut<LocalTransform>(demo.m_eye)->value.translation = {demo.center.x, demo.center.y, 0};
                                          demo.world().getMut<Camera2DView>(demo.m_eye)->viewHeight = demo.viewHeight;
                                      } else {
                                          demo.world().getMut<LocalTransform>(demo.m_eye)->value = demo.free ? demo.camera.transform() : demo.look;
                                      }
                                  },
                                  this)
                                  .setExclusive()
                                  .onMainThread());
    if (build()) return true;
    clear();
    m_engine.reset();
    return false;
}

void WorldDemo::onStop(DemoContext&) {
    m_wantsCapture = false;
    captureMouse(false);
    m_held = {};
    m_shots.clear();
    m_meshes.clear();
    m_paints.clear();
    clear();
    m_engine.reset();
}

void WorldDemo::onEvent(DemoContext&, const platform::Event& event) {
    const bool frees = event.type == platform::EventType::KeyDown && (event.key.key == platform::Key::Tab || event.key.key == platform::Key::LeftAlt) && !event.key.repeat;
    if (frees && m_wantsCapture) captureMouse(!m_captured);
    else if (event.type == platform::EventType::MouseButtonDown && m_wantsCapture && !m_captured) return captureMouse(true); // browsers want a click
    if (event.type == platform::EventType::CursorLockLost || event.type == platform::EventType::FocusLost) m_captured = false;
    m_engine->handleEvent(event);
}

void WorldDemo::captureMouse(bool capture) {
    m_wantsCapture = m_wantsCapture || capture;
    if (m_unattended || capture == m_captured) return;
    m_captured = capture;
    platform::setCursorMode(m_window, capture ? platform::CursorMode::Locked : platform::CursorMode::Normal);
}

Vec2 WorldDemo::lookInput(f32 dt) const {
    const input::InputSystem& input = m_engine->input();
    Vec2 turn = m_turn->vector() * (2.8f * dt);
    if (m_captured || input.down(Control::mouse(MouseControl::Right))) {
        turn += Vec2{input.value(Control::mouse(MouseControl::DeltaX)), -input.value(Control::mouse(MouseControl::DeltaY))} * 0.0024f;
    }
    turn += Vec2{input.value(Control::touch(TouchControl::PanX)), -input.value(Control::touch(TouchControl::PanY))} * 0.004f;
    return {-turn.x, turn.y};
}

bool WorldDemo::rayFromMouse(Ray& ray) { return m_engine->rayThrough(m_engine->input().state().mousePosition, ray); }

Vec2 WorldDemo::mouse2D() const {
    const Vec2 size = screenSize(), at = m_engine->input().state().mousePosition - size * 0.5f;
    return center + Vec2{at.x, -at.y} * (viewHeight / size.y);
}

Vec2 WorldDemo::screenSize() const {
    const platform::Extent2D size = platform::windowFramebufferSize(m_window);
    return {max(static_cast<f32>(size.width), 1.0f), max(static_cast<f32>(size.height), 1.0f)};
}

void WorldDemo::write(ui::Context& ui, Vec2 at, f32 size, StringView text, ui::Color color, ui::TextAlign align) {
    ui::TextStyle style;
    style.family = ui.fontFamily();
    style.size = max(size * screenSize().y / 1080.0f, 9.0f);
    ui::TextLayout layout;
    layout.build(style, text);
    const Vec2 extent = layout.size();
    const f32 edge = max(style.size * 0.05f, 1.0f);
    at.x -= align == ui::TextAlign::Center ? extent.x * 0.5f : align == ui::TextAlign::Right ? extent.x : 0.0f;
    at.y -= extent.y * 0.5f;
    ui.background().text(at + Vec2{edge}, layout, ui::Color::hex(0x000000).faded(0.6f * static_cast<f32>(color.a) / 255.0f));
    ui.background().text(at, layout, color);
}

bool WorldDemo::onScreen(Vec3 at, Vec2& pixel) {
    const Vec2 screen = screenSize();
    if (flat()) {
        pixel = screen * 0.5f + Vec2{at.x - center.x, center.y - at.y} * (screen.y / viewHeight);
        return true;
    }
    render::Camera seen = lens();
    const Transform eye = free ? camera.transform() : look;
    seen.position = eye.translation, seen.rotation = eye.rotation;
    const Vec4 clip = seen.projectionMatrix(screen.x / screen.y) * seen.view() * Vec4{at, 1.0f};
    if (clip.w <= 0.1f) return false;
    pixel = {(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (0.5f - clip.y / clip.w * 0.5f) * screen.y};
    return true;
}

void WorldDemo::reticle(ui::Context& ui) { ui::Crosshair{}.draw(ui.background(), screenSize() * 0.5f, max(screenSize().y / 900.0f, 1.0f)); }

void WorldDemo::writeAt(ui::Context& ui, Vec3 at, f32 size, StringView text, ui::Color color) {
    Vec2 pixel;
    if (onScreen(at, pixel)) write(ui, pixel, size, text, color);
}

bool WorldDemo::menu(ui::Context& ui, StringView title, StringView text, Span<const char* const> choices, u32& chosen, bool confirm) {
    bool taken = false;
    write(ui, {screenSize().x * 0.5f, screenSize().y * 0.24f}, 96.0f, title, ui::Color::hex(0xFFD23F));
    if (ui.beginWindow("menu", {.position = {0, 40}, .size = {380, 0}, .anchored = true, .anchor = {0.5f, 0.5f}, .titleBar = false, .movable = false, .resizable = false})) {
        ui.paragraph(text);
        ui.space(6);
        for (u32 i = 0; i < choices.size(); ++i) {
            if (i == 0 ? ui.primaryButton(choices[i]) : ui.button(choices[i])) chosen = i, taken = true;
        }
    }
    ui.endWindow();
    if (confirm) chosen = 0, taken = true;
    return taken;
}

void WorldDemo::hearts(ui::Context& ui, u32 left, u32 all) {
    const f32 unit = screenSize().y / 1080.0f;
    for (u32 i = 0; i < all; ++i) {
        const Vec2 at = Vec2{50.0f + 48.0f * static_cast<f32>(i), 46.0f} * unit;
        const ui::Color color = i < left ? ui::Color::hex(0xE4483A) : ui::Color::hex(0x55333A);
        constexpr f32 kSides[] = {-7.5f, 7.5f};
        for (const f32 side : kSides) ui.background().circle(at + Vec2{side, -4.0f} * unit, 9.5f * unit, color);
        for (u32 k = 0; k < 9; ++k) ui.background().circle(at + Vec2{0, 1.0f + 1.6f * static_cast<f32>(k)} * unit, (13.0f - 1.4f * static_cast<f32>(k)) * unit, color);
    }
}

String WorldDemo::timeText(f32 seconds) { return String::format("%u:%04.1f", static_cast<u32>(seconds) / 60, static_cast<f64>(modulo(seconds, 60.0f))); }

void WorldDemo::showMouse() {
    captureMouse(false);
    m_wantsCapture = false;
}

void WorldDemo::onUpdate(DemoContext&, f64 deltaSeconds) {
    ++m_frames;
    if (free) camera.update(*m_engine, static_cast<f32>(deltaSeconds));
    if (takes) drag();
    frame(static_cast<f32>(deltaSeconds));
    m_engine->update(deltaSeconds);
}

void WorldDemo::onUi(DemoContext& context, ui::Context& ui) {
    if (framed()) {
        if (ui.beginWindow(m_title, {.position = panel, .size = {330, 0}})) widgets(ui);
        ui.endWindow();
    }
    overlay(ui);
    if (m_leaves) context.requestExit();
}

input::Action* WorldDemo::button(const char* name, platform::Key key, platform::GamepadButton pad) {
    input::Action* const action = &m_controls->addAction(name, input::ActionType::Button);
    action->bind(Control::key(key));
    if (pad != platform::GamepadButton::Count) action->bind(Control::gamepadButton(pad));
    return action;
}

render::Camera& WorldDemo::lens() { return world().getMut<CameraView>(m_eye)->lens; }

void WorldDemo::setSun(f32 elevation, f32 azimuth, f32 lux, u32 srgb) {
    world().getMut<LocalTransform>(m_sun)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, azimuth) * Quat::fromAxisAngle({1, 0, 0}, -elevation);
    render::SunDesc& sun = world().getMut<SunLight>(m_sun)->sun;
    sun.illuminance = lux;
    sun.color = colorFromHex(srgb);
}

// --- Hands --------------------------------------------------------------------------------------------------------------------------

void WorldDemo::drag() {
    Ray ray;
    points = rayFromMouse(ray) && physics().raycast(ray.origin, ray.direction, 100.0f, pointed);
    if (m_take->pressed() && points && physics().body(pointed.body).type == physics::BodyType::Dynamic) {
        m_held = pointed.body;
        m_reach = pointed.distance;
        const physics::Pose pose = physics().pose(m_held);
        m_grip = conjugate(pose.rotation).rotate(pointed.position - pose.position);
    }
    if (!m_take->down() || !physics().alive(m_held)) m_held = {};
    if (!m_held.valid()) return;
    m_goal = ray.origin + ray.direction * m_reach;
    const physics::Pose pose = physics().pose(m_held);
    m_engine->debugDraw().line(pose.position + pose.rotation.rotate(m_grip), m_goal, {1.0f, 0.9f, 0.2f, 1}, 0.0f, false);
}

void WorldDemo::pull() {
    if (!m_held.valid() || !physics().alive(m_held)) return;
    // A spring with a damper, as strong as the thing is heavy
    const physics::Pose pose = physics().pose(m_held);
    const Vec3 arm = pose.rotation.rotate(m_grip), at = pose.position + arm;
    const Vec3 speed = physics().velocity(m_held) + cross(physics().angularVelocity(m_held), arm);
    const f32 mass = physics().body(m_held).mass();
    const Vec3 force = (m_goal - at) * 90.0f - speed * 14.0f - physics().gravity();
    physics().applyForceAt(m_held, force * mass, at);
}

ecs::Entity WorldDemo::fire(f32 radius, f32 mass, f32 speed) {
    if (m_shots.size() >= 30) {
        if (world().alive(m_shots[0])) world().destroyRecursive(m_shots[0]);
        m_shots.removeAt(0);
    }
    const Transform eye = free ? camera.transform() : look;
    const Vec3 ahead = eye.rotation.rotate({0, 0, -1});
    m_shots.push(ball(eye.translation + ahead, radius, paint(0x30343B, 0.3f, 1.0f), mass));
    RigidBody& body = *world().getMut<RigidBody>(m_shots.back());
    body.velocity = ahead * speed;
    body.continuous = true;
    return m_shots.back();
}

void WorldDemo::forgetShots() {
    for (const Entity shot : m_shots) {
        if (world().alive(shot)) world().destroyRecursive(shot);
    }
    m_shots.clear();
}

void WorldDemo::blast(Vec3 at, f32 radius, f32 speed) {
    physics::QueryFilter filter;
    filter.statics = filter.kinematics = false;
    physics().overlap(
        physics::Shape::makeSphere(radius), physics::Pose{at, {}},
        [&](const physics::OverlapHit& hit) {
            const Vec3 away = physics().position(hit.body) - at + Vec3{0, 0.8f, 0};
            const f32 strength = saturate(1.0f - length(away) / (radius + 1.0f)) * speed;
            physics().applyImpulseAt(hit.body, normalize(away) * (strength * physics().body(hit.body).mass()), hit.position);
        },
        filter);
}

// --- Things to build with ---------------------------------------------------------------------------------------------------------

render::MaterialId WorldDemo::paint(u32 srgb, f32 roughness, f32 metallic) {
    for (const PaintKey& p : m_paints) {
        if (p.color == srgb && p.roughness == roughness && p.metallic == metallic && p.nits == 0.0f) return p.id;
    }
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(srgb);
    desc.roughness = roughness;
    desc.metallic = metallic;
    m_paints.push(PaintKey{srgb, roughness, metallic, 0.0f, m_engine->scene().addMaterial(desc)});
    return m_paints.back().id;
}

render::MaterialId WorldDemo::glow(u32 srgb, f32 nits) {
    for (const PaintKey& p : m_paints) {
        if (p.color == srgb && p.nits == nits) return p.id;
    }
    render::MaterialDesc desc;
    desc.baseColor = {0, 0, 0, 1};
    desc.emissive = colorFromHex(srgb);
    desc.emissiveIntensity = nits;
    m_paints.push(PaintKey{srgb, 0.0f, 0.0f, nits, m_engine->scene().addMaterial(desc)});
    return m_paints.back().id;
}

render::MeshId WorldDemo::mesh(u32 kind, Vec3 size) {
    for (const MeshKey& m : m_meshes) {
        if (m.kind == kind && m.size == size) return m.id;
    }
    const geometry::Mesh made = kind == 0   ? geometry::makeCube(size).toMesh(0.6f)
                                : kind == 1 ? geometry::makeUvSphere(size.x, 32, 16).toMesh()
                                : kind == 2 ? geometry::makeCapsule(size.x, (size.y + size.x) * 2.0f, 24, 8).toMesh()
                                            : geometry::makeCylinder(size.x, size.y, 32).toMesh(0.6f);
    m_meshes.push(MeshKey{kind, size, m_engine->scene().addMesh(made)});
    return m_meshes.back().id;
}

ecs::Entity WorldDemo::decor(Vec3 at, render::MeshId mesh, render::MaterialId material, Quat turned) {
    return world().create(LocalTransform{Transform{at, turned, Vec3{1.0f}}}, MeshRenderer(mesh, material));
}

ecs::Entity WorldDemo::thing(Vec3 at, Shape shape, render::MeshId mesh, render::MaterialId material, f32 mass, Quat turned) {
    const Entity entity = decor(at, mesh, material, turned);
    world().add(entity, Collider{move(shape), {}, {}, false});
    if (mass > 0.0f) {
        RigidBody body;
        body.mass = mass;
        world().add(entity, move(body));
    }
    return entity;
}
ecs::Entity WorldDemo::block(Vec3 at, Vec3 size, render::MaterialId material, f32 mass, Quat turned) { return thing(at, Shape::makeBox(size * 0.5f), cube(size), material, mass, turned); }
ecs::Entity WorldDemo::ball(Vec3 at, f32 radius, render::MaterialId material, f32 mass) { return thing(at, Shape::makeSphere(radius), sphere(radius), material, mass); }
ecs::Entity WorldDemo::pill(Vec3 at, f32 radius, f32 halfHeight, render::MaterialId material, f32 mass, Quat turned) {
    return thing(at, Shape::makeCapsule(halfHeight, radius), capsule(radius, halfHeight), material, mass, turned);
}

ecs::Entity WorldDemo::ground(f32 size, u32 light, u32 dark) {
    const SurfaceTextures tiles = makeTiles(512, 4, colorFromHex(light), colorFromHex(dark));
    render::Scene& scene = m_engine->scene();
    render::MaterialDesc desc;
    desc.roughness = 1.0f;
    desc.uvScale = size / 4.0f;
    desc.baseColorTexture = scene.addTexture(tiles.color, true);
    desc.normalTexture = scene.addTexture(tiles.normal, false);
    desc.metalRoughTexture = scene.addTexture(tiles.metalRough, false);
    const Entity floor = decor({}, scene.addMesh(geometry::makePlane({size, size}, 4, 4).toMesh()), scene.addMaterial(desc));
    world().create(LocalTransform{Transform::fromTranslation({0, -1, 0})}, Collider{Shape::makeBox({size * 0.5f, 1, size * 0.5f}), {}, {}, false});
    return floor;
}

} // namespace sandbox
