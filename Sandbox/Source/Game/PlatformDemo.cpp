#include <Game/PlatformDemo.h>

#include <Nothonics/Core/Format.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Gamepad.h>
#include <Nothonics/Platform/SystemInfo.h>
#include <Nothonics/Render/BitmapFont.h>

namespace sandbox {

using namespace nt;
using namespace nt::platform;

namespace {

const LinearColor kTextColor = colorFromSrgb8(230, 232, 240);
const LinearColor kMutedColor = colorFromSrgb8(150, 156, 175);
const LinearColor kAccentColor = colorFromSrgb8(120, 200, 255);

const char* modeName(WindowMode mode) {
    switch (mode) {
    case WindowMode::Windowed: return "windowed";
    case WindowMode::Borderless: return "borderless";
    case WindowMode::Fullscreen: return "fullscreen";
    }
    return "?";
}

const char* cursorModeName(CursorMode mode) {
    switch (mode) {
    case CursorMode::Normal: return "normal";
    case CursorMode::Hidden: return "hidden";
    case CursorMode::Locked: return "locked";
    }
    return "?";
}

// The bitmap font has ASCII (and a few symbols): show other characters as U+XXXX.
void appendPrintable(String& out, StringView utf8) {
    for (usize i = 0; i < utf8.size();) {
        const u8 lead = static_cast<u8>(utf8[i]);
        u32 codepoint = lead;
        usize length = 1;
        if (lead >= 0xF0) { codepoint = lead & 0x07; length = 4; }
        else if (lead >= 0xE0) { codepoint = lead & 0x0F; length = 3; }
        else if (lead >= 0xC0) { codepoint = lead & 0x1F; length = 2; }
        for (usize k = 1; k < length && i + k < utf8.size(); ++k) {
            codepoint = (codepoint << 6) | (static_cast<u8>(utf8[i + k]) & 0x3F);
        }
        if (codepoint >= 32 && codepoint < 127) {
            out.append(static_cast<char>(codepoint));
        } else {
            out.appendFormat("<U+%04X>", codepoint);
        }
        i += length;
    }
}

void appendModifiers(String& out, u8 modifiers) {
    if (modifiers & kModifierShift) out.append("Shift+");
    if (modifiers & kModifierControl) out.append("Ctrl+");
    if (modifiers & kModifierAlt) out.append("Alt+");
    if (modifiers & kModifierSuper) out.append("Super+");
}

} // namespace

bool PlatformDemo::onStart(DemoContext&) { return true; }

void PlatformDemo::onStop(DemoContext& context) {
    // Leave the window as the selector expects it.
    m_audio.close();
    stopTextInput(context.window);
    setCursorMode(context.window, CursorMode::Normal);
    setWindowMode(context.window, WindowMode::Windowed);
    for (u32 i = 0; i < kMaxGamepads; ++i) {
        setGamepadRumble(i, 0.0f, 0.0f);
    }
}

void PlatformDemo::renderTone(f32* samples, u32 frames, u32 channels, void* user) {
    PlatformDemo* demo = static_cast<PlatformDemo*>(user);
    if (!demo->m_toneOn.load(MemoryOrder::Relaxed)) {
        return; // the device has zeroed the buffer
    }
    const f64 step = 440.0 / static_cast<f64>(demo->m_toneRate);
    for (u32 f = 0; f < frames; ++f) {
        const f32 value = 0.1f * static_cast<f32>(sin(kTwoPiF64 * demo->m_tonePhase));
        demo->m_tonePhase += step;
        if (demo->m_tonePhase >= 1.0) demo->m_tonePhase -= 1.0;
        for (u32 c = 0; c < channels; ++c) {
            samples[f * channels + c] = value;
        }
    }
}

void PlatformDemo::toggleAudio() {
    if (!m_audio.isOpen()) {
        AudioDesc desc;
        desc.callback = &renderTone;
        desc.user = this;
        if (!m_audio.open(desc)) {
            return;
        }
        m_toneRate = m_audio.format().sampleRate;
    }
    m_toneOn.store(!m_toneOn.load());
}

void PlatformDemo::setMode(DemoContext& context, WindowMode mode) {
    m_mode = m_mode == mode ? WindowMode::Windowed : mode;
    setWindowMode(context.window, m_mode);
}

void PlatformDemo::onEvent(DemoContext& context, const Event& event) {
    Window* window = context.window;
    switch (event.type) {
    case EventType::KeyDown:
    case EventType::KeyUp: {
        const bool down = event.type == EventType::KeyDown;
        m_lastKey = event.key.key;
        m_lastKeyDown = down;
        m_lastModifiers = event.key.modifiers;
        if (!event.key.repeat) {
            m_keysHeld = down ? m_keysHeld + 1 : (m_keysHeld > 0 ? m_keysHeld - 1 : 0);
        }
        if (!down || event.key.repeat) {
            break;
        }
        switch (event.key.key) {
        case Key::F1:
            if (textInputActive(window)) {
                stopTextInput(window);
            } else {
                startTextInput(window);
                setTextInputArea(window, 20, 300, 400, 30);
            }
            break;
        case Key::F2:
            m_clipboardStatus = setClipboardText(m_typed.size() ? m_typed.cStr() : "Nothonics clipboard test") ? String("copied")
                                                                                                              : String("copy failed");
            break;
        case Key::F3: {
            String text;
            if (clipboardText(text)) {
                m_typed.append(text);
                m_clipboardStatus = String("pasted");
            } else {
                m_clipboardStatus = String("clipboard empty");
            }
            break;
        }
        case Key::F4:
            setCursorMode(window, cursorMode(window) == CursorMode::Locked ? CursorMode::Normal : CursorMode::Locked);
            break;
        case Key::F5:
            setCursorMode(window, cursorMode(window) == CursorMode::Hidden ? CursorMode::Normal : CursorMode::Hidden);
            break;
        case Key::F6: setMode(context, WindowMode::Fullscreen); break;
        case Key::F7: setMode(context, WindowMode::Borderless); break;
        case Key::F8: toggleAudio(); break;
        case Key::F9:
            for (u32 i = 0; i < kMaxGamepads; ++i) setGamepadRumble(i, 0.6f, 0.6f);
            m_rumbleRemaining = 0.5;
            break;
        case Key::Backspace:
            if (textInputActive(window) && m_typed.size() > 0) {
                // Remove the last UTF-8 character.
                u32 size = m_typed.size();
                do { --size; } while (size > 0 && (static_cast<u8>(m_typed.cStr()[size]) & 0xC0) == 0x80);
                m_typed = String(m_typed.view().substr(0, size));
            }
            break;
        default: break;
        }
        break;
    }
    case EventType::TextInput: m_typed.append(event.text.utf8); break;
    case EventType::TextComposition: m_composition = String(event.composition.text); break;
    case EventType::MouseMove:
        m_mouseX = event.mouseMove.x;
        m_mouseY = event.mouseMove.y;
        break;
    case EventType::MouseButtonDown: m_mouseButtons |= 1u << static_cast<u32>(event.mouseButton.button); break;
    case EventType::MouseButtonUp: m_mouseButtons &= ~(1u << static_cast<u32>(event.mouseButton.button)); break;
    case EventType::MouseWheel: m_wheel += event.mouseWheel.delta; break;
    case EventType::MouseRawMotion:
        m_rawX += event.mouseMotion.dx;
        m_rawY += event.mouseMotion.dy;
        break;
    case EventType::MouseEnter: m_mouseInside = true; break;
    case EventType::MouseLeave: m_mouseInside = false; break;
    case EventType::TouchBegin:
        ++m_touches;
        [[fallthrough]];
    case EventType::TouchMove:
        m_touchX = event.touch.x;
        m_touchY = event.touch.y;
        break;
    case EventType::TouchEnd:
    case EventType::TouchCancel:
        if (m_touches > 0) --m_touches;
        break;
    case EventType::GamepadConnected:
    case EventType::GamepadDisconnected:
        m_gamepadEvent = String();
        m_gamepadEvent.appendFormat("pad %u %s", event.gamepad,
                                    event.type == EventType::GamepadConnected ? "connected" : "disconnected");
        break;
    case EventType::FullscreenChanged:
        if (!event.fullscreen && m_mode == WindowMode::Fullscreen) m_mode = WindowMode::Windowed;
        break;
    default: break;
    }
}

void PlatformDemo::onUpdate(DemoContext& context, f64 deltaSeconds) {
    if (m_rumbleRemaining > 0.0) {
        m_rumbleRemaining -= deltaSeconds;
        if (m_rumbleRemaining <= 0.0) {
            for (u32 i = 0; i < kMaxGamepads; ++i) setGamepadRumble(i, 0.0f, 0.0f);
        }
    }
    if (m_autorunRemaining <= 0.0) {
        return;
    }
    // Unattended: one toggle every half second, each undone by the next step.
    m_autorunElapsed += deltaSeconds;
    m_autorunRemaining -= deltaSeconds;
    if (m_autorunElapsed >= 0.5) {
        m_autorunElapsed = 0.0;
        Window* window = context.window;
        switch (m_autorunStep++ % 10) {
        case 0: startTextInput(window); break;
        case 1: stopTextInput(window); break;
        case 2: setMode(context, WindowMode::Borderless); break;
        case 3: setMode(context, WindowMode::Borderless); break; // back to windowed
        case 4: setCursorMode(window, CursorMode::Hidden); break;
        case 5: setCursorMode(window, CursorMode::Normal); break;
        case 6: toggleAudio(); break;
        case 7: toggleAudio(); break;
        case 8: setMode(context, WindowMode::Fullscreen); break;
        case 9: setMode(context, WindowMode::Fullscreen); break; // back to windowed
        default: break;
        }
    }
    if (m_autorunRemaining <= 0.0) {
        context.requestQuit();
    }
}

void PlatformDemo::onRender(DemoContext& context, rhi::CommandList* commands) {
    render::ShapeRenderer2D& shapes = *context.shapes;
    const Extent2D extent = context.extent;
    const f32 s = max(1.0f, floor(static_cast<f32>(extent.height) / 540.0f));
    const f32 left = 20.0f * s;
    f32 y = 16.0f * s;
    const f32 line = 12.0f * s;
    Window* window = context.window;

    shapes.beginScreen(extent);
    render::drawText(shapes, Vec2{left, y}, "PLATFORM", 3.0f * s, kTextColor);
    y += 34.0f * s;

    String text;
    auto row = [&](const char* label, const String& value, LinearColor color = kTextColor) {
        render::drawText(shapes, Vec2{left, y}, label, 2.0f * s, kMutedColor);
        render::drawText(shapes, Vec2{left + 132.0f * s, y}, value.view(), 2.0f * s, color); // labels are up to 10 glyphs
        y += 2.0f * line;
    };

    text.clear();
    text.appendFormat("%ux%u px  dpi %.2f  %s  %s  cursor %s", extent.width, extent.height,
                      static_cast<f64>(windowDpiScale(window)), modeName(windowMode(window)),
                      windowHasFocus(window) ? "focused" : "unfocused", cursorModeName(cursorMode(window)));
    row("Window", text);

    text.clear();
    appendModifiers(text, m_lastModifiers);
    text.appendFormat("%s %s  (%u held)", keyName(m_lastKey), m_lastKeyDown ? "down" : "up", m_keysHeld);
    row("Keyboard", text);

    text.clear();
    text.appendFormat("%d,%d %s  buttons %c%c%c%c%c  wheel %.1f  raw %.0f,%.0f", m_mouseX, m_mouseY,
                      m_mouseInside ? "inside" : "outside", (m_mouseButtons & 1) ? 'L' : '-', (m_mouseButtons & 2) ? 'R' : '-',
                      (m_mouseButtons & 4) ? 'M' : '-', (m_mouseButtons & 8) ? '4' : '-', (m_mouseButtons & 16) ? '5' : '-',
                      static_cast<f64>(m_wheel), static_cast<f64>(m_rawX), static_cast<f64>(m_rawY));
    row("Mouse", text);

    text.clear();
    text.appendFormat("%u down, last %.0f,%.0f", m_touches, static_cast<f64>(m_touchX), static_cast<f64>(m_touchY));
    row("Touch", text);

    text.clear();
    bool anyPad = false;
    for (u32 i = 0; i < kMaxGamepads; ++i) {
        GamepadState pad;
        if (!gamepadState(i, pad)) continue;
        anyPad = true;
        text.appendFormat("#%u L %.2f,%.2f R %.2f,%.2f T %.2f/%.2f buttons %04x  ", i,
                          static_cast<f64>(pad.axis(GamepadAxis::LeftX)), static_cast<f64>(pad.axis(GamepadAxis::LeftY)),
                          static_cast<f64>(pad.axis(GamepadAxis::RightX)), static_cast<f64>(pad.axis(GamepadAxis::RightY)),
                          static_cast<f64>(pad.axis(GamepadAxis::LeftTrigger)),
                          static_cast<f64>(pad.axis(GamepadAxis::RightTrigger)), pad.buttons);
    }
    if (!anyPad) {
        text.append("none connected (");
        text.append(m_gamepadEvent);
        text.append(")");
    }
    row("Gamepads", text);

    text.clear();
    text.append(textInputActive(window) ? "ON  " : "off ");
    appendPrintable(text, m_typed);
    row("Text", text, textInputActive(window) ? kAccentColor : kTextColor);
    text.clear();
    appendPrintable(text, m_composition);
    row("Composing", text, kAccentColor);
    row("Clipboard", m_clipboardStatus);

    text.clear();
    if (m_audio.isOpen()) {
        text.appendFormat("%u Hz %u ch, tone %s, %llu frames", m_audio.format().sampleRate, m_audio.format().channels,
                          m_toneOn.load() ? "on" : "off", static_cast<unsigned long long>(m_audio.framesRendered()));
    } else {
        text.append("closed");
    }
    row("Audio", text);

    const CpuInfo& cpu = cpuInfo();
    text.clear();
    text.appendFormat("%s, %u cores / %u threads", cpu.brand, cpu.physicalCores, cpu.logicalProcessors);
    row("Processor", text);

    const MemoryStatus memory = memoryStatus();
    const PowerStatus power = powerStatus();
    text.clear();
    text.appendFormat("%llu of %llu MiB free, process %llu MiB;  power %s %d%%",
                      static_cast<unsigned long long>(memory.availablePhysical >> 20),
                      static_cast<unsigned long long>(memory.totalPhysical >> 20),
                      static_cast<unsigned long long>(memory.processUsage >> 20),
                      power.source == PowerSource::Mains ? "mains" : power.source == PowerSource::Battery ? "battery" : "?",
                      power.batteryPercent);
    row("System", text);

    const char* help = "F1 text  F2 copy  F3 paste  F4 lock cursor  F5 hide cursor  F6 fullscreen  F7 borderless  "
                       "F8 tone  F9 rumble  Esc back";
    render::drawText(shapes, Vec2{left, static_cast<f32>(extent.height) - 24.0f * s}, help, 2.0f * s, kMutedColor);
    shapes.render(commands);
}

} // namespace sandbox
