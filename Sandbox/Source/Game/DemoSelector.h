#pragma once

#include <Game/Demo.h>

#include <Nothonics/Core/String.h>

namespace sandbox {

// The Sandbox start screen: the names of all demos in a list on the left, under the headings of their groups, and on the
// right a larger panel that says what the chosen one is, with a button that starts it.
// Keys: Up and Down choose (also Home, End, Page Up and Page Down), and the choice is always scrolled into view; typing the
// start of a name finds it; Enter or Space starts it; Escape quits.
// Mouse: a click on a name chooses it, a click on Start or a double click on a name starts it; the wheel and the scroll bar
// move the list. Touch: tap as the mouse clicks, drag to scroll.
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
    nt::ui::Rect itemRect(nt::u32 index) const { return m_items[index].moved({0, m_view.min.y - m_scroll}); } // a name in the list
    const nt::ui::Rect& view() const { return m_view; }           // the part of the list's panel that the names scroll in
    const nt::ui::Rect& listPanel() const { return m_list; }
    const nt::ui::Rect& infoPanel() const { return m_info; }
    const nt::ui::Rect& startButton() const { return m_start; }
    bool scrolls() const { return m_content > m_view.height() + 0.5f; }
    bool stacked() const { return m_stacked; } // a narrow window: the information is below the list, not beside it

private:
    struct Heading {
        const char* text = nullptr;
        nt::f32 y = 0.0f; // from the top of the content
    };

    void arrange(nt::ui::Context& ui, nt::Vec2 extent);
    nt::u32 itemAt(nt::Vec2 point) const; // kMaxU32 if none
    void choose(nt::u32 index);
    void find(char letter);
    void scrollTo(nt::f32 offset, bool atOnce);
    void reveal(bool atOnce);
    nt::ui::Rect scrollBar() const; // the part that moves
    Action click(nt::Vec2 at);      // of the mouse, or a tap

    nt::u32 m_selected = 0;
    nt::String m_typed;
    nt::f32 m_typedAge = 0.0f;

    nt::Vec2 m_mouse{-1.0f};
    bool m_mouseKnown = false;
    nt::u32 m_clicked = nt::kMaxU32; // the name that was clicked last, and how long ago: for double clicks
    nt::f32 m_clickAge = 0.0f;
    bool m_dragsBar = false;
    nt::f32 m_dragFrom = 0.0f, m_dragScroll = 0.0f;
    bool m_touching = false, m_touchMoved = false, m_touchScrolls = false;
    nt::u32 m_finger = 0;

    // The arrangement
    nt::Vec2 m_extent{};
    nt::f32 m_scale = 0.0f, m_unit = 1.0f, m_margin = 0.0f;
    bool m_stacked = false;
    nt::ui::Rect m_list{}, m_info{}, m_view{}, m_start{};
    nt::Array<nt::ui::Rect> m_items; // y from the top of the content
    nt::Array<Heading> m_headings;
    nt::f32 m_content = 0.0f; // height of all names and headings
    nt::f32 m_scroll = 0.0f, m_scrollGoal = 0.0f;
    bool m_reveal = true;
};

} // namespace sandbox
