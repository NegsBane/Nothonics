#pragma once

#include <Game/Demo.h>

#include <Nothonics/Input/InputSystem.h>

namespace sandbox {

// Which key does what: change it, see what is used twice, and keep it for the next time. A small ship shows that it works.
class InputDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    void onRender(DemoContext& context, nt::rhi::CommandList* commands) override;
    void onUi(DemoContext& context, nt::ui::Context& ui) override;

private:
    void bindUsual();
    void save();
    bool load();

    nt::input::InputSystem m_input;
    nt::input::InputContext* m_game = nullptr;
    nt::input::Action *m_move = nullptr, *m_fire = nullptr, *m_boost = nullptr, *m_shield = nullptr, *m_aim = nullptr;
    // What is being chosen now
    nt::input::Action* m_choosing = nullptr;
    nt::u32 m_binding = 0, m_part = 0;
    nt::input::Control m_before{};
    nt::String m_note;
    nt::f32 m_sensitivity = 1.0f;
    bool m_invert = false;

    struct Shot {
        nt::Vec2 at, velocity;
        nt::f32 left;
    };
    nt::Vec2 m_ship{}, m_speed{};
    nt::f32 m_heading = 1.5708f, m_shieldSize = 0.0f, m_since = 0.0f;
    nt::Array<Shot> m_shots;
};

} // namespace sandbox
