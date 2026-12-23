#include <Game/InputDemo.h>

#include <Nothonics/Gameplay/UserText.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/ShapeRenderer2D.h>
#include <Nothonics/UI/Context.h>

namespace sandbox {

using namespace nt;
using input::Action;
using input::ActionType;
using input::Binding;
using input::Control;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
// Without the device: "Keyboard/W" is W.
String shortName(Control control) {
    String name = input::controlName(control);
    const StringView all = name;
    for (u32 i = 0; i < all.size(); ++i) {
        if (all[i] == '/') return all.substr(0, i) == "Gamepad" ? String::format("Pad %s", String(all.substr(i + 1)).cStr()) : String(all.substr(i + 1));
    }
    return name;
}
const char* partName(const Binding& binding, u32 part) {
    static constexpr const char* k2D[] = {"up", "down", "left", "right"};
    static constexpr const char* k1D[] = {"less", "more"};
    static constexpr const char* kStick[] = {"across", "along"};
    if (binding.kind == Binding::Kind::Composite2D) return k2D[part];
    if (binding.kind == Binding::Kind::Composite1D) return k1D[part];
    return binding.kind == Binding::Kind::Stick ? kStick[part] : "";
}
} // namespace

bool InputDemo::onStart(DemoContext&) {
    m_game = &m_input.addContext("ship");
    m_move = &m_game->addAction("move", ActionType::Vector2);
    m_aim = &m_game->addAction("turn", ActionType::Axis);
    m_fire = &m_game->addAction("fire", ActionType::Button);
    m_boost = &m_game->addAction("boost", ActionType::Button);
    m_shield = &m_game->addAction("shield", ActionType::Button);
    bindUsual();
    if (load()) m_note = "Your keys from the last time are back.";
    return true;
}

void InputDemo::bindUsual() {
    Action* const all[] = {m_move, m_aim, m_fire, m_boost, m_shield};
    for (Action* action : all) action->clearBindings();
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_aim->bindComposite1D(Control::key(Key::Right), Control::key(Key::Left));
    m_fire->bind(Control::key(Key::Space));
    m_fire->bind(Control::gamepadButton(GamepadButton::A));
    m_boost->bind(Control::key(Key::LeftShift));
    m_boost->bind(Control::gamepadButton(GamepadButton::B));
    m_shield->bind(Control::key(Key::E));
    m_shield->bind(Control::gamepadButton(GamepadButton::X));
}

void InputDemo::save() {
    String text;
    m_input.saveBindings(text);
    m_note = gameplay::saveText("Sandbox.bindings", text) ? "Saved for the next time." : "Could not be saved.";
}

bool InputDemo::load() {
    const String text = gameplay::loadText("Sandbox.bindings");
    return !text.empty() && m_input.loadBindings(text) > 0;
}

void InputDemo::onEvent(DemoContext&, const platform::Event& event) { m_input.handleEvent(event); }

void InputDemo::onUpdate(DemoContext&, f64 deltaSeconds) {
    m_input.update(deltaSeconds);
    const f32 dt = static_cast<f32>(deltaSeconds);
    if (m_choosing) {
        const input::RebindStatus status = m_input.rebindStatus();
        if (status == input::RebindStatus::Listening) return; // the ship waits too
        if (status == input::RebindStatus::Done) {
            const Control chosen = m_input.reboundControl();
            Array<Action*> users;
            m_input.findConflicts(chosen, users);
            m_note = String::format("%s now does \"%s\".", input::controlName(chosen).cStr(), String(m_choosing->name()).cStr());
            for (const Action* user : users) {
                if (user != m_choosing) m_note = String::format("%s now does \"%s\", and \"%s\" too.", input::controlName(chosen).cStr(), String(m_choosing->name()).cStr(), String(user->name()).cStr());
            }
        }
        m_choosing = nullptr;
        return;
    }
    const f32 turn = m_aim->value() * m_sensitivity * (m_invert ? -1.0f : 1.0f);
    m_heading += turn * 3.5f * dt;
    m_speed += m_move->vector() * ((m_boost->down() ? 16.0f : 7.0f) * dt);
    m_speed *= exp(-1.6f * dt);
    m_ship += m_speed * dt;
    m_ship.x = clamp(m_ship.x, -8.0f, 8.0f), m_ship.y = clamp(m_ship.y, -4.5f, 4.5f);
    m_shieldSize += ((m_shield->down() ? 1.0f : 0.0f) - m_shieldSize) * (1.0f - exp(-14.0f * dt));
    m_since += dt;
    if (m_fire->down() && m_since > 0.14f) {
        const Vec2 ahead{cos(m_heading), sin(m_heading)};
        m_shots.push({m_ship + ahead * 0.5f, ahead * 11.0f + m_speed, 1.4f});
        m_since = 0.0f;
    }
    for (Shot& shot : m_shots) shot.at += shot.velocity * dt, shot.left -= dt;
    m_shots.removeIf([](const Shot& shot) { return shot.left <= 0.0f; });
}

void InputDemo::onRender(DemoContext& context, rhi::CommandList* commands) {
    render::Camera2D camera;
    camera.center = {-3.5f, 0.0f}; // the window is on the left
    camera.viewHeight = 11.0f;
    render::ShapeRenderer2D& shapes = *context.shapes;
    shapes.begin(camera, context.extent);
    for (u32 i = 0; i < 90; ++i) shapes.drawCircle({modulo(static_cast<f32>(i) * 3.77f, 20.0f) - 10.0f, modulo(static_cast<f32>(i) * 7.31f, 11.0f) - 5.5f}, 0.02f + 0.01f * static_cast<f32>(i % 3), colorFromSrgb8(120, 130, 160));
    for (const Shot& shot : m_shots) shapes.drawCircle(shot.at, 0.08f, colorFromSrgb8(255, 210, 90));
    const Vec2 ahead{cos(m_heading), sin(m_heading)}, side{-ahead.y, ahead.x};
    if (m_shieldSize > 0.02f) shapes.drawCircle(m_ship, 0.75f * m_shieldSize, colorFromSrgb8(40, 80, 130));
    if (m_boost->down()) shapes.drawCircle(m_ship - ahead * 0.5f, 0.2f, colorFromSrgb8(255, 120, 40));
    for (i32 i = -1; i <= 1; i += 2) shapes.drawCircle(m_ship - ahead * 0.22f + side * (0.3f * static_cast<f32>(i)), 0.14f, colorFromSrgb8(120, 160, 210));
    for (u32 i = 0; i < 9; ++i) shapes.drawCircle(m_ship + ahead * (-0.3f + 0.09f * static_cast<f32>(i)), 0.27f - 0.024f * static_cast<f32>(i), colorFromSrgb8(200, 215, 235));
    shapes.render(commands);
}

void InputDemo::onUi(DemoContext&, ui::Context& ui) {
    if (ui.beginWindow("Controls", {.position = {16, 16}, .size = {430, 0}})) {
        ui.paragraph("Click on a key or button to choose another one, then press it. Escape: leave it as it is.");
        ui.separator();
        Action* const all[] = {m_move, m_aim, m_fire, m_boost, m_shield};
        for (Action* action : all) {
            ui.pushId(action->name());
            ui.heading(action->name());
            for (u32 b = 0; b < action->bindingCount(); ++b) {
                const Binding& binding = action->binding(b);
                ui.pushId(static_cast<u64>(b));
                if (binding.controlCount > 1) ui.row(binding.controlCount);
                for (u32 part = 0; part < binding.controlCount; ++part) {
                    ui.pushId(static_cast<u64>(part) + 100);
                    const bool here = m_choosing == action && m_binding == b && m_part == part;
                    const String name = shortName(binding.controls[part]);
                    const char* const what = partName(binding, part);
                    const String text = here ? String("press ...") : *what ? String::format("%s: %s", what, name.cStr()) : name;
                    if (binding.controlCount == 1) ui.nextWidth(0.5f);
                    if (here ? ui.primaryButton(text) : ui.button(text)) {
                        m_input.cancelRebind();
                        m_choosing = action, m_binding = b, m_part = part;
                        m_input.startRebind(*action, b, part);
                    }
                    ui.popId();
                }
                ui.popId();
            }
            ui.popId();
        }
        ui.separator();
        ui.slider("Turning speed", m_sensitivity, 0.3f, 3.0f);
        ui.checkbox("Turn the other way", m_invert);
        ui.row(3u);
        if (ui.primaryButton("Save")) save();
        if (ui.button("Load")) m_note = load() ? "Loaded." : "Nothing was saved.";
        if (ui.button("As it was")) bindUsual(), m_note = "The usual keys are back.";
        if (!m_note.empty()) ui.paragraph(m_note);
    }
    ui.endWindow();
}

} // namespace sandbox
