#pragma once

#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Types.h>
#include <Nothonics/Platform/Event.h>

// Windows (on the Web: a canvas). Any number can be open; each queues its own events, and
// pumpEvents() collects OS messages for all of them.
namespace nt::platform {

enum class WindowMode : u8 {
    Windowed,   // decorated, movable
    Borderless, // no title bar or frame, same size and position
    Fullscreen, // borderless, covering the whole monitor (the Web: the Fullscreen API)
};

struct WindowDesc {
    const char* title = "Nothonics";
    u32 width = 1280; // logical size; scaled by the display's DPI (a child window: pixels)
    u32 height = 720;
    bool resizable = true;
    bool visible = true; // false: create hidden, show later with showWindow()
    WindowMode mode = WindowMode::Windowed;
    // Embedding: a native parent to create the window inside (Win32: an HWND; it fills the given
    // size at the parent's top-left). The Web: an HTMLCanvasElement id string (null: the loader's
    // canvas option, else the first <canvas>, else a new one).
    const void* parent = nullptr;
};

struct Extent2D {
    u32 width = 0;
    u32 height = 0;
};

// OS handles for graphics API surface creation (Win32: HINSTANCE and HWND).
struct NativeWindowHandles {
    void* instance = nullptr;
    void* window = nullptr;
};

Window* createWindow(const WindowDesc& desc);
void destroyWindow(Window* window);

// All open windows, in creation order.
u32 windowCount();
Window* windowAt(u32 index);

void setWindowTitle(Window* window, const char* utf8Title);
// A picture for the title bar and taskbar (the Web: the browser tab): RGBA, 8 bits each, top row first. 32, 64 or
// 256 pixels wide is best. Windows programs show the icon of their executable otherwise.
void setWindowIcon(Window* window, const u8* pixels, u32 width, u32 height);
void showWindow(Window* window);
void hideWindow(Window* window);
Extent2D windowFramebufferSize(const Window* window);
// Sets the client (framebuffer) size in pixels.
void setWindowFramebufferSize(Window* window, u32 width, u32 height);
void setWindowPosition(Window* window, i32 x, i32 y);
f32 windowDpiScale(const Window* window);
bool windowIsMinimized(const Window* window);
bool windowHasFocus(const Window* window);
void minimizeWindow(Window* window);
void maximizeWindow(Window* window);
void restoreWindow(Window* window);
void focusWindow(Window* window);
NativeWindowHandles windowNativeHandles(const Window* window);

void setWindowMode(Window* window, WindowMode mode);
WindowMode windowMode(const Window* window);

// --- Cursor ----------------------------------------------------------------------------------

enum class CursorShape : u8 {
    Arrow,
    IBeam,
    Hand,
    Crosshair,
    Move,
    ResizeHorizontal,
    ResizeVertical,
    ResizeDiagonalDown, // top-left to bottom-right
    ResizeDiagonalUp,   // bottom-left to top-right
    NotAllowed,
    Wait,
};

enum class CursorMode : u8 {
    Normal,
    Hidden, // invisible over the window, otherwise normal
    // Hidden and held inside the window, for mouse-look: read MouseRawMotion events. The Web
    // uses Pointer Lock, which the browser grants only in response to a click or key press and
    // which the user can end with Esc (CursorLockLost). Until the browser has granted it nothing is
    // reported. Where the browser can, the motion is that of the device, without acceleration.
    Locked,
};

void setCursorShape(Window* window, CursorShape shape);
void setCursorMode(Window* window, CursorMode mode);
CursorMode cursorMode(const Window* window);
// Moves the cursor to a position in framebuffer pixels (not supported on the Web).
void setCursorPosition(Window* window, i32 x, i32 y);

// --- Text input ------------------------------------------------------------------------------

// While text input is on, typed characters arrive as TextInput events and IME composition as
// TextComposition events (and on the Web an on-screen keyboard can appear). Off by default, so
// games do not get IME pop-ups while players use the keyboard as a controller.
void startTextInput(Window* window);
void stopTextInput(Window* window);
bool textInputActive(const Window* window);
// Where the text being edited is (framebuffer pixels), so the IME can place its candidate list.
void setTextInputArea(Window* window, i32 x, i32 y, i32 width, i32 height);

// --- Clipboard -------------------------------------------------------------------------------

bool setClipboardText(const char* utf8Text);
// The Web: the most recent text from a paste into the page or from setClipboardText (reading the
// system clipboard needs a permission prompt). Returns false if there is no text.
bool clipboardText(String& out);

// --- Events ----------------------------------------------------------------------------------

// Processes pending OS messages for every window (and polls gamepads), queuing their events.
void pumpEvents();

// Removes the oldest queued event of one window; returns false when its queue is empty.
bool pollWindowEvent(Window* window, Event& event);
// Removes the oldest device event (gamepad connections); returns false when none is queued.
bool pollDeviceEvent(Event& event);

} // namespace nt::platform
