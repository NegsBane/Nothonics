#include <Game/SandboxApp.h>

#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Render/Image.h>

namespace sandbox {

using namespace nt;

namespace {
constexpr const char* kLog = "Sandbox";
CVar<bool> gHdr("r.hdr", false, "Present in HDR (HDR10 or scRGB) when the display supports it");
CVar<f32> gUiScale("ui.scale", 1.0f, "Size of the user interface, on top of the display's scale (0.5 to 4)");
CVar<bool> gMeasure("sandbox.measure", false, "Smoke runs: log the slowest profiler zones of the last frames (at most 200)");
CVar<u32> gPictureEvery("sandbox.pictureEvery", 0, "With --pictures: also a numbered picture after every so many frames");
CVar<bool> gVsync("r.vsync", true, "Wait for vertical sync when presenting");
} // namespace

bool SandboxApp::onInit(platform::AppContext& context) {
    m_app = &context;

    rhi::DeviceDesc deviceDesc;
    deviceDesc.window = context.window;
    deviceDesc.applicationName = "Nothonics Sandbox";
    deviceDesc.enableValidation = NT_BUILD_DEBUG != 0;
    deviceDesc.hdr = gHdr.get();
    deviceDesc.vsync = gVsync.get();
    Result<rhi::Device*> device = rhi::createDevice(deviceDesc);
    if (!device) {
        NT_LOG_FATAL(kLog, "Could not create the GPU device: %s", device.error().message);
        return false;
    }
    m_device = device.value();
    static const char* const kColorSpaces[] = {"SDR (sRGB)", "HDR10 (PQ)", "scRGB (linear)"};
    NT_LOG_INFO(kLog, "Swapchain %s, %s; display HDR capable: %s", rhi::formatInfo(rhi::swapchainFormat(m_device)).name,
                kColorSpaces[static_cast<u32>(rhi::swapchainColorSpace(m_device))], rhi::deviceFeatures(m_device).hdrOutput ? "yes" : "no");

    if (Result<void> shapes = m_shapes.initialize(m_device); !shapes) {
        NT_LOG_FATAL(kLog, "Could not initialize the shape renderer: %s", shapes.error().message);
        return false;
    }

    if (Result<void> started = m_uiRenderer.initialize(m_device, rhi::swapchainFormat(m_device), rhi::swapchainColorSpace(m_device)); !started) {
        NT_LOG_FATAL(kLog, "Could not start the user interface: %s", started.error().message);
        return false;
    }
    m_console.addCommand("quit", "Closes the Sandbox", [](ui::Console&, StringView, void* user) { static_cast<platform::AppContext*>(user)->requestQuit(); }, &context);
    m_console.addCommand("demo", "Starts the demo with this name", [](ui::Console& console, StringView name, void* user) {
        const u32 index = findDemo(name);
        if (index != kMaxU32) {
            static_cast<SandboxApp*>(user)->m_requestedDemo = index;
            return;
        }
        for (const DemoInfo& info : demos()) console.print(info.name);
    }, this);

    if (!unattended()) m_shaders.start(m_device);
    m_context.window = context.window;
    m_context.device = m_device;
    m_context.shapes = &m_shapes;
    m_context.uiRenderer = &m_uiRenderer;

    NT_LOG_INFO(kLog, "%zu demo(s) available", demos().size());
    if (m_initialDemo == kSelector) {
        m_smokeSelector = m_smokeFrames > 0;
    } else if (unattended()) {
        startUnattended(m_initialDemo == kMaxU32 ? 0 : m_initialDemo);
    } else if (m_initialDemo != kMaxU32) {
        startDemo(m_initialDemo);
    }
    updateWindowTitle();
    return true;
}

void SandboxApp::startUnattended(u32 index) {
    startDemo(index);
    if (!m_demo) {
        m_failed = true;
        return;
    }
    const u32 seconds = m_smokeFrames > 0 ? (m_smokeFrames + 59) / 60 : m_autorunSeconds;
    m_autorunRemaining = static_cast<f64>(seconds);
    m_framesShown = m_framesRefused = m_framesLoading = 0;
    m_demo->setAutorun(seconds);
}

// The demo has shown its frames: on to the next one, the selector, or the end.
void SandboxApp::finishSmokeRun() {
    const u32 messages = rhi::debugValidationMessageCount(m_device);
    if (messages > 0 || rhi::isDeviceLost(m_device)) m_failed = true;
    NT_LOG_INFO(kLog, "Smoke run of '%s': %u frames, %u validation messages", m_demo ? demos()[m_demoIndex].name : "Selector", m_framesShown, messages);
    if (m_smokeSelector) {
        m_smokeSelector = false;
        return;
    }
    const u32 next = m_demoIndex + 1;
    stopDemo();
    if (m_initialDemo != kMaxU32) return;
    if (next < demos().size()) startUnattended(next);
    else m_smokeSelector = true, m_framesShown = m_framesRefused = m_framesLoading = 0;
}

void SandboxApp::onShutdown(platform::AppContext& context) {
    stopDemo();
    if (m_device && unattended() && rhi::debugValidationMessageCount(m_device) > 0) m_failed = true;
    if (m_failed) context.exitCode = 1;
    if (m_device) {
        rhi::waitIdle(m_device);
        m_shaders.stop();
        m_uiRenderer.shutdown();
        m_shapes.shutdown();
        rhi::destroyDevice(m_device);
        m_device = nullptr;
    }
}

void SandboxApp::startDemo(u32 index) {
    stopDemo();
    const DemoInfo& info = demos()[index];
    m_context.exitRequested = false;
    m_demo = info.create();
    m_demoIndex = index;
    if (!m_demo->onStart(m_context)) {
        NT_LOG_ERROR(kLog, "Demo '%s' failed to start", info.name);
        info.destroy(m_demo);
        m_demo = nullptr;
    } else {
        NT_LOG_INFO(kLog, "Started demo '%s'", info.name);
        m_selector.select(index); // the selector reopens on this demo
    }
    updateWindowTitle();
}

void SandboxApp::stopDemo() {
    if (!m_demo) {
        return;
    }
    rhi::waitIdle(m_device); // the demo may own GPU resources still in use
    m_demo->onStop(m_context);
    demos()[m_demoIndex].destroy(m_demo);
    m_demo = nullptr;
    m_context.uiScale = 1.0f;
    m_ui.setStyle(ui::Style::dark());
    NT_LOG_INFO(kLog, "Returned to the demo selector");
    updateWindowTitle();
}

void SandboxApp::updateWindowTitle() {
    if (!m_app) {
        return;
    }
    char title[128];
    if (m_demo) {
        formatString(title, sizeof(title), "Nothonics Sandbox \xE2\x80\x94 %s", demos()[m_demoIndex].name);
    } else {
        formatString(title, sizeof(title), "Nothonics Sandbox");
    }
    platform::setWindowTitle(m_app->window, title);
}

void SandboxApp::toggleProfiling() {
    m_profiler.open = true;
    if (profiler::isCapturing()) m_profiler.stop();
    else m_profiler.start();
}

void SandboxApp::buildUi(f64 deltaSeconds) {
    m_ui.setScale(platform::windowDpiScale(m_app->window) * m_context.uiScale * clamp(gUiScale.get(), 0.5f, 4.0f));
    m_ui.navigateWithGamepad(deltaSeconds);
    m_ui.beginFrame({static_cast<f32>(m_context.extent.width), static_cast<f32>(m_context.extent.height)}, deltaSeconds);
    if (m_demo) m_demo->onUi(m_context, m_ui);
    else m_selector.draw(m_ui, {static_cast<f32>(m_context.extent.width), static_cast<f32>(m_context.extent.height)}, static_cast<f32>(deltaSeconds));
    if (m_showStats) {
        char size[64];
        formatString(size, sizeof(size), "%u x %u, %s", m_context.extent.width, m_context.extent.height, rhi::deviceInfo(m_device).adapterName.cStr());
        const StringView lines[] = {size};
        m_stats.draw(m_ui, lines);
    }
    m_profiler.draw(m_ui);
    m_console.draw(m_ui);
    m_ui.endFrame();
}

void SandboxApp::onEvent(platform::AppContext& context, const platform::Event& event) {
    const bool pressed = event.type == platform::EventType::KeyDown && !event.key.repeat;
    if (pressed && event.key.key == platform::Key::Grave) {
        m_console.toggle();
        return;
    }
    if (m_ui.handleEvent(event)) return;
    if (pressed && event.key.key == platform::Key::F1) {
        m_showStats = !m_showStats;
        return;
    }
    // In the selector P is a letter to find demos with, and in a demo that takes letters too: there it needs Ctrl
    if (pressed && m_demo && event.key.key == platform::Key::P && (!m_demo->takesLetters() || (event.key.modifiers & platform::kModifierControl) != 0)) {
        toggleProfiling();
        return;
    }
    if (m_demo) {
        if (event.type == platform::EventType::KeyDown && event.key.key == platform::Key::Escape) {
            stopDemo();
            return;
        }
        m_demo->onEvent(m_context, event);
        return;
    }

    const DemoSelector::Action action = m_selector.onEvent(event);
    if (action.type == DemoSelector::Action::Type::Launch) {
        startDemo(action.demo);
    } else if (action.type == DemoSelector::Action::Type::Quit) {
        context.requestQuit();
    }
}

void SandboxApp::onFrame(platform::AppContext& context, f64 deltaSeconds) {
    NT_PROFILE_FUNCTION();
    jobs::runMainThreadJobs();
    if (m_requestedDemo != kMaxU32) startDemo(m_requestedDemo);
    m_requestedDemo = kMaxU32;

    if (m_smokeFrames > 0) {
        if ((m_demo || m_smokeSelector) && (m_framesShown >= m_smokeFrames || m_context.quitRequested || m_context.exitRequested)) {
            m_context.quitRequested = m_context.exitRequested = false;
            finishSmokeRun();
        }
        if (!m_demo && !m_smokeSelector) {
            context.requestQuit();
            return;
        }
        deltaSeconds = 1.0 / 60.0;
    }
    m_uiDelta += deltaSeconds;
    const bool waiting = m_smokeFrames > 0 && m_framesRefused > 0; // a smoke run shows every step it takes
    if (m_demo && !waiting) {
        m_demo->onUpdate(m_context, deltaSeconds);
        if (m_autorunSeconds > 0 && (m_autorunRemaining -= deltaSeconds) <= 0.0) {
            m_context.requestQuit();
        }
        if (m_smokeFrames == 0) {
            if (m_context.quitRequested) {
                context.requestQuit();
                return;
            }
            if (m_context.exitRequested) {
                stopDemo();
            }
        }
    } else if (!m_demo && !m_smokeSelector && unattended()) {
        context.requestQuit(); // it did not start
        return;
    }

    m_shaders.update();
    rhi::CommandList* commands = rhi::beginFrame(m_device);
    if (!commands) {
        // Minimized, or (the Web) waiting for the GPU
        if (m_framesRefused++ == 0) m_refusedSince = Instant::now();
        if (m_smokeFrames > 0 && m_refusedSince.elapsed().seconds() > 60.0) {
            NT_LOG_ERROR(kLog, "No frames can be shown");
            m_failed = true;
            m_smokeSelector = false;
            stopDemo();
        }
        return;
    }
    m_framesRefused = 0;
    m_context.extent = rhi::swapchainExtent(m_device);
    m_shapes.beginFrame();
    m_stats.frame(m_uiDelta);
    buildUi(m_uiDelta);
    m_uiDelta = 0.0;
    m_ui.updateWindow(context.window);
    m_uiRenderer.prepare(commands, m_ui.atlas());
    if (m_demo && m_demo->rendersScene()) {
        m_demo->onRenderScene(m_context, commands, rhi::swapchainTexture(m_device));
        const rhi::ColorAttachment over{rhi::swapchainView(m_device), rhi::LoadOp::Load, rhi::StoreOp::Store, {}};
        rhi::RenderingDesc pass;
        pass.colors = {&over, 1};
        pass.debugName = "Overlay";
        rhi::cmdBeginRendering(commands, pass);
    } else {
        rhi::cmdBeginSwapchainPass(commands, m_demo ? m_demo->clearColor() : colorFromSrgb8(14, 16, 24));
    }
    if (m_demo) m_demo->onRender(m_context, commands);
    m_uiRenderer.render(commands, m_ui.drawList(), m_context.extent);
    rhi::cmdEndPass(commands);
    if (!m_demo || !m_demo->loading()) ++m_framesShown;
    else if (m_smokeFrames > 0 && ++m_framesLoading > 100000) m_failed = true, m_framesShown = m_smokeFrames; // its files never come
#if !defined(__wasm__)
    if ((m_demo || m_smokeSelector) && !m_pictures.empty() && (m_framesShown == m_smokeFrames || (gPictureEvery.get() > 0 && m_framesShown % gPictureEvery.get() == 0 && (!m_demo || !m_demo->loading())))) {
        render::TextureCapture capture;
        capture.start(m_device, commands, rhi::swapchainTexture(m_device), rhi::ResourceState::ColorAttachment);
        rhi::endFrame(m_device);
        rhi::waitIdle(m_device);
        render::Image image;
        String path = m_pictures;
        path.appendFormat("/%s", m_demo ? demos()[m_demoIndex].name : "Selector");
        if (m_framesShown != m_smokeFrames) path.appendFormat("-%u", m_framesShown);
        path.append(".png");
        platform::createDirectory(m_pictures.cStr());
        if (!capture.poll(image) || !render::writePng(path.cStr(), image)) NT_LOG_WARNING(kLog, "Could not save %s", path.cStr());
        return;
    }
#endif
    rhi::endFrame(m_device);
    profiler::frameMark();
    if (gMeasure.get() && m_smokeFrames > 0) {
        const u32 frames = min(m_smokeFrames / 2, 200u);
        if (m_framesShown == m_smokeFrames - frames && !profiler::isCapturing()) profiler::startCapture();
        if (m_framesShown == m_smokeFrames && profiler::isCapturing()) {
            const profiler::Capture capture = profiler::stopCapture();
            NT_LOG_INFO(kLog, "%.2f ms per frame", capture.duration.milliseconds() / frames);
            const Array<profiler::ZoneStatistics> zones = capture.zoneStatistics();
            for (u32 i = 0; i < min(zones.size(), 30u); ++i) NT_LOG_INFO(kLog, "%8.3f ms %6.1f times: %s", zones[i].total.milliseconds() / frames, static_cast<f64>(zones[i].count) / frames, String(zones[i].name).cStr());
        }
    }
}

} // namespace sandbox
