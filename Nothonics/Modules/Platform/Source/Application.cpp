#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Core/WebHost.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/Time.h>

namespace nt::platform {
namespace {

struct Running {
    Application* application = nullptr;
    AppContext context;
    Instant previous{};
    bool active = false;
};

Running g_running;

} // namespace

bool beginApplication(Application& application, const AppDesc& desc) {
    if (g_running.active) {
        NT_LOG_ERROR("Platform", "beginApplication: an application is already running");
        return false;
    }
    initializePlatform();

    g_running = Running{};
    g_running.application = &application;
    // Created hidden and shown once the application has initialized, so no blank window appears
    // during startup.
    WindowDesc windowDesc = desc.window;
    windowDesc.visible = false;
    g_running.context.window = createWindow(windowDesc);
    if (!g_running.context.window) {
        NT_LOG_FATAL("Platform", "Failed to create the main window");
        return false;
    }
    if (!application.onInit(g_running.context)) {
        NT_LOG_FATAL("Platform", "Application failed to initialize");
        application.onShutdown(g_running.context);
        destroyWindow(g_running.context.window);
        g_running = Running{};
        return false;
    }
    if (desc.window.visible) {
        showWindow(g_running.context.window);
    }
    g_running.previous = Instant::now();
    g_running.active = true;
    return true;
}

bool tickApplication() {
    if (!g_running.active) {
        return false;
    }
    Application& application = *g_running.application;
    AppContext& context = g_running.context;

    pumpEvents();
    // Every window's events (in window order), then device events.
    for (u32 i = 0; i < windowCount(); ++i) {
        Window* window = windowAt(i);
        Event event;
        while (pollWindowEvent(window, event)) {
            context.stayOpen = false;
            application.onEvent(context, event);
            if (event.type == EventType::CloseRequested && window == context.window && !context.stayOpen) {
                context.requestQuit();
            }
            if (windowAt(i) != window) {
                break; // the application destroyed this window while handling its event
            }
        }
    }
    Event deviceEvent;
    while (pollDeviceEvent(deviceEvent)) {
        application.onEvent(context, deviceEvent);
    }
    pollAsyncIo();
    if (context.quitRequested) {
        return false;
    }

    const Instant now = Instant::now();
    const f64 deltaSeconds = static_cast<f64>((now - g_running.previous).nanoseconds) * 1e-9;
    g_running.previous = now;
    application.onFrame(context, deltaSeconds);
    return !context.quitRequested;
}

int endApplication() {
    if (!g_running.active) {
        return 0;
    }
    g_running.application->onShutdown(g_running.context);
    const int exitCode = g_running.context.exitCode;
    destroyWindow(g_running.context.window);
    g_running = Running{};
    return exitCode;
}

AppContext* applicationContext() { return g_running.active ? &g_running.context : nullptr; }

#if NT_PLATFORM_WEB

namespace {
bool webFrame(f64, void*) {
    if (tickApplication()) {
        return true;
    }
    web::exitProgram(endApplication());
    return false;
}
} // namespace

int runApplication(Application& application, const AppDesc& desc) {
    if (!beginApplication(application, desc)) {
        return 1;
    }
    web::runFrameLoop(&webFrame, nullptr); // does not return
}

#else

int runApplication(Application& application, const AppDesc& desc) {
    if (!beginApplication(application, desc)) {
        return 1;
    }
    while (tickApplication()) {
        if (windowIsMinimized(g_running.context.window)) {
            sleepSeconds(0.01); // nothing to present; don't spin
        }
    }
    return endApplication();
}

#endif

} // namespace nt::platform
