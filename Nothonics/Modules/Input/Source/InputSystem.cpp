#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Input/InputSystem.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::input {

using platform::Event;
using platform::EventType;

namespace {

bool testBit(const u64* words, u32 bit) { return (words[bit >> 6] >> (bit & 63)) & 1u; }
void setBit(u64* words, u32 bit) { words[bit >> 6] |= 1ull << (bit & 63); }
void clearBit(u64* words, u32 bit) { words[bit >> 6] &= ~(1ull << (bit & 63)); }

f32 applyDeadZone(f32 value, f32 minimum, f32 maximum) {
    const f32 magnitude = abs(value);
    if (magnitude <= minimum) return 0.0f;
    const f32 scaled = maximum > minimum ? min((magnitude - minimum) / (maximum - minimum), 1.0f) : 1.0f;
    return value < 0 ? -scaled : scaled;
}

f32 applyCurve(f32 value, f32 exponent) {
    const f32 magnitude = pow(abs(value), exponent);
    return value < 0 ? -magnitude : magnitude;
}

// Runs the processors over a binding's output (x carries one-dimensional values).
Vec2 process(const Binding& binding, Vec2 v) {
    for (u32 i = 0; i < binding.processorCount; ++i) {
        const Processor& p = binding.processors[i];
        switch (p.kind) {
        case Processor::Kind::DeadZone:
            v = {applyDeadZone(v.x, p.a, p.b), applyDeadZone(v.y, p.a, p.b)};
            break;
        case Processor::Kind::RadialDeadZone: {
            const f32 magnitude = length(v);
            if (magnitude <= p.a) {
                v = {};
            } else {
                const f32 scaled = p.b > p.a ? min((magnitude - p.a) / (p.b - p.a), 1.0f) : 1.0f;
                v = v * (scaled / magnitude);
            }
            break;
        }
        case Processor::Kind::Scale: v = {v.x * p.a, v.y * (p.b != 0 ? p.b : p.a)}; break;
        case Processor::Kind::Invert: v = {p.a != 0 ? -v.x : v.x, p.b != 0 ? -v.y : v.y}; break;
        case Processor::Kind::Curve: v = {applyCurve(v.x, p.a), applyCurve(v.y, p.a)}; break;
        case Processor::Kind::Clamp: v = {clamp(v.x, p.a, p.b), clamp(v.y, p.a, p.b)}; break;
        case Processor::Kind::Normalize: {
            const f32 magnitude = length(v);
            if (magnitude > 1.0f) v = v / magnitude;
            break;
        }
        }
    }
    return v;
}

} // namespace

InputSystem::InputSystem() = default;

InputSystem::~InputSystem() {
    for (InputContext* context : m_contexts) deleteObject(heapAllocator(), context);
}

// --- Events and frames -----------------------------------------------------------------------

void InputSystem::handleEvent(const Event& event) {
    if (m_playback) {
        return; // live input is ignored while a recording plays
    }
    if (m_recording && event.type != EventType::TextComposition) {
        Event copy = event;
        copy.window = nullptr;
        m_recording->events.push(copy);
    }
    applyEvent(event);
}

void InputSystem::applyEvent(const Event& event) {
    DeviceState& s = m_live;
    switch (event.type) {
    case EventType::TouchBegin:
    case EventType::TouchMove:
    case EventType::TouchEnd:
    case EventType::TouchCancel: {
        const bool owned = m_virtual.handleEvent(event);
        m_gestures.handleEvent(event, m_time);
        if (owned && event.type == EventType::TouchBegin) m_gestures.ignoreTouch(event.touch.id);
        break;
    }
    case EventType::KeyDown: {
        const u32 key = static_cast<u32>(event.key.key);
        if (!testBit(s.keys, key)) setBit(s.keysPressed, key);
        setBit(s.keys, key);
        s.modifiers = event.key.modifiers;
        break;
    }
    case EventType::KeyUp: {
        const u32 key = static_cast<u32>(event.key.key);
        if (testBit(s.keys, key)) setBit(s.keysReleased, key);
        clearBit(s.keys, key);
        s.modifiers = event.key.modifiers;
        break;
    }
    case EventType::MouseMove:
        s.mousePosition = {static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)};
        m_virtual.handleEvent(event);
        break;
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp: {
        const u8 bit = static_cast<u8>(1u << static_cast<u32>(event.mouseButton.button));
        s.mousePosition = {static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        if (event.type == EventType::MouseButtonDown) {
            if (!(s.mouseButtons & bit)) s.mousePressed |= bit;
            s.mouseButtons |= bit;
        } else {
            if (s.mouseButtons & bit) s.mouseReleased |= bit;
            s.mouseButtons &= static_cast<u8>(~bit);
        }
        s.modifiers = event.mouseButton.modifiers;
        m_virtual.handleEvent(event);
        break;
    }
    case EventType::MouseRawMotion: s.mouseDelta += Vec2{event.mouseMotion.dx, event.mouseMotion.dy}; break;
    case EventType::MouseWheel: s.wheel += Vec2{event.mouseWheel.delta, event.mouseWheel.horizontal}; break;
    case EventType::FocusLost:
        // Nothing stays held while the window is in the background.
        for (u32 i = 0; i < DeviceState::kKeyWords; ++i) {
            s.keysReleased[i] |= s.keys[i];
            s.keys[i] = 0;
            s.keysPressed[i] = 0;
        }
        s.mouseReleased |= s.mouseButtons;
        s.mousePressed = 0;
        s.mouseButtons = 0;
        s.modifiers = 0;
        m_virtual.releaseAll();
        m_gestures.reset();
        break;
    default: break;
    }
}

void InputSystem::update(f64 deltaSeconds) {
    if (m_playback) {
        if (m_playbackFrame >= m_playback->frames.size()) {
            stopPlayback();
        } else {
            const RecordedFrame& frame = m_playback->frames[m_playbackFrame++];
            m_playbackDelta = frame.deltaSeconds;
            deltaSeconds = frame.deltaSeconds;
            for (u32 i = 0; i < frame.eventCount; ++i) applyEvent(m_playback->events[frame.firstEvent + i]);
            for (u32 g = 0; g < platform::kMaxGamepads; ++g) m_live.gamepads[g] = frame.gamepads[g];
        }
    }
    if (!m_playback) {
        for (u32 g = 0; g < platform::kMaxGamepads; ++g) {
            if (m_simulating[g]) {
                m_live.gamepads[g] = m_simulated[g];
            } else {
                platform::gamepadState(g, m_live.gamepads[g]);
            }
        }
    }
    if (m_recording) {
        RecordedFrame frame;
        frame.deltaSeconds = deltaSeconds;
        const u32 recorded = m_recording->frames.empty() ? 0 : m_recording->frames.back().firstEvent + m_recording->frames.back().eventCount;
        frame.firstEvent = recorded;
        frame.eventCount = m_recording->events.size() - recorded;
        for (u32 g = 0; g < platform::kMaxGamepads; ++g) frame.gamepads[g] = m_live.gamepads[g];
        m_recording->frames.push(frame);
    }

    m_time += deltaSeconds;
    for (u32 i = 0; i < m_virtual.count() && i < DeviceState::kMaxVirtualControls; ++i) {
        for (u16 part = 0; part < 3; ++part) m_live.virtualValues[i][part] = m_virtual.value(static_cast<u8>(i), part);
    }
    m_previous = m_current;
    m_current = m_live;
    // Per-frame accumulators start over.
    for (u32 i = 0; i < DeviceState::kKeyWords; ++i) {
        m_live.keysPressed[i] = 0;
        m_live.keysReleased[i] = 0;
    }
    m_live.mousePressed = 0;
    m_live.mouseReleased = 0;
    m_live.mouseDelta = {};
    m_live.wheel = {};

    m_gestures.update(m_time);
    updateRebind();
    evaluateActions(deltaSeconds);
    m_haptics.update(deltaSeconds);
}

// --- Device queries ----------------------------------------------------------------------------

namespace {
const HashMap<u32, bool>& noConsumption() {
    static const HashMap<u32, bool> empty;
    return empty;
}
} // namespace

f32 InputSystem::controlValue(const DeviceState& s, Control control, const HashMap<u32, bool>& consumed) const {
    if (consumed.contains(control.key32())) return 0.0f;
    switch (control.device) {
    case Device::Keyboard:
        // A key tapped and released between updates still counts for one frame.
        return control.code < static_cast<u32>(platform::Key::Count) &&
                       (testBit(s.keys, control.code) || testBit(s.keysPressed, control.code))
                   ? 1.0f
                   : 0.0f;
    case Device::Mouse:
        switch (static_cast<MouseControl>(control.code)) {
        case MouseControl::X: return s.mousePosition.x;
        case MouseControl::Y: return s.mousePosition.y;
        case MouseControl::DeltaX: return s.mouseDelta.x;
        case MouseControl::DeltaY: return s.mouseDelta.y;
        case MouseControl::Wheel: return s.wheel.x;
        case MouseControl::WheelHorizontal: return s.wheel.y;
        default: {
            const u8 bit = static_cast<u8>(1u << control.code);
            return ((s.mouseButtons | s.mousePressed) & bit) ? 1.0f : 0.0f;
        }
        }
    case Device::Gamepad: {
        f32 best = 0.0f;
        for (u32 g = 0; g < platform::kMaxGamepads; ++g) {
            if (control.index != kAnyGamepad && control.index != g) continue;
            const platform::GamepadState& pad = s.gamepads[g];
            if (!pad.connected) continue;
            const f32 v = control.code < kGamepadAxisBase
                              ? (pad.pressed(static_cast<platform::GamepadButton>(control.code)) ? 1.0f : 0.0f)
                              : pad.axes[(control.code - kGamepadAxisBase) % static_cast<u32>(platform::GamepadAxis::Count)];
            if (abs(v) > abs(best)) best = v;
        }
        return best;
    }
    case Device::Touch: {
        const GestureFrame& g = m_gestures.frame();
        switch (static_cast<TouchControl>(control.code)) {
        case TouchControl::Tap: return g.tap ? 1.0f : 0.0f;
        case TouchControl::DoubleTap: return g.doubleTap ? 1.0f : 0.0f;
        case TouchControl::LongPress: return g.longPress ? 1.0f : 0.0f;
        case TouchControl::SwipeLeft: return g.swipe == SwipeDirection::Left ? 1.0f : 0.0f;
        case TouchControl::SwipeRight: return g.swipe == SwipeDirection::Right ? 1.0f : 0.0f;
        case TouchControl::SwipeUp: return g.swipe == SwipeDirection::Up ? 1.0f : 0.0f;
        case TouchControl::SwipeDown: return g.swipe == SwipeDirection::Down ? 1.0f : 0.0f;
        case TouchControl::PinchDelta: return g.pinchDelta;
        case TouchControl::RotateDelta: return g.rotateDelta;
        case TouchControl::PanX: return g.pan.x;
        case TouchControl::PanY: return g.pan.y;
        case TouchControl::TouchCount: return static_cast<f32>(g.touchCount);
        case TouchControl::PrimaryX: return g.primary.x;
        case TouchControl::PrimaryY: return g.primary.y;
        default: return 0.0f;
        }
    }
    case Device::Virtual:
        return control.index < DeviceState::kMaxVirtualControls && control.code < 3 ? s.virtualValues[control.index][control.code]
                                                                                    : 0.0f;
    case Device::None: return 0.0f;
    }
    return 0.0f;
}

f32 InputSystem::value(Control control) const { return controlValue(m_current, control, noConsumption()); }

bool InputSystem::isDownIn(const DeviceState& state, Control control) const {
    return abs(controlValue(state, control, noConsumption())) >= 0.5f;
}

bool InputSystem::down(Control control) const { return isDownIn(m_current, control); }

bool InputSystem::pressed(Control control) const {
    if (control.device == Device::Keyboard) return control.code < static_cast<u32>(platform::Key::Count) && testBit(m_current.keysPressed, control.code);
    if (control.device == Device::Mouse && control.code < static_cast<u16>(MouseControl::X)) return (m_current.mousePressed >> control.code) & 1u;
    if (control.device == Device::Touch && control.isButton()) return value(control) > 0.0f; // one-frame pulses
    // Others: compare with the previous frame.
    return isDownIn(m_current, control) && !isDownIn(m_previous, control);
}

bool InputSystem::released(Control control) const {
    if (control.device == Device::Keyboard) return control.code < static_cast<u32>(platform::Key::Count) && testBit(m_current.keysReleased, control.code);
    if (control.device == Device::Mouse && control.code < static_cast<u16>(MouseControl::X)) return (m_current.mouseReleased >> control.code) & 1u;
    return !isDownIn(m_current, control) && isDownIn(m_previous, control);
}

bool InputSystem::gamepadConnected(u32 index) const { return index < platform::kMaxGamepads && m_current.gamepads[index].connected; }

void InputSystem::simulateGamepad(u32 index, const platform::GamepadState* state) {
    if (index >= platform::kMaxGamepads) return;
    m_simulating[index] = state != nullptr;
    m_simulated[index] = state ? *state : platform::GamepadState{};
}

// --- Actions -----------------------------------------------------------------------------------

InputContext& InputSystem::addContext(StringView name, i32 priority) {
    InputContext* context = newObject<InputContext>(heapAllocator(), name, priority);
    m_contexts.push(context);
    return *context;
}

InputContext* InputSystem::findContext(StringView name) {
    for (InputContext* context : m_contexts) {
        if (context->name() == name) return context;
    }
    return nullptr;
}

Action* InputSystem::findAction(StringView path) {
    usize slash = 0;
    while (slash < path.size() && path[slash] != '/') ++slash;
    if (slash >= path.size()) return nullptr;
    InputContext* context = findContext(path.substr(0, slash));
    return context ? context->find(path.substr(slash + 1)) : nullptr;
}

void InputSystem::bindingValue(const Binding& binding, const HashMap<u32, bool>& consumed, f32& scalar, Vec2& vector) const {
    scalar = 0;
    vector = {};
    if (binding.modifiers && (m_current.modifiers & binding.modifiers) != binding.modifiers) {
        return;
    }
    auto v = [&](u32 i) { return controlValue(m_current, binding.controls[i], consumed); };
    Vec2 raw{};
    switch (binding.kind) {
    case Binding::Kind::Single: raw = {v(0), 0}; break;
    case Binding::Kind::Composite1D: raw = {v(1) - v(0), 0}; break;
    case Binding::Kind::Composite2D: {
        raw = {v(3) - v(2), v(0) - v(1)}; // right - left, up - down
        const f32 magnitude = length(raw);
        if (magnitude > 1.0f) raw = raw / magnitude; // diagonals are not faster
        break;
    }
    case Binding::Kind::Stick: raw = {v(0), v(1)}; break;
    }
    vector = process(binding, raw);
    scalar = vector.x;
}

void InputSystem::evaluateActions(f64 deltaSeconds) {
    // Highest priority first (stable for equal priorities).
    Array<InputContext*>& ordered = m_ordered;
    ordered.clear();
    for (InputContext* context : m_contexts) ordered.push(context);
    for (u32 i = 1; i < ordered.size(); ++i) {
        InputContext* value = ordered[i];
        u32 j = i;
        while (j > 0 && ordered[j - 1]->priority() < value->priority()) {
            ordered[j] = ordered[j - 1];
            --j;
        }
        ordered[j] = value;
    }
    HashMap<u32, bool>& consumed = m_consumed;
    consumed.clear();
    bool blocked = false;
    for (InputContext* context : ordered) {
        if (!context->enabled || blocked) {
            for (u32 a = 0; a < context->actionCount(); ++a) context->action(a).resetState();
            continue;
        }
        Array<u32>& usedControls = m_usedControls;
        usedControls.clear();
        for (u32 a = 0; a < context->actionCount(); ++a) {
            Action& action = context->action(a);
            f32 bestScalar = 0;
            Vec2 bestVector{};
            f32 bestMagnitude = 0;
            for (u32 b = 0; b < action.bindingCount(); ++b) {
                const Binding& binding = action.binding(b);
                f32 scalar;
                Vec2 vector;
                bindingValue(binding, consumed, scalar, vector);
                const f32 magnitude = action.type() == ActionType::Vector2 ? length(vector) : abs(scalar);
                if (magnitude > 0.0f) {
                    for (u32 c = 0; c < binding.controlCount; ++c) usedControls.push(binding.controls[c].key32());
                }
                if (magnitude > bestMagnitude) {
                    bestMagnitude = magnitude;
                    bestScalar = scalar;
                    bestVector = vector;
                }
            }
            const bool isDown = action.type() == ActionType::Button ? bestMagnitude >= action.pressThreshold : bestMagnitude > 0.0f;
            action.setState(action.type() == ActionType::Button ? bestMagnitude : bestScalar, bestVector, isDown, deltaSeconds);
        }
        // Controls this context used are hidden from the contexts below (after the whole context,
        // so its own actions can share controls).
        if (context->consumesInput) {
            for (u32 key : usedControls) consumed.insert(key, true);
        }
        blocked = context->blocksLower;
    }
}

// --- Rebinding ---------------------------------------------------------------------------------

void InputSystem::startRebind(Action& action, u32 bindingIndex, u32 part, u32 allowedDevices) {
    m_rebind = Rebind{};
    m_rebind.status = RebindStatus::Listening;
    m_rebind.action = &action;
    m_rebind.binding = bindingIndex;
    m_rebind.part = part;
    m_rebind.allowedDevices = allowedDevices;
    m_rebind.waitForRelease = true;
}

void InputSystem::cancelRebind() {
    if (m_rebind.status == RebindStatus::Listening) m_rebind.status = RebindStatus::Cancelled;
}

void InputSystem::updateRebind() {
    Rebind& r = m_rebind;
    if (r.status != RebindStatus::Listening) {
        return;
    }
    const DeviceState& s = m_current;
    auto allowed = [&](Device device) { return (r.allowedDevices >> static_cast<u32>(device)) & 1u; };
    if (r.waitForRelease) {
        // Whatever was held when listening began (the confirm button) must be let go first.
        bool anything = s.mouseButtons != 0;
        for (u64 word : s.keys) anything = anything || word != 0;
        for (const platform::GamepadState& pad : s.gamepads) anything = anything || pad.buttons != 0;
        if (!anything) r.waitForRelease = false;
        return;
    }
    Control found;
    if (testBit(s.keysPressed, static_cast<u32>(platform::Key::Escape))) {
        r.status = RebindStatus::Cancelled;
        return;
    }
    if (allowed(Device::Keyboard)) {
        for (u32 key = 1; key < static_cast<u32>(platform::Key::Count) && !found.valid(); ++key) {
            if (testBit(s.keysPressed, key)) found = Control::key(static_cast<platform::Key>(key));
        }
    }
    if (!found.valid() && allowed(Device::Mouse) && s.mousePressed) {
        for (u16 button = 0; button < 5 && !found.valid(); ++button) {
            if ((s.mousePressed >> button) & 1u) found = Control::mouse(static_cast<MouseControl>(button));
        }
    }
    if (!found.valid() && allowed(Device::Gamepad)) {
        for (u32 g = 0; g < platform::kMaxGamepads && !found.valid(); ++g) {
            const platform::GamepadState& now = s.gamepads[g];
            const platform::GamepadState& before = m_previous.gamepads[g];
            const u32 newButtons = now.buttons & ~before.buttons;
            for (u16 b = 0; b < static_cast<u16>(platform::GamepadButton::Count) && !found.valid(); ++b) {
                if ((newButtons >> b) & 1u) found = Control::gamepadButton(static_cast<platform::GamepadButton>(b));
            }
            for (u16 a = 0; a < static_cast<u16>(platform::GamepadAxis::Count) && !found.valid(); ++a) {
                if (abs(now.axes[a]) >= 0.5f && abs(before.axes[a]) < 0.5f) found = Control::gamepadAxis(static_cast<platform::GamepadAxis>(a));
            }
        }
    }
    if (!found.valid()) {
        return;
    }
    Action& action = *r.action;
    while (action.bindingCount() <= r.binding) action.bind(Control{});
    Binding& binding = action.binding(r.binding);
    if (r.part < 4) {
        binding.controls[r.part] = found;
        if (binding.controlCount <= r.part) binding.controlCount = static_cast<u8>(r.part + 1);
    }
    r.result = found;
    r.status = RebindStatus::Done;
}

void InputSystem::findConflicts(Control control, Array<Action*>& out) {
    for (InputContext* context : m_contexts) {
        if (!context->enabled) continue;
        for (u32 a = 0; a < context->actionCount(); ++a) {
            Action& action = context->action(a);
            bool uses = false;
            for (u32 b = 0; b < action.bindingCount() && !uses; ++b) {
                const Binding& binding = action.binding(b);
                for (u32 c = 0; c < binding.controlCount; ++c) uses = uses || binding.controls[c] == control;
            }
            if (uses) out.push(&action);
        }
    }
}

// --- Saved bindings ------------------------------------------------------------------------------

namespace {
const char* kindName(Binding::Kind kind) {
    switch (kind) {
    case Binding::Kind::Single: return "single";
    case Binding::Kind::Composite1D: return "composite1d";
    case Binding::Kind::Composite2D: return "composite2d";
    case Binding::Kind::Stick: return "stick";
    }
    return "single";
}

StringView trim(StringView text) {
    while (!text.empty() && (text[0] == ' ' || text[0] == '\t' || text[0] == '\r')) text = text.substr(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text = text.removeSuffix(1);
    return text;
}

// Splits off the next space-separated word.
StringView nextWord(StringView& text) {
    text = trim(text);
    usize end = 0;
    while (end < text.size() && text[end] != ' ' && text[end] != '\t') ++end;
    const StringView word = text.substr(0, end);
    text = text.substr(end);
    return word;
}
} // namespace

void InputSystem::saveBindings(String& out) const {
    out.append("# Nothonics input bindings: context/action/binding = kind controls...\n");
    for (const InputContext* context : m_contexts) {
        InputContext& c = const_cast<InputContext&>(*context);
        for (u32 a = 0; a < c.actionCount(); ++a) {
            Action& action = c.action(a);
            for (u32 b = 0; b < action.bindingCount(); ++b) {
                const Binding& binding = action.binding(b);
                out.appendFormat("%.*s/%.*s/%u = %s", static_cast<int>(c.name().size()), c.name().data(),
                                 static_cast<int>(action.name().size()), action.name().data(), b, kindName(binding.kind));
                for (u32 i = 0; i < binding.controlCount; ++i) {
                    out.append(' ');
                    out.append(controlName(binding.controls[i]));
                }
                out.append('\n');
            }
        }
    }
}

u32 InputSystem::loadBindings(StringView text) {
    u32 applied = 0;
    while (!text.empty()) {
        usize end = 0;
        while (end < text.size() && text[end] != '\n') ++end;
        StringView line = trim(text.substr(0, end));
        text = text.substr(end < text.size() ? end + 1 : end);
        if (line.empty() || line[0] == '#') continue;
        usize equals = 0;
        while (equals < line.size() && line[equals] != '=') ++equals;
        if (equals >= line.size()) continue;
        const StringView path = trim(line.substr(0, equals));
        StringView rest = line.substr(equals + 1);
        // path: context/action/index
        usize lastSlash = path.size();
        while (lastSlash > 0 && path[lastSlash - 1] != '/') --lastSlash;
        if (lastSlash == 0) continue;
        u32 index = 0;
        if (!parseU32(path.substr(lastSlash), index)) continue;
        Action* action = findAction(path.substr(0, lastSlash - 1));
        if (!action || index > action->bindingCount()) continue;

        const StringView kindWord = nextWord(rest);
        Binding::Kind kind = Binding::Kind::Single;
        u8 needed = 1;
        if (kindWord == "composite1d") { kind = Binding::Kind::Composite1D; needed = 2; }
        else if (kindWord == "composite2d") { kind = Binding::Kind::Composite2D; needed = 4; }
        else if (kindWord == "stick") { kind = Binding::Kind::Stick; needed = 2; }
        else if (kindWord != "single") continue;
        Control controls[4];
        bool ok = true;
        for (u8 i = 0; i < needed && ok; ++i) {
            controls[i] = parseControl(nextWord(rest));
            ok = controls[i].valid();
        }
        if (!ok) continue;
        Binding& binding = index < action->bindingCount() ? action->binding(index) : action->bind(Control{});
        binding.kind = kind;
        binding.controlCount = needed;
        for (u8 i = 0; i < needed; ++i) binding.controls[i] = controls[i];
        ++applied;
    }
    return applied;
}

// --- Recording ---------------------------------------------------------------------------------

void InputSystem::startRecording(InputRecording& recording) {
    recording.clear();
    m_recording = &recording;
}

void InputSystem::stopRecording() { m_recording = nullptr; }

void InputSystem::startPlayback(const InputRecording& recording) {
    m_playback = &recording;
    m_playbackFrame = 0;
    m_playbackDelta = 0;
    // Start from a clean slate, like the recording did.
    m_live = DeviceState{};
    m_current = DeviceState{};
    m_previous = DeviceState{};
    m_gestures.reset();
    m_virtual.releaseAll();
    for (InputContext* context : m_contexts) {
        for (u32 a = 0; a < context->actionCount(); ++a) context->action(a).resetState();
    }
}

void InputSystem::stopPlayback() {
    m_playback = nullptr;
    m_live = DeviceState{};
}

} // namespace nt::input
