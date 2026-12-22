#include <Game/IslandDemo.h>

#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Game.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using input::ActionType;
using input::Control;
using ecs::Entity;
using platform::Key;

namespace {
constexpr const char* kLog = "Island";
#ifdef NT_SANDBOX_ASSETS
constexpr const char* kFolder = NT_SANDBOX_ASSETS;
#else
constexpr const char* kFolder = nullptr;
#endif
constexpr u32 kMaxThrown = 40;
} // namespace

bool IslandDemo::onStart(DemoContext& context) {
    m_engine = makeUnique<Engine>();
    m_fromFiles = kFolder && platform::directoryExists(kFolder);
    EngineDesc desc;
    desc.ui = false; // the Sandbox has one
    desc.assets.hotReload = m_fromFiles;
    desc.renderer.outputColorSpace = rhi::swapchainColorSpace(context.device);
    if (Result<void> started = m_engine->initialize(context.device, desc); !started) {
        NT_LOG_ERROR(kLog, "%s", started.error().message);
        return false;
    }
    if (!mountGameAssets(m_engine->assets(), "Sandbox.ntpak", kFolder)) return false;

    input::InputSystem& input = m_engine->input();
    m_camera.initialize(input);
    m_camera.place({17.0f, 7.5f, 17.0f}, {1.5f, 3.0f, -1.5f});
    input::InputContext& controls = input.addContext("island", 1);
    m_throw = &controls.addAction("throw", ActionType::Button);
    m_throw->bind(Control::key(Key::Space));
    m_throw->bind(Control::gamepadButton(platform::GamepadButton::A));
    m_restart = &controls.addAction("restart", ActionType::Button);
    m_restart->bind(Control::key(Key::R));

    const bool strong = rhi::deviceInfo(context.device).tier == rhi::Tier::Desktop;
    m_engine->renderer().settings = render::qualitySettings(strong ? render::QualityPreset::High : render::QualityPreset::Medium, rhi::deviceInfo(context.device));
    m_eye = m_engine->world().create(LocalTransform{m_camera.transform()}, CameraView{});
    m_level = m_engine->assets().load<SceneData>("Levels/Island.scene");
    m_crate = m_engine->assets().load<SceneData>("Prefabs/Crate.prefab");
    start();
    return true;
}

void IslandDemo::onStop(DemoContext&) {
    m_level = {};
    m_crate = {};
    m_engine.reset();
}

void IslandDemo::onEvent(DemoContext&, const platform::Event& event) { m_engine->handleEvent(event); }

// True until everything of the level is there.
bool IslandDemo::loading() const { return m_engine && m_engine->assets().loadingCount() > 0; }

void IslandDemo::start() {
    ecs::World& world = m_engine->world();
    for (const Entity crate : m_thrown) {
        if (world.alive(crate)) world.destroyRecursive(crate);
    }
    m_thrown.clear();
    if (world.alive(m_root)) world.destroyRecursive(m_root);
    m_root = world.create(LocalTransform{}, SceneAsset{m_level});
}

void IslandDemo::throwCrate() {
    const SceneData* const crate = m_crate.get();
    if (!crate) return;
    ecs::World& world = m_engine->world();
    if (m_thrown.size() >= kMaxThrown) {
        if (world.alive(m_thrown[0])) world.destroyRecursive(m_thrown[0]);
        m_thrown.removeAt(0);
    }
    Transform at = m_camera.transform();
    const Vec3 ahead = at.rotation.rotate({0, 0, -1});
    at.translation += ahead * 1.5f;
    const Entity thrown = crate->spawn(world, at);
    if (RigidBody* body = world.getMut<RigidBody>(thrown)) {
        body->velocity = ahead * 18.0f;
        body->angularVelocity = {2.0f, 1.0f, 0.5f};
    }
    m_thrown.push(thrown);
}

void IslandDemo::onUpdate(DemoContext&, f64 deltaSeconds) {
    m_camera.update(m_engine->input(), static_cast<f32>(deltaSeconds));
    if (m_restart->pressed()) start();
    if (m_throw->pressed() || (m_autorun && !loading() && ++m_frames == 15)) throwCrate();
    m_engine->world().getMut<LocalTransform>(m_eye)->value = m_camera.transform();
    m_engine->update(deltaSeconds);
}

void IslandDemo::onRenderScene(DemoContext&, rhi::CommandList* commands, rhi::Texture* target) { m_engine->render(commands, target); }

void IslandDemo::onUi(DemoContext& context, ui::Context& ui) {
    if (ui.beginWindow("Island", {.position = {16, 16}, .size = {340, 0}})) {
        const u32 waiting = m_engine->assets().loadingCount();
        char line[96];
        if (waiting > 0) formatString(line, sizeof(line), "Loading, %u to go", waiting);
        else formatString(line, sizeof(line), "%u entities in the level", m_level.get() ? m_level.get()->entityCount() : 0u);
        ui.label(line);
        if (m_level.state() == asset::AssetState::Failed) ui.label("The level cannot be loaded: see the log.", ui.style().warning);
        if (ui.primaryButton("Throw a crate")) throwCrate();
        if (ui.button("Start over")) start();
        if (ui.button("Copy the level as text")) {
            const Entity roots[] = {m_root};
            const String text = writeScene(m_engine->world(), roots, m_engine->components());
            m_message = platform::setClipboardText(text.cStr()) ? StringView("Copied, as it is now.") : StringView("The clipboard is not available.");
        }
        if (!m_message.empty()) ui.label(m_message);
        ui.paragraph(m_fromFiles ? "Everything here comes from the files in Sandbox/Assets. Change one, and see what happens." : "Everything here comes from files, packed into Sandbox.ntpak.");
        ui.paragraph("WASD, Q and E: fly. Right mouse button: look. Space: throw. R: start over.");
    }
    ui.endWindow();
    NT_UNUSED(context);
}

} // namespace sandbox
