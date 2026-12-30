// Windows on the Web are canvases. The loader (Features/40-window.js) listens to the DOM and calls
// the nt_web_* exports below, which queue events; pumpEvents only polls gamepads.

#include "../MotionGuard.h"
#include "../PlatformInternal.h"
#include "WebImports.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Platform/Gamepad.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Platform/Window.h>

extern "C" {
// Binds a canvas (by element id, else the loader's canvas option, else the first <canvas>, else a
// new one sized width x height CSS pixels). Returns a handle > 0, or 0.
NT_WEB_IMPORT(canvasCreate) int ntJsCanvasCreate(const char* id, nt::usize idLength, nt::u32 width, nt::u32 height,
                                                 int visible);
NT_WEB_IMPORT(canvasDestroy) void ntJsCanvasDestroy(int handle);
NT_WEB_IMPORT(canvasSetTitle) void ntJsCanvasSetTitle(int handle, const char* title, nt::usize length);
NT_WEB_IMPORT(setPageIcon) void ntJsSetPageIcon(const nt::u8* pixels, nt::u32 width, nt::u32 height);
NT_WEB_IMPORT(canvasSetVisible) void ntJsCanvasSetVisible(int handle, int visible);
NT_WEB_IMPORT(canvasSetSize) void ntJsCanvasSetSize(int handle, nt::u32 width, nt::u32 height);
NT_WEB_IMPORT(canvasFocus) void ntJsCanvasFocus(int handle);
NT_WEB_IMPORT(canvasSetCursor) void ntJsCanvasSetCursor(int handle, int shape, int mode);
NT_WEB_IMPORT(canvasSetFullscreen) void ntJsCanvasSetFullscreen(int handle, int fullscreen);
NT_WEB_IMPORT(textInput) void ntJsTextInput(int handle, int enable, int x, int y, int width, int height);
NT_WEB_IMPORT(clipboardWrite) void ntJsClipboardWrite(const char* text, nt::usize length);
NT_WEB_IMPORT(clipboardRead) nt::usize ntJsClipboardRead(char* buffer, nt::usize capacity);
// Fills `values` with 4 slots of {connected, buttons, 6 axes (floats as bits)} and writes names.
NT_WEB_IMPORT(gamepadsPoll) void ntJsGamepadsPoll(nt::f32* values, char* names, nt::u32 nameCapacity);
NT_WEB_IMPORT(gamepadRumble) int ntJsGamepadRumble(nt::u32 index, nt::f32 low, nt::f32 high);
}

namespace nt::platform {

class Window {
public:
    static constexpr u32 kEventCapacity = 512;
    static constexpr u32 kCompositionBuffers = 8;

    int handle = 0;
    Window* next = nullptr;
    Extent2D size{};
    f32 dpiScale = 1.0f;
    bool focused = false;
    bool hidden = false;
    WindowMode mode = WindowMode::Windowed;
    CursorShape cursorShape = CursorShape::Arrow;
    CursorMode cursorMode = CursorMode::Normal;
    bool textInput = false;
    i32 textArea[4] = {};
    String compositions[kCompositionBuffers];
    u32 nextComposition = 0;
    static constexpr u32 kDropBuffers = 4;
    Array<String> drops[kDropBuffers]; // events point into them
    u32 nextDrop = 0;

    internal::MotionGuard motion; // of the held mouse: reports that cannot be true do not go on

    Event events[kEventCapacity] = {};
    u32 eventHead = 0;
    u32 eventCount = 0;

    void push(Event event) {
        event.window = this;
        if (eventCount < kEventCapacity) {
            events[(eventHead + eventCount) % kEventCapacity] = event;
            ++eventCount;
        }
    }
    void push(EventType type) {
        Event event{};
        event.type = type;
        push(event);
    }
};

namespace {

Window* g_windows = nullptr;

Window* findWindow(int handle) {
    for (Window* window = g_windows; window; window = window->next) {
        if (window->handle == handle) return window;
    }
    return nullptr;
}

void applyCursor(Window* window) {
    ntJsCanvasSetCursor(window->handle, static_cast<int>(window->cursorShape), static_cast<int>(window->cursorMode));
}

} // namespace

Window* createWindow(const WindowDesc& desc) {
    const char* id = static_cast<const char*>(desc.parent);
    const int handle = ntJsCanvasCreate(id, id ? StringView(id).size() : 0, desc.width, desc.height, desc.visible ? 1 : 0);
    if (handle <= 0) {
        return nullptr;
    }
    Window* window = newObject<Window>(heapAllocator());
    window->handle = handle;
    Window** link = &g_windows;
    while (*link) link = &(*link)->next;
    *link = window;
    if (desc.title && window == g_windows) {
        ntJsCanvasSetTitle(handle, desc.title, StringView(desc.title).size());
    }
    // The loader reports the initial size (and DPI) through nt_web_resize during canvasCreate.
    return window;
}

void destroyWindow(Window* window) {
    if (!window) {
        return;
    }
    for (Window** link = &g_windows; *link; link = &(*link)->next) {
        if (*link == window) {
            *link = window->next;
            break;
        }
    }
    ntJsCanvasDestroy(window->handle);
    deleteObject(heapAllocator(), window);
}

u32 windowCount() {
    u32 count = 0;
    for (Window* window = g_windows; window; window = window->next) ++count;
    return count;
}

Window* windowAt(u32 index) {
    Window* window = g_windows;
    for (; window && index > 0; --index) window = window->next;
    return window;
}

void setWindowTitle(Window* window, const char* utf8Title) {
    ntJsCanvasSetTitle(window->handle, utf8Title, StringView(utf8Title).size());
}
void setWindowIcon(Window*, const u8* pixels, u32 width, u32 height) { ntJsSetPageIcon(pixels, width, height); }
void showWindow(Window* window) { ntJsCanvasSetVisible(window->handle, 1); }
void hideWindow(Window* window) { ntJsCanvasSetVisible(window->handle, 0); }
Extent2D windowFramebufferSize(const Window* window) { return window->hidden ? Extent2D{} : window->size; }
void setWindowFramebufferSize(Window* window, u32 width, u32 height) { ntJsCanvasSetSize(window->handle, width, height); }
void setWindowPosition(Window*, i32, i32) {} // the page lays the canvas out
f32 windowDpiScale(const Window* window) { return window->dpiScale; }
bool windowIsMinimized(const Window* window) { return window->hidden; }
bool windowHasFocus(const Window* window) { return window->focused; }
void minimizeWindow(Window*) {}
void maximizeWindow(Window* window) { setWindowMode(window, WindowMode::Fullscreen); }
void restoreWindow(Window* window) { setWindowMode(window, WindowMode::Windowed); }
void focusWindow(Window* window) { ntJsCanvasFocus(window->handle); }

NativeWindowHandles windowNativeHandles(const Window* window) {
    // The canvas handle, which the WebGPU backend passes back to the loader.
    return NativeWindowHandles{nullptr, reinterpret_cast<void*>(static_cast<uptr>(window->handle))};
}

void setWindowMode(Window* window, WindowMode mode) {
    if (mode == window->mode) {
        return;
    }
    // The browser enters fullscreen only from a user gesture: the loader asks at once and again
    // on the next click or key press; FullscreenChanged reports when it actually happens.
    if (mode == WindowMode::Fullscreen || window->mode == WindowMode::Fullscreen) {
        ntJsCanvasSetFullscreen(window->handle, mode == WindowMode::Fullscreen ? 1 : 0);
    }
    window->mode = mode;
}

WindowMode windowMode(const Window* window) { return window->mode; }

void setCursorShape(Window* window, CursorShape shape) {
    window->cursorShape = shape;
    applyCursor(window);
}

void setCursorMode(Window* window, CursorMode mode) {
    if (mode != window->cursorMode) window->motion.reset();
    window->cursorMode = mode;
    applyCursor(window);
}

CursorMode cursorMode(const Window* window) { return window->cursorMode; }
void setCursorPosition(Window*, i32, i32) {} // browsers do not allow moving the cursor

void startTextInput(Window* window) {
    window->textInput = true;
    ntJsTextInput(window->handle, 1, window->textArea[0], window->textArea[1], window->textArea[2], window->textArea[3]);
}

void stopTextInput(Window* window) {
    window->textInput = false;
    ntJsTextInput(window->handle, 0, 0, 0, 0, 0);
}

bool textInputActive(const Window* window) { return window->textInput; }

void setTextInputArea(Window* window, i32 x, i32 y, i32 width, i32 height) {
    window->textArea[0] = x;
    window->textArea[1] = y;
    window->textArea[2] = width;
    window->textArea[3] = height;
    if (window->textInput) {
        ntJsTextInput(window->handle, 1, x, y, width, height);
    }
}

bool setClipboardText(const char* utf8Text) {
    ntJsClipboardWrite(utf8Text, StringView(utf8Text).size());
    return true;
}

bool clipboardText(String& out) {
    char buffer[1024];
    const usize length = ntJsClipboardRead(buffer, sizeof(buffer));
    if (length == kMaxUSize) {
        return false; // nothing known
    }
    out.clear();
    if (length < sizeof(buffer)) {
        out.append(StringView(buffer, length));
        return true;
    }
    char* large = static_cast<char*>(heapAllocator().allocate(length + 1, 1));
    ntJsClipboardRead(large, length + 1);
    out.append(StringView(large, length));
    heapAllocator().deallocate(large, length + 1, 1);
    return true;
}

void pumpEvents() {
    internal::updateGamepads();
    internal::updateAudio();
}

bool pollWindowEvent(Window* window, Event& event) {
    if (window->eventCount == 0) {
        return false;
    }
    event = window->events[window->eventHead];
    window->eventHead = (window->eventHead + 1) % Window::kEventCapacity;
    --window->eventCount;
    return true;
}

// --- Gamepads --------------------------------------------------------------------------------

namespace {
GamepadState g_gamepads[kMaxGamepads];
}

namespace internal {

void updateGamepads() {
    constexpr u32 kStride = 2 + static_cast<u32>(GamepadAxis::Count);
    f32 values[kMaxGamepads * kStride] = {};
    char names[kMaxGamepads * 64] = {};
    ntJsGamepadsPoll(values, names, 64);
    for (u32 i = 0; i < kMaxGamepads; ++i) {
        const f32* slot = values + i * kStride;
        const bool connected = slot[0] != 0.0f;
        GamepadState& state = g_gamepads[i];
        if (connected != state.connected) {
            Event event{};
            event.type = connected ? EventType::GamepadConnected : EventType::GamepadDisconnected;
            event.gamepad = i;
            pushDeviceEvent(event);
        }
        state.connected = connected;
        if (!connected) {
            state = GamepadState{};
            continue;
        }
        state.buttons = static_cast<u32>(slot[1]);
        for (u32 a = 0; a < static_cast<u32>(GamepadAxis::Count); ++a) {
            state.axes[a] = slot[2 + a];
        }
        for (u32 c = 0; c < 63; ++c) {
            state.name[c] = names[i * 64 + c];
        }
        state.name[63] = '\0';
    }
}

} // namespace internal

bool gamepadState(u32 index, GamepadState& state) {
    if (index >= kMaxGamepads) {
        state = GamepadState{};
        return false;
    }
    state = g_gamepads[index];
    return state.connected;
}

bool setGamepadRumble(u32 index, f32 lowFrequency, f32 highFrequency) {
    return index < kMaxGamepads && g_gamepads[index].connected && ntJsGamepadRumble(index, lowFrequency, highFrequency) != 0;
}

} // namespace nt::platform

// --- Events from the loader ------------------------------------------------------------------

using namespace nt;
using namespace nt::platform;

extern "C" {

__attribute__((export_name("nt_web_resize"))) void nt_web_resize(int handle, u32 width, u32 height, f64 dpr) {
    Window* window = findWindow(handle);
    if (!window) return;
    if (static_cast<f32>(dpr) != window->dpiScale) {
        window->dpiScale = static_cast<f32>(dpr);
        Event event{};
        event.type = EventType::DpiChanged;
        event.dpiScale = window->dpiScale;
        window->push(event);
    }
    if (width != window->size.width || height != window->size.height) {
        window->size = Extent2D{width, height};
        Event event{};
        event.type = EventType::Resized;
        event.resize = ResizeEvent{width, height};
        window->push(event);
    }
}

// Events without data: focus, visibility, fullscreen and pointer-lock changes.
__attribute__((export_name("nt_web_signal"))) void nt_web_signal(int handle, int type) {
    Window* window = findWindow(handle);
    if (!window) return;
    const EventType eventType = static_cast<EventType>(type);
    switch (eventType) {
    case EventType::FocusGained: window->focused = true; break;
    case EventType::FocusLost: window->focused = false; break;
    case EventType::Hidden: window->hidden = true; break;
    case EventType::Shown: window->hidden = false; break;
    case EventType::CursorLockLost:
        window->cursorMode = CursorMode::Normal;
        window->motion.reset();
        break;
    default: break;
    }
    window->push(eventType);
}

__attribute__((export_name("nt_web_fullscreen"))) void nt_web_fullscreen(int handle, int fullscreen) {
    Window* window = findWindow(handle);
    if (!window) return;
    window->mode = fullscreen ? WindowMode::Fullscreen : (window->mode == WindowMode::Fullscreen ? WindowMode::Windowed : window->mode);
    Event event{};
    event.type = EventType::FullscreenChanged;
    event.fullscreen = fullscreen != 0;
    window->push(event);
}

__attribute__((export_name("nt_web_key"))) void nt_web_key(int handle, int down, int key, int repeat, int modifiers) {
    Window* window = findWindow(handle);
    if (!window || key <= 0 || key >= static_cast<int>(Key::Count)) return;
    Event event{};
    event.type = down ? EventType::KeyDown : EventType::KeyUp;
    event.key = KeyEvent{static_cast<Key>(key), repeat != 0, static_cast<u8>(modifiers)};
    window->push(event);
}

// kind: 0 move, 1 down, 2 up, 3 enter, 4 leave.
__attribute__((export_name("nt_web_mouse"))) void nt_web_mouse(int handle, int kind, int button, f64 x, f64 y, int modifiers) {
    Window* window = findWindow(handle);
    if (!window) return;
    Event event{};
    switch (kind) {
    case 0:
        event.type = EventType::MouseMove;
        event.mouseMove = MouseMoveEvent{static_cast<i32>(x), static_cast<i32>(y)};
        break;
    case 1:
    case 2:
        event.type = kind == 1 ? EventType::MouseButtonDown : EventType::MouseButtonUp;
        event.mouseButton = MouseButtonEvent{static_cast<MouseButton>(button), static_cast<u8>(modifiers),
                                             static_cast<i32>(x), static_cast<i32>(y)};
        break;
    case 3: event.type = EventType::MouseEnter; break;
    default: event.type = EventType::MouseLeave; break;
    }
    window->push(event);
}

__attribute__((export_name("nt_web_wheel"))) void nt_web_wheel(int handle, f64 vertical, f64 horizontal) {
    Window* window = findWindow(handle);
    if (!window) return;
    Event event{};
    event.type = EventType::MouseWheel;
    event.mouseWheel = MouseWheelEvent{static_cast<f32>(vertical), static_cast<f32>(horizontal)};
    window->push(event);
}

// milliseconds: when the browser saw it, on the clock of its events. A loader that does not say it yet leaves it out.
__attribute__((export_name("nt_web_motion"))) void nt_web_motion(int handle, f64 dx, f64 dy, f64 milliseconds) {
    Window* window = findWindow(handle);
    if (!window) return;
    f32 x = static_cast<f32>(dx), y = static_cast<f32>(dy);
    const f64 seconds = milliseconds == milliseconds ? milliseconds * 1e-3 : secondsNow(); // not a number: left out
    if (!window->motion.pass(seconds, x, y)) return; // see MotionGuard.h
    Event event{};
    event.type = EventType::MouseRawMotion;
    event.mouseMotion = MouseMotionEvent{x, y};
    window->push(event);
}

// kind: 0 begin, 1 move, 2 end, 3 cancel.
__attribute__((export_name("nt_web_touch"))) void nt_web_touch(int handle, int kind, u32 id, f64 x, f64 y, f64 pressure) {
    Window* window = findWindow(handle);
    if (!window) return;
    Event event{};
    event.type = static_cast<EventType>(static_cast<int>(EventType::TouchBegin) + kind);
    event.touch = TouchEvent{id, static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(pressure)};
    window->push(event);
}

__attribute__((export_name("nt_web_text"))) void nt_web_text(int handle, u32 codepoint) {
    Window* window = findWindow(handle);
    if (!window || !window->textInput) return;
    window->push(internal::makeTextEvent(window, codepoint));
}

// Files dropped at (x, y), already in memory. `paths`: separated by newlines.
__attribute__((export_name("nt_web_drop"))) void nt_web_drop(int handle, f64 x, f64 y, const char* paths, usize length) {
    Window* window = findWindow(handle);
    if (!window || length == 0) return;
    Array<String>& files = window->drops[window->nextDrop];
    window->nextDrop = (window->nextDrop + 1) % Window::kDropBuffers;
    files.clear();
    StringView rest(paths, length);
    while (!rest.empty()) {
        const usize end = rest.find('\n');
        files.push(String(rest.substr(0, end)));
        rest = end == StringView::kNotFound ? StringView() : rest.removePrefix(end + 1);
    }
    Event event{};
    event.type = EventType::FilesDropped;
    event.drop = DropEvent{files.data(), files.size(), static_cast<i32>(x), static_cast<i32>(y)};
    window->push(event);
}

__attribute__((export_name("nt_web_composition"))) void nt_web_composition(int handle, const char* text, usize length, u32 cursor) {
    Window* window = findWindow(handle);
    if (!window || !window->textInput) return;
    String& buffer = window->compositions[window->nextComposition];
    window->nextComposition = (window->nextComposition + 1) % Window::kCompositionBuffers;
    buffer.clear();
    buffer.append(StringView(text, length));
    Event event{};
    event.type = EventType::TextComposition;
    event.composition = CompositionEvent{buffer.cStr(), cursor};
    window->push(event);
}

} // extern "C"
