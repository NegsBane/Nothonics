#include <Game/DemoSelector.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using ui::Color, ui::Rect;

namespace {

constexpr Color kBright = Color::hex(0xECEEF5), kMuted = Color::hex(0x9AA1B5), kAccent = Color::hex(0xFFC45C), kAccentBright = Color::hex(0xFFD98A);
constexpr Color kPanel = Color::hex(0x171A25), kEdge = Color::hex(0x2A3042), kChosen = Color::hex(0x323B58), kHover = Color::hex(0x222739);
constexpr Color kOnAccent = Color::hex(0x1B1E28), kBar = Color::hex(0x59627E), kSoft = Color::hex(0xC3C8D6);

// In units, which are pixels on a display at 100%
constexpr f32 kMargin = 24.0f, kHeader = 76.0f, kFooter = 38.0f, kPanelGap = 14.0f;
constexpr f32 kListPad = 8.0f, kRow = 30.0f, kRowGap = 2.0f, kHeadingRow = 24.0f, kGroupGap = 8.0f, kNameSize = 15.0f, kHeadingSize = 12.0f, kBarRoom = 12.0f;
constexpr f32 kInfoPad = 26.0f, kStartWide = 168.0f, kStartHigh = 46.0f;
constexpr f32 kLeastBeside = 560.0f; // narrower than this, the information goes below the list
constexpr f32 kTypingPause = 1.2f, kDoubleClick = 0.45f;

ui::TextStyle textStyle(ui::Context& ui, f32 size) {
    ui::TextStyle style;
    style.family = ui.fontFamily();
    style.size = size;
    return style;
}

bool sameGroup(u32 a, u32 b) { return StringView(demos()[a].group) == StringView(demos()[b].group); }

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }

bool nameStarts(u32 index, StringView typed) {
    const StringView name = demos()[index].name;
    if (typed.size() > name.size()) return false;
    for (usize i = 0; i < typed.size(); ++i) {
        if (lower(name[i]) != lower(typed[i])) return false;
    }
    return true;
}

} // namespace

// --- Where everything is --------------------------------------------------------------------------------------------------

void DemoSelector::arrange(ui::Context& ui, Vec2 extent) {
    if (extent == m_extent && ui.scale() == m_scale) return;
    m_extent = extent;
    m_scale = ui.scale();
    // Larger on large windows, so that the screen is not mostly empty
    m_unit = m_scale * clamp(min(extent.x / (1280.0f * m_scale), extent.y / (720.0f * m_scale)), 1.0f, 1.6f);
    const f32 u = m_unit;
    m_margin = min(kMargin * u, extent.x * 0.04f);
    const f32 top = min(kHeader * u, extent.y * 0.3f), bottom = max(extent.y - kFooter * u, top + 1.0f);
    const f32 left = m_margin, right = max(extent.x - m_margin, left + 1.0f), gap = kPanelGap * u;
    m_stacked = right - left < kLeastBeside * u;
    if (m_stacked) {
        const f32 high = clamp((bottom - top) * 0.42f, min(170.0f * u, (bottom - top) * 0.5f), 260.0f * u);
        m_info = {{left, bottom - high}, {right, bottom}};
        m_list = {{left, top}, {right, max(m_info.min.y - gap, top + 1.0f)}};
    } else {
        const f32 wide = clamp((right - left) * 0.27f, 210.0f * u, 330.0f * u);
        m_list = {{left, top}, {left + wide, bottom}};
        m_info = {{m_list.max.x + gap, top}, {right, bottom}};
    }
    const f32 pad = min(kListPad * u, m_list.height() * 0.2f);
    m_view = {{m_list.min.x + pad, m_list.min.y + pad}, {max(m_list.max.x - pad, m_list.min.x + pad + 1.0f), max(m_list.max.y - pad, m_list.min.y + pad + 1.0f)}};

    // The names, one below the other, with the name of each group above its first
    m_items.clear();
    m_headings.clear();
    const u32 count = static_cast<u32>(demos().size());
    const f32 width = max(m_view.width() - kBarRoom * u, 1.0f);
    f32 y = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        if (i == 0 || !sameGroup(i, i - 1)) {
            if (i > 0) y += kGroupGap * u;
            m_headings.push({demos()[i].group, y});
            y += kHeadingRow * u;
        }
        m_items.push(Rect::at({m_view.min.x, y}, {width, kRow * u}));
        y += (kRow + kRowGap) * u;
    }
    m_content = y;

    const f32 inside = min(kInfoPad * u, m_info.width() * 0.08f);
    const Vec2 size{min(kStartWide * u, max(m_info.width() - 2.0f * inside, 1.0f)), min(kStartHigh * u, max(m_info.height() * 0.3f, 1.0f))};
    m_start = Rect::at({m_info.min.x + inside, m_info.max.y - inside - size.y}, size);
    m_reveal = true;
}

u32 DemoSelector::itemAt(Vec2 point) const {
    if (!m_view.contains(point)) return kMaxU32;
    for (u32 i = 0; i < m_items.size(); ++i) {
        if (itemRect(i).contains(point)) return i;
    }
    return kMaxU32;
}

Rect DemoSelector::scrollBar() const {
    const f32 track = m_view.height(), length = min(max(track * track / max(m_content, 1.0f), 28.0f * m_unit), track), most = max(m_content - track, 1.0f);
    const f32 width = 6.0f * m_unit;
    return Rect::at({m_view.max.x - width, m_view.min.y + (track - length) * m_scroll / most}, {width, length});
}

void DemoSelector::scrollTo(f32 offset, bool atOnce) {
    m_scrollGoal = clamp(offset, 0.0f, max(m_content - m_view.height(), 0.0f));
    if (atOnce) m_scroll = m_scrollGoal;
}

// The chosen name, with the name of its group if it is the first of it
void DemoSelector::reveal(bool atOnce) {
    if (m_selected >= m_items.size()) return;
    const Rect& item = m_items[m_selected];
    const bool first = m_selected == 0 || !sameGroup(m_selected, m_selected - 1);
    const f32 above = first ? kHeadingRow * m_unit + (m_selected > 0 ? kGroupGap * m_unit : 0.0f) : 0.0f, edge = kRowGap * m_unit;
    f32 goal = m_scrollGoal;
    if (item.max.y + edge > goal + m_view.height()) goal = item.max.y + edge - m_view.height();
    if (item.min.y - above < goal) goal = item.min.y - above;
    scrollTo(goal, atOnce);
}

// --- What the player does -------------------------------------------------------------------------------------------------

void DemoSelector::select(u32 index) {
    if (index >= demos().size()) return;
    choose(index);
    m_typed.clear();
}

void DemoSelector::choose(u32 index) {
    m_selected = index;
    m_clicked = kMaxU32;
    m_reveal = true;
}

void DemoSelector::find(char letter) {
    const u32 count = static_cast<u32>(demos().size());
    if (m_typedAge > kTypingPause) m_typed.clear();
    m_typedAge = 0.0f;
    m_typed.append(letter);
    for (u32 i = 0; i < count; ++i) { // more letters of the one that is chosen, or another one
        const u32 at = (m_selected + i) % count;
        if (m_typed.size() > 1 && nameStarts(at, m_typed.view())) return choose(at);
    }
    // The first letter, also of something new: the same again goes on to the next one
    m_typed.clear();
    m_typed.append(letter);
    for (u32 i = 1; i <= count; ++i) {
        const u32 at = (m_selected + i) % count;
        if (nameStarts(at, m_typed.view())) return choose(at);
    }
}

// On a name: that one is chosen, and started by the second click of two. On the button: the chosen one starts
DemoSelector::Action DemoSelector::click(Vec2 at) {
    if (m_start.contains(at)) return {Action::Type::Launch, m_selected};
    const u32 item = itemAt(at);
    if (item == kMaxU32) return {};
    const bool twice = item == m_clicked && m_clickAge < kDoubleClick;
    choose(item);
    if (twice) return {Action::Type::Launch, item};
    m_clicked = item, m_clickAge = 0.0f;
    return {};
}

DemoSelector::Action DemoSelector::onEvent(const platform::Event& event) {
    using platform::EventType, platform::Key;
    const u32 count = static_cast<u32>(demos().size());
    switch (event.type) {
    case EventType::KeyDown: {
        const Key key = event.key.key;
        if (event.key.modifiers & (platform::kModifierControl | platform::kModifierAlt | platform::kModifierSuper)) break;
        // As many names as fit into the list, less one, so that the eye finds its place again
        const u32 page = static_cast<u32>(max(m_view.height() / ((kRow + kRowGap) * m_unit) - 1.0f, 1.0f));
        switch (key) {
        case Key::Up:
        case Key::Left: choose((m_selected + count - 1) % count); break;
        case Key::Down:
        case Key::Right: choose((m_selected + 1) % count); break;
        case Key::PageUp: choose(m_selected > page ? m_selected - page : 0); break;
        case Key::PageDown: choose(min(m_selected + page, count - 1)); break;
        case Key::Home: choose(0); break;
        case Key::End: choose(count - 1); break;
        case Key::Enter:
        case Key::NumpadEnter:
        case Key::Space:
            if (!event.key.repeat) return {Action::Type::Launch, m_selected};
            break;
        case Key::Escape:
            if (!event.key.repeat) return {Action::Type::Quit, 0}; // not while it is still down from leaving a demo
            break;
        default:
            if (key >= Key::A && key <= Key::Z && !event.key.repeat) find(static_cast<char>('a' + (static_cast<u32>(key) - static_cast<u32>(Key::A))));
            break;
        }
        break;
    }
    case EventType::MouseMove:
        m_mouse = {static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)};
        m_mouseKnown = true;
        if (m_dragsBar) {
            const f32 track = m_view.height() - scrollBar().height();
            scrollTo(m_dragScroll + (m_mouse.y - m_dragFrom) * (m_content - m_view.height()) / max(track, 1.0f), true);
        }
        break;
    case EventType::MouseButtonDown: {
        if (event.mouseButton.button != platform::MouseButton::Left) break;
        const Vec2 at{static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        m_mouse = at, m_mouseKnown = true;
        if (scrolls() && m_view.contains(at) && at.x >= scrollBar().min.x - 4.0f * m_unit) {
            const Rect bar = scrollBar();
            if (at.y < bar.min.y || at.y > bar.max.y) scrollTo(m_scrollGoal + (at.y < bar.min.y ? -0.9f : 0.9f) * m_view.height(), false);
            else m_dragsBar = true, m_dragFrom = at.y, m_dragScroll = m_scroll;
            break;
        }
        return click(at);
    }
    case EventType::MouseButtonUp:
        if (event.mouseButton.button == platform::MouseButton::Left) m_dragsBar = false;
        break;
    case EventType::FocusLost:
        m_dragsBar = m_touching = false;
        break;
    case EventType::MouseWheel:
        if (scrolls()) scrollTo(m_scrollGoal - event.mouseWheel.delta * 90.0f * m_unit, false);
        break;
    case EventType::TouchBegin:
        if (m_touching) break;
        m_touching = true, m_touchMoved = false, m_finger = event.touch.id;
        m_touchScrolls = m_list.contains({event.touch.x, event.touch.y});
        m_dragFrom = event.touch.y, m_dragScroll = m_scroll;
        m_mouseKnown = false; // nothing hovers under a finger
        break;
    case EventType::TouchMove:
        if (!m_touching || event.touch.id != m_finger) break;
        m_touchMoved |= abs(event.touch.y - m_dragFrom) > 10.0f * m_unit;
        if (m_touchMoved && m_touchScrolls) scrollTo(m_dragScroll + m_dragFrom - event.touch.y, true);
        break;
    case EventType::TouchEnd:
    case EventType::TouchCancel:
        if (!m_touching || event.touch.id != m_finger) break;
        m_touching = false;
        if (event.type == EventType::TouchEnd && !m_touchMoved) return click({event.touch.x, event.touch.y});
        break;
    default: break;
    }
    return {};
}

// --- What it looks like ---------------------------------------------------------------------------------------------------

void DemoSelector::draw(ui::Context& ui, Vec2 extent, f32 deltaSeconds) {
    if (extent.x < 1.0f || extent.y < 1.0f) return;
    const bool first = m_items.empty();
    const Vec2 before = m_extent;
    arrange(ui, extent);
    if (m_reveal) reveal(first || before != extent);
    m_reveal = false;
    scrollTo(m_scrollGoal, false);
    const f32 rest = m_scrollGoal - m_scroll;
    m_scroll = abs(rest) < 0.5f ? m_scrollGoal : m_scroll + rest * (1.0f - exp(-18.0f * deltaSeconds));
    m_typedAge += deltaSeconds, m_clickAge += deltaSeconds;

    ui::DrawList& list = ui.background();
    const f32 u = m_unit, line = max(u, 1.0f);
    const auto centered = [&](f32 y, f32 size, StringView text, Color color) {
        const Vec2 needs = ui::measureText(textStyle(ui, size * u), text);
        // Narrow windows get smaller letters
        const f32 fit = min(1.0f, (extent.x - 2.0f * m_margin) / max(needs.x, 1.0f));
        list.text({floor((extent.x - needs.x * fit) * 0.5f), floor(y - needs.y * fit * 0.5f)}, textStyle(ui, size * u * fit), text, color);
    };
    const f32 header = m_list.min.y;
    centered(header * 0.4f, 30.0f, "Nothonics Sandbox", kBright);
    centered(header * 0.78f, 13.5f, String::format("%u demos and games", m_items.size()).view(), kMuted);

    // The list of names
    list.box(m_list, {.fill = kPanel, .border = kEdge, .borderWidth = line, .radius = 8.0f * u});
    list.pushClip(m_view);
    const f32 shift = m_view.min.y - m_scroll;
    for (const Heading& heading : m_headings) list.text({m_view.min.x + 6.0f * u, heading.y + shift + 7.0f * u}, textStyle(ui, kHeadingSize * u), heading.text, kAccent);
    const u32 hovered = m_mouseKnown && !m_touching && !m_dragsBar ? itemAt(m_mouse) : kMaxU32;
    for (u32 i = 0; i < m_items.size(); ++i) {
        const Rect item = itemRect(i);
        if (!item.overlaps(m_view)) continue;
        const bool chosen = i == m_selected;
        if (chosen || i == hovered) list.fill(item, chosen ? kChosen : kHover, 5.0f * u);
        if (chosen) list.fill({{item.min.x, item.min.y + 5.0f * u}, {item.min.x + 3.0f * u, item.max.y - 5.0f * u}}, kAccent, 1.5f * u);
        const ui::TextStyle style = textStyle(ui, kNameSize * u);
        list.text({item.min.x + 13.0f * u, floor(item.center().y - ui::measureText(style, demos()[i].name).y * 0.5f)}, style, demos()[i].name, chosen ? kAccent : kBright);
    }
    list.popClip();
    if (scrolls()) {
        const Rect bar = scrollBar();
        list.fill({{bar.min.x, m_view.min.y}, {bar.max.x, m_view.max.y}}, kHover, 3.0f * u);
        list.fill(bar, m_dragsBar ? kAccent : kBar, 3.0f * u);
    }

    // What the chosen one is
    list.box(m_info, {.fill = kPanel, .border = kEdge, .borderWidth = line, .radius = 8.0f * u});
    const DemoInfo& demo = demos()[min(m_selected, static_cast<u32>(demos().size()) - 1)];
    const f32 inside = m_start.min.x - m_info.min.x, width = max(m_info.width() - 2.0f * inside, 1.0f), small = m_stacked ? 0.82f : 1.0f;
    list.pushClip({m_info.min, {m_info.max.x, max(m_start.min.y - 6.0f * u, m_info.min.y)}});
    f32 y = m_info.min.y + inside * (m_stacked ? 0.6f : 1.0f);
    const f32 x = m_info.min.x + inside;
    list.text({x, y}, textStyle(ui, 13.0f * u), demo.group, kAccent);
    y += 22.0f * u;
    list.text({x, y}, textStyle(ui, 32.0f * u * small), demo.name, kBright);
    y += 46.0f * u * small;
    list.fill({{x, y}, {x + width, y + line}}, kEdge);
    y += 16.0f * u * small;
    ui::TextLayout text;
    const ui::TextStyle body = textStyle(ui, 17.0f * u * small);
    text.build(body, demo.description, width);
    list.text({x, y}, text, kBright);
    y += ui::measureText(body, demo.description, width).y + 18.0f * u * small;
    if (demo.details && !m_stacked) { // more about it, where there is room
        const ui::TextStyle more = textStyle(ui, 14.5f * u);
        const f32 column = min(width, 760.0f * u); // lines that are too long are hard to read
        ui::TextLayout details;
        details.build(more, demo.details, column);
        list.text({x, y}, details, kSoft);
        y += ui::measureText(more, demo.details, column).y + 20.0f * u;
    }
    list.text({x, y}, textStyle(ui, 12.5f * u), String::format("From the command line: Sandbox --demo=%s", demo.name).view(), kMuted);
    y += 19.0f * u;
    list.text({x, y}, textStyle(ui, 12.5f * u), "Escape in a demo comes back to this list.", kMuted);
    list.popClip();

    // The button that starts it
    const bool over = m_mouseKnown && !m_touching && m_start.contains(m_mouse);
    list.box(m_start, {.fill = over ? kAccentBright : kAccent, .radius = 8.0f * u});
    const ui::TextStyle label = textStyle(ui, min(18.0f * u, m_start.height() * 0.5f));
    const Vec2 needs = ui::measureText(label, "Start");
    list.text({floor(m_start.center().x - needs.x * 0.5f), floor(m_start.center().y - needs.y * 0.5f)}, label, "Start", kOnAccent);
    const ui::TextStyle beside = textStyle(ui, 13.0f * u);
    if (const Vec2 hint = ui::measureText(beside, "or press Enter"); m_start.max.x + 14.0f * u + hint.x < m_info.max.x - inside) {
        list.text({m_start.max.x + 14.0f * u, floor(m_start.center().y - hint.y * 0.5f)}, beside, "or press Enter", kMuted);
    }

    const f32 low = (m_info.max.y + extent.y) * 0.5f;
    if (!m_typed.empty() && m_typedAge < kTypingPause) centered(low, 15.0f, String::format("Find: %s", m_typed.cStr()).view(), kAccent);
    else centered(low, 13.5f, "Up and Down: choose     Enter or Start: begin     Type a name: find     Esc: quit", kMuted);
}

} // namespace sandbox
