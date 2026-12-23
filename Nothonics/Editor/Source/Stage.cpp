#include <Nothonics/Editor/Stage.h>

namespace nt::editor {

bool Stage::start(rhi::Device* device, StringView assetFolder, String* error) {
    stop();
    m_device = device;
    m_engine = makeUnique<runtime::Engine>();
    runtime::EngineDesc desc;
    desc.audio.device = false;
    desc.assets.hotReload = true;
    if (device) {
        desc.renderer.outputFormat = rhi::swapchainFormat(device);
        desc.renderer.outputColorSpace = rhi::swapchainColorSpace(device);
    }
    const Result<void> started = m_engine->initialize(device, desc);
    if (!started || !m_engine->assets().mountDirectory(assetFolder)) {
        if (error) *error = started ? String("The assets are gone") : String(started.error().message);
        m_engine.reset();
        return false;
    }
    if (device) m_engine->clearColor = {0.05f, 0.05f, 0.06f, 1};
    m_sun = world().create(ecs::LocalTransform{}, runtime::SunLight{});
    m_eye = world().create(ecs::LocalTransform{}, runtime::CameraView{}, runtime::EditorCamera{});
    turnSun(-0.35f, -0.75f); // from the left of where one looks at first
    return true;
}

void Stage::stop() {
    if (!m_engine) return;
    if (m_device) rhi::waitIdle(m_device);
    picture.destroy();
    m_engine->shutdown();
    m_engine.reset();
}

void Stage::clear() {
    Array<ecs::Entity> all;
    world().query(ecs::QueryDesc().read<ecs::LocalTransform>()).each<const ecs::LocalTransform>([&](ecs::Entity entity, const ecs::LocalTransform&) {
        if (entity != m_sun && entity != m_eye && ecs::parentOf(world(), entity).isNull()) all.push(entity);
    });
    for (const ecs::Entity entity : all) {
        if (world().alive(entity)) world().destroyRecursive(entity);
    }
}

void Stage::look(const render::Camera& from) {
    world().getMut<ecs::LocalTransform>(m_eye)->value = {from.position, from.rotation, {1, 1, 1}};
    world().getMut<runtime::CameraView>(m_eye)->lens = from;
}

void Stage::turnSun(f32 yaw, f32 pitch) {
    world().getMut<ecs::LocalTransform>(m_sun)->value.rotation = normalize(Quat::fromAxisAngle({0, 1, 0}, yaw) * Quat::fromAxisAngle({1, 0, 0}, pitch));
}

void Stage::showSun(bool on) {
    if (on == world().has<runtime::SunLight>(m_sun)) return;
    if (on) world().add(m_sun, runtime::SunLight{});
    else world().remove<runtime::SunLight>(m_sun);
}

void Stage::setBackdrop(bool sky, LinearColor color) {
    world().getMut<runtime::CameraView>(m_eye)->active = sky;
    m_engine->clearColor = sky ? LinearColor{0.05f, 0.05f, 0.06f, 1} : color;
}

void Stage::update(f64 deltaSeconds) {
    if (m_engine) m_engine->update(deltaSeconds);
}

void Stage::render(rhi::CommandList* commands) {
    if (!m_engine || picture.empty()) return;
    m_engine->render(commands, picture.begin(commands));
    picture.end(commands);
}

} // namespace nt::editor
