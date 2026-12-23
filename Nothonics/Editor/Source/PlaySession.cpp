#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Editor/PlaySession.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Project.h>

namespace nt::editor {

using platform::Event;
using platform::EventType;

bool PlaySession::start(const Desc& desc, String* error) {
    stop();
    m_desc = desc;
    const auto fail = [&](String message) {
        if (error) *error = move(message);
        destroyGame();
        m_engine.reset();
        return false;
    };
    // The scene as it is, saved or not: in a folder of its own that is mounted too
    platform::knownFolderPath(platform::KnownFolder::Cache, m_sceneFolder);
    m_sceneFolder = platform::pathJoin(m_sceneFolder, "Editor");
    platform::createDirectory(m_sceneFolder.cStr());
    m_sceneFile = String::format("Play-%016llx.scene", static_cast<unsigned long long>(Guid::create().high));
    if (platform::writeFile(platform::pathJoin(m_sceneFolder, m_sceneFile).cStr(), desc.scene.cStr(), desc.scene.size()) != platform::FileError::None) return fail("The scene cannot be written for the game");

    m_game = desc.game.create ? desc.game.create() : newObject<runtime::SceneGame>(heapAllocator());
    m_game->startScene = m_sceneFile;
    m_engine = makeUnique<runtime::Engine>();
    m_game->onTypes(m_engine->components());
    runtime::EngineDesc engine = desc.engine;
    runtime::ProjectSettings project;
    if (runtime::loadProject(nullptr, desc.folder.cStr(), project)) runtime::configure(engine, project);
    if (desc.device) {
        engine.renderer.outputFormat = rhi::swapchainFormat(desc.device);
        engine.renderer.outputColorSpace = rhi::swapchainColorSpace(desc.device);
    }
    engine.assets.hotReload = true;
    if (Result<void> started = m_engine->initialize(desc.device, engine); !started) return fail(String(started.error().message));
    asset::AssetManager& assets = m_engine->assets();
    if (!assets.mountDirectory(m_sceneFolder) || !assets.mountDirectory(desc.folder)) return fail("The assets are gone");
    if (!m_game->onStart(*m_engine)) return fail("The game does not start");
    m_paused = m_step = false;
    m_camera = {};
    m_blind = 0;
    return true;
}

// Rather than nothing at all, one sees the scene from where the editor looked at it
void PlaySession::lookWithoutCamera() {
    ecs::World& world = m_engine->world();
    bool found = false;
    world.query(ecs::QueryDesc().read<runtime::CameraView>()).each<const runtime::CameraView>([&](ecs::Entity entity, const runtime::CameraView& camera) { found = found || (camera.active && entity != m_camera); });
    if (found) {
        if (world.alive(m_camera)) world.destroy(m_camera);
        m_camera = {};
        m_blind = 0;
        return;
    }
    if (world.alive(m_camera) || ++m_blind < 20) return; // the level may not be there yet
    runtime::CameraView camera;
    camera.lens = m_desc.view;
    m_camera = world.create(ecs::LocalTransform{{m_desc.view.position, m_desc.view.rotation, {1, 1, 1}}}, move(camera));
    NT_LOG_WARNING("Editor", "The game has no camera: this is the view of the editor");
}

void PlaySession::destroyGame() {
    if (m_game && m_desc.game.destroy) m_desc.game.destroy(m_game);
    else if (m_game) deleteObject(heapAllocator(), static_cast<runtime::SceneGame*>(m_game));
    m_game = nullptr;
    if (!m_sceneFile.empty()) platform::deleteFile(platform::pathJoin(m_sceneFolder, m_sceneFile).cStr());
    m_sceneFile.clear();
}

void PlaySession::stop() {
    if (!m_engine) return;
    if (m_desc.device) rhi::waitIdle(m_desc.device);
    if (m_target) {
        if (beforePictureGoes) beforePictureGoes();
        rhi::destroyTexture(m_desc.device, m_target);
        m_target = nullptr;
    }
    m_game->onStop(*m_engine);
    m_engine->shutdown();
    destroyGame();
    m_engine.reset();
}

void PlaySession::handleEvent(const Event& event, const ui::Rect& picture) {
    if (!m_engine) return;
    Event e = event;
    const i32 left = static_cast<i32>(picture.min.x), top = static_cast<i32>(picture.min.y);
    switch (e.type) {
    case EventType::MouseMove: e.mouseMove.x -= left, e.mouseMove.y -= top; break;
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp: e.mouseButton.x -= left, e.mouseButton.y -= top; break;
    case EventType::TouchBegin:
    case EventType::TouchMove:
    case EventType::TouchEnd:
    case EventType::TouchCancel: e.touch.x -= picture.min.x, e.touch.y -= picture.min.y; break;
    // Those are about the editor's window
    case EventType::CloseRequested:
    case EventType::Resized:
    case EventType::FilesDropped: return;
    default: break;
    }
    if (!m_engine->handleEvent(e)) m_game->onEvent(*m_engine, e);
}

void PlaySession::update(f64 deltaSeconds, f32 uiScale) {
    if (!m_engine) return;
    if (m_paused && !m_step) return;
    const f64 delta = m_step ? 1.0 / 60.0 : deltaSeconds;
    m_step = false;
    m_game->onUpdate(*m_engine, delta);
    if (m_game->takeRestart()) {
        const Desc again = m_desc;
        String error;
        if (!start(again, &error)) NT_LOG_ERROR("Editor", "The game cannot start again: %s", error.cStr());
        return;
    }
    if (m_engine->hasUi()) m_engine->ui().setScale(uiScale * m_game->uiScale);
    m_engine->update(delta);
    if (m_engine->hasUi()) m_game->onUi(*m_engine, m_engine->ui());
    lookWithoutCamera();
    if (m_game->quitRequested() || m_engine->scripts().quitRequested()) stop();
}

void PlaySession::setSize(platform::Extent2D size) {
    if (!m_engine || !m_desc.device || size.width == 0 || size.height == 0) return;
    if (m_target) {
        if (rhi::textureDesc(m_target).width == size.width && rhi::textureDesc(m_target).height == size.height) return;
        if (beforePictureGoes) beforePictureGoes();
        rhi::destroyTexture(m_desc.device, m_target); // once the GPU is done with it
    }
    rhi::TextureDesc desc;
    desc.format = rhi::swapchainFormat(m_desc.device);
    desc.width = size.width;
    desc.height = size.height;
    desc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled | rhi::TextureUsage::CopySource;
    desc.debugName = "Game";
    m_target = rhi::createTexture(m_desc.device, desc);
    m_fresh = true;
}

void PlaySession::render(rhi::CommandList* commands) {
    if (!m_engine || !m_target || (m_paused && !m_fresh)) return; // as it was
    m_game->onPrepare(*m_engine, commands);
    rhi::cmdBarrier(commands, rhi::TextureBarrier{m_target, m_fresh ? rhi::ResourceState::Undefined : rhi::ResourceState::ShaderRead, rhi::ResourceState::ColorAttachment});
    m_fresh = false;
    m_engine->render(commands, m_target);
    m_game->onRender(*m_engine, commands, m_target);
    rhi::cmdBarrier(commands, rhi::TextureBarrier{m_target, rhi::ResourceState::ColorAttachment, rhi::ResourceState::ShaderRead});
}

} // namespace nt::editor
