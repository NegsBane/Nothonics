#include <Game/WorldDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Surfaces.h>
#include <Nothonics/Packs/Places/Daylight.h>
#include <Nothonics/UI/Crosshair.h>
#include <Nothonics/UI/Label.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using input::Control;
using input::MouseControl;
using input::Processor;
using input::TouchControl;
using physics::Shape;
using platform::GamepadAxis;

namespace {
CVar<f32> gHour("sandbox.hour", -1.0f, "Demos in a world: the light of this hour, 0 to 24, instead of their own; below 0: their own");
CVar<bool> gDull("sandbox.dull", false, "With sandbox.hour: clouds hide the sun");
} // namespace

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
                                                if (demo.takes) demo.m_hand.pull(demo.physics());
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
    start(*m_engine);
    if (build()) return true;
    clear();
    dropModels();
    stop();
    m_engine.reset();
    return false;
}

packs::models::Wardrobe& WorldDemo::wardrobe() {
    if (!m_wardrobe) m_wardrobe = makeUnique<packs::models::Wardrobe>(), m_wardrobe->create(*m_engine);
    return *m_wardrobe;
}

packs::models::ModelLibrary& WorldDemo::models() {
    if (!m_models) m_models = makeUnique<packs::models::ModelLibrary>(), m_models->create(*m_engine);
    return *m_models;
}

// While the engine is still there
void WorldDemo::dropModels() {
    if (m_models) m_models->clear();
    m_models.reset(), m_wardrobe.reset();
}

bool WorldDemo::loading() const { return (m_wardrobe && m_wardrobe->waiting() > 0) || (m_models && m_models->waiting() > 0); }

void WorldDemo::onStop(DemoContext&) {
    m_wantsCapture = false;
    captureMouse(false);
    m_hand.release();
    m_shots.clear();
    clear();
    dropModels();
    stop();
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

void WorldDemo::write(ui::Context& ui, Vec2 at, f32 size, StringView text, ui::Color color, ui::TextAlign align) { ui::drawLabel(ui.background(), *ui.fontFamily(), at, size * screenSize().y / 1080.0f, text, color, align); }

bool WorldDemo::onScreen(Vec3 at, Vec2& pixel) {
    const Vec2 screen = screenSize();
    if (flat()) {
        pixel = screen * 0.5f + Vec2{at.x - center.x, center.y - at.y} * (screen.y / viewHeight);
        return true;
    }
    return m_engine->pixelOf(at, pixel);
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
    ui::drawHearts(ui.background(), Vec2{50.0f, 46.0f} * unit, left, all, unit);
}

String WorldDemo::timeText(f32 seconds) { return String::format("%u:%04.1f", static_cast<u32>(seconds) / 60, static_cast<f64>(modulo(seconds, 60.0f))); }

void WorldDemo::showMouse() {
    captureMouse(false);
    m_wantsCapture = false;
}

// The light of another hour or under clouds, for looking at any demo in it: as a game with a day of its own sets it
void WorldDemo::setHour(f32 hour, bool dull) {
    using namespace packs::places;
    render::Scene& scene = engine().scene();
    const Daylight light = daylightAt(hour, dull ? 1.0f : 0.0f);
    world().getMut<LocalTransform>(m_sun)->value.rotation = light.rotation, world().getMut<SunLight>(m_sun)->sun = light.sun;
    scene.skyLights = light.sky, scene.fog.color = light.haze, scene.atmosphere.groundVisible = false;
    if (dull && m_frames == 1) dimSky(Vec3{0.62f, 0.68f, 0.78f} * 10500.0f, Vec3{light.haze.r, light.haze.g, light.haze.b} * (0.95f / light.glow));
    scene.skybox.intensity = dull ? light.glow : 1.0f;
    m_engine->renderer().settings.exposureCompensation = light.compensation;
}

void WorldDemo::onUpdate(DemoContext&, f64 deltaSeconds) {
    ++m_frames;
    if (free) camera.update(*m_engine, static_cast<f32>(deltaSeconds));
    if (takes) drag();
    frame(static_cast<f32>(deltaSeconds));
    if (m_wardrobe) m_wardrobe->update();
    if (m_models) m_models->update(seenFrom);
    if (gHour.get() >= 0.0f && !flat()) setHour(gHour.get(), gDull.get());
    m_engine->update(deltaSeconds);
}

void WorldDemo::onUi(DemoContext& context, ui::Context& ui) {
    if (framed()) {
        if (ui.beginWindow(m_title, {.position = panel, .size = {330, 0}})) widgets(ui);
        ui.endWindow();
    }
    m_engine->overlay().draw(*m_engine, ui.background(), *ui.fontFamily(), screenSize());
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
    if (m_take->pressed() && points && m_hand.take(physics(), pointed.body, pointed.position)) m_reach = pointed.distance;
    if (!m_take->down() || !m_hand.holds(physics())) return m_hand.release();
    m_hand.goal = ray.origin + ray.direction * m_reach;
    m_engine->debugDraw().line(m_hand.place(physics()), m_hand.goal, {1.0f, 0.9f, 0.2f, 1}, 0.0f, false);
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

void WorldDemo::blast(Vec3 at, f32 radius, f32 speed) { physics::blast(physics(), at, {.radius = radius, .speed = speed}); }

ecs::Entity WorldDemo::ground(f32 size, u32 light, u32 dark) { return packs::basics::addGround(engine(), size, light, dark); }

} // namespace sandbox
