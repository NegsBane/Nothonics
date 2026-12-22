#pragma once

#include <Game/Demo.h>

#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Audio.h>

namespace sandbox {

// Shows what the platform layer sees, live: window state, keyboard, mouse (including raw motion),
// touch, gamepads, text input and IME composition, the clipboard, audio output, and processor,
// memory and power information. For checking input devices by hand.
//
// Keys (F-keys, so they never clash with typing): F1 text input, F2 copy, F3 paste, F4 lock the
// cursor, F5 hide the cursor, F6 fullscreen, F7 borderless, F8 audio test tone, F9 gamepad
// rumble. Esc returns to the selector.
class PlatformDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onStop(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    void onRender(DemoContext& context, nt::rhi::CommandList* commands) override;

    // Runs unattended: exercises each toggle in turn, then quits.
    void setAutorun(nt::u32 seconds) override { m_autorunRemaining = static_cast<nt::f64>(seconds); }

private:
    static void renderTone(nt::f32* samples, nt::u32 frames, nt::u32 channels, void* user);
    void toggleAudio();
    void setMode(DemoContext& context, nt::platform::WindowMode mode);

    // Keyboard and mouse.
    nt::platform::Key m_lastKey = nt::platform::Key::Unknown;
    bool m_lastKeyDown = false;
    nt::u8 m_lastModifiers = 0;
    nt::u32 m_keysHeld = 0;
    nt::i32 m_mouseX = 0;
    nt::i32 m_mouseY = 0;
    nt::u32 m_mouseButtons = 0;
    nt::f32 m_wheel = 0.0f;
    nt::f32 m_rawX = 0.0f;
    nt::f32 m_rawY = 0.0f;
    bool m_mouseInside = false;

    // Touch.
    nt::u32 m_touches = 0;
    nt::f32 m_touchX = 0.0f;
    nt::f32 m_touchY = 0.0f;

    // Text.
    nt::String m_typed;
    nt::String m_composition;
    nt::String m_clipboardStatus{"-"};

    // Gamepads.
    nt::String m_gamepadEvent{"-"};
    nt::f64 m_rumbleRemaining = 0.0;

    // Audio (the callback runs on the audio thread).
    nt::platform::AudioDevice m_audio;
    nt::Atomic<bool> m_toneOn{false};
    nt::f64 m_tonePhase = 0.0;
    nt::u32 m_toneRate = 48000;

    nt::platform::WindowMode m_mode = nt::platform::WindowMode::Windowed;
    nt::f64 m_autorunRemaining = 0.0;
    nt::f64 m_autorunElapsed = 0.0;
    nt::u32 m_autorunStep = 0;
};

} // namespace sandbox
