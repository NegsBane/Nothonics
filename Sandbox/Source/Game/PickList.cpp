#include <Game/PickList.h>

#include <Game/Look.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace look;
using ui::Rect;

namespace {
// In units, as the start screen's list
constexpr f32 kListPad = 8.0f, kRow = 28.0f, kRowGap = 2.0f, kHeadingRow = 24.0f, kGroupGap = 8.0f, kNameSize = 14.5f, kHeadingSize = 12.0f, kBarRoom = 12.0f;
} // namespace

void PickList::clear() {
    m_names.clear(), m_headings.clear();
    m_selected = 0, m_scroll = m_scrollGoal = 0.0f;
    m_arranged = false, m_reveal = m_jump = true;
    m_dragsBar = m_finger = false;
}

void PickList::heading(StringView text) {
    Heading& heading = m_headings.emplace();
    heading.text = String(text), heading.before = m_names.size();
    m_arranged = false;
}

void PickList::add(StringView name, StringView note) {
    Name& one = m_names.emplace();
    one.text = String(name), one.note = String(note);
    m_arranged = false;
}

void PickList::select(u32 index) {
    if (index >= m_names.size()) return;
    m_selected = index;
    m_reveal = true;
}

void PickList::place(const Rect& panel, f32 unit) {
    if (panel == m_panel && unit == m_unit && m_arranged) return;
    m_panel = panel, m_unit = unit;
    m_reveal = m_jump = true;
    arrange();
}

void PickList::arrange() {
    const f32 u = m_unit, pad = min(kListPad * u, m_panel.height() * 0.2f);
    m_view = {{m_panel.min.x + pad, m_panel.min.y + pad}, {max(m_panel.max.x - pad, m_panel.min.x + pad + 1.0f), max(m_panel.max.y - pad, m_panel.min.y + pad + 1.0f)}};
    const f32 width = max(m_view.width() - kBarRoom * u, 1.0f);
    f32 y = 0.0f;
    u32 heading = 0;
    for (u32 i = 0; i < m_names.size(); ++i) {
        for (; heading < m_headings.size() && m_headings[heading].before <= i; ++heading) {
            if (i > 0) y += kGroupGap * u;
            m_headings[heading].y = y;
            y += kHeadingRow * u;
        }
        m_names[i].rect = Rect::at({m_view.min.x, y}, {width, kRow * u});
        y += (kRow + kRowGap) * u;
    }
    m_content = y;
    m_arranged = true;
}

u32 PickList::page() const { return static_cast<u32>(max(m_view.height() / ((kRow + kRowGap) * m_unit) - 1.0f, 1.0f)); }

u32 PickList::itemAt(Vec2 point) const {
    if (!m_view.contains(point)) return kMaxU32;
    for (u32 i = 0; i < m_names.size(); ++i) {
        if (itemRect(i).contains(point)) return i;
    }
    return kMaxU32;
}

Rect PickList::scrollBar() const {
    const f32 track = m_view.height(), length = min(max(track * track / max(m_content, 1.0f), 28.0f * m_unit), track), most = max(m_content - track, 1.0f);
    const f32 width = 6.0f * m_unit;
    return Rect::at({m_view.max.x - width, m_view.min.y + (track - length) * m_scroll / most}, {width, length});
}

void PickList::scrollTo(f32 offset, bool atOnce) {
    m_scrollGoal = clamp(offset, 0.0f, max(m_content - m_view.height(), 0.0f));
    if (atOnce) m_scroll = m_scrollGoal;
}

// The chosen name, with its heading if it is the first below it
void PickList::reveal(bool atOnce) {
    if (m_selected >= m_names.size()) return;
    const Rect& item = m_names[m_selected].rect;
    f32 above = 0.0f;
    for (const Heading& heading : m_headings) {
        if (heading.before == m_selected) above = item.min.y - heading.y;
    }
    const f32 edge = kRowGap * m_unit;
    f32 goal = m_scrollGoal;
    if (item.max.y + edge > goal + m_view.height()) goal = item.max.y + edge - m_view.height();
    if (item.min.y - above < goal) goal = item.min.y - above;
    scrollTo(goal, atOnce);
}

bool PickList::key(platform::Key key) {
    using platform::Key;
    const u32 count = m_names.size();
    if (count == 0) return key == Key::Up || key == Key::Down || key == Key::PageUp || key == Key::PageDown || key == Key::Home || key == Key::End;
    switch (key) {
    case Key::Up: select((m_selected + count - 1) % count); return true;
    case Key::Down: select((m_selected + 1) % count); return true;
    case Key::PageUp: select(m_selected > page() ? m_selected - page() : 0); return true;
    case Key::PageDown: select(min(m_selected + page(), count - 1)); return true;
    case Key::Home: select(0); return true;
    case Key::End: select(count - 1); return true;
    default: return false;
    }
}

void PickList::press(Vec2 at, bool finger) {
    m_mouse = at, m_mouseKnown = !finger;
    if (!m_panel.contains(at)) return;
    if (finger) { // it chooses when it lets go without having moved
        m_finger = true, m_fingerMoved = false, m_dragFrom = at.y, m_dragScroll = m_scroll;
        return;
    }
    if (scrolls() && m_view.contains(at) && at.x >= scrollBar().min.x - 4.0f * m_unit) {
        const Rect bar = scrollBar();
        if (at.y < bar.min.y || at.y > bar.max.y) scrollTo(m_scrollGoal + (at.y < bar.min.y ? -0.9f : 0.9f) * m_view.height(), false);
        else m_dragsBar = true, m_dragFrom = at.y, m_dragScroll = m_scroll;
        return;
    }
    if (const u32 item = itemAt(at); item != kMaxU32) select(item);
}

void PickList::move(Vec2 to) {
    m_mouse = to;
    if (m_finger) {
        m_fingerMoved |= abs(to.y - m_dragFrom) > 10.0f * m_unit;
        if (m_fingerMoved) scrollTo(m_dragScroll + m_dragFrom - to.y, true);
        return;
    }
    m_mouseKnown = true;
    if (m_dragsBar) {
        const f32 track = m_view.height() - scrollBar().height();
        scrollTo(m_dragScroll + (to.y - m_dragFrom) * (m_content - m_view.height()) / max(track, 1.0f), true);
    }
}

void PickList::release() {
    if (m_finger && !m_fingerMoved) {
        if (const u32 item = itemAt(m_mouse); item != kMaxU32) select(item);
    }
    m_finger = m_dragsBar = false;
}

void PickList::wheel(f32 notches) {
    if (scrolls()) scrollTo(m_scrollGoal - notches * 84.0f * m_unit, false);
}

void PickList::leave() { m_mouseKnown = m_dragsBar = m_finger = false; }

void PickList::draw(ui::Context& ui, f32 deltaSeconds) {
    if (!m_arranged) arrange();
    if (m_reveal) reveal(m_jump);
    m_reveal = m_jump = false;
    scrollTo(m_scrollGoal, false);
    const f32 rest = m_scrollGoal - m_scroll;
    m_scroll = abs(rest) < 0.5f ? m_scrollGoal : m_scroll + rest * (1.0f - exp(-18.0f * deltaSeconds));

    ui::DrawList& list = ui.background();
    const f32 u = m_unit, line = max(u, 1.0f);
    list.box(m_panel, {.fill = kPanel, .border = kEdge, .borderWidth = line, .radius = 8.0f * u});
    list.pushClip(m_view);
    const f32 shift = m_view.min.y - m_scroll;
    for (const Heading& heading : m_headings) list.text({m_view.min.x + 6.0f * u, heading.y + shift + 7.0f * u}, textStyle(ui, kHeadingSize * u), heading.text.view(), kAccent);
    const u32 hovered = m_mouseKnown && !m_finger && !m_dragsBar ? itemAt(m_mouse) : kMaxU32;
    const ui::TextStyle style = textStyle(ui, kNameSize * u), small = textStyle(ui, 11.5f * u);
    for (u32 i = 0; i < m_names.size(); ++i) {
        const Rect item = itemRect(i);
        if (!item.overlaps(m_view)) continue;
        const bool chosen = i == m_selected;
        if (chosen || i == hovered) list.fill(item, chosen ? kChosen : kHover, 5.0f * u);
        if (chosen) list.fill({{item.min.x, item.min.y + 5.0f * u}, {item.min.x + 3.0f * u, item.max.y - 5.0f * u}}, kAccent, 1.5f * u);
        f32 right = item.max.x - 8.0f * u;
        if (!m_names[i].note.empty()) {
            const Vec2 needs = ui::measureText(small, m_names[i].note.view());
            right -= needs.x;
            list.text({floor(right), floor(item.center().y - needs.y * 0.5f)}, small, m_names[i].note.view(), kMuted);
            right -= 6.0f * u;
        }
        // A name that is too long for its row ends where the note begins
        list.pushClip({item.min, {max(right, item.min.x), item.max.y}});
        list.text({item.min.x + 12.0f * u, floor(item.center().y - ui::measureText(style, m_names[i].text.view()).y * 0.5f)}, style, m_names[i].text.view(), chosen ? kAccent : kBright);
        list.popClip();
    }
    list.popClip();
    if (scrolls()) {
        const Rect bar = scrollBar();
        list.fill({{bar.min.x, m_view.min.y}, {bar.max.x, m_view.max.y}}, kHover, 3.0f * u);
        list.fill(bar, m_dragsBar ? kAccent : kBar, 3.0f * u);
    }
}

} // namespace sandbox
