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

void FreeCamera::place(Vec3 position, Vec3 target) {
    m_position = position;
    const Vec3 forward = normalize(target - position);
    m_yaw = atan2(-forward.x, -forward.z);
    m_pitch = asin(forward.y);
}

void FreeCamera::update(const input::InputSystem& input, f32 deltaSeconds) {
    constexpr f32 kMouseTurn = 0.0025f, kTouchTurn = 0.004f, kStickTurn = 2.5f; // radians per count, pixel and second
    Vec2 turn = m_look->vector() * (kStickTurn * deltaSeconds);
    if (input.down(Control::mouse(MouseControl::Right))) {
        turn += Vec2{input.value(Control::mouse(MouseControl::DeltaX)), -input.value(Control::mouse(MouseControl::DeltaY))} * kMouseTurn;
    }
    const bool touching = input.value(Control::touch(TouchControl::TouchCount)) == 1.0f;
    const Vec2 touch{input.value(Control::touch(TouchControl::PrimaryX)), input.value(Control::touch(TouchControl::PrimaryY))};
    if (touching && m_touching) turn += Vec2{touch.x - m_lastTouch.x, m_lastTouch.y - touch.y} * -kTouchTurn; // drags the view along
    m_touching = touching;
    m_lastTouch = touch;
    m_yaw -= turn.x;
    m_pitch = clamp(m_pitch + turn.y, -1.55f, 1.55f);

    const Vec2 move = m_move->vector();
    Vec3 step = transform().rotation.rotate({move.x, 0.0f, -move.y}) + Vec3{0.0f, m_rise->value(), 0.0f};
    step = step * (speed * (m_fast->down() ? 4.0f : 1.0f) * deltaSeconds);
    const Vec2 pan{input.value(Control::touch(TouchControl::PanX)), input.value(Control::touch(TouchControl::PanY))};
    step += transform().rotation.rotate({-pan.x, 0.0f, -pan.y}) * 0.01f;
    m_position += step;
}

Transform FreeCamera::transform() const {
    return Transform{m_position, Quat::fromAxisAngle({0, 1, 0}, m_yaw) * Quat::fromAxisAngle({1, 0, 0}, m_pitch), Vec3{1.0f}};
}

} // namespace sandbox
