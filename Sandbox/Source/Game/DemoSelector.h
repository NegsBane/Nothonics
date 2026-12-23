#pragma once

#include <Game/Demo.h>

#include <Nothonics/Core/String.h>

namespace sandbox {

// The Sandbox start screen: cards of all demos in groups. The arrow keys, Home, End, Page Up and Page Down choose one, which is
// always scrolled into view; typing the start of a name finds it. Enter or Space starts it, Escape quits. Mouse: point and
// click, wheel and scroll bar. Touch: tap and drag.
class DemoSelector {
public:
    struct Action {
        enum class Type : nt::u8 { None, Launch, Quit };
        Type type = Type::None;
        nt::u32 demo = 0;
    };

    Action onEvent(const nt::platform::Event& event);
    // Under all windows. Sizes follow ui.scale(), and grow on large windows.
    void draw(nt::ui::Context& ui, nt::Vec2 extent, nt::f32 deltaSeconds);

    void select(nt::u32 index);
    nt::u32 selected() const { return m_selected; }

    // Where things are since the last draw, in pixels
    nt::ui::Rect cardRect(nt::u32 index) const { return m_cards[index].moved({0, m_view.min.y - m_scroll}); }
    const nt::ui::Rect& view() const { return m_view; }  // the part of the window that the cards scroll in
    bool scrolls() const { return m_content > m_view.height() + 0.5f; }

private:
    struct Heading {
        const char* text = nullptr;
        nt::Vec2 at;
    };

    void arrange(nt::ui::Context& ui, nt::Vec2 extent);
    bool place(nt::ui::Context& ui, nt::f32 unit); // true if all cards are in view
    nt::u32 cardAt(nt::Vec2 point) const;          // kMaxU32 if none
    void choose(nt::u32 index);                    // with the keyboard
    void step(nt::i32 rows, bool around);
    void find(char letter);
    void scrollTo(nt::f32 offset, bool atOnce);
    void reveal(bool atOnce);
    nt::ui::Rect scrollBar() const; // the part that moves

    nt::u32 m_selected = 0;
    nt::f32 m_column = 0.0f; // where Up and Down go on, also after a row that is shorter
    nt::String m_typed;
    nt::f32 m_typedAge = 0.0f;

    // A mouse that lies still, or is only touched, does not take the choice away from the keyboard.
    nt::Vec2 m_mouse{-1.0f}, m_mouseAtKey{-1.0f};
    bool m_keyboard = true, m_mouseKnown = false;
    bool m_wheeled = false;
    bool m_dragsBar = false;
    nt::f32 m_dragFrom = 0.0f, m_dragScroll = 0.0f;
    bool m_touching = false, m_touchMoved = false;
    nt::u32 m_finger = 0;

    // The arrangement
    nt::Vec2 m_extent{};
    nt::f32 m_scale = 0.0f, m_unit = 1.0f;
    nt::ui::Rect m_view{};
    nt::Array<nt::ui::Rect> m_cards; // y from the top of the content
    nt::Array<Heading> m_headings;
    nt::f32 m_content = 0.0f, m_margin = 0.0f; // height of the content; around it
    nt::f32 m_scroll = 0.0f, m_scrollGoal = 0.0f;
    bool m_reveal = true;
};

} // namespace sandbox
