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
        device.preferIntegratedGpu = m_desc.integratedGpu;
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
        if (m_desc.step > 0.0) deltaSeconds = m_desc.step;
        const bool timed = m_desc.timings && m_desc.frames > 0 && m_frames >= m_desc.frames / 2;
        if (timed && !m_timed) beginTimings();
        const Instant begun = Instant::now();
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
        const Instant updated = Instant::now();
        if (m_desc.frames > 0 && ++m_frames > m_desc.frames) m_game.requestQuit(m_game.exitCode());
        if (m_engine.scripts().quitRequested()) m_game.requestQuit();
        if (m_game.quitRequested()) {
            if (m_timed) endTimings();
            context.exitCode = m_game.exitCode();
            context.requestQuit();
            return;
        }
        m_shaders.update();
        if (timed && m_desc.without) {
            const StringView without(m_desc.without);
            render::RenderSettings& settings = m_engine.renderer().settings;
            if (without.contains("volumes")) settings.shadowVolumes = false;
            if (without.contains("bounds")) settings.drawBounds = false;
            if (without.contains("counts")) settings.gpuDrawCounts = false;
        }
        if (rhi::CommandList* commands = rhi::beginFrame(m_device)) {
            rhi::Texture* target = rhi::swapchainTexture(m_device);
            m_game.onPrepare(m_engine, commands);
            m_engine.render(commands, target);
            m_game.onRender(m_engine, commands, target);
            const Instant recorded = Instant::now();
#if !NT_PLATFORM_WEB
            const bool last = m_frames == m_desc.frames, filmed = m_desc.filmFrom > 0 && m_frames >= m_desc.filmFrom;
            if (m_desc.picture && (last || filmed)) {
                render::TextureCapture capture;
                capture.start(m_device, commands, target, rhi::ResourceState::ColorAttachment);
                rhi::endFrame(m_device);
                rhi::waitIdle(m_device);
                render::Image image;
                const String file = filmed ? String::format("%s_%04u.png", m_desc.picture, static_cast<u32>(m_frames - m_desc.filmFrom + 1)) : String(m_desc.picture);
                if (!capture.poll(image) || !render::writePng(file.cStr(), image)) NT_LOG_WARNING(kLog, "Could not save %s", file.cStr());
                if (!last) m_engine.updateWindow(context.window);
                return;
            }
#endif
            rhi::endFrame(m_device);
            m_engine.updateWindow(context.window);
            if (timed) addTimings(deltaSeconds, begun, updated, recorded);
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
    // GameDesc::timings
    struct GpuZone {
        const char* name;
        u32 depth;
        f64 milliseconds; // of all frames together
    };

    void beginTimings() {
        m_timed = true;
        m_engine.renderer().profiler().passes = true;
        profiler::startCapture();
    }

    void addTimings(f64 deltaSeconds, Instant begun, Instant updated, Instant recorded) {
        ++m_timedFrames;
        m_frameSeconds += deltaSeconds;
        m_updateSeconds += (updated - begun).seconds();
        m_recordSeconds += (recorded - updated).seconds();
        m_submitSeconds += (Instant::now() - recorded).seconds();
        render::GpuProfiler& gpu = m_engine.renderer().profiler();
        m_gpuMilliseconds += gpu.frameMilliseconds();
        // In the order of the frame; passes that come and go find their place by name.
        u32 at = 0;
        for (const render::GpuProfiler::Zone& zone : gpu.zones()) {
            u32 found = m_gpuZones.size();
            for (u32 i = 0; i < m_gpuZones.size() && found == m_gpuZones.size(); ++i) {
                const u32 k = (at + i) % m_gpuZones.size();
                if (m_gpuZones[k].name == zone.name && m_gpuZones[k].depth == zone.depth) found = k;
            }
            if (found == m_gpuZones.size()) {
                m_gpuZones.push(GpuZone{zone.name, zone.depth, 0.0});
                for (; found > at; --found) swap(m_gpuZones[found], m_gpuZones[found - 1]);
            }
            m_gpuZones[found].milliseconds += zone.milliseconds;
            at = found + 1;
        }
    }

    void endTimings() {
        const profiler::Capture capture = profiler::stopCapture();
        const f64 frames = static_cast<f64>(max(m_timedFrames, 1u));
        NT_LOG_INFO(kLog, "Timings over %u frames: %.2f ms a frame (%.1f a second); update %.2f, record %.2f, submit and wait %.2f; GPU %.2f", m_timedFrames,
                    m_frameSeconds / frames * 1e3, frames / max(m_frameSeconds, 1e-9), m_updateSeconds / frames * 1e3, m_recordSeconds / frames * 1e3,
                    m_submitSeconds / frames * 1e3, m_gpuMilliseconds / frames);
        const render::RenderStats& stats = m_engine.renderer().stats();
        NT_LOG_INFO(kLog, "  drawn: %u instances, %u lights, %u shadow views, %u passes, %u draws one by one (%u more left out)", stats.instances, stats.lights, stats.shadowViews, stats.graph.passes - stats.graph.culledPasses, stats.draws, stats.drawsSaved);
        for (const GpuZone& zone : m_gpuZones) {
            NT_LOG_INFO(kLog, "  GPU %*s%-32s %7.3f ms", static_cast<int>(zone.depth * 2), "", zone.name, zone.milliseconds / frames);
        }
        u32 shown = 0;
        for (const profiler::ZoneStatistics& zone : capture.zoneStatistics()) {
            if (++shown > 40) break;
            const String name(zone.name);
            NT_LOG_INFO(kLog, "  CPU %-40s %7.3f ms  (%.1f calls)", name.cStr(), zone.total.milliseconds() / frames, static_cast<f64>(zone.count) / frames);
        }
    }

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
    bool m_timed = false;
    u32 m_timedFrames = 0;
    f64 m_frameSeconds = 0.0, m_updateSeconds = 0.0, m_recordSeconds = 0.0, m_submitSeconds = 0.0, m_gpuMilliseconds = 0.0;
    Array<GpuZone> m_gpuZones;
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
