#pragma once

#include <Game/Demo.h>

#include <Nothonics/Core/String.h>
#include <Nothonics/UI/View.h>

namespace sandbox {

// The user interface: every widget, text, long lists, themes and sizes, and a game's display over a playing field.
// Mouse, touch, keyboard (Tab, arrows, Enter) and gamepad all work.
class InterfaceDemo final : public Demo {
public:
    InterfaceDemo();
    bool onStart(DemoContext& context) override;
    void onStop(DemoContext& context) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override { NT_UNUSED(context), m_time += deltaSeconds, m_step += deltaSeconds; }
    void onEvent(DemoContext& context, const nt::platform::Event& event) override { NT_UNUSED(context), m_view.handleEvent(event); }
    void onRender(DemoContext&, nt::rhi::CommandList*) override {}
    void onUi(DemoContext& context, nt::ui::Context& ui) override;
    nt::LinearColor clearColor() const override { return nt::colorFromSrgb8(46, 66, 88); }
    void setAutorun(nt::u32 seconds) override { m_autorun = static_cast<nt::f64>(seconds); }

private:
    static constexpr nt::u32 kItems = 100000;

    void menuBar(DemoContext& context, nt::ui::Context& ui);
    void arrange(nt::ui::Context& ui, bool docked);
    void widgets(nt::ui::Context& ui);
    void lists(nt::ui::Context& ui);
    void text(nt::ui::Context& ui);
    void look(DemoContext& context, nt::ui::Context& ui);
    void display(DemoContext& context, nt::ui::Context& ui);
    void sortItems();

    nt::f64 m_time = 0.0;
    nt::f64 m_autorun = 0.0;
    bool m_arranged = false, m_paused = false;
    nt::f64 m_step = 0.0; // since the view was updated
    nt::ui::View m_view;
    nt::rhi::Texture* m_frameTexture = nullptr;
    nt::ui::ImageId m_frame = 0;

    bool m_showWidgets = true, m_showLists = true, m_showText = true, m_showLook = true, m_showDisplay = true;
    nt::u32 m_theme = 0;
    nt::f32 m_scale = 1.0f; // while the slider is held
    // What the widgets change
    bool m_check = true, m_toggle = false;
    nt::u32 m_radio = 0, m_quality = 2, m_clicks = 0;
    nt::f32 m_volume = 0.7f, m_health = 0.8f;
    nt::i32 m_count = 3;
    nt::Vec3 m_position{1.0f, 2.0f, 3.0f};
    nt::LinearColor m_color = nt::colorFromSrgb8(240, 150, 60);
    nt::String m_name, m_notes, m_link;
    nt::Array<nt::u32> m_order; // of the items
    nt::u32 m_selected = 2;
    nt::ui::TableSort m_sort, m_sorted;
};

} // namespace sandbox
