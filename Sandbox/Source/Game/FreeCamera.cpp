#include <Game/FreeCamera.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using input::Control;
using input::MouseControl;
using input::Processor;
using input::TouchControl;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

void FreeCamera::initialize(input::InputSystem& input) {
    input::InputContext& context = input.addContext("camera");
    m_move = &context.addAction("move", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(Processor::radialDeadZone(0.2f));
    m_rise = &context.addAction("rise", input::ActionType::Axis);
    m_rise->bindComposite1D(Control::key(Key::Q), Control::key(Key::E));
    m_rise->bindComposite1D(Control::gamepadAxis(GamepadAxis::LeftTrigger), Control::gamepadAxis(GamepadAxis::RightTrigger));
    m_look = &context.addAction("look", input::ActionType::Vector2);
    m_look->bindStick(Control::gamepadAxis(GamepadAxis::RightX), Control::gamepadAxis(GamepadAxis::RightY)).process(Processor::radialDeadZone(0.2f));
    m_fast = &context.addAction("fast", input::ActionType::Button);
    m_fast->bind(Control::key(Key::LeftShift));
    m_fast->bind(Control::gamepadButton(GamepadButton::LeftShoulder));
}

void FreeCamera::place(Vec3 position, Vec3 target) { m_camera.place(position, target); }

void FreeCamera::update(runtime::Engine& engine, f32 deltaSeconds) {
    constexpr f32 kMouseTurn = 0.0025f, kTouchTurn = 0.004f, kStickTurn = 2.5f; // radians per count, pixel and second
    const input::InputSystem& input = engine.input();
    Vec2 turn = m_look->vector() * (kStickTurn * deltaSeconds);
    if (input.down(Control::mouse(MouseControl::Right))) {
        turn += Vec2{input.value(Control::mouse(MouseControl::DeltaX)), -input.value(Control::mouse(MouseControl::DeltaY))} * kMouseTurn;
    }
    const bool touching = input.value(Control::touch(TouchControl::TouchCount)) == 1.0f;
    const Vec2 touch{input.value(Control::touch(TouchControl::PrimaryX)), input.value(Control::touch(TouchControl::PrimaryY))};
    if (touching && m_touching) turn += Vec2{touch.x - m_lastTouch.x, m_lastTouch.y - touch.y} * -kTouchTurn; // drags the view along
    m_touching = touching;
    m_lastTouch = touch;
    m_camera.rotate({-turn.x, turn.y});

    const auto touches = [&](Vec3 from, Vec3 to, f32 radius) { return engine.cameraTouches(from, to, radius); };
    m_camera.position = engine.cameraOutside(m_camera.position, m_camera.radius);
    m_camera.speed = speed * (m_fast->down() ? 4.0f : 1.0f);
    m_camera.inertia = 0.06f;
    // Q and E go straight up and down, wherever it looks
    const Vec2 move = m_move->vector();
    const Vec3 up = conjugate(m_camera.angles.rotation()).rotate({0.0f, m_rise->value(), 0.0f});
    m_camera.update(deltaSeconds, Vec3{move.x, 0.0f, -move.y} + up, touches);
    const Vec2 pan{input.value(Control::touch(TouchControl::PanX)), input.value(Control::touch(TouchControl::PanY))};
    m_camera.shift(m_camera.angles.rotation().rotate({-pan.x, 0.0f, -pan.y}) * 0.01f, touches);
}

} // namespace sandbox
