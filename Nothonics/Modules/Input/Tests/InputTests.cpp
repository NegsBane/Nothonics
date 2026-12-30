#include <Nothonics/Input/Input.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::input;
using platform::Event;
using platform::EventType;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {

constexpr f64 kDt = 1.0 / 60.0;

Event keyEvent(Key key, bool down, u8 modifiers = 0) {
    Event e{};
    e.type = down ? EventType::KeyDown : EventType::KeyUp;
    e.key.key = key;
    e.key.repeat = false;
    e.key.modifiers = modifiers;
    return e;
}

Event mouseButtonEvent(platform::MouseButton button, bool down, i32 x = 0, i32 y = 0) {
    Event e{};
    e.type = down ? EventType::MouseButtonDown : EventType::MouseButtonUp;
    e.mouseButton.button = button;
    e.mouseButton.x = x;
    e.mouseButton.y = y;
    return e;
}

Event touchEvent(EventType type, u32 id, f32 x, f32 y) {
    Event e{};
    e.type = type;
    e.touch.id = id;
    e.touch.x = x;
    e.touch.y = y;
    e.touch.pressure = 1.0f;
    return e;
}

// A system with no real gamepads, whatever is plugged into the test machine.
struct TestInput {
    InputSystem input;
    platform::GamepadState pad;
    TestInput() {
        for (u32 g = 0; g < platform::kMaxGamepads; ++g) input.simulateGamepad(g, &pad);
    }
    void setPad(const platform::GamepadState* state) { input.simulateGamepad(0, state); }
    void key(Key k, bool down, u8 modifiers = 0) { input.handleEvent(keyEvent(k, down, modifiers)); }
    void step(f64 dt = kDt) { input.update(dt); }
};

platform::GamepadState connectedPad() {
    platform::GamepadState pad;
    pad.connected = true;
    return pad;
}

} // namespace

// --- Device abstraction ------------------------------------------------------------------------

NT_TEST(Input, ControlNamesRoundTrip) {
    const Control controls[] = {
        Control::key(Key::W),
        Control::key(Key::Num7),
        Control::key(Key::NumpadEnter),
        Control::mouse(MouseControl::Right),
        Control::mouse(MouseControl::DeltaY),
        Control::gamepadButton(GamepadButton::A),
        Control::gamepadButton(GamepadButton::DPadLeft, 2),
        Control::gamepadAxis(GamepadAxis::RightTrigger),
        Control::touch(TouchControl::SwipeUp),
        Control::virtualControl(3, VirtualPart::Y),
    };
    for (const Control& control : controls) {
        const String name = controlName(control);
        NT_EXPECT(parseControl(name.view()) == control);
    }
    NT_EXPECT(controlName(Control::key(Key::W)).view() == "Keyboard/W");
    NT_EXPECT(controlName(Control::gamepadButton(GamepadButton::DPadLeft, 2)).view() == "Gamepad3/DPadLeft");
    NT_EXPECT(!parseControl("Keyboard/NotAKey").valid());
    NT_EXPECT(!parseControl("Nonsense").valid());
}

NT_TEST(Input, KeyAndMouseEdges) {
    TestInput t;
    const Control space = Control::key(Key::Space);
    t.step();
    NT_EXPECT(!t.input.down(space));

    t.key(Key::Space, true);
    t.step();
    NT_EXPECT(t.input.down(space));
    NT_EXPECT(t.input.pressed(space));
    t.step();
    NT_EXPECT(t.input.down(space));
    NT_EXPECT(!t.input.pressed(space));
    t.key(Key::Space, false);
    t.step();
    NT_EXPECT(!t.input.down(space));
    NT_EXPECT(t.input.released(space));

    // A tap inside one frame still counts as pressed (and down) for that frame.
    t.key(Key::Space, true);
    t.key(Key::Space, false);
    t.step();
    NT_EXPECT(t.input.pressed(space));
    NT_EXPECT(t.input.released(space));
    NT_EXPECT(t.input.down(space));
    t.step();
    NT_EXPECT(!t.input.down(space));

    const Control left = Control::mouse(MouseControl::Left);
    t.input.handleEvent(mouseButtonEvent(platform::MouseButton::Left, true, 40, 50));
    Event motion{};
    motion.type = EventType::MouseRawMotion;
    motion.mouseMotion.dx = 3;
    motion.mouseMotion.dy = -2;
    t.input.handleEvent(motion);
    t.input.handleEvent(motion);
    t.step();
    NT_EXPECT(t.input.pressed(left));
    NT_EXPECT_NEAR(t.input.value(Control::mouse(MouseControl::X)), 40.0f, 1e-6f);
    NT_EXPECT_NEAR(t.input.value(Control::mouse(MouseControl::DeltaX)), 6.0f, 1e-6f);
    NT_EXPECT_NEAR(t.input.value(Control::mouse(MouseControl::DeltaY)), -4.0f, 1e-6f);
    t.step();
    NT_EXPECT(t.input.down(left));
    NT_EXPECT_NEAR(t.input.value(Control::mouse(MouseControl::DeltaX)), 0.0f, 1e-6f); // deltas are per frame

    // Losing focus releases everything held.
    Event focus{};
    focus.type = EventType::FocusLost;
    t.key(Key::A, true);
    t.input.handleEvent(focus);
    t.step();
    NT_EXPECT(!t.input.down(left));
    NT_EXPECT(t.input.released(left));
    NT_EXPECT(!t.input.down(Control::key(Key::A)));
}

NT_TEST(Input, GamepadControls) {
    TestInput t;
    platform::GamepadState pad = connectedPad();
    pad.buttons = 1u << static_cast<u32>(GamepadButton::A);
    pad.axes[static_cast<u32>(GamepadAxis::LeftX)] = -0.75f;
    t.setPad(&pad);
    t.step();
    NT_EXPECT(t.input.gamepadConnected(0));
    NT_EXPECT(!t.input.gamepadConnected(1));
    NT_EXPECT(t.input.pressed(Control::gamepadButton(GamepadButton::A)));
    NT_EXPECT(t.input.pressed(Control::gamepadButton(GamepadButton::A, 0)));
    NT_EXPECT(!t.input.down(Control::gamepadButton(GamepadButton::A, 1)));
    NT_EXPECT_NEAR(t.input.value(Control::gamepadAxis(GamepadAxis::LeftX)), -0.75f, 1e-6f);
    t.step();
    NT_EXPECT(!t.input.pressed(Control::gamepadButton(GamepadButton::A)));
    pad.buttons = 0;
    t.setPad(&pad);
    t.step();
    NT_EXPECT(t.input.released(Control::gamepadButton(GamepadButton::A)));
}

// --- Actions, composites, processors -----------------------------------------------------------

NT_TEST(Input, ButtonActionsAndHeldTime) {
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& jump = play.addAction("jump", ActionType::Button);
    jump.bind(Control::key(Key::Space));
    jump.bind(Control::gamepadButton(GamepadButton::A));
    NT_EXPECT(t.input.findAction("play/jump") == &jump);
    NT_EXPECT(t.input.findAction("play/nothing") == nullptr);

    t.key(Key::Space, true);
    t.step();
    NT_EXPECT(jump.pressed());
    NT_EXPECT(jump.down());
    t.step();
    t.step();
    NT_EXPECT(!jump.pressed());
    NT_EXPECT_NEAR(jump.heldSeconds(), static_cast<f32>(2 * kDt), 1e-4f);
    t.key(Key::Space, false);
    t.step();
    NT_EXPECT(jump.released());
    NT_EXPECT(!jump.down());

    // The second binding works too.
    platform::GamepadState pad = connectedPad();
    pad.buttons = 1u << static_cast<u32>(GamepadButton::A);
    t.setPad(&pad);
    t.step();
    NT_EXPECT(jump.pressed());

    // Modifier requirement: Ctrl+S only.
    Action& save = play.addAction("save", ActionType::Button);
    save.bind(Control::key(Key::S)).requireModifiers(platform::kModifierControl);
    t.key(Key::S, true);
    t.step();
    NT_EXPECT(!save.down());
    t.key(Key::S, false);
    t.step();
    t.key(Key::LeftControl, true, platform::kModifierControl);
    t.key(Key::S, true, platform::kModifierControl);
    t.step();
    NT_EXPECT(save.pressed());
}

NT_TEST(Input, WaitForRelease) {
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& strike = play.addAction("strike", ActionType::Button);
    strike.bind(Control::key(Key::Space));

    // The press that captured the mouse is not a blow, however long it is held
    t.key(Key::Space, true);
    strike.waitForRelease();
    for (u32 i = 0; i < 3; ++i) {
        t.step();
        NT_EXPECT(!strike.pressed() && !strike.down() && !strike.released());
        NT_EXPECT_NEAR(strike.value(), 0.0f, 1e-6f);
    }
    t.key(Key::Space, false);
    t.step();
    NT_EXPECT(!strike.released());

    // The next one is
    t.key(Key::Space, true);
    t.step();
    NT_EXPECT(strike.pressed() && strike.down());

    // Asked for while it is down: it ends now, and only once
    strike.waitForRelease();
    t.step();
    NT_EXPECT(strike.released() && !strike.down());
    t.step();
    NT_EXPECT(!strike.released() && !strike.down());
}

NT_TEST(Input, CompositeAxes) {
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& throttle = play.addAction("throttle", ActionType::Axis);
    throttle.bindComposite1D(Control::key(Key::S), Control::key(Key::W));
    Action& move = play.addAction("move", ActionType::Vector2);
    move.bindComposite2D(Control::key(Key::Up), Control::key(Key::Down), Control::key(Key::Left), Control::key(Key::Right));
    move.bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY));

    t.key(Key::W, true);
    t.step();
    NT_EXPECT_NEAR(throttle.value(), 1.0f, 1e-6f);
    t.key(Key::S, true);
    t.step();
    NT_EXPECT_NEAR(throttle.value(), 0.0f, 1e-6f); // both cancel
    t.key(Key::W, false);
    t.step();
    NT_EXPECT_NEAR(throttle.value(), -1.0f, 1e-6f);

    t.key(Key::Up, true);
    t.key(Key::Right, true);
    t.step();
    // Diagonals are normalized.
    NT_EXPECT_NEAR(move.vector().x, 0.70710678f, 1e-5f);
    NT_EXPECT_NEAR(move.vector().y, 0.70710678f, 1e-5f);
    t.key(Key::Up, false);
    t.key(Key::Right, false);

    // The stick wins when it is the larger input.
    platform::GamepadState pad = connectedPad();
    pad.axes[static_cast<u32>(GamepadAxis::LeftX)] = -0.4f;
    pad.axes[static_cast<u32>(GamepadAxis::LeftY)] = 0.3f;
    t.setPad(&pad);
    t.step();
    NT_EXPECT_NEAR(move.vector().x, -0.4f, 1e-6f);
    NT_EXPECT_NEAR(move.vector().y, 0.3f, 1e-6f);
    NT_EXPECT(move.down());
}

NT_TEST(Input, Processors) {
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& steer = play.addAction("steer", ActionType::Axis);
    steer.bind(Control::gamepadAxis(GamepadAxis::LeftX)).process(Processor::deadZone(0.2f, 0.9f));
    Action& look = play.addAction("look", ActionType::Vector2);
    look.bindStick(Control::gamepadAxis(GamepadAxis::RightX), Control::gamepadAxis(GamepadAxis::RightY))
        .process(Processor::radialDeadZone(0.25f))
        .process(Processor::invert(0, 1))
        .process(Processor::scale(2.0f));
    Action& curved = play.addAction("curved", ActionType::Axis);
    curved.bind(Control::gamepadAxis(GamepadAxis::LeftY)).process(Processor::curve(2.0f));
    Action& clamped = play.addAction("clamped", ActionType::Axis);
    clamped.bind(Control::gamepadAxis(GamepadAxis::RightTrigger)).process(Processor::scale(3.0f)).process(Processor::clamp(0.0f, 1.0f));

    platform::GamepadState pad = connectedPad();
    auto axis = [&](GamepadAxis a) -> f32& { return pad.axes[static_cast<u32>(a)]; };
    axis(GamepadAxis::LeftX) = 0.15f;
    axis(GamepadAxis::RightX) = 0.1f;
    axis(GamepadAxis::RightY) = 0.1f;
    axis(GamepadAxis::LeftY) = -0.5f;
    axis(GamepadAxis::RightTrigger) = 0.5f;
    t.setPad(&pad);
    t.step();
    NT_EXPECT_NEAR(steer.value(), 0.0f, 1e-6f);   // inside the dead zone
    NT_EXPECT_NEAR(look.vector().x, 0.0f, 1e-6f); // inside the radial dead zone
    NT_EXPECT_NEAR(curved.value(), -0.25f, 1e-5f);
    NT_EXPECT_NEAR(clamped.value(), 1.0f, 1e-6f);

    axis(GamepadAxis::LeftX) = -0.55f; // halfway through 0.2..0.9
    axis(GamepadAxis::RightX) = 0.0f;
    axis(GamepadAxis::RightY) = 0.625f; // halfway through 0.25..1
    t.setPad(&pad);
    t.step();
    NT_EXPECT_NEAR(steer.value(), -0.5f, 1e-5f);
    NT_EXPECT_NEAR(look.vector().x, 0.0f, 1e-6f);
    NT_EXPECT_NEAR(look.vector().y, -1.0f, 1e-5f); // 0.5, inverted, scaled by 2

    axis(GamepadAxis::LeftX) = 0.95f;
    t.setPad(&pad);
    t.step();
    NT_EXPECT_NEAR(steer.value(), 1.0f, 1e-6f); // past the outer dead zone
}

// --- Layered contexts --------------------------------------------------------------------------

NT_TEST(Input, LayeredContexts) {
    TestInput t;
    InputContext& play = t.input.addContext("play", 0);
    Action& jump = play.addAction("jump", ActionType::Button);
    jump.bind(Control::key(Key::Space));
    Action& walk = play.addAction("walk", ActionType::Button);
    walk.bind(Control::key(Key::W));

    InputContext& menu = t.input.addContext("menu", 10);
    Action& confirm = menu.addAction("confirm", ActionType::Button);
    confirm.bind(Control::key(Key::Space));

    // The menu takes Space; W still reaches gameplay.
    t.key(Key::Space, true);
    t.key(Key::W, true);
    t.step();
    NT_EXPECT(confirm.down());
    NT_EXPECT(!jump.down());
    NT_EXPECT(walk.down());

    // A menu that does not consume input shares it.
    menu.consumesInput = false;
    t.step();
    NT_EXPECT(confirm.down());
    NT_EXPECT(jump.down());

    // A blocking menu silences everything below.
    menu.blocksLower = true;
    t.step();
    NT_EXPECT(confirm.down());
    NT_EXPECT(!jump.down());
    NT_EXPECT(!walk.down());
    NT_EXPECT(walk.released());

    // A disabled menu passes everything through.
    menu.enabled = false;
    t.step();
    NT_EXPECT(!confirm.down());
    NT_EXPECT(jump.down());
    NT_EXPECT(walk.pressed());
}

// --- Touch gestures ----------------------------------------------------------------------------

NT_TEST(Input, TapDoubleTapAndLongPress) {
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& tap = play.addAction("tap", ActionType::Button);
    tap.bind(Control::touch(TouchControl::Tap));

    t.input.handleEvent(touchEvent(EventType::TouchBegin, 1, 100, 100));
    t.step(0.05);
    NT_EXPECT_EQ(t.input.gesture().touchCount, 1u);
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 1, 102, 101));
    t.step(0.05);
    NT_EXPECT(t.input.gesture().tap);
    NT_EXPECT(!t.input.gesture().doubleTap);
    NT_EXPECT(tap.pressed());
    NT_EXPECT_NEAR(t.input.gesture().tapPosition.x, 102.0f, 1e-6f);
    t.step(0.05);
    NT_EXPECT(!t.input.gesture().tap); // a pulse

    t.input.handleEvent(touchEvent(EventType::TouchBegin, 2, 104, 100));
    t.step(0.05);
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 2, 104, 100));
    t.step(0.05);
    NT_EXPECT(t.input.gesture().doubleTap);

    // Long press: hold still past the threshold.
    t.step(1.0);
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 3, 300, 300));
    for (int i = 0; i < 40; ++i) t.step(kDt);
    bool longPressed = t.input.gesture().longPress;
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 3, 300, 300));
    t.step();
    // It fired once, at the threshold, and the release was not a tap.
    NT_EXPECT(!longPressed);
    NT_EXPECT(!t.input.gesture().tap);
}

NT_TEST(Input, LongPressFiresOnce) {
    TestInput t;
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 1, 50, 50));
    u32 fired = 0;
    for (int i = 0; i < 60; ++i) {
        t.step(kDt);
        if (t.input.gesture().longPress) ++fired;
    }
    NT_EXPECT_EQ(fired, 1u);
}

NT_TEST(Input, Swipes) {
    TestInput t;
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 1, 100, 100));
    t.step(0.05);
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 160, 105));
    t.step(0.05);
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 1, 220, 110));
    t.step(0.05);
    NT_EXPECT(t.input.gesture().swipe == SwipeDirection::Right);
    NT_EXPECT(!t.input.gesture().tap);
    NT_EXPECT(t.input.pressed(Control::touch(TouchControl::SwipeRight)));

    t.input.handleEvent(touchEvent(EventType::TouchBegin, 2, 100, 300));
    t.step(0.05);
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 2, 95, 150)); // screen y is down: up
    t.step(0.05);
    NT_EXPECT(t.input.gesture().swipe == SwipeDirection::Up);

    // Too slow is not a swipe.
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 3, 100, 100));
    t.step(1.0);
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 3, 300, 100));
    t.step(0.05);
    NT_EXPECT(t.input.gesture().swipe == SwipeDirection::None);
}

NT_TEST(Input, PinchRotateAndPan) {
    TestInput t;
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 1, 100, 200));
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 2, 200, 200));
    t.step();
    NT_EXPECT_EQ(t.input.gesture().touchCount, 2u);

    // Spread to twice the distance.
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 50, 200));
    t.input.handleEvent(touchEvent(EventType::TouchMove, 2, 250, 200));
    t.step();
    NT_EXPECT_NEAR(t.input.gesture().pinchDelta, 1.0f, 1e-5f);
    NT_EXPECT_NEAR(t.input.gesture().rotateDelta, 0.0f, 1e-5f);

    // Rotate a quarter turn counter-clockwise (on screen, with y down) around the center.
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 150, 300));
    t.input.handleEvent(touchEvent(EventType::TouchMove, 2, 150, 100));
    t.step();
    NT_EXPECT_NEAR(t.input.gesture().pinchDelta, 0.0f, 1e-5f);
    NT_EXPECT_NEAR(abs(t.input.gesture().rotateDelta), kPi * 0.5f, 1e-4f);

    // Move both fingers together: pan.
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 160, 310));
    t.input.handleEvent(touchEvent(EventType::TouchMove, 2, 160, 110));
    t.step();
    NT_EXPECT_NEAR(t.input.gesture().pan.x, 10.0f, 1e-4f);
    NT_EXPECT_NEAR(t.input.gesture().pan.y, 10.0f, 1e-4f);
    NT_EXPECT_NEAR(t.input.value(Control::touch(TouchControl::PanX)), 10.0f, 1e-4f);

    // Lifting both fingers is not a tap.
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 1, 160, 310));
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 2, 160, 110));
    t.step();
    NT_EXPECT(!t.input.gesture().tap);
    NT_EXPECT_EQ(t.input.gesture().touchCount, 0u);
}

// --- Virtual controls --------------------------------------------------------------------------

NT_TEST(Input, VirtualJoystickAndButton) {
    TestInput t;
    VirtualControls& pad = t.input.virtualControls();
    const u8 stick = pad.addJoystick("move", {100, 400}, 80, 50);
    const u8 fire = pad.addButton("fire", {500, 350}, {600, 450});
    NT_EXPECT_EQ(pad.find("fire"), static_cast<i32>(fire));

    InputContext& play = t.input.addContext("play");
    Action& move = play.addAction("move", ActionType::Vector2);
    move.bindStick(Control::virtualControl(stick, VirtualPart::X), Control::virtualControl(stick, VirtualPart::Y));
    Action& shoot = play.addAction("shoot", ActionType::Button);
    shoot.bind(Control::virtualControl(fire, VirtualPart::Button));
    Action& tap = play.addAction("tap", ActionType::Button);
    tap.bind(Control::touch(TouchControl::Tap));

    t.input.handleEvent(touchEvent(EventType::TouchBegin, 1, 110, 410));
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 125, 375)); // right 25, up 25 from the center
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 2, 550, 400));
    t.step();
    NT_EXPECT_NEAR(move.vector().x, 0.5f, 1e-5f);
    NT_EXPECT_NEAR(move.vector().y, 0.5f, 1e-5f); // y up
    NT_EXPECT(shoot.pressed());

    // The knob stops at its travel.
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 300, 400));
    t.step();
    NT_EXPECT_NEAR(move.vector().x, 1.0f, 1e-5f);
    NT_EXPECT_NEAR(move.vector().y, 0.0f, 1e-5f);

    // Releasing the button is not a tap gesture (the virtual control owned that finger).
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 2, 550, 400));
    t.step();
    NT_EXPECT(shoot.released());
    NT_EXPECT(!tap.pressed());

    t.input.handleEvent(touchEvent(EventType::TouchEnd, 1, 300, 400));
    t.step();
    NT_EXPECT_NEAR(length(move.vector()), 0.0f, 1e-6f);

    // A touch outside every control goes to the gesture recognizer.
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 3, 300, 100));
    t.step(0.05);
    t.input.handleEvent(touchEvent(EventType::TouchEnd, 3, 300, 100));
    t.step(0.05);
    NT_EXPECT(tap.pressed());

    // Mouse emulation for desktop testing.
    pad.mouseEmulatesTouch = true;
    t.input.handleEvent(mouseButtonEvent(platform::MouseButton::Left, true, 560, 360));
    t.step();
    NT_EXPECT(shoot.pressed());
    t.input.handleEvent(mouseButtonEvent(platform::MouseButton::Left, false, 560, 360));
    t.step();
    NT_EXPECT(shoot.released());
}

NT_TEST(Input, FloatingJoystick) {
    TestInput t;
    VirtualControls& pad = t.input.virtualControls();
    const u8 stick = pad.addJoystick("move", {100, 100}, 100, 40, true);
    t.input.handleEvent(touchEvent(EventType::TouchBegin, 1, 150, 150)); // the knob centers here
    t.step();
    NT_EXPECT_NEAR(t.input.value(Control::virtualControl(stick, VirtualPart::X)), 0.0f, 1e-6f);
    t.input.handleEvent(touchEvent(EventType::TouchMove, 1, 130, 150));
    t.step();
    NT_EXPECT_NEAR(t.input.value(Control::virtualControl(stick, VirtualPart::X)), -0.5f, 1e-5f);
    NT_EXPECT(t.input.down(Control::virtualControl(stick, VirtualPart::Button)));
}

// --- Rebinding and saved bindings --------------------------------------------------------------

NT_TEST(Input, RuntimeRebinding) {
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& jump = play.addAction("jump", ActionType::Button);
    jump.bind(Control::key(Key::Space));
    Action& crouch = play.addAction("crouch", ActionType::Button);
    crouch.bind(Control::key(Key::C));

    // The key that opened the rebind prompt is still held: it must be released first.
    t.key(Key::Enter, true);
    t.step();
    t.input.startRebind(jump, 0);
    t.step();
    NT_EXPECT(t.input.rebindStatus() == RebindStatus::Listening);
    t.key(Key::Enter, false);
    t.step();
    NT_EXPECT(t.input.rebindStatus() == RebindStatus::Listening);
    t.key(Key::J, true);
    t.step();
    NT_EXPECT(t.input.rebindStatus() == RebindStatus::Done);
    NT_EXPECT(t.input.reboundControl() == Control::key(Key::J));
    NT_EXPECT(jump.binding(0).controls[0] == Control::key(Key::J));
    t.key(Key::J, false);
    t.step();

    t.key(Key::J, true);
    t.step();
    NT_EXPECT(jump.pressed());
    t.key(Key::J, false);
    t.step();

    // Conflicts.
    Array<Action*> conflicts;
    t.input.findConflicts(Control::key(Key::C), conflicts);
    NT_EXPECT_EQ(conflicts.size(), 1u);
    NT_EXPECT(conflicts[0] == &crouch);

    // Device filter: keys are ignored while listening for a gamepad button.
    t.input.startRebind(crouch, 0, 0, 1u << static_cast<u32>(Device::Gamepad));
    t.step();
    t.key(Key::K, true);
    t.step();
    NT_EXPECT(t.input.rebindStatus() == RebindStatus::Listening);
    t.key(Key::K, false);
    platform::GamepadState pad = connectedPad();
    pad.buttons = 1u << static_cast<u32>(GamepadButton::B);
    t.setPad(&pad);
    t.step();
    NT_EXPECT(t.input.rebindStatus() == RebindStatus::Done);
    NT_EXPECT(crouch.binding(0).controls[0] == Control::gamepadButton(GamepadButton::B));
    t.setPad(nullptr);
    t.input.simulateGamepad(0, &t.pad);
    t.step();

    // Escape cancels.
    t.input.startRebind(jump, 0);
    t.step();
    t.key(Key::Escape, true);
    t.step();
    NT_EXPECT(t.input.rebindStatus() == RebindStatus::Cancelled);
    NT_EXPECT(jump.binding(0).controls[0] == Control::key(Key::J));
}

NT_TEST(Input, SaveAndLoadBindings) {
    String saved;
    {
        TestInput t;
        InputContext& play = t.input.addContext("play");
        Action& jump = play.addAction("jump", ActionType::Button);
        jump.bind(Control::key(Key::J));
        jump.bind(Control::gamepadButton(GamepadButton::Y));
        Action& move = play.addAction("move", ActionType::Vector2);
        move.bindComposite2D(Control::key(Key::I), Control::key(Key::K), Control::key(Key::J), Control::key(Key::L));
        move.bindStick(Control::gamepadAxis(GamepadAxis::RightX), Control::gamepadAxis(GamepadAxis::RightY));
        t.input.saveBindings(saved);
    }
    // Defaults differ; processors on the defaults survive loading.
    TestInput t;
    InputContext& play = t.input.addContext("play");
    Action& jump = play.addAction("jump", ActionType::Button);
    jump.bind(Control::key(Key::Space));
    Action& move = play.addAction("move", ActionType::Vector2);
    move.bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    move.bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY))
        .process(Processor::radialDeadZone(0.2f));

    const u32 applied = t.input.loadBindings(saved.view());
    NT_EXPECT_EQ(applied, 4u);
    NT_EXPECT_EQ(jump.bindingCount(), 2u); // index 1 was appended
    NT_EXPECT(jump.binding(0).controls[0] == Control::key(Key::J));
    NT_EXPECT(jump.binding(1).controls[0] == Control::gamepadButton(GamepadButton::Y));
    NT_EXPECT(move.binding(0).kind == Binding::Kind::Composite2D);
    NT_EXPECT(move.binding(0).controls[3] == Control::key(Key::L));
    NT_EXPECT(move.binding(1).controls[0] == Control::gamepadAxis(GamepadAxis::RightX));
    NT_EXPECT_EQ(move.binding(1).processorCount, 1u);

    String again;
    t.input.saveBindings(again);
    NT_EXPECT(again.view() == saved.view());

    // Junk lines and unknown actions are skipped.
    NT_EXPECT_EQ(t.input.loadBindings("# comment\nplay/fly/0 = single Keyboard/F\nplay/jump/0 = single Keyboard/Bogus\ngarbage\n"), 0u);
}

// --- Haptics -----------------------------------------------------------------------------------

NT_TEST(Input, HapticsEnvelope) {
    Haptics haptics;
    HapticEffect engine;
    engine.lowFrequency = 0.8f;
    engine.highFrequency = 0.4f;
    engine.duration = 1.0f;
    engine.attack = 0.5f;
    engine.release = 0.25f;
    engine.gamepad = 0;
    const Haptics::EffectId id = haptics.play(engine);
    f32 low = 0, high = 0;

    haptics.update(0.25); // halfway up the attack
    haptics.currentStrength(0, low, high);
    NT_EXPECT_NEAR(low, 0.4f, 1e-4f);
    NT_EXPECT_NEAR(high, 0.2f, 1e-4f);
    haptics.currentStrength(1, low, high);
    NT_EXPECT_NEAR(low, 0.0f, 1e-6f); // other pads stay still

    haptics.update(0.375); // t = 0.625: full
    haptics.currentStrength(0, low, high);
    NT_EXPECT_NEAR(low, 0.8f, 1e-4f);

    // Strongest effect per motor wins; intensity scales everything.
    HapticEffect hit;
    hit.lowFrequency = 0.2f;
    hit.highFrequency = 1.0f;
    hit.duration = 0.1f;
    haptics.play(hit);
    haptics.intensity = 0.5f;
    haptics.update(0.0);
    haptics.currentStrength(0, low, high);
    NT_EXPECT_NEAR(low, 0.4f, 1e-4f);
    NT_EXPECT_NEAR(high, 0.5f, 1e-4f);
    NT_EXPECT_EQ(haptics.activeEffects(), 2u);
    haptics.intensity = 1.0f;

    haptics.update(0.25); // t = 0.875: halfway down the release; the hit has ended
    haptics.currentStrength(0, low, high);
    NT_EXPECT_NEAR(low, 0.4f, 1e-4f);
    NT_EXPECT_NEAR(high, 0.2f, 1e-4f);
    NT_EXPECT_EQ(haptics.activeEffects(), 1u);

    haptics.update(0.5);
    NT_EXPECT_EQ(haptics.activeEffects(), 0u);

    // Endless effects run until stopped.
    HapticEffect rumble;
    rumble.lowFrequency = 0.3f;
    rumble.duration = -1.0f;
    const Haptics::EffectId endless = haptics.play(rumble);
    haptics.update(100.0);
    NT_EXPECT_EQ(haptics.activeEffects(), 1u);
    haptics.stop(endless);
    haptics.update(0.0);
    NT_EXPECT_EQ(haptics.activeEffects(), 0u);
    haptics.currentStrength(2, low, high);
    NT_EXPECT_NEAR(low, 0.0f, 1e-6f);
    (void)id;
    haptics.stopAll();
}

// --- Recording and playback --------------------------------------------------------------------

namespace {
struct ActionTrace {
    bool pressed;
    bool down;
    Vec2 move;
};

void setupActions(InputSystem& input, Action*& jump, Action*& move) {
    InputContext& play = input.addContext("play");
    jump = &play.addAction("jump", ActionType::Button);
    jump->bind(Control::key(Key::Space));
    jump->bind(Control::touch(TouchControl::Tap));
    move = &play.addAction("move", ActionType::Vector2);
    move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY));
}
} // namespace

NT_TEST(Input, RecordingAndPlayback) {
    InputRecording recording;
    Array<ActionTrace> live;
    Array<f64> steps;
    {
        TestInput t;
        Action* jump;
        Action* move;
        setupActions(t.input, jump, move);
        t.input.startRecording(recording);
        NT_EXPECT(t.input.recording());
        platform::GamepadState pad = connectedPad();
        for (u32 frame = 0; frame < 120; ++frame) {
            if (frame % 17 == 3) t.key(Key::Space, true);
            if (frame % 17 == 5) t.key(Key::Space, false);
            if (frame == 10) t.key(Key::D, true);
            if (frame == 40) t.key(Key::D, false);
            if (frame == 50) t.input.handleEvent(touchEvent(EventType::TouchBegin, 7, 10, 10));
            if (frame == 52) t.input.handleEvent(touchEvent(EventType::TouchEnd, 7, 10, 10));
            pad.axes[static_cast<u32>(GamepadAxis::LeftY)] = frame >= 60 ? sin(static_cast<f32>(frame) * 0.1f) : 0.0f;
            t.setPad(&pad);
            const f64 dt = frame % 3 == 0 ? 1.0 / 30.0 : 1.0 / 60.0;
            steps.push(dt);
            t.step(dt);
            live.push({jump->pressed(), jump->down(), move->vector()});
        }
        t.input.stopRecording();
    }
    NT_EXPECT_EQ(recording.frameCount(), 120u);

    // Through bytes and back.
    Array<u8> bytes;
    recording.save(bytes);
    InputRecording loaded;
    NT_REQUIRE(loaded.load(Span<const u8>(bytes.data(), bytes.size())));
    NT_EXPECT_EQ(loaded.frameCount(), 120u);
    NT_EXPECT_EQ(loaded.events.size(), recording.events.size());
    InputRecording truncated;
    NT_EXPECT(!truncated.load(Span<const u8>(bytes.data(), bytes.size() / 2)));

    TestInput t;
    Action* jump;
    Action* move;
    setupActions(t.input, jump, move);
    t.input.startPlayback(loaded);
    u32 mismatches = 0;
    u32 jumps = 0;
    for (u32 frame = 0; frame < 120; ++frame) {
        t.key(Key::A, frame % 2 == 0); // live input is ignored during playback
        t.step(1.0);                   // and the recorded step is used
        if (t.input.playbackDeltaTime() != steps[frame]) ++mismatches;
        const ActionTrace& expected = live[frame];
        if (jump->pressed() != expected.pressed || jump->down() != expected.down || move->vector().x != expected.move.x ||
            move->vector().y != expected.move.y) {
            ++mismatches;
        }
        jumps += jump->pressed() ? 1 : 0;
    }
    NT_EXPECT_EQ(mismatches, 0u);
    NT_EXPECT(jumps >= 7u);
    NT_EXPECT(t.input.playingBack());
    t.step();
    NT_EXPECT(!t.input.playingBack());
}
