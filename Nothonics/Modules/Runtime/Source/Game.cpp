#include <Nothonics/Runtime/Game.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Runtime/Project.h>

namespace nt::runtime {

namespace {

constexpr const char* kLog = "Runtime";

class GameApplication final : public platform::Application {
public:
    GameApplication(Game& game, const GameDesc& desc) : m_game(game), m_desc(desc) {}

    bool onInit(platform::AppContext& context) override {
        rhi::DeviceDesc device;
        device.window = context.window;
        device.applicationName = m_desc.title;
        device.enableValidation = m_desc.validation;
        device.hdr = m_desc.hdr;
        device.vsync = m_desc.vsync;
        Result<rhi::Device*> created = rhi::createDevice(device);
        if (!created) {
            NT_LOG_FATAL(kLog, "Could not create the GPU device: %s", created.error().message);
            return false;
        }
        m_device = created.value();
        EngineDesc& engine = m_desc.engine;
        engine.renderer.outputFormat = rhi::swapchainFormat(m_device);
        engine.renderer.outputColorSpace = rhi::swapchainColorSpace(m_device);
        if (m_desc.assetFolder) engine.assets.hotReload = true;
        m_game.onTypes(m_engine.components());
        if (Result<void> started = m_engine.initialize(m_device, engine); !started) {
            NT_LOG_FATAL(kLog, "Could not start the engine: %s", started.error().message);
            destroyDevice();
            return false;
        }
        // In browsers, saved games and options are only there after a while.
        platform::beginPersistentLoad(m_storage);
        platform::pollAsyncIo();
        return m_storage.pending() || start();
    }

    // The engine too: nothing of the game before is left.
    bool restart() {
        rhi::waitIdle(m_device);
        m_game.onStop(m_engine);
        m_shaders.stop();
        m_engine.shutdown();
        m_started = false;
        m_game.onTypes(m_engine.components());
        if (Result<void> started = m_engine.initialize(m_device, m_desc.engine); !started) {
            NT_LOG_FATAL(kLog, "Could not start the engine again: %s", started.error().message);
            destroyDevice();
            return false;
        }
        return start();
    }

    bool start() {
        m_started = (!m_desc.assetPackage && !m_desc.assetFolder) || mountGameAssets(m_engine.assets(), m_desc.assetPackage, m_desc.assetFolder);
        m_started = m_started && m_game.onStart(m_engine);
        if (!m_started) {
            m_engine.shutdown();
            destroyDevice();
        }
        if (m_started && m_desc.shaderReload) m_shaders.start(m_device);
        return m_started;
    }

    void onEvent(platform::AppContext& context, const platform::Event& event) override {
        if (m_started && event.type == platform::EventType::CloseRequested && !m_game.onClose(m_engine)) context.stayOpen = true;
        if (m_started && !m_engine.handleEvent(event)) m_game.onEvent(m_engine, event);
    }

    void onFrame(platform::AppContext& context, f64 deltaSeconds) override {
        jobs::runMainThreadJobs();
        if (!m_started) {
            platform::pollAsyncIo();
            if (m_storage.pending()) return;
            if (!start()) {
                context.exitCode = 1;
                context.requestQuit();
                return;
            }
        }
        m_game.onUpdate(m_engine, deltaSeconds);
        if (m_game.takeRestart()) {
            if (restart()) return;
            context.exitCode = 1;
            context.requestQuit();
            return;
        }
        if (m_engine.hasUi()) m_engine.ui().setScale(platform::windowDpiScale(context.window) * m_game.uiScale);
        m_engine.update(deltaSeconds);
        if (m_engine.hasUi()) m_game.onUi(m_engine, m_engine.ui());
        if (m_desc.frames > 0 && ++m_frames > m_desc.frames) m_game.requestQuit(m_game.exitCode());
        if (m_engine.scripts().quitRequested()) m_game.requestQuit();
        if (m_game.quitRequested()) {
            context.exitCode = m_game.exitCode();
            context.requestQuit();
            return;
        }
        m_shaders.update();
        if (rhi::CommandList* commands = rhi::beginFrame(m_device)) {
            rhi::Texture* target = rhi::swapchainTexture(m_device);
            m_game.onPrepare(m_engine, commands);
            m_engine.render(commands, target);
            m_game.onRender(m_engine, commands, target);
#if !NT_PLATFORM_WEB
            if (m_desc.picture && m_frames == m_desc.frames) {
                render::TextureCapture capture;
                capture.start(m_device, commands, target, rhi::ResourceState::ColorAttachment);
                rhi::endFrame(m_device);
                rhi::waitIdle(m_device);
                render::Image image;
                if (!capture.poll(image) || !render::writePng(m_desc.picture, image)) NT_LOG_WARNING(kLog, "Could not save %s", m_desc.picture);
                return;
            }
#endif
            rhi::endFrame(m_device);
            m_engine.updateWindow(context.window);
        }
        profiler::frameMark();
    }

    void onShutdown(platform::AppContext&) override {
        if (!m_device) return;
        if (m_started) {
            rhi::waitIdle(m_device);
            m_game.onStop(m_engine);
        }
        m_engine.shutdown();
        destroyDevice();
    }

    ~GameApplication() override { platform::releasePersistent(m_storage); }

private:
    void destroyDevice() {
        m_shaders.stop();
        rhi::destroyDevice(m_device);
        m_device = nullptr;
    }

    Game& m_game;
    GameDesc m_desc;
    rhi::Device* m_device = nullptr;
    rhi::ShaderReloader m_shaders;
    Engine m_engine;
    platform::AsyncOperation m_storage;
    bool m_started = false;
    u64 m_frames = 0;
};

} // namespace

bool mountGameAssets(asset::AssetManager& assets, const char* package, const char* folder) {
    if (folder && platform::directoryExists(folder)) return assets.mountDirectory(folder);
    if (!package) {
        NT_LOG_ERROR(kLog, "There is no asset folder '%s'", folder ? folder : "");
        return false;
    }
#if NT_PLATFORM_WEB
    return assets.mountPackage(package);
#else
    String program; // not the current directory, which can be any
    platform::knownFolderPath(platform::KnownFolder::Executable, program);
    return assets.mountPackage(platform::pathJoin(program, package));
#endif
}

int runGame(Game& game, const GameDesc& given) {
    GameDesc desc = given;
    ProjectSettings project;
    project.title = desc.title;
    project.width = desc.width;
    project.height = desc.height;
    project.vsync = desc.vsync;
    project.hdr = desc.hdr;
    project.stepsPerSecond = static_cast<f32>(1.0 / desc.engine.fixedStep);
    project.maxOriginDistance = desc.engine.maxOriginDistance;
    project.gravity = desc.engine.physics.gravity;
    project.gravity2D = desc.engine.physics2D.gravity;
    if (loadProject(desc.assetPackage, desc.assetFolder, project)) {
        desc.title = project.title.cStr();
        desc.width = project.width;
        desc.height = project.height;
        desc.vsync = project.vsync;
        desc.hdr = project.hdr;
        configure(desc.engine, project);
    }
    GameApplication application(game, desc);
    platform::AppDesc app;
    app.window.title = desc.title;
    app.window.width = desc.width;
    app.window.height = desc.height;
    app.window.visible = !desc.hidden;
    const bool ownJobs = jobs::initialize();
    const int exitCode = platform::runApplication(application, app);
    if (ownJobs) jobs::shutdown();
    return exitCode;
}

int runHeadless(Game& game, const HeadlessDesc& desc) {
    platform::initializePlatform();
    const bool ownJobs = jobs::initialize();
    int exitCode = 1;
    {
        Engine engine;
        game.onTypes(engine.components());
        const Result<void> started = engine.initialize(nullptr, desc.engine);
        if (started && game.onStart(engine)) {
            const f64 step = desc.engine.fixedStep;
            const Instant start = Instant::now();
            f64 due = 0.0; // since the start
            bool failed = false;
            for (u64 frame = 0; (desc.frames == 0 || frame < desc.frames) && !game.quitRequested(); ++frame) {
                jobs::runMainThreadJobs();
                game.onUpdate(engine, step);
                if (game.takeRestart()) {
                    game.onStop(engine);
                    engine.shutdown();
                    game.onTypes(engine.components());
                    if (!engine.initialize(nullptr, desc.engine) || !game.onStart(engine)) {
                        failed = true;
                        break;
                    }
                    continue;
                }
                engine.update(step);
                if (engine.scripts().quitRequested()) game.requestQuit();
                if (engine.hasUi()) game.onUi(engine, engine.ui());
                if (!desc.realTime) continue;
                if (platform::stopRequested()) game.requestQuit(game.exitCode());
                due += step;
                const f64 now = start.elapsed().seconds();
                if (due > now) platform::sleepSeconds(due - now);
                else if (now - due > 1.0) due = now; // too slow: do not try to catch up
            }
            if (!failed) {
                game.onStop(engine);
                exitCode = game.exitCode();
            }
        }
    }
    if (ownJobs) jobs::shutdown();
    return exitCode;
}

} // namespace nt::runtime
