#include <Game/RenderingDemo.h>
#include <Game/Sounds.h>
#include <Game/Textures.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::render;
using input::ActionType;
using input::Control;
using platform::GamepadButton;
using platform::Key;

namespace {

constexpr const char* kLog = "Rendering";
constexpr StringView kPresetNames[] = {"Low", "Medium", "High", "Ultra"};

CVar<i32> gQuality("sandbox.quality", -1, "Rendering demo: 0 (low) to 3 (ultra); -1: by the device");
CVar<i32> gTime("sandbox.time", -1, "Rendering demo: 0 noon, 1 evening, 2 night");

struct TimeOfDay {
    const char* name;
    f32 elevation; // of the sun, radians
    f32 azimuth;
    f32 illuminance; // lux
    LinearColor color;
};
const TimeOfDay kTimes[] = {
    {"Noon", 0.95f, 0.7f, 100000.0f, {1.0f, 0.98f, 0.95f, 1.0f}},
    {"Evening", 0.16f, 1.1f, 30000.0f, {1.0f, 0.78f, 0.55f, 1.0f}},
    {"Night", 0.7f, 2.2f, 2.0f, {0.65f, 0.75f, 1.0f, 1.0f}},
};

// Candela: enough to be seen beside the sun, or beside the moon.
f32 lampIntensity(u32 time) { return time == 0 ? 20000.0f : time == 1 ? 8000.0f : 60.0f; }

LocalTransform at(Vec3 position) { return LocalTransform{Transform::fromTranslation(position)}; }

const Vec3 kProbe{0.0f, 1.5f, 0.5f};

} // namespace

Entity RenderingDemo::add(Vec3 position, MeshId mesh, MaterialId material) { return m_engine->world().create(at(position), MeshRenderer(mesh, material)); }

bool RenderingDemo::onStart(DemoContext& context) {
    m_engine = makeUnique<Engine>();
    EngineDesc desc;
    desc.scene.meshes.meshlets = rhi::deviceInfo(context.device).features.meshShaders; // for the Ultra preset
    desc.ui = false; // the Sandbox has one
    desc.renderer.outputColorSpace = rhi::swapchainColorSpace(context.device);
    if (Result<void> started = m_engine->initialize(context.device, desc); !started) {
        NT_LOG_ERROR(kLog, "%s", started.error().message);
        return false;
    }
    setupInput();
    buildScene();
    for (u32 i = 0; i < 4; ++i) m_knocks.sounds.push(makeKnock(0.8f + 0.1f * static_cast<f32>(i), i + 1));
    m_knocks.pitchLow = 0.85f;
    m_knocks.pitchHigh = 1.15f;
    m_knocks.maxPlaying = 16;
    m_knocks.voice.minDistance = 3.0f;
    const u32 automatic = rhi::deviceInfo(context.device).tier == rhi::Tier::Desktop ? 2 : 1;
    setQuality(gQuality.get() >= 0 ? static_cast<u32>(min(gQuality.get(), 3)) : automatic);
    setTime(static_cast<u32>(clamp(gTime.get(), 0, 2)));
    m_engine->frameSystems.add(
        ecs::SystemDesc("demo", [](ecs::SystemContext& c) { static_cast<RenderingDemo*>(c.user)->update(); }, this).setExclusive().onMainThread());
    return true;
}

void RenderingDemo::onStop(DemoContext&) { m_engine.reset(); }

void RenderingDemo::onEvent(DemoContext&, const platform::Event& event) { m_engine->handleEvent(event); }

void RenderingDemo::setupInput() {
    input::InputSystem& input = m_engine->input();
    m_camera.initialize(input);
    m_camera.place({7.5f, 3.6f, 10.5f}, {-0.5f, 1.0f, 0.0f});
    input::InputContext& context = input.addContext("rendering", 1);
    const auto button = [&](const char* name, Key key) {
        input::Action* action = &context.addAction(name, ActionType::Button);
        action->bind(Control::key(key));
        return action;
    };
    m_quality[0] = button("low", Key::Num1);
    m_quality[1] = button("medium", Key::Num2);
    m_quality[2] = button("high", Key::Num3);
    m_quality[3] = button("ultra", Key::Num4);
    m_nextQuality = &context.addAction("next quality", ActionType::Button);
    m_nextQuality->bind(Control::gamepadButton(GamepadButton::DPadRight));
    m_nextTime = button("time of day", Key::T);
    m_nextTime->bind(Control::gamepadButton(GamepadButton::DPadUp));
    m_nextTime->bind(Control::touch(input::TouchControl::DoubleTap));
    m_toggleLamps = button("lamps", Key::L);
    m_toggleLamps->bind(Control::gamepadButton(GamepadButton::X));
    m_togglePath = button("path", Key::F);
    m_drop = button("drop", Key::G);
    m_drop->bind(Control::gamepadButton(GamepadButton::A));
    m_pause = button("pause", Key::Space);
    m_pause->bind(Control::gamepadButton(GamepadButton::Start));
    m_singleStep = button("single step", Key::N);
    m_togglePanel = button("panel", Key::H);
}

void RenderingDemo::buildScene() {
    Scene& scene = m_engine->scene();
    ecs::World& world = m_engine->world();
    const auto material = [&](LinearColor color, f32 metallic, f32 roughness) {
        MaterialDesc desc;
        desc.baseColor = color;
        desc.metallic = metallic;
        desc.roughness = roughness;
        return scene.addMaterial(desc);
    };
    const auto textured = [&](const SurfaceTextures& textures, f32 repeat) {
        MaterialDesc desc;
        desc.roughness = 1.0f;
        desc.uvScale = repeat;
        desc.baseColorTexture = scene.addTexture(textures.color, true);
        desc.normalTexture = scene.addTexture(textures.normal, false);
        desc.metalRoughTexture = scene.addTexture(textures.metalRough, false);
        return scene.addMaterial(desc);
    };
    const auto solid = [&](Vec3 position, Vec3 size, MaterialId id) {
        const Entity entity = add(position, scene.addMesh(geometry::makeCube(size).toMesh(0.6f)), id);
        world.add(entity, Collider{physics::Shape::makeBox(size * 0.5f), {}, {}, false});
        return entity;
    };

    // Floor and walls
    const MaterialId floor = textured(makeTiles(1024, 8, {0.52f, 0.5f, 0.46f, 1}, {0.2f, 0.21f, 0.23f, 1}), 6.0f);
    add({0, 0, 0}, scene.addMesh(geometry::makePlane({48, 48}, 8, 8).toMesh()), floor);
    world.create(at({0, -0.5f, 0}), Collider{physics::Shape::makeBox({24, 0.5f, 24}), {}, {}, false});
    const MaterialId bricks = textured(makeBricks(1024, 4, 12, {0.42f, 0.14f, 0.08f, 1}, {0.45f, 0.43f, 0.4f, 1}), 1.0f);
    for (u32 i = 0; i < 5; ++i) solid({-8.0f + 4.0f * static_cast<f32>(i), 2.0f, -5.0f}, {4.0f, 4.0f, 0.5f}, bricks);
    const MaterialId stone = material({0.62f, 0.6f, 0.56f, 1}, 0.0f, 0.8f);
    const MeshId column = scene.addMesh(geometry::makeCylinder(0.35f, 4.0f, 40).toMesh(0.6f));
    for (u32 i = 0; i < 6; ++i) {
        const f32 z = -3.0f + 3.0f * static_cast<f32>(i);
        world.add(add({-9.0f, 2.0f, z}, column, stone), Collider{physics::Shape::makeCapsule(1.65f, 0.35f), {}, {}, false});
        solid({-9.0f, 4.15f, z}, {1.0f, 0.3f, 3.0f}, stone);
    }

    // Smooth to rough: metal in front, paint behind
    const MeshId sphere = scene.addMesh(geometry::makeUvSphere(0.45f, 64, 32).toMesh());
    for (u32 i = 0; i < 7; ++i) {
        const f32 roughness = 0.03f + 0.95f * static_cast<f32>(i) / 6.0f, x = -3.3f + 1.1f * static_cast<f32>(i);
        for (u32 row = 0; row < 2; ++row) {
            const LinearColor color = row == 0 ? LinearColor{1.0f, 0.77f, 0.34f, 1} : LinearColor{0.05f, 0.2f, 0.55f, 1};
            const Entity ball = add({x, 0.45f, row == 0 ? 1.0f : -0.6f}, sphere, material(color, row == 0 ? 1.0f : 0.0f, roughness));
            world.add(ball, Collider{physics::Shape::makeSphere(0.45f), {}, {}, false});
        }
    }

    // A pane of colored glass, a mirror ball, and glowing rings
    MaterialDesc glass;
    glass.baseColor = {0.3f, 0.85f, 0.6f, 0.35f};
    glass.roughness = 0.05f;
    glass.transparent = true;
    solid({5.6f, 1.2f, 2.6f}, {2.4f, 2.4f, 0.06f}, scene.addMaterial(glass));
    add({-5.6f, 1.2f, 1.2f}, scene.addMesh(geometry::makeUvSphere(1.2f, 96, 48).toMesh()), material({0.95f, 0.95f, 0.95f, 1}, 1.0f, 0.02f));
    MaterialDesc glow;
    glow.baseColor = {0, 0, 0, 1};
    glow.emissive = {1.0f, 0.25f, 0.05f, 1};
    glow.emissiveIntensity = 12000.0f;
    Transform ring = Transform::fromTranslation({0.0f, 2.6f, -4.5f});
    ring.rotation = Quat::fromAxisAngle({1, 0, 0}, kPi * 0.5f);
    const MeshId torus = scene.addMesh(geometry::makeTorus(0.8f, 0.07f, 64, 16).toMesh());
    world.create(LocalTransform{ring}, MeshRenderer(torus, scene.addMaterial(glow)));

    // Lights
    m_sun = world.create(LocalTransform{}, SunLight{});
    const LinearColor colors[kLamps] = {{1.0f, 0.35f, 0.15f, 1}, {0.25f, 0.55f, 1.0f, 1}, {0.4f, 1.0f, 0.35f, 1}};
    const MeshId bulb = scene.addMesh(geometry::makeIcoSphere(0.09f, 2).toMesh());
    for (u32 i = 0; i < kLamps; ++i) {
        LightSource lamp;
        lamp.light.color = colors[i];
        lamp.light.range = 9.0f;
        lamp.light.castShadows = true;
        m_lamps[i] = world.create(LocalTransform{}, move(lamp));
        MaterialDesc lit;
        lit.baseColor = {0, 0, 0, 1};
        lit.emissive = colors[i];
        MeshRenderer renderer(bulb, scene.addMaterial(lit));
        renderer.castShadows = false; // the lamp is inside
        m_bulbs[i] = world.create(LocalTransform{}, move(renderer));
        ecs::setParent(world, m_bulbs[i], m_lamps[i]);
    }
    ReflectionProbe probe;
    probe.halfExtents = {8.8f, 6.0f, 6.0f};
    m_probe = world.create(at(kProbe), move(probe));

    // Sparks
    ParticleEmitter sparks;
    sparks.emitter.rate = 500.0f;
    sparks.emitter.speedMin = 2.5f;
    sparks.emitter.speedMax = 5.0f;
    sparks.emitter.spread = 0.35f;
    sparks.emitter.sizeStart = 0.035f;
    sparks.emitter.sizeEnd = 0.01f;
    sparks.emitter.intensity = 30000.0f;
    sparks.emitter.groundHeight = 0.0f;
    sparks.emitter.capacity = 2048;
    world.create(at({7.5f, 0.1f, -1.5f}), move(sparks));

    // Crates
    const MeshId crate = scene.addMesh(geometry::makeCube(Vec3{0.7f}).toMesh(0.6f));
    const MaterialId wood[] = {material({0.55f, 0.33f, 0.14f, 1}, 0.0f, 0.7f), material({0.6f, 0.1f, 0.08f, 1}, 0.0f, 0.45f),
                               material({0.75f, 0.76f, 0.78f, 1}, 1.0f, 0.35f)};
    for (u32 i = 0; i < kCrates; ++i) {
        RigidBody body;
        body.mass = 20.0f;
        m_crates[i] = add({}, crate, wood[i % 3]);
        world.add(m_crates[i], Collider{physics::Shape::makeBox(Vec3{0.35f}), {}, {}, false});
        world.add(m_crates[i], move(body));
    }
    dropCrates();

    CameraView view;
    view.lens.fovY = 0.95f;
    m_view = world.create(LocalTransform{m_camera.transform()}, move(view));
}

void RenderingDemo::dropCrates() {
    for (u32 i = 0; i < kCrates; ++i) {
        Transform& place = m_engine->world().getMut<LocalTransform>(m_crates[i])->value;
        place.translation = {4.2f + 0.45f * static_cast<f32>(i % 3), 1.2f + 0.95f * static_cast<f32>(i), -2.6f + 0.3f * static_cast<f32>(i % 2)};
        place.rotation = Quat::fromAxisAngle(normalize(Vec3{1.0f, 0.4f * static_cast<f32>(i % 4), 0.3f}), 0.35f * static_cast<f32>(i));
        const physics::BodyId body = m_engine->bodyOf(m_crates[i]);
        if (!body.valid()) continue;
        m_engine->physics().setVelocity(body, {});
        m_engine->physics().setAngularVelocity(body, {});
    }
}

void RenderingDemo::setQuality(u32 preset) {
    m_preset = preset;
    RenderSettings& settings = m_engine->renderer().settings;
    settings = qualitySettings(static_cast<QualityPreset>(preset), rhi::deviceInfo(m_engine->device()));
    settings.path = m_deferred ? RenderPath::Deferred : RenderPath::Auto;
    NT_LOG_INFO(kLog, "Quality: %s", kPresetNames[preset].data());
}

void RenderingDemo::setTime(u32 time) {
    m_time = time;
    const TimeOfDay& now = kTimes[time];
    ecs::World& world = m_engine->world();
    world.getMut<LocalTransform>(m_sun)->value.rotation =
        Quat::fromAxisAngle({0, 1, 0}, now.azimuth) * Quat::fromAxisAngle({1, 0, 0}, -now.elevation);
    render::SunDesc& sun = world.getMut<SunLight>(m_sun)->sun;
    sun.illuminance = now.illuminance;
    sun.color = now.color;
    for (u32 i = 0; i < kLamps; ++i) {
        LightSource& lamp = *world.getMut<LightSource>(m_lamps[i]);
        lamp.light.intensity = m_lampsOn ? lampIntensity(time) : 0.0f;
        const MaterialId bulb = world.get<MeshRenderer>(m_bulbs[i])->materials[0];
        MaterialDesc desc = m_engine->scene().material(bulb);
        desc.emissiveIntensity = lamp.light.intensity * 4.0f;
        m_engine->scene().setMaterial(bulb, desc);
    }
    world.getMut<ReflectionProbe>(m_probe)->capture = true; // it all looks different now
}

void RenderingDemo::setAutorun(u32 seconds) {
    m_autorun = static_cast<f64>(seconds);
    m_autorunTime = 0.0;
}

void RenderingDemo::update() {
    const GameTime& time = *m_engine->world().resource<GameTime>();
    for (u32 i = 0; i < 4; ++i) {
        if (m_quality[i]->pressed()) setQuality(i);
    }
    if (m_nextQuality->pressed()) setQuality((m_preset + 1) % 4);
    if (m_nextTime->pressed()) setTime((m_time + 1) % NT_ARRAY_COUNT(kTimes));
    if (m_toggleLamps->pressed()) {
        m_lampsOn = !m_lampsOn;
        setTime(m_time);
    }
    if (m_togglePath->pressed()) {
        m_deferred = !m_deferred;
        setQuality(m_preset);
    }
    if (m_drop->pressed()) dropCrates();
    m_engine->world().read(m_collisions, [&](const CollisionEvent& e) {
        if (!e.begin || e.trigger || e.impulse < 0.5f) return;
        m_knocks.voice.volume = min(e.impulse * 0.06f, 1.0f);
        m_engine->audio().playAt(m_knocks, e.position);
    });
    if (m_pause->pressed()) m_engine->setPaused(!m_engine->paused());
    if (m_singleStep->pressed()) {
        m_engine->setPaused(true);
        m_engine->stepOnce();
    }
    if (m_togglePanel->pressed()) m_panel = !m_panel;

    if (m_autorun > 0.0) {
        // Every quality, and every time of day, unless one is asked for.
        const f64 progress = min(m_autorunTime / m_autorun, 0.9999);
        const u32 preset = static_cast<u32>(progress * 4.0), hour = static_cast<u32>(progress * 6.0) % 3;
        if (preset != m_preset && gQuality.get() < 0) setQuality(preset);
        if (hour != m_time && gTime.get() < 0) setTime(hour);
        const f32 angle = 0.6f + 0.6f * static_cast<f32>(progress);
        m_camera.place({sin(angle) * 13.0f, 3.6f, cos(angle) * 13.0f}, {-0.5f, 1.0f, 0.0f});
        m_autorunTime += time.realDelta;
    } else {
        m_camera.update(m_engine->input(), static_cast<f32>(time.realDelta));
    }
    ecs::World& world = m_engine->world();
    world.getMut<LocalTransform>(m_view)->value = m_camera.transform();
    for (u32 i = 0; i < kLamps; ++i) {
        const f32 angle = static_cast<f32>(time.elapsed) * 0.4f + kTwoPi * static_cast<f32>(i) / static_cast<f32>(kLamps);
        world.getMut<LocalTransform>(m_lamps[i])->value.translation = {cos(angle) * 4.6f, 1.9f + 0.3f * sin(angle * 3.0f), 0.2f + sin(angle) * 2.8f};
    }
}

void RenderingDemo::onUpdate(DemoContext&, f64 deltaSeconds) {
    m_smoothedFrame = lerp(m_smoothedFrame, deltaSeconds, 0.05);
    m_engine->update(deltaSeconds);
}

void RenderingDemo::onRenderScene(DemoContext&, rhi::CommandList* commands, rhi::Texture* target) { m_engine->render(commands, target); }

void RenderingDemo::onUi(DemoContext&, ui::Context& ui) {
    if (!m_panel) return;
    if (ui.beginWindow("Rendering", {.position = {16, 16}, .size = {330, 0}})) {
        Renderer& renderer = m_engine->renderer();
        const RenderStats& stats = renderer.stats();
        ui.labelFormat("%.0f fps, GPU %.1f ms", 1.0 / max(m_smoothedFrame, 1e-4), renderer.profiler().frameMilliseconds());
        ui.labelFormat("%u instances, %u lights, %u passes", stats.instances, stats.lights, stats.graph.passes);
        u32 preset = m_preset, time = m_time;
        if (ui.combo("Quality", preset, kPresetNames)) setQuality(preset);
        const StringView times[] = {kTimes[0].name, kTimes[1].name, kTimes[2].name};
        if (ui.combo("Time of day", time, times)) setTime(time);
        if (ui.toggle("Lamps", m_lampsOn)) setTime(m_time);
        if (ui.toggle("Deferred", m_deferred)) setQuality(m_preset);
        RenderSettings& settings = renderer.settings;
        if (ui.section("Picture", false)) {
            constexpr StringView kTonemappers[] = {"ACES", "AgX", "Neutral", "None"};
            u32 tonemapper = static_cast<u32>(settings.tonemapper);
            if (ui.combo("Tone curve", tonemapper, kTonemappers)) settings.tonemapper = static_cast<Tonemapper>(tonemapper);
            ui.slider("Exposure", settings.exposureCompensation, -4.0f, 4.0f, "%.1f EV");
            ui.slider("Saturation", settings.saturation, 0.0f, 2.0f);
            ui.slider("Contrast", settings.contrast, 0.5f, 1.5f);
            ui.slider("Vignette", settings.vignette, 0.0f, 1.0f);
            ui.checkbox("Bloom", settings.bloom);
            ui.sameLine(16);
            ui.checkbox("Fog", settings.volumetricFog);
        }
        if (ui.button("Drop the crates")) dropCrates();
        ui.sameLine();
        if (ui.button(m_engine->paused() ? "Continue" : "Pause")) m_engine->setPaused(!m_engine->paused());
        ui.sameLine();
        if (ui.button("Step")) {
            m_engine->setPaused(true);
            m_engine->stepOnce();
        }
        ui.sameLine();
        ui.checkbox("Sound", m_audioPanel.open);
        ui.paragraph("WASD and the mouse move the camera. H hides this window.");
    }
    ui.endWindow();
    m_audioPanel.position = {360, 16};
    m_audioPanel.draw(ui, m_engine->audio());
}

} // namespace sandbox
