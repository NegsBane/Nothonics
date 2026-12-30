#include "MotionGuard.h"

#include <Nothonics/Platform/Application.h>
#include <Nothonics/Platform/Gamepad.h>
#include <Nothonics/Platform/Window.h>
#include <Nothonics/Test/Test.h>

#if NT_PLATFORM_WINDOWS
    #include <windows.h>
#endif

using namespace nt;
using namespace nt::platform;

// What a held mouse reports, 60 times a second, through the guard: what goes on to the game, and the largest of it
namespace {
struct Guarded {
    internal::MotionGuard guard;
    f64 time = 10.0;
    f32 sum = 0.0f, most = 0.0f;
    u32 passed = 0;
    void report(f32 dx, f64 after = 1.0 / 60.0) {
        time += after;
        f32 x = dx, y = 0.0f;
        if (!guard.pass(time, x, y)) return;
        sum += x, most = max(most, abs(x)), ++passed;
    }
};
} // namespace

// One report of hundreds of counts in the middle of a slow movement never happened: a browser's hidden pointer was put back
NT_TEST(Input, AJumpOfAHeldMouseIsDropped) {
    Guarded mouse;
    for (u32 i = 0; i < 20; ++i) mouse.report(6.0f);
    mouse.report(640.0f);
    for (u32 i = 0; i < 20; ++i) mouse.report(6.0f);
    mouse.report(-900.0f); // the other way, as when the pointer is put back
    for (u32 i = 0; i < 20; ++i) mouse.report(6.0f);
    NT_EXPECT_NEAR(mouse.sum, 60.0f * 6.0f, 0.01f);
    NT_EXPECT_NEAR(mouse.most, 6.0f, 0.01f);
    NT_EXPECT_EQ(mouse.guard.dropped(), 2u);
    // The very first report after the mouse was taken can be one too
    mouse.guard.reset();
    mouse.report(700.0f);
    mouse.report(3.0f);
    NT_EXPECT_NEAR(mouse.sum, 60.0f * 6.0f + 3.0f, 0.01f);
}

// A hand that turns fast speeds up over a few reports: all of it goes on, and nothing waits
NT_TEST(Input, AFastTurnOfTheMousePasses) {
    const f32 flick[] = {4, 30, 150, 420, 900, 1400, 1100, 500, 120, 20, 3};
    Guarded mouse;
    f32 all = 0.0f;
    for (const f32 counts : flick) mouse.report(counts), all += counts;
    NT_EXPECT_NEAR(mouse.sum, all, 0.01f);
    NT_EXPECT_EQ(mouse.passed, 11u);
    // From rest at once, as with few frames a second: the first report waits for the second, and both go on
    Guarded slow;
    slow.report(2.0f, 1.0 / 30.0), slow.report(700.0f, 1.0 / 30.0);
    NT_EXPECT_NEAR(slow.sum, 2.0f, 0.01f);
    slow.report(1500.0f, 1.0 / 30.0), slow.report(900.0f, 1.0 / 30.0), slow.report(-800.0f, 1.0 / 30.0); // and back
    NT_EXPECT_NEAR(slow.sum, 2.0f + 700.0f + 1500.0f + 900.0f - 800.0f, 0.01f);
    NT_EXPECT_EQ(slow.guard.dropped(), 0u);
    // A mouse that reports a thousand times a second, as on a desktop: nothing of the fastest hand is held back
    Guarded fine;
    all = 0.0f;
    for (u32 i = 0; i < 400; ++i) {
        const f32 counts = 260.0f * sin(kPi * static_cast<f32>(i) / 400.0f); // up to 4 m/s at 1600 counts an inch
        fine.report(counts, 0.001), all += counts;
    }
    NT_EXPECT_NEAR(fine.sum, all, 0.5f);
    NT_EXPECT_EQ(fine.guard.dropped(), 0u);
}

// After the program hung, one report holds all that the hand did in the meantime: the view does not leap there
NT_TEST(Input, WhatPiledUpWhileTheProgramHungIsDropped) {
    Guarded mouse;
    for (u32 i = 0; i < 30; ++i) mouse.report(25.0f);
    mouse.report(1200.0f, 0.8);
    for (u32 i = 0; i < 30; ++i) mouse.report(25.0f);
    NT_EXPECT_NEAR(mouse.sum, 60.0f * 25.0f, 0.01f);
    // Positions of a remote desktop are in large units: they go on, but a jump when it connects again does not
    Guarded remote;
    for (u32 i = 0; i < 30; ++i) remote.report(i % 10 < 5 ? 450.0f : -450.0f);
    NT_EXPECT_NEAR(remote.sum, 0.0f, 0.01f);
    NT_EXPECT_EQ(remote.guard.dropped(), 0u);
    remote.report(30000.0f), remote.report(450.0f);
    NT_EXPECT_NEAR(remote.sum, 450.0f, 0.01f);
}

NT_TEST(Input, KeyNamesAndDeadZone) {
    NT_EXPECT(StringView(keyName(Key::A)) == "A");
    NT_EXPECT(StringView(keyName(Key::NumpadEnter)) == "Numpad Enter");
    NT_EXPECT(StringView(keyName(Key::Count)) == "Unknown");

    f32 x = 0.1f, y = 0.05f;
    applyRadialDeadZone(x, y, 0.15f);
    NT_EXPECT(x == 0.0f && y == 0.0f);
    x = 1.0f;
    y = 0.0f;
    applyRadialDeadZone(x, y, 0.15f);
    NT_EXPECT_NEAR(x, 1.0, 1e-6);
    x = 0.575f; // halfway between the dead zone and the edge
    y = 0.0f;
    applyRadialDeadZone(x, y, 0.15f);
    NT_EXPECT_NEAR(x, 0.5, 1e-5);

    GamepadState state;
    NT_EXPECT(!gamepadState(kMaxGamepads, state));
    NT_EXPECT(!state.connected);
}

#if NT_PLATFORM_WINDOWS

namespace {

HWND hwndOf(Window* window) { return static_cast<HWND>(windowNativeHandles(window).window); }

// Pumps messages and returns the first event of `type` for `window` (others are dropped).
bool waitForEvent(Window* window, EventType type, Event& out) {
    for (int attempt = 0; attempt < 50; ++attempt) {
        pumpEvents();
        Event event;
        while (pollWindowEvent(window, event)) {
            if (event.type == type) {
                out = event;
                return true;
            }
        }
        Sleep(1);
    }
    return false;
}

void drain(Window* window) {
    pumpEvents();
    Event event;
    while (pollWindowEvent(window, event)) {
    }
}

} // namespace

NT_TEST(Window, MultipleWindowsAndModes) {
    const u32 before = windowCount();
    WindowDesc desc;
    desc.title = "Nothonics test A";
    desc.visible = false;
    Window* a = createWindow(desc);
    desc.title = "Nothonics test B";
    Window* b = createWindow(desc);
    NT_REQUIRE(a && b);
    NT_EXPECT_EQ(windowCount(), before + 2);
    NT_EXPECT(windowAt(before) == a && windowAt(before + 1) == b);
    drain(a);
    drain(b);

    // Each window queues only its own events.
    setWindowFramebufferSize(a, 640, 360);
    Event event;
    NT_REQUIRE(waitForEvent(a, EventType::Resized, event));
    NT_EXPECT(event.window == a);
    NT_EXPECT_EQ(event.resize.width, 640u);
    NT_EXPECT_EQ(event.resize.height, 360u);
    NT_EXPECT_EQ(windowFramebufferSize(a).width, 640u);
    pumpEvents();
    NT_EXPECT(!pollWindowEvent(b, event) || event.type != EventType::Resized);

    // Fullscreen covers the monitor; windowed restores the previous size.
    showWindow(a);
    setWindowMode(a, WindowMode::Fullscreen);
    NT_EXPECT(windowMode(a) == WindowMode::Fullscreen);
    NT_REQUIRE(waitForEvent(a, EventType::FullscreenChanged, event));
    NT_EXPECT(event.fullscreen);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoW(MonitorFromWindow(hwndOf(a), MONITOR_DEFAULTTONEAREST), &monitor);
    drain(a);
    NT_EXPECT_EQ(windowFramebufferSize(a).width, static_cast<u32>(monitor.rcMonitor.right - monitor.rcMonitor.left));
    setWindowMode(a, WindowMode::Windowed);
    drain(a);
    NT_EXPECT_EQ(windowFramebufferSize(a).width, 640u);
    NT_EXPECT_EQ(windowFramebufferSize(a).height, 360u);
    NT_EXPECT((GetWindowLongPtrW(hwndOf(a), GWL_STYLE) & WS_CAPTION) == WS_CAPTION);

    // Borderless keeps the client size and drops the frame.
    setWindowMode(a, WindowMode::Borderless);
    drain(a);
    NT_EXPECT((GetWindowLongPtrW(hwndOf(a), GWL_STYLE) & WS_CAPTION) == 0);
    NT_EXPECT_EQ(windowFramebufferSize(a).width, 640u);
    setWindowMode(a, WindowMode::Windowed);

    // Cursor state is per window.
    setCursorShape(a, CursorShape::Hand);
    setCursorMode(a, CursorMode::Hidden);
    NT_EXPECT(cursorMode(a) == CursorMode::Hidden);
    NT_EXPECT(cursorMode(b) == CursorMode::Normal);
    setCursorMode(a, CursorMode::Normal);

    destroyWindow(b);
    NT_EXPECT_EQ(windowCount(), before + 1);
    destroyWindow(a);
    NT_EXPECT_EQ(windowCount(), before);
}

NT_TEST(Window, TextInputAndClipboard) {
    WindowDesc desc;
    desc.title = "Nothonics text test";
    desc.visible = false;
    Window* window = createWindow(desc);
    NT_REQUIRE(window);
    drain(window);
    HWND hwnd = hwndOf(window);

    // Characters are ignored until text input starts.
    SendMessageW(hwnd, WM_CHAR, L'x', 0);
    Event event;
    pumpEvents();
    bool sawText = false;
    while (pollWindowEvent(window, event)) sawText = sawText || event.type == EventType::TextInput;
    NT_EXPECT(!sawText);

    startTextInput(window);
    NT_EXPECT(textInputActive(window));
    SendMessageW(hwnd, WM_CHAR, 0x00E9, 0); // é
    SendMessageW(hwnd, WM_CHAR, 0xD834, 0); // U+1D11E (musical G clef) as a surrogate pair
    SendMessageW(hwnd, WM_CHAR, 0xDD1E, 0);
    SendMessageW(hwnd, WM_CHAR, 0x0008, 0); // Backspace is a key, not text
    u32 codepoints[4] = {};
    String utf8;
    u32 count = 0;
    pumpEvents();
    while (pollWindowEvent(window, event)) {
        if (event.type == EventType::TextInput && count < 4) {
            codepoints[count++] = event.text.codepoint;
            utf8.append(event.text.utf8);
        }
    }
    NT_EXPECT_EQ(count, 2u);
    NT_EXPECT_EQ(codepoints[0], 0xE9u);
    NT_EXPECT_EQ(codepoints[1], 0x1D11Eu);
    NT_EXPECT(utf8 == "\xC3\xA9\xF0\x9D\x84\x9E");
    setTextInputArea(window, 10, 20, 200, 30);
    stopTextInput(window);
    NT_EXPECT(!textInputActive(window));

    // Clipboard round trip (restoring the user's clipboard text afterwards).
    String saved;
    const bool hadText = clipboardText(saved);
    const char* sample = "Nothonics \xE2\x9C\x93 clipboard \xF0\x9D\x84\x9E";
    NT_REQUIRE(setClipboardText(sample));
    String read;
    NT_EXPECT(clipboardText(read));
    NT_EXPECT(read == sample);
    if (hadText) {
        setClipboardText(saved.cStr());
    }
    destroyWindow(window);
}

NT_TEST(Window, EmbeddedChildWindow) {
    WindowDesc hostDesc;
    hostDesc.title = "Nothonics host";
    hostDesc.visible = false;
    Window* host = createWindow(hostDesc);
    NT_REQUIRE(host);
    WindowDesc childDesc;
    childDesc.parent = hwndOf(host);
    childDesc.width = 320;
    childDesc.height = 200;
    childDesc.visible = true;
    Window* child = createWindow(childDesc);
    NT_REQUIRE(child);
    NT_EXPECT(GetParent(hwndOf(child)) == hwndOf(host));
    NT_EXPECT_EQ(windowFramebufferSize(child).width, 320u);
    NT_EXPECT_EQ(windowFramebufferSize(child).height, 200u);
    drain(child);
    setWindowFramebufferSize(child, 400, 300); // the host resizes its view
    Event event;
    NT_EXPECT(waitForEvent(child, EventType::Resized, event));
    NT_EXPECT_EQ(event.resize.width, 400u);
    destroyWindow(child);
    destroyWindow(host);
}

namespace {

class CountingApp : public Application {
public:
    u32 frames = 0;
    bool initialized = false;
    bool shutDown = false;
    bool sawClose = false;

    bool onInit(AppContext& context) override {
        initialized = context.window != nullptr;
        return true;
    }
    void onEvent(AppContext&, const Event& event) override { sawClose = sawClose || event.type == EventType::CloseRequested; }
    void onFrame(AppContext&, f64 deltaSeconds) override {
        frames += deltaSeconds >= 0.0 ? 1 : 0;
    }
    void onShutdown(AppContext&) override { shutDown = true; }
};

} // namespace

NT_TEST(Application, SteppedByHost) {
    CountingApp app;
    AppDesc desc;
    desc.window.title = "Nothonics stepped app";
    desc.window.visible = false;
    NT_REQUIRE(beginApplication(app, desc));
    NT_EXPECT(app.initialized);
    NT_EXPECT(applicationContext() != nullptr);
    CountingApp second;
    NT_EXPECT(!beginApplication(second, desc)); // one at a time
    for (int i = 0; i < 3; ++i) {
        NT_EXPECT(tickApplication());
    }
    NT_EXPECT_EQ(app.frames, 3u);
    PostMessageW(hwndOf(applicationContext()->window), WM_CLOSE, 0, 0);
    NT_EXPECT(!tickApplication()); // the close request ends the run
    NT_EXPECT(app.sawClose);
    endApplication();
    NT_EXPECT(app.shutDown);
    NT_EXPECT(applicationContext() == nullptr);
}

#endif

// --- Embedding (both platforms) ----------------------------------------------------------------

#include <Nothonics/Platform/Embedding.h>

namespace {

u32 g_embeddedFrames = 0;
bool g_embeddedShutdown = false;

class EmbeddedTestApp : public Application {
public:
    bool onInit(AppContext&) override { return true; }
    void onFrame(AppContext&, f64) override { ++g_embeddedFrames; }
    void onShutdown(AppContext&) override { g_embeddedShutdown = true; }
};

} // namespace

NT_EMBEDDABLE_APPLICATION(EmbeddedTestApp)

NT_TEST(Embedding, CInterface) {
    g_embeddedFrames = 0;
    NT_REQUIRE(ntEmbedStart(nullptr, 300, 150) == 1);
    NT_EXPECT(ntEmbedStart(nullptr, 300, 150) == 0); // already running
    NT_EXPECT(ntEmbedFrame() == 1);
    NT_EXPECT(ntEmbedFrame() == 1);
    NT_EXPECT_EQ(g_embeddedFrames, 2u);
    ntEmbedResize(200, 100);
    NT_EXPECT(ntEmbedSetCVar("no.such.cvar", "1") == 0);
    ntEmbedStop();
    NT_EXPECT(g_embeddedShutdown);
    NT_EXPECT(ntEmbedFrame() == 0);
}

#if NT_PLATFORM_WEB

    #include "Web/WebImports.h"

extern "C" {
NT_WEB_IMPORT(testEvent) void ntJsTestEvent(int handle, int kind, int a, int b);
}

namespace {
int handleOf(Window* window) { return static_cast<int>(reinterpret_cast<uptr>(windowNativeHandles(window).window)); }
} // namespace

NT_ASYNC_TEST(Window, WebCanvasEvents) {
    static Window* window = nullptr;
    if (step == 0) {
        WindowDesc desc;
        desc.width = 320;
        desc.height = 200;
        window = createWindow(desc);
        NT_REQUIRE_ASYNC(window != nullptr);
        NT_EXPECT_EQ(windowCount(), 1u);
        return false;
    }
    if (windowFramebufferSize(window).width == 0 && step < 1000) {
        return false; // the initial size arrives from the browser
    }
    const f32 dpr = windowDpiScale(window);
    NT_EXPECT(dpr > 0.0f);
    NT_EXPECT_EQ(windowFramebufferSize(window).width, static_cast<u32>(320.0f * dpr + 0.5f));

    Event event;
    while (pollWindowEvent(window, event)) {
    }
    const int handle = handleOf(window);
    ntJsTestEvent(handle, 1, static_cast<int>(Key::W), 0);
    ntJsTestEvent(handle, 2, static_cast<int>(Key::W), 0);
    ntJsTestEvent(handle, 3, 10, 20);
    ntJsTestEvent(handle, 4, 10, 20);
    ntJsTestEvent(handle, 5, 10, 20);
    ntJsTestEvent(handle, 6, -100, 0);
    ntJsTestEvent(handle, 10, 30, 40);
    u32 seen = 0;
    while (pollWindowEvent(window, event)) {
        NT_EXPECT(event.window == window);
        switch (event.type) {
        case EventType::KeyDown: seen |= event.key.key == Key::W ? 1u : 0u; break;
        case EventType::KeyUp: seen |= event.key.key == Key::W ? 2u : 0u; break;
        case EventType::MouseMove: seen |= event.mouseMove.x == static_cast<i32>(10 * dpr) ? 4u : 0u; break;
        case EventType::MouseRawMotion: seen |= event.mouseMotion.dx == 3.0f && event.mouseMotion.dy == -2.0f ? 8u : 0u; break;
        case EventType::MouseButtonDown: seen |= event.mouseButton.button == MouseButton::Right ? 16u : 0u; break;
        case EventType::MouseButtonUp: seen |= 32u; break;
        case EventType::MouseWheel: seen |= event.mouseWheel.delta == 1.0f ? 64u : 0u; break;
        case EventType::TouchBegin: seen |= event.touch.id == 7 ? 128u : 0u; break;
        default: break;
        }
    }
    NT_EXPECT_EQ(seen, 255u);

    // Text input through the hidden textarea, including IME composition.
    startTextInput(window);
    setTextInputArea(window, 10, 10, 100, 20);
    ntJsTestEvent(handle, 7, 0xE9, 0);
    ntJsTestEvent(handle, 8, 0, 0);
    ntJsTestEvent(handle, 9, 0, 0);
    String typed;
    bool sawComposition = false;
    bool sawCompositionEnd = false;
    while (pollWindowEvent(window, event)) {
        if (event.type == EventType::TextInput) typed.append(event.text.utf8);
        if (event.type == EventType::TextComposition) {
            if (StringView(event.composition.text) == "\xE3\x81\xAB\xE3\x81\xBB") sawComposition = true;
            if (event.composition.text[0] == '\0') sawCompositionEnd = true;
        }
    }
    NT_EXPECT(typed == "\xC3\xA9\xE6\x97\xA5\xE6\x9C\xAC"); // é日本
    NT_EXPECT(sawComposition && sawCompositionEnd);
    stopTextInput(window);
    ntJsTestEvent(handle, 7, 'x', 0); // ignored while text input is off
    bool sawText = false;
    while (pollWindowEvent(window, event)) sawText = sawText || event.type == EventType::TextInput;
    NT_EXPECT(!sawText);

    NT_EXPECT(setClipboardText("from the engine"));
    String clip;
    NT_EXPECT(clipboardText(clip));
    NT_EXPECT(clip == "from the engine");

    // Pointer lock and fullscreen need a real user gesture; the requests must still be safe.
    setCursorShape(window, CursorShape::Crosshair);
    setCursorMode(window, CursorMode::Locked);
    NT_EXPECT(cursorMode(window) == CursorMode::Locked);
    setCursorMode(window, CursorMode::Normal);
    setWindowMode(window, WindowMode::Fullscreen);
    setWindowMode(window, WindowMode::Windowed);

    GamepadState pad;
    pumpEvents(); // polls navigator.getGamepads()
    NT_EXPECT(!gamepadState(0, pad) || pad.connected);

    destroyWindow(window);
    NT_EXPECT_EQ(windowCount(), 0u);
    return true;
}

#endif
