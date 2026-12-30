#include "Win32Common.h"

#include "../MotionGuard.h"
#include "../PlatformInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Platform/Window.h>

#include <imm.h>
#include <shellapi.h>

namespace nt::platform {

class Window {
public:
    static constexpr u32 kEventCapacity = 512;
    static constexpr u32 kCompositionBuffers = 8;

    HWND hwnd = nullptr;
    Window* next = nullptr; // in the list of open windows
    Extent2D size{};
    f32 dpiScale = 1.0f;
    bool minimized = false;
    bool focused = false;
    bool child = false;
    bool trackingMouse = false;
    bool keyDown[static_cast<u32>(Key::Count)] = {};

    WindowMode mode = WindowMode::Windowed;
    DWORD windowedStyle = 0;
    WINDOWPLACEMENT windowedPlacement{};

    CursorShape cursorShape = CursorShape::Arrow;
    CursorMode cursorMode = CursorMode::Normal;

    bool textInput = false;
    wchar_t highSurrogate = 0;
    String compositions[kCompositionBuffers];
    u32 nextComposition = 0;
    RECT textArea{};

    // Paths of the last drops; events point into them.
    static constexpr u32 kDropBuffers = 4;
    Array<String> drops[kDropBuffers];
    u32 nextDrop = 0;
    HICON icon = nullptr;

    // Absolute-mode raw mice (remote desktop, tablets) report positions: deltas come from these.
    LONG lastRawX = 0;
    LONG lastRawY = 0;
    bool haveRawPosition = false;
    internal::MotionGuard motion; // reports that cannot be true do not go on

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

constexpr wchar_t kWindowClassName[] = L"NothonicsWindow";
Window* g_windows = nullptr;

u8 currentModifiers() {
    u8 modifiers = 0;
    if (GetKeyState(VK_SHIFT) < 0) modifiers |= kModifierShift;
    if (GetKeyState(VK_CONTROL) < 0) modifiers |= kModifierControl;
    if (GetKeyState(VK_MENU) < 0) modifiers |= kModifierAlt;
    if (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) modifiers |= kModifierSuper;
    return modifiers;
}

Key translateKey(USHORT virtualKey, USHORT makeCode, bool extended) {
    if (virtualKey >= 'A' && virtualKey <= 'Z') {
        return static_cast<Key>(static_cast<u16>(Key::A) + (virtualKey - 'A'));
    }
    if (virtualKey >= '0' && virtualKey <= '9') {
        return static_cast<Key>(static_cast<u16>(Key::Num0) + (virtualKey - '0'));
    }
    if (virtualKey >= VK_F1 && virtualKey <= VK_F12) {
        return static_cast<Key>(static_cast<u16>(Key::F1) + (virtualKey - VK_F1));
    }
    if (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_NUMPAD9) {
        return static_cast<Key>(static_cast<u16>(Key::Numpad0) + (virtualKey - VK_NUMPAD0));
    }
    switch (virtualKey) {
    case VK_SPACE: return Key::Space;
    case VK_RETURN: return extended ? Key::NumpadEnter : Key::Enter;
    case VK_ESCAPE: return Key::Escape;
    case VK_TAB: return Key::Tab;
    case VK_BACK: return Key::Backspace;
    case VK_LEFT: return Key::Left;
    case VK_RIGHT: return Key::Right;
    case VK_UP: return Key::Up;
    case VK_DOWN: return Key::Down;
    case VK_SHIFT: return makeCode == 0x36 ? Key::RightShift : Key::LeftShift;
    case VK_CONTROL: return extended ? Key::RightControl : Key::LeftControl;
    case VK_MENU: return extended ? Key::RightAlt : Key::LeftAlt;
    case VK_INSERT: return Key::Insert;
    case VK_DELETE: return Key::Delete;
    case VK_HOME: return Key::Home;
    case VK_END: return Key::End;
    case VK_PRIOR: return Key::PageUp;
    case VK_NEXT: return Key::PageDown;
    case VK_CAPITAL: return Key::CapsLock;
    case VK_SCROLL: return Key::ScrollLock;
    case VK_NUMLOCK: return Key::NumLock;
    case VK_SNAPSHOT: return Key::PrintScreen;
    case VK_PAUSE: return Key::Pause;
    case VK_APPS: return Key::Menu;
    case VK_LWIN: return Key::LeftSuper;
    case VK_RWIN: return Key::RightSuper;
    case VK_OEM_3: return Key::Grave;
    case VK_OEM_MINUS: return Key::Minus;
    case VK_OEM_PLUS: return Key::Equals;
    case VK_OEM_4: return Key::LeftBracket;
    case VK_OEM_6: return Key::RightBracket;
    case VK_OEM_5: return Key::Backslash;
    case VK_OEM_1: return Key::Semicolon;
    case VK_OEM_7: return Key::Apostrophe;
    case VK_OEM_COMMA: return Key::Comma;
    case VK_OEM_PERIOD: return Key::Period;
    case VK_OEM_2: return Key::Slash;
    case VK_DECIMAL: return Key::NumpadDecimal;
    case VK_DIVIDE: return Key::NumpadDivide;
    case VK_MULTIPLY: return Key::NumpadMultiply;
    case VK_SUBTRACT: return Key::NumpadSubtract;
    case VK_ADD: return Key::NumpadAdd;
    default: return Key::Unknown;
    }
}

void pushKey(Window* window, EventType type, Key key, bool repeat) {
    Event event{};
    event.type = type;
    event.key = KeyEvent{key, repeat, currentModifiers()};
    window->push(event);
}

void handleRawInput(Window* window, LPARAM lParam) {
    alignas(RAWINPUT) u8 buffer[1024]; // reports of gamepads are longer than RAWINPUT
    UINT size = sizeof(buffer);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, buffer, &size, sizeof(RAWINPUTHEADER)) ==
        static_cast<UINT>(-1)) {
        return;
    }
    const RAWINPUT& raw = *reinterpret_cast<const RAWINPUT*>(buffer);
    if (raw.header.dwType == RIM_TYPEHID) {
        internal::handleHidInput(&raw);
        return;
    }
    if (raw.header.dwType == RIM_TYPEMOUSE) {
        const RAWMOUSE& mouse = raw.data.mouse;
        f32 dx = 0.0f;
        f32 dy = 0.0f;
        if (mouse.usFlags & MOUSE_MOVE_ABSOLUTE) {
            if (window->haveRawPosition) {
                dx = static_cast<f32>(mouse.lLastX - window->lastRawX);
                dy = static_cast<f32>(mouse.lLastY - window->lastRawY);
            }
            window->lastRawX = mouse.lLastX;
            window->lastRawY = mouse.lLastY;
            window->haveRawPosition = true;
        } else {
            dx = static_cast<f32>(mouse.lLastX);
            dy = static_cast<f32>(mouse.lLastY);
        }
        if ((dx != 0.0f || dy != 0.0f) && window->motion.pass(secondsNow(), dx, dy)) { // see MotionGuard.h
            Event event{};
            event.type = EventType::MouseRawMotion;
            event.mouseMotion = MouseMotionEvent{dx, dy};
            window->push(event);
        }
        return;
    }
    if (raw.header.dwType != RIM_TYPEKEYBOARD) {
        return;
    }
    const RAWKEYBOARD& keyboard = raw.data.keyboard;
    if (keyboard.VKey == 0xFF) {
        return; // part of an escaped sequence
    }
    const Key key = translateKey(keyboard.VKey, keyboard.MakeCode, (keyboard.Flags & RI_KEY_E0) != 0);
    if (key == Key::Unknown) {
        return;
    }
    bool& down = window->keyDown[static_cast<u32>(key)];
    if ((keyboard.Flags & RI_KEY_BREAK) == 0) {
        pushKey(window, EventType::KeyDown, key, down);
        down = true;
    } else if (down) {
        pushKey(window, EventType::KeyUp, key, false);
        down = false;
    }
}

void releaseAllKeys(Window* window) {
    for (u32 i = 0; i < static_cast<u32>(Key::Count); ++i) {
        if (window->keyDown[i]) {
            window->keyDown[i] = false;
            pushKey(window, EventType::KeyUp, static_cast<Key>(i), false);
        }
    }
}

HCURSOR systemCursor(CursorShape shape) {
    LPCWSTR id = IDC_ARROW;
    switch (shape) {
    case CursorShape::Arrow: id = IDC_ARROW; break;
    case CursorShape::IBeam: id = IDC_IBEAM; break;
    case CursorShape::Hand: id = IDC_HAND; break;
    case CursorShape::Crosshair: id = IDC_CROSS; break;
    case CursorShape::Move: id = IDC_SIZEALL; break;
    case CursorShape::ResizeHorizontal: id = IDC_SIZEWE; break;
    case CursorShape::ResizeVertical: id = IDC_SIZENS; break;
    case CursorShape::ResizeDiagonalDown: id = IDC_SIZENWSE; break;
    case CursorShape::ResizeDiagonalUp: id = IDC_SIZENESW; break;
    case CursorShape::NotAllowed: id = IDC_NO; break;
    case CursorShape::Wait: id = IDC_WAIT; break;
    }
    return LoadCursorW(nullptr, id);
}

// Holds a locked cursor still at the window's center (re-applied on focus, move and resize);
// raw input carries the motion.
void applyCursorClip(Window* window) {
    if (window->cursorMode == CursorMode::Locked && window->focused) {
        RECT client;
        GetClientRect(window->hwnd, &client);
        POINT center{(client.left + client.right) / 2, (client.top + client.bottom) / 2};
        ClientToScreen(window->hwnd, &center);
        RECT clip{center.x, center.y, center.x + 1, center.y + 1};
        ClipCursor(&clip);
    } else if (window->focused) {
        ClipCursor(nullptr);
    }
}

void updateImeCandidatePosition(Window* window) {
    HIMC context = ImmGetContext(window->hwnd);
    if (!context) {
        return;
    }
    CANDIDATEFORM candidate{};
    candidate.dwStyle = CFS_EXCLUDE;
    candidate.ptCurrentPos = POINT{window->textArea.left, window->textArea.bottom};
    candidate.rcArea = window->textArea;
    ImmSetCandidateWindow(context, &candidate);
    COMPOSITIONFORM composition{};
    composition.dwStyle = CFS_POINT;
    composition.ptCurrentPos = POINT{window->textArea.left, window->textArea.top};
    ImmSetCompositionWindow(context, &composition);
    ImmReleaseContext(window->hwnd, context);
}

void pushComposition(Window* window, const wchar_t* text, int length, int cursor) {
    String& buffer = window->compositions[window->nextComposition];
    window->nextComposition = (window->nextComposition + 1) % Window::kCompositionBuffers;
    buffer.clear();
    u32 cursorBytes = 0;
    if (length > 0) {
        win32::appendWide(buffer, text, length);
        if (cursor > 0) {
            String prefix;
            win32::appendWide(prefix, text, cursor < length ? cursor : length);
            cursorBytes = prefix.size();
        }
    }
    Event event{};
    event.type = EventType::TextComposition;
    event.composition = CompositionEvent{buffer.cStr(), cursorBytes};
    window->push(event);
}

void handleImeComposition(Window* window, LPARAM lParam) {
    if (!(lParam & GCS_COMPSTR)) {
        return;
    }
    HIMC context = ImmGetContext(window->hwnd);
    if (!context) {
        return;
    }
    const LONG bytes = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
    wchar_t inlineText[256];
    wchar_t* text = bytes <= static_cast<LONG>(sizeof(inlineText))
                        ? inlineText
                        : static_cast<wchar_t*>(heapAllocator().allocate(static_cast<usize>(bytes), 2));
    const LONG copied = bytes > 0 ? ImmGetCompositionStringW(context, GCS_COMPSTR, text, static_cast<DWORD>(bytes)) : 0;
    const int cursor = (lParam & GCS_CURSORPOS) ? ImmGetCompositionStringW(context, GCS_CURSORPOS, nullptr, 0) : 0;
    pushComposition(window, text, copied > 0 ? static_cast<int>(copied / static_cast<LONG>(sizeof(wchar_t))) : 0, cursor);
    if (text != inlineText) {
        heapAllocator().deallocate(text, static_cast<usize>(bytes), 2);
    }
    ImmReleaseContext(window->hwnd, context);
}

void handlePointer(Window* window, UINT message, WPARAM wParam) {
    const UINT32 id = GET_POINTERID_WPARAM(wParam);
    POINTER_INPUT_TYPE type = PT_POINTER;
    if (!GetPointerType(id, &type) || (type != PT_TOUCH && type != PT_PEN)) {
        return;
    }
    POINTER_INFO info{};
    if (!GetPointerInfo(id, &info)) {
        return;
    }
    POINT point = info.ptPixelLocation;
    ScreenToClient(window->hwnd, &point);
    f32 pressure = 1.0f;
    if (type == PT_PEN) {
        POINTER_PEN_INFO pen{};
        if (GetPointerPenInfo(id, &pen) && (pen.penMask & PEN_MASK_PRESSURE)) {
            pressure = static_cast<f32>(pen.pressure) / 1024.0f;
        }
    }
    Event event{};
    event.type = message == WM_POINTERDOWN ? EventType::TouchBegin
                 : message == WM_POINTERUP ? EventType::TouchEnd
                 : (info.pointerFlags & POINTER_FLAG_CANCELED) ? EventType::TouchCancel
                                                               : EventType::TouchMove;
    event.touch = TouchEvent{id, static_cast<f32>(point.x), static_cast<f32>(point.y), pressure};
    window->push(event);
}

void handleDrop(Window* window, HDROP drop) {
    Array<String>& files = window->drops[window->nextDrop];
    window->nextDrop = (window->nextDrop + 1) % Window::kDropBuffers;
    files.clear();
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
        Array<wchar_t> path;
        path.resize(DragQueryFileW(drop, i, nullptr, 0) + 1);
        DragQueryFileW(drop, i, path.data(), path.size());
        String file;
        win32::appendWide(file, path.data(), -1, true);
        files.push(nt::move(file));
    }
    POINT point{};
    DragQueryPoint(drop, &point);
    DragFinish(drop);
    Event event{};
    event.type = EventType::FilesDropped;
    event.drop = DropEvent{files.data(), files.size(), point.x, point.y};
    window->push(event);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!window) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    Event event{};
    switch (message) {
    case WM_CLOSE:
        window->push(EventType::CloseRequested);
        return 0;

    case WM_SIZE: {
        const bool wasMinimized = window->minimized;
        window->minimized = wParam == SIZE_MINIMIZED;
        if (window->minimized && !wasMinimized) {
            window->push(EventType::Minimized);
            window->push(EventType::Hidden);
        } else if (!window->minimized && wasMinimized) {
            window->push(EventType::Restored);
            window->push(EventType::Shown);
        }
        if (!window->minimized) {
            window->size = Extent2D{LOWORD(lParam), HIWORD(lParam)};
            event.type = EventType::Resized;
            event.resize = ResizeEvent{window->size.width, window->size.height};
            window->push(event);
            applyCursorClip(window);
        }
        return 0;
    }

    case WM_MOVE:
        event.type = EventType::Moved;
        event.move = MoveEvent{static_cast<i16>(LOWORD(lParam)), static_cast<i16>(HIWORD(lParam))};
        window->push(event);
        applyCursorClip(window);
        return 0;

    case WM_DPICHANGED: {
        window->dpiScale = static_cast<f32>(HIWORD(wParam)) / USER_DEFAULT_SCREEN_DPI;
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                     suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
        event.type = EventType::DpiChanged;
        event.dpiScale = window->dpiScale;
        window->push(event);
        return 0;
    }

    case WM_INPUT:
        handleRawInput(window, lParam);
        break; // DefWindowProc performs cleanup for WM_INPUT

    case WM_INPUT_DEVICE_CHANGE:
        internal::handleHidDevice(reinterpret_cast<void*>(lParam), wParam == GIDC_ARRIVAL);
        return 0;

    case WM_DISPLAYCHANGE:
        if (window == g_windows) { // every window hears of it
            event.type = EventType::DisplaysChanged;
            internal::pushDeviceEvent(event);
        }
        break;

    case WM_DROPFILES:
        handleDrop(window, reinterpret_cast<HDROP>(wParam));
        return 0;

    case WM_SETFOCUS:
        window->focused = true;
        applyCursorClip(window);
        window->push(EventType::FocusGained);
        return 0;

    case WM_KILLFOCUS:
        window->focused = false;
        if (window->cursorMode == CursorMode::Locked) {
            ClipCursor(nullptr); // never keep the cursor trapped while another program is active
        }
        releaseAllKeys(window);
        window->push(EventType::FocusLost);
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            SetCursor(window->cursorMode == CursorMode::Normal ? systemCursor(window->cursorShape) : nullptr);
            return TRUE;
        }
        break;

    case WM_MOUSEMOVE:
        if (!window->trackingMouse) {
            TRACKMOUSEEVENT track{};
            track.cbSize = sizeof(track);
            track.dwFlags = TME_LEAVE;
            track.hwndTrack = hwnd;
            TrackMouseEvent(&track);
            window->trackingMouse = true;
            window->push(EventType::MouseEnter);
        }
        event.type = EventType::MouseMove;
        event.mouseMove = MouseMoveEvent{static_cast<i16>(LOWORD(lParam)), static_cast<i16>(HIWORD(lParam))};
        window->push(event);
        return 0;

    case WM_MOUSELEAVE:
        window->trackingMouse = false;
        window->push(EventType::MouseLeave);
        return 0;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_XBUTTONUP: {
        const bool down = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN ||
                          message == WM_XBUTTONDOWN;
        MouseButton button = MouseButton::Left;
        if (message == WM_RBUTTONDOWN || message == WM_RBUTTONUP) {
            button = MouseButton::Right;
        } else if (message == WM_MBUTTONDOWN || message == WM_MBUTTONUP) {
            button = MouseButton::Middle;
        } else if (message == WM_XBUTTONDOWN || message == WM_XBUTTONUP) {
            button = GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? MouseButton::X1 : MouseButton::X2;
        }
        // Keep receiving mouse messages while a button is held, even outside the window.
        if (down) {
            SetCapture(hwnd);
            if (window->child) {
                SetFocus(hwnd); // an embedded window takes keyboard focus when clicked
            }
        } else if ((wParam & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2)) == 0) {
            ReleaseCapture();
        }
        event.type = down ? EventType::MouseButtonDown : EventType::MouseButtonUp;
        event.mouseButton = MouseButtonEvent{button, currentModifiers(), static_cast<i16>(LOWORD(lParam)),
                                             static_cast<i16>(HIWORD(lParam))};
        window->push(event);
        return message == WM_XBUTTONDOWN || message == WM_XBUTTONUP ? TRUE : 0;
    }

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: {
        const f32 notches = static_cast<f32>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA;
        event.type = EventType::MouseWheel;
        event.mouseWheel = message == WM_MOUSEWHEEL ? MouseWheelEvent{notches, 0.0f} : MouseWheelEvent{0.0f, notches};
        window->push(event);
        return 0;
    }

    case WM_POINTERDOWN:
    case WM_POINTERUPDATE:
    case WM_POINTERUP:
        handlePointer(window, message, wParam);
        break; // DefWindowProc still promotes touch to mouse messages for mouse-only code

    case WM_CHAR:
        if (window->textInput) {
            const wchar_t unit = static_cast<wchar_t>(wParam);
            if (unit >= 0xD800 && unit <= 0xDBFF) {
                window->highSurrogate = unit;
                return 0;
            }
            u32 codepoint = unit;
            if (unit >= 0xDC00 && unit <= 0xDFFF) {
                if (!window->highSurrogate) return 0;
                codepoint = 0x10000 + ((static_cast<u32>(window->highSurrogate) - 0xD800) << 10) + (unit - 0xDC00u);
            }
            window->highSurrogate = 0;
            // Control characters (Enter, Backspace, Tab, Ctrl+letter) are key events, not text.
            if (codepoint >= 32 && codepoint != 127) {
                window->push(internal::makeTextEvent(window, codepoint));
            }
        }
        return 0;

    case WM_IME_SETCONTEXT:
        // The application draws the composition text itself; keep only the candidate list.
        lParam &= ~static_cast<LPARAM>(ISC_SHOWUICOMPOSITIONWINDOW);
        break;

    case WM_IME_STARTCOMPOSITION:
        updateImeCandidatePosition(window);
        return 0;

    case WM_IME_COMPOSITION:
        handleImeComposition(window, lParam);
        break; // DefWindowProc turns a result string into WM_CHAR messages

    case WM_IME_ENDCOMPOSITION:
        pushComposition(window, nullptr, 0, 0);
        break;

    case WM_SYSCOMMAND:
        if ((wParam & 0xFFF0) == SC_KEYMENU) {
            return 0; // no window menu on Alt; it would stall the frame loop
        }
        break;

    case WM_ERASEBKGND:
        return 1;

    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool registerWindowClass(HINSTANCE instance) {
    static bool registered = false;
    if (registered) {
        return true;
    }
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    windowClass.lpfnWndProc = &windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = nullptr; // chosen per message (WM_SETCURSOR)
    windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1)); // of the executable, see nt_package
    if (!windowClass.hIcon) windowClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.lpszClassName = kWindowClassName;
    registered = RegisterClassExW(&windowClass) != 0;
    return registered;
}

void registerRawInput(HWND hwnd) {
    RAWINPUTDEVICE devices[4] = {};
    devices[0].usUsagePage = 0x01; // generic desktop
    devices[0].usUsage = 0x06;     // keyboard
    devices[0].hwndTarget = hwnd;
    devices[1].usUsagePage = 0x01;
    devices[1].usUsage = 0x02; // mouse (raw motion; the cursor keeps working)
    devices[1].hwndTarget = hwnd;
    devices[2].usUsagePage = devices[3].usUsagePage = 0x01;
    devices[2].usUsage = 0x05; // gamepads
    devices[3].usUsage = 0x04; // joysticks
    devices[2].dwFlags = devices[3].dwFlags = RIDEV_DEVNOTIFY;
    devices[2].hwndTarget = devices[3].hwndTarget = hwnd;
    if (!RegisterRawInputDevices(devices, 4, sizeof(RAWINPUTDEVICE))) {
        NT_LOG_WARNING("Platform", "RegisterRawInputDevices failed (error %lu)", GetLastError());
    }
}

} // namespace

// --- Creation --------------------------------------------------------------------------------

Window* createWindow(const WindowDesc& desc) {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!registerWindowClass(instance)) {
        NT_LOG_ERROR("Platform", "RegisterClassExW failed (error %lu)", GetLastError());
        return nullptr;
    }

    Window* window = newObject<Window>(heapAllocator());
    if (!window) {
        return nullptr;
    }
    wchar_t title[256];
    win32::utf8ToWide(desc.title, title, 256);
    HWND parent = static_cast<HWND>(const_cast<void*>(desc.parent));
    window->child = parent != nullptr;

    if (window->child) {
        // Embedded: a child window at the parent's top-left, sized in pixels.
        window->hwnd = CreateWindowExW(0, kWindowClassName, title, WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0,
                                       static_cast<int>(desc.width), static_cast<int>(desc.height), parent, nullptr,
                                       instance, window);
    } else {
        DWORD style = WS_OVERLAPPEDWINDOW;
        if (!desc.resizable) {
            style &= ~static_cast<DWORD>(WS_THICKFRAME | WS_MAXIMIZEBOX);
        }
        window->windowedStyle = style;

        const UINT dpi = GetDpiForSystem();
        window->dpiScale = static_cast<f32>(dpi) / USER_DEFAULT_SCREEN_DPI;
        f32 clientWidth = static_cast<f32>(desc.width) * window->dpiScale;
        f32 clientHeight = static_cast<f32>(desc.height) * window->dpiScale;

        // Fit the window within the primary monitor's work area (excluding the taskbar), keeping
        // the requested aspect ratio, and center it there.
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY), &monitor);
        const RECT work = monitor.rcWork;
        RECT frame{0, 0, 0, 0};
        AdjustWindowRectExForDpi(&frame, style, FALSE, 0, dpi); // frame thickness around an empty client area
        const f32 maxClientWidth = static_cast<f32>((work.right - work.left) - (frame.right - frame.left));
        const f32 maxClientHeight = static_cast<f32>((work.bottom - work.top) - (frame.bottom - frame.top));
        const f32 fit = min(1.0f, min(maxClientWidth / clientWidth, maxClientHeight / clientHeight));
        clientWidth *= fit;
        clientHeight *= fit;

        RECT rect{0, 0, static_cast<LONG>(clientWidth), static_cast<LONG>(clientHeight)};
        AdjustWindowRectExForDpi(&rect, style, FALSE, 0, dpi);
        const int windowWidth = rect.right - rect.left;
        const int windowHeight = rect.bottom - rect.top;
        const int x = work.left + ((work.right - work.left) - windowWidth) / 2;
        const int y = work.top + ((work.bottom - work.top) - windowHeight) / 2;

        window->hwnd = CreateWindowExW(0, kWindowClassName, title, style, x, y, windowWidth, windowHeight, nullptr,
                                       nullptr, instance, window);
    }
    if (!window->hwnd) {
        NT_LOG_ERROR("Platform", "CreateWindowExW failed (error %lu)", GetLastError());
        deleteObject(heapAllocator(), window);
        return nullptr;
    }

    registerRawInput(window->hwnd);
    DragAcceptFiles(window->hwnd, TRUE);
    ImmAssociateContextEx(window->hwnd, nullptr, 0); // no IME until text input is started

    window->dpiScale = static_cast<f32>(GetDpiForWindow(window->hwnd)) / USER_DEFAULT_SCREEN_DPI;
    RECT client{};
    GetClientRect(window->hwnd, &client);
    window->size = Extent2D{static_cast<u32>(client.right - client.left), static_cast<u32>(client.bottom - client.top)};

    // Append to the list of open windows.
    Window** link = &g_windows;
    while (*link) link = &(*link)->next;
    *link = window;

    if (desc.mode != WindowMode::Windowed && !window->child) {
        setWindowMode(window, desc.mode);
    }
    if (desc.visible) {
        ShowWindow(window->hwnd, SW_SHOW);
    }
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
    if (window->cursorMode == CursorMode::Locked && window->focused) {
        ClipCursor(nullptr);
    }
    if (window->hwnd) {
        SetWindowLongPtrW(window->hwnd, GWLP_USERDATA, 0);
        DestroyWindow(window->hwnd);
    }
    if (window->icon) DestroyIcon(window->icon);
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

// --- Properties ------------------------------------------------------------------------------

void showWindow(Window* window) { ShowWindow(window->hwnd, SW_SHOW); }
void hideWindow(Window* window) { ShowWindow(window->hwnd, SW_HIDE); }

void setWindowTitle(Window* window, const char* utf8Title) {
    wchar_t title[512];
    win32::utf8ToWide(utf8Title, title, 512);
    SetWindowTextW(window->hwnd, title);
}

void setWindowIcon(Window* window, const u8* pixels, u32 width, u32 height) {
    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(header);
    header.bV5Width = static_cast<LONG>(width);
    header.bV5Height = -static_cast<LONG>(height); // the top row first
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;
    HDC dc = GetDC(nullptr);
    void* bits = nullptr;
    HBITMAP color = CreateDIBSection(dc, reinterpret_cast<const BITMAPINFO*>(&header), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    HBITMAP mask = CreateBitmap(static_cast<int>(width), static_cast<int>(height), 1, 1, nullptr);
    HICON icon = nullptr;
    if (color && mask) {
        u8* out = static_cast<u8*>(bits);
        for (usize i = 0; i < static_cast<usize>(width) * height * 4; i += 4) {
            out[i] = pixels[i + 2];
            out[i + 1] = pixels[i + 1];
            out[i + 2] = pixels[i];
            out[i + 3] = pixels[i + 3];
        }
        ICONINFO info{TRUE, 0, 0, mask, color};
        icon = CreateIconIndirect(&info);
    }
    if (color) DeleteObject(color);
    if (mask) DeleteObject(mask);
    if (!icon) return;
    SendMessageW(window->hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    SendMessageW(window->hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
    if (window->icon) DestroyIcon(window->icon);
    window->icon = icon;
}

Extent2D windowFramebufferSize(const Window* window) { return window->minimized ? Extent2D{} : window->size; }

void setWindowFramebufferSize(Window* window, u32 width, u32 height) {
    RECT rect{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    if (!window->child) {
        const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(window->hwnd, GWL_STYLE));
        AdjustWindowRectExForDpi(&rect, style, FALSE, 0, GetDpiForWindow(window->hwnd));
    }
    SetWindowPos(window->hwnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void setWindowPosition(Window* window, i32 x, i32 y) {
    SetWindowPos(window->hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

f32 windowDpiScale(const Window* window) { return window->dpiScale; }
bool windowIsMinimized(const Window* window) { return window->minimized; }
bool windowHasFocus(const Window* window) { return window->focused; }
void minimizeWindow(Window* window) { ShowWindow(window->hwnd, SW_MINIMIZE); }
void maximizeWindow(Window* window) { ShowWindow(window->hwnd, SW_MAXIMIZE); }
void restoreWindow(Window* window) { ShowWindow(window->hwnd, SW_RESTORE); }

void focusWindow(Window* window) {
    if (window->child) {
        SetFocus(window->hwnd);
    } else {
        SetForegroundWindow(window->hwnd);
    }
}

NativeWindowHandles windowNativeHandles(const Window* window) {
    return NativeWindowHandles{GetModuleHandleW(nullptr), window->hwnd};
}

void setWindowMode(Window* window, WindowMode mode) {
    if (window->child || mode == window->mode) {
        return;
    }
    const WindowMode previous = window->mode;
    if (previous == WindowMode::Windowed) {
        window->windowedStyle = static_cast<DWORD>(GetWindowLongPtrW(window->hwnd, GWL_STYLE)) & ~static_cast<DWORD>(WS_VISIBLE);
        window->windowedPlacement.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(window->hwnd, &window->windowedPlacement);
    }
    window->mode = mode;
    const DWORD visible = static_cast<DWORD>(GetWindowLongPtrW(window->hwnd, GWL_STYLE)) & WS_VISIBLE;

    switch (mode) {
    case WindowMode::Windowed:
        SetWindowLongPtrW(window->hwnd, GWL_STYLE, static_cast<LONG_PTR>(window->windowedStyle | visible));
        SetWindowPlacement(window->hwnd, &window->windowedPlacement);
        SetWindowPos(window->hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        break;
    case WindowMode::Borderless: {
        RECT client;
        GetClientRect(window->hwnd, &client);
        POINT origin{0, 0};
        ClientToScreen(window->hwnd, &origin);
        if (previous == WindowMode::Fullscreen) {
            // From fullscreen: return to the windowed client rectangle.
            const RECT normal = window->windowedPlacement.rcNormalPosition;
            RECT frame{0, 0, 0, 0};
            AdjustWindowRectExForDpi(&frame, window->windowedStyle, FALSE, 0, GetDpiForWindow(window->hwnd));
            origin = POINT{normal.left - frame.left, normal.top - frame.top};
            client = RECT{0, 0, (normal.right - normal.left) - (frame.right - frame.left),
                          (normal.bottom - normal.top) - (frame.bottom - frame.top)};
        }
        SetWindowLongPtrW(window->hwnd, GWL_STYLE, static_cast<LONG_PTR>(WS_POPUP | visible));
        SetWindowPos(window->hwnd, nullptr, origin.x, origin.y, client.right, client.bottom,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        break;
    }
    case WindowMode::Fullscreen: {
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromWindow(window->hwnd, MONITOR_DEFAULTTONEAREST), &monitor);
        const RECT area = monitor.rcMonitor;
        SetWindowLongPtrW(window->hwnd, GWL_STYLE, static_cast<LONG_PTR>(WS_POPUP | visible));
        SetWindowPos(window->hwnd, HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        break;
    }
    }
    if ((previous == WindowMode::Fullscreen) != (mode == WindowMode::Fullscreen)) {
        Event event{};
        event.type = EventType::FullscreenChanged;
        event.fullscreen = mode == WindowMode::Fullscreen;
        window->push(event);
    }
}

WindowMode windowMode(const Window* window) { return window->mode; }

// --- Cursor ----------------------------------------------------------------------------------

namespace {
// Re-evaluates the cursor at once if it is over the window (WM_SETCURSOR otherwise waits for a
// mouse move).
void refreshCursor(Window* window) {
    POINT point;
    GetCursorPos(&point);
    if (WindowFromPoint(point) == window->hwnd) {
        SetCursor(window->cursorMode == CursorMode::Normal ? systemCursor(window->cursorShape) : nullptr);
    }
}
} // namespace

void setCursorShape(Window* window, CursorShape shape) {
    window->cursorShape = shape;
    refreshCursor(window);
}

void setCursorMode(Window* window, CursorMode mode) {
    if (window->cursorMode == mode) {
        return;
    }
    window->cursorMode = mode;
    window->motion.reset();
    applyCursorClip(window);
    refreshCursor(window);
}

CursorMode cursorMode(const Window* window) { return window->cursorMode; }

void setCursorPosition(Window* window, i32 x, i32 y) {
    POINT point{x, y};
    ClientToScreen(window->hwnd, &point);
    SetCursorPos(point.x, point.y);
}

// --- Text input ------------------------------------------------------------------------------

void startTextInput(Window* window) {
    if (!window->textInput) {
        window->textInput = true;
        window->highSurrogate = 0;
        ImmAssociateContextEx(window->hwnd, nullptr, IACE_DEFAULT);
    }
}

void stopTextInput(Window* window) {
    if (window->textInput) {
        window->textInput = false;
        HIMC context = ImmGetContext(window->hwnd);
        if (context) {
            ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0); // drop a half-composed string
            ImmReleaseContext(window->hwnd, context);
        }
        ImmAssociateContextEx(window->hwnd, nullptr, 0);
    }
}

bool textInputActive(const Window* window) { return window->textInput; }

void setTextInputArea(Window* window, i32 x, i32 y, i32 width, i32 height) {
    window->textArea = RECT{x, y, x + width, y + height};
    if (window->textInput) {
        updateImeCandidatePosition(window);
    }
}

// --- Clipboard -------------------------------------------------------------------------------

namespace {
bool openClipboard() {
    // Another program can hold the clipboard briefly: retry a few times.
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (OpenClipboard(nullptr)) {
            return true;
        }
        Sleep(2);
    }
    return false;
}
} // namespace

bool setClipboardText(const char* utf8Text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8Text, -1, nullptr, 0);
    if (length <= 0) {
        return false;
    }
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(wchar_t) * static_cast<usize>(length));
    if (!memory) {
        return false;
    }
    wchar_t* text = static_cast<wchar_t*>(GlobalLock(memory));
    MultiByteToWideChar(CP_UTF8, 0, utf8Text, -1, text, length);
    GlobalUnlock(memory);
    if (!openClipboard()) {
        GlobalFree(memory);
        return false;
    }
    EmptyClipboard();
    const bool ok = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
    CloseClipboard();
    if (!ok) {
        GlobalFree(memory); // ownership passes to the clipboard only on success
    }
    return ok;
}

bool clipboardText(String& out) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !openClipboard()) {
        return false;
    }
    bool ok = false;
    if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(data))) {
            out.clear();
            win32::appendWide(out, text);
            GlobalUnlock(data);
            ok = true;
        }
    }
    CloseClipboard();
    return ok;
}

// --- Events ----------------------------------------------------------------------------------

void pumpEvents() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    internal::updateGamepads();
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

} // namespace nt::platform
