#pragma once

#include <Nothonics/Core/String.h>

namespace nt::platform {

class Window;

// Physical keys, named by their position on a US keyboard (layout-independent: W is the key
// above S on every layout). Text typed by the user arrives as TextInput events instead.
enum class Key : u16 {
    Unknown = 0,
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Space, Enter, Escape, Tab, Backspace,
    Left, Right, Up, Down,
    LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Insert, Delete, Home, End, PageUp, PageDown,
    CapsLock, ScrollLock, NumLock, PrintScreen, Pause, Menu,
    LeftSuper, RightSuper, // Windows / Command keys
    Grave, Minus, Equals, LeftBracket, RightBracket, Backslash, Semicolon, Apostrophe, Comma, Period, Slash,
    Numpad0, Numpad1, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
    NumpadDecimal, NumpadDivide, NumpadMultiply, NumpadSubtract, NumpadAdd, NumpadEnter,
    Count,
};

const char* keyName(Key key);

// Modifier keys held during a key or mouse event.
enum KeyModifier : u8 {
    kModifierShift = 1 << 0,
    kModifierControl = 1 << 1,
    kModifierAlt = 1 << 2,
    kModifierSuper = 1 << 3,
};

enum class MouseButton : u8 { Left, Right, Middle, X1, X2 };

enum class EventType : u8 {
    CloseRequested,
    Resized,
    DpiChanged,
    Moved,
    Minimized,
    Restored, // from minimized
    FocusGained,
    FocusLost,
    KeyDown,
    KeyUp,
    TextInput,       // a typed character (only while text input is enabled)
    TextComposition, // IME pre-edit text being composed (only while text input is enabled)
    MouseMove,
    MouseButtonDown,
    MouseButtonUp,
    MouseWheel,
    // Relative device motion, unaffected by cursor speed or screen edges. A single report that is far larger than
    // the ones around it is a fault of the device or the browser, and left out: a hand speeds up over several.
    MouseRawMotion,
    MouseEnter,
    MouseLeave,
    TouchBegin,
    TouchMove,
    TouchEnd,
    TouchCancel,
    GamepadConnected,
    GamepadDisconnected,
    CursorLockLost, // the OS or browser released a locked cursor (the Web: the user pressed Esc)
    FullscreenChanged,
    // Lifecycle (the Web: page visibility; desktop: the window is minimized or restored).
    Hidden,
    Shown,
    FilesDropped,    // dragged onto the window
    DisplaysChanged, // one was connected, removed or set up differently (a device event)
};

struct ResizeEvent {
    u32 width; // framebuffer pixels
    u32 height;
};

struct MoveEvent {
    i32 x; // window position in screen pixels
    i32 y;
};

struct KeyEvent {
    Key key;
    bool repeat;
    u8 modifiers; // KeyModifier bits
};

struct TextEvent {
    u32 codepoint; // Unicode scalar value
    char utf8[5];  // the same character as null-terminated UTF-8
};

// While composing with an IME. `text` is the whole pre-edit string (empty when composition ends
// or is cancelled; the result then arrives as TextInput events). Valid until the next poll.
struct CompositionEvent {
    const char* text;
    u32 cursor; // byte offset of the caret within text
};

// Cursor position in framebuffer pixels from the window's top-left corner.
struct MouseMoveEvent {
    i32 x;
    i32 y;
};

struct MouseButtonEvent {
    MouseButton button;
    u8 modifiers;
    i32 x;
    i32 y;
};

struct MouseWheelEvent {
    f32 delta;      // notches; positive = away from the user
    f32 horizontal; // notches; positive = right
};

struct MouseMotionEvent {
    f32 dx; // device units (counts); multiply by a sensitivity setting
    f32 dy; // positive = down
};

struct TouchEvent {
    u32 id; // stable while the finger is down
    f32 x;  // framebuffer pixels
    f32 y;
    f32 pressure; // 0..1 (1 if the device does not report it)
};

// Paths of files and folders; valid until the next poll. The Web: copies of the files in memory.
struct DropEvent {
    const String* files;
    u32 count;
    i32 x; // framebuffer pixels
    i32 y;
};

struct Event {
    EventType type;
    Window* window; // the window it happened in (null for device events such as gamepads)
    union {
        ResizeEvent resize;           // Resized
        MoveEvent move;               // Moved
        KeyEvent key;                 // KeyDown, KeyUp
        TextEvent text;               // TextInput
        CompositionEvent composition; // TextComposition
        f32 dpiScale;                 // DpiChanged: 1.0 = 96 DPI
        MouseMoveEvent mouseMove;     // MouseMove
        MouseButtonEvent mouseButton; // MouseButtonDown, MouseButtonUp
        MouseWheelEvent mouseWheel;   // MouseWheel
        MouseMotionEvent mouseMotion; // MouseRawMotion
        TouchEvent touch;             // Touch*
        u32 gamepad;                  // GamepadConnected, GamepadDisconnected: the gamepad index
        bool fullscreen;              // FullscreenChanged
        DropEvent drop;               // FilesDropped
    };
};

} // namespace nt::platform
