#pragma once

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Input/Actions.h>
#include <Nothonics/Input/Gestures.h>
#include <Nothonics/Input/Haptics.h>
#include <Nothonics/Input/Recording.h>
#include <Nothonics/Input/VirtualControls.h>

// The input system: device state, actions in layered contexts, gestures, virtual controls,
// rebinding, haptics, and recording / playback.
//
//   InputSystem input;
//   onEvent(event):   input.handleEvent(event);
//   onFrame(dt):      input.update(dt);  ... read actions ...
namespace nt::input {

// Raw state of every device, for one frame.
struct DeviceState {
    static constexpr u32 kKeyWords = (static_cast<u32>(platform::Key::Count) + 63) / 64;

    u64 keys[kKeyWords] = {};
    u64 keysPressed[kKeyWords] = {};  // went down since the last update (survives a tap within a frame)
    u64 keysReleased[kKeyWords] = {};
    u8 modifiers = 0;
    u8 mouseButtons = 0;
    u8 mousePressed = 0;
    u8 mouseReleased = 0;
    Vec2 mousePosition{};
    Vec2 mouseDelta{};
    Vec2 wheel{};
    platform::GamepadState gamepads[platform::kMaxGamepads];
    static constexpr u32 kMaxVirtualControls = 32;
    f32 virtualValues[kMaxVirtualControls][3] = {}; // button, x, y per slot
};

enum class RebindStatus : u8 { Idle, Listening, Done, Cancelled };

class InputSystem {
public:
    InputSystem();
    ~InputSystem();
    InputSystem(const InputSystem&) = delete;
    InputSystem& operator=(const InputSystem&) = delete;

    // Feed every platform event (ignored during playback).
    void handleEvent(const platform::Event& event);
    // Once per frame, after the frame's events: computes device edges, gestures, actions and
    // haptics. During playback the recorded frame replaces live input.
    void update(f64 deltaSeconds);

    // --- Devices ------------------------------------------------------------------------------
    f32 value(Control control) const;
    bool down(Control control) const;
    bool pressed(Control control) const;  // went down this frame
    bool released(Control control) const;
    const DeviceState& state() const { return m_current; }
    // Gamepads seen this frame (with a GamepadConnected / Disconnected for changes).
    bool gamepadConnected(u32 index) const;
    // Supplies a gamepad slot instead of polling the hardware (tests, remote play, bots); null
    // resumes polling.
    void simulateGamepad(u32 index, const platform::GamepadState* state);

    // --- Contexts and actions ------------------------------------------------------------------
    InputContext& addContext(StringView name, i32 priority = 0);
    InputContext* findContext(StringView name);
    // "context/action".
    Action* findAction(StringView path);
    u32 contextCount() const { return m_contexts.size(); }
    InputContext& context(u32 index) { return *m_contexts[index]; }

    // --- Rebinding and saved bindings ----------------------------------------------------------
    // Listens for the next control the player presses (or moves past halfway) on the allowed
    // devices and puts it into part `part` of the binding. Escape cancels. Check rebindStatus() each frame.
    void startRebind(Action& action, u32 bindingIndex, u32 part = 0, u32 allowedDevices = ~0u);
    void cancelRebind();
    RebindStatus rebindStatus() const { return m_rebind.status; }
    Control reboundControl() const { return m_rebind.result; }
    // Actions (in enabled contexts) that already use `control`.
    void findConflicts(Control control, Array<Action*>& out);
    // Every binding's controls as text ("gameplay/move/0 = composite2d Keyboard/W Keyboard/S ...").
    void saveBindings(String& out) const;
    // Applies saved controls over the matching bindings; returns how many were applied.
    u32 loadBindings(StringView text);

    // --- Touch, virtual controls, haptics --------------------------------------------------------
    GestureRecognizer& gestures() { return m_gestures; }
    const GestureFrame& gesture() const { return m_gestures.frame(); }
    VirtualControls& virtualControls() { return m_virtual; }
    Haptics& haptics() { return m_haptics; }

    // --- Recording and playback ------------------------------------------------------------------
    void startRecording(InputRecording& recording);
    void stopRecording();
    bool recording() const { return m_recording != nullptr; }
    // Replays a recording, one frame per update(); live input is ignored until it ends.
    void startPlayback(const InputRecording& recording);
    void stopPlayback();
    bool playingBack() const { return m_playback != nullptr; }
    // The recorded frame's time step (use it as the game's step during playback).
    f64 playbackDeltaTime() const { return m_playbackDelta; }
    u32 playbackFrame() const { return m_playbackFrame; }

private:
    void applyEvent(const platform::Event& event);
    void evaluateActions(f64 deltaSeconds);
    bool isDownIn(const DeviceState& state, Control control) const;
    f32 controlValue(const DeviceState& state, Control control, const HashMap<u32, bool>& consumed) const;
    void bindingValue(const Binding& binding, const HashMap<u32, bool>& consumed, f32& scalar, Vec2& vector) const;
    void updateRebind();

    platform::GamepadState m_simulated[platform::kMaxGamepads];
    bool m_simulating[platform::kMaxGamepads] = {};
    DeviceState m_live;     // changed by events
    DeviceState m_current;  // this frame
    DeviceState m_previous; // the frame before
    f64 m_time = 0;
    Array<InputContext*> m_contexts;
    // Scratch reused every frame (no allocation once warm).
    Array<InputContext*> m_ordered;
    HashMap<u32, bool> m_consumed;
    Array<u32> m_usedControls;
    GestureRecognizer m_gestures;
    VirtualControls m_virtual;
    Haptics m_haptics;

    struct Rebind {
        RebindStatus status = RebindStatus::Idle;
        Action* action = nullptr;
        u32 binding = 0;
        u32 part = 0;
        u32 allowedDevices = 0;
        Control result;
        bool waitForRelease = false; // ignore controls already held when listening started
    } m_rebind;

    InputRecording* m_recording = nullptr;
    const InputRecording* m_playback = nullptr;
    u32 m_playbackFrame = 0;
    f64 m_playbackDelta = 0;
};

} // namespace nt::input
