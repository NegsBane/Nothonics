#pragma once

#include <Nothonics/Core/Types.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/Platform/Window.h>

namespace nt::platform {

struct AppContext {
    Window* window = nullptr; // the main window
    bool quitRequested = false;
    int exitCode = 0; // of the program; may be set until onShutdown returns

    bool stayOpen = false; // set while handling a CloseRequested of the main window: the program goes on

    void requestQuit() { quitRequested = true; }
};

// An application driven by the platform layer. The engine never owns a blocking loop:
// the platform calls onFrame once per display frame (a native loop on desktop,
// requestAnimationFrame on the Web, or the host program when embedded).
class Application {
public:
    virtual ~Application() = default;

    // Return false to abort startup.
    virtual bool onInit(AppContext& context) = 0;
    // Events from every window (event.window says which) and device events (window is null).
    // A CloseRequested from the main window ends the run after this returns, unless context.stayOpen.
    virtual void onEvent(AppContext& context, const Event& event) {
        NT_UNUSED(context);
        NT_UNUSED(event);
    }
    virtual void onFrame(AppContext& context, f64 deltaSeconds) = 0;
    virtual void onShutdown(AppContext& context) { NT_UNUSED(context); }
};

struct AppDesc {
    WindowDesc window;
};

// Sets up the platform, creates the main window and runs the application until it quits.
// Returns the process exit code: AppContext::exitCode, or 1 if the start failed. On the Web it does not return: frames continue from
// requestAnimationFrame and the page receives the exit code when the application quits.
int runApplication(Application& application, const AppDesc& desc);

// The same run, one step at a time, for a host that owns the loop (an editor embedding the engine
// in its own window: set AppDesc::window.parent). One application at a time.
//   if (beginApplication(app, desc)) { while (tickApplication()) { ... } endApplication(); }
// beginApplication returns false (having cleaned up) if the window or onInit fails.
bool beginApplication(Application& application, const AppDesc& desc);
// One frame: pumps OS events, delivers them, publishes async IO and calls onFrame. Returns false
// once the application has asked to quit; then call endApplication.
bool tickApplication();
int endApplication(); // returns AppContext::exitCode
// The running application's context, or null.
AppContext* applicationContext();

// Process-wide platform setup (DPI awareness, console, log and assert hooks). Called by
// beginApplication.
void initializePlatform();

// For programs without a window, such as servers: whether somebody wants it to end, with Ctrl+C, by closing the console, or by
// shutting down the computer. From the first call on that does not happen by itself; there are a few seconds to save things.
bool stopRequested();

} // namespace nt::platform
