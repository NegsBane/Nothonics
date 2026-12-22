#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/Platform/Gamepad.h>

// Input recording: every raw input event and gamepad state, frame by frame, with each frame's
// time step. Played back through the InputSystem, it reproduces the same actions exactly, for
// replays, bug reports and automated tests (use playbackDeltaTime() as the frame's step to keep
// the game deterministic).
namespace nt::input {

struct RecordedFrame {
    f64 deltaSeconds = 0;
    u32 firstEvent = 0; // into InputRecording::events
    u32 eventCount = 0;
    platform::GamepadState gamepads[platform::kMaxGamepads];
};

struct InputRecording {
    Array<RecordedFrame> frames;
    Array<platform::Event> events; // window pointers and text compositions are not kept

    u32 frameCount() const { return frames.size(); }
    void clear();
    // A compact binary form.
    void save(Array<u8>& out) const;
    bool load(Span<const u8> data);
};

} // namespace nt::input
