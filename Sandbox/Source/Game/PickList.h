#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/UI/Context.h>

namespace sandbox {

// A list of names to choose one from, in a panel, under headings if there are any: the kind of list that the start screen
// has. It scrolls with the wheel, its bar, a finger, and by itself to whatever is chosen.
//
//   list.clear();  list.heading("Models");  list.add("Trees", "14");
//   list.place(panel, unit);                // where it is, each frame
//   list.press(at) ... list.key(Key::Down) ... list.wheel(delta)
//   list.draw(ui, dt);
class PickList {
public:
    void clear();
    void heading(nt::StringView text);                      // above the names that follow
    void add(nt::StringView name, nt::StringView note = {}); // note: small, at the right
    nt::u32 count() const { return m_names.size(); }
    nt::StringView name(nt::u32 index) const { return m_names[index].text.view(); }

    nt::u32 selected() const { return m_selected; }
    void select(nt::u32 index); // and scrolls there

    // unit: pixels of one unit of a display at 100%, as the start screen has it
    void place(const nt::ui::Rect& panel, nt::f32 unit);
    const nt::ui::Rect& panel() const { return m_panel; }
    const nt::ui::Rect& view() const { return m_view; } // the part that the names scroll in
    nt::ui::Rect itemRect(nt::u32 index) const { return m_names[index].rect.moved({0, m_view.min.y - m_scroll}); }
    bool scrolls() const { return m_content > m_view.height() + 0.5f; }
    nt::u32 page() const; // as many names as fit, less one

    // What the player does. Whether the choice changed is seen by selected().
    bool key(nt::platform::Key key);          // Up, Down, Page Up, Page Down, Home, End. False: not a key of lists
    void press(nt::Vec2 at, bool finger = false); // the left button, or a finger that may go on to drag the list
    void move(nt::Vec2 to);
    void release();
    void wheel(nt::f32 notches);
    void leave(); // the mouse is somewhere else

    void draw(nt::ui::Context& ui, nt::f32 deltaSeconds);

private:
    struct Name {
        nt::String text, note;
        nt::ui::Rect rect{}; // y from the top of the content
    };
    struct Heading {
        nt::String text;
        nt::u32 before = 0; // the name that it stands above
        nt::f32 y = 0.0f;
    };
    void arrange();
    nt::u32 itemAt(nt::Vec2 point) const; // kMaxU32 if none
    void scrollTo(nt::f32 offset, bool atOnce);
    void reveal(bool atOnce);
    nt::ui::Rect scrollBar() const;

    nt::Array<Name> m_names;
    nt::Array<Heading> m_headings;
    nt::u32 m_selected = 0;

    nt::ui::Rect m_panel{}, m_view{};
    nt::f32 m_unit = 1.0f;
    nt::f32 m_content = 0.0f, m_scroll = 0.0f, m_scrollGoal = 0.0f;
    bool m_arranged = false, m_reveal = true, m_jump = true;

    nt::Vec2 m_mouse{-1.0f};
    bool m_mouseKnown = false, m_dragsBar = false;
    bool m_finger = false, m_fingerMoved = false;
    nt::f32 m_dragFrom = 0.0f, m_dragScroll = 0.0f;
};

} // namespace sandbox
