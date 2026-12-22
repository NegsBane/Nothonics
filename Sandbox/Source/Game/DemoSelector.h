#pragma once

#include <Game/Demo.h>

namespace sandbox {

// The Sandbox start screen: a list of demos to launch. Keyboard: Up/Down (or W/S) to select,
// Enter or Space to launch, 1-9 to launch directly, Escape to quit. Mouse: hover to select,
// click to launch, wheel to move the selection.
class DemoSelector {
public:
    struct Action {
        enum class Type : nt::u8 { None, Launch, Quit };
        Type type = Type::None;
        nt::u32 demo = 0;
    };

    Action onEvent(const nt::platform::Event& event);
    void render(nt::render::ShapeRenderer2D& shapes, nt::rhi::CommandList* commands, nt::platform::Extent2D extent);

    void select(nt::u32 index);

private:
    struct Layout {
        nt::f32 scale = 1.0f;
        nt::f32 listLeft = 0.0f;
        nt::f32 listTop = 0.0f;
        nt::f32 entryWidth = 0.0f;
        nt::f32 entryHeight = 0.0f;
        nt::f32 entryGap = 0.0f;
    };

    static Layout computeLayout(nt::platform::Extent2D extent);
    nt::u32 entryAt(nt::i32 x, nt::i32 y) const; // kMaxU32 if none

    Layout m_layout;         // from the last render, for mouse hit testing
    nt::u32 m_selected = 0;
};

} // namespace sandbox
