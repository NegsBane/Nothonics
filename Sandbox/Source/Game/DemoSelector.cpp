#include <Game/DemoSelector.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using ui::Color, ui::Rect;

namespace {

constexpr Color kBright = Color::hex(0xECEEF5), kMuted = Color::hex(0x9AA1B5), kAccent = Color::hex(0xFFC45C);
constexpr Color kCard = Color::hex(0x1C202D), kCardEdge = Color::hex(0x2A3042), kChosen = Color::hex(0x323B58);

// In units, which are pixels on a display at 100%
constexpr f32 kMargin = 28.0f, kGap = 8.0f, kGroupGap = 14.0f, kHeading = 24.0f, kHeader = 84.0f, kFooter = 40.0f;
constexpr f32 kLeastCard = 270.0f, kWidestCard = 380.0f, kPadding = 13.0f, kNameSize = 18.0f, kTextSize = 13.0f, kTextTop = 34.0f;
constexpr u32 kMostColumns = 5;
constexpr f32 kStill = 6.0f; // the mouse has to move by more than this to choose
constexpr f32 kTypingPause = 1.2f;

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
    // The largest size at which all demos are seen at once. If there is none, they scroll.
    constexpr f32 kSizes[] = {1.6f, 1.5f, 1.4f, 1.3f, 1.2f, 1.1f, 1.0f, 0.92f, 0.85f};
    bool fits = false;
    for (const f32 size : kSizes) {
        if (fits) break;
        fits = place(ui, m_scale * size);
    }
    if (!fits) place(ui, m_scale);
    m_column = m_cards[m_selected].center().x;
    m_reveal = true;
}

bool DemoSelector::place(ui::Context& ui, f32 unit) {
    m_unit = unit;
    const u32 count = static_cast<u32>(demos().size());
    m_margin = min(kMargin * unit, m_extent.x * 0.04f);
    const f32 room = max(m_extent.x - 2.0f * m_margin, 1.0f), gap = kGap * unit;
    const u32 columns = static_cast<u32>(clamp((room + gap) / (kLeastCard * unit + gap), 1.0f, static_cast<f32>(kMostColumns)));
    const f32 width = floor(min((room - gap * static_cast<f32>(columns - 1)) / static_cast<f32>(columns), (columns == 1 ? 2.0f : 1.0f) * kWidestCard * unit));
    const f32 left = floor((m_extent.x - width * static_cast<f32>(columns) - gap * static_cast<f32>(columns - 1)) * 0.5f);

    // All cards are as high as the longest description needs
    f32 text = 0.0f;
    for (const DemoInfo& demo : demos()) text = max(text, ui::measureText(textStyle(ui, kTextSize * unit), demo.description, width - 2.0f * kPadding * unit).y);
    const f32 height = ceil(kTextTop * unit + text + 9.0f * unit);

    m_cards.clear();
    m_headings.clear();
    f32 y = 0.0f;
    u32 column = 0;
    for (u32 i = 0; i < count; ++i) {
        const bool first = i == 0 || !sameGroup(i, i - 1);
        if (!first && ++column == columns) column = 0, y += height + gap;
        if (first) {
            if (i > 0) y += height + kGroupGap * unit;
            column = 0;
            m_headings.push({demos()[i].group, {left + 1.0f * unit, y}});
            y += kHeading * unit;
        }
        m_cards.push(Rect::at({left + static_cast<f32>(column) * (width + gap), y}, {width, height}));
    }
    m_content = y + height;
    const f32 top = kHeader * unit, bottom = max(m_extent.y - kFooter * unit, top + 1.0f);
    m_view = {{0.0f, top}, {m_extent.x, bottom}};
    if (scrolls()) return false;
    m_view.min.y += floor((m_view.height() - m_content) * 0.35f); // not all of the empty space at the bottom
    return true;
}

u32 DemoSelector::cardAt(Vec2 point) const {
    if (!m_view.contains(point)) return kMaxU32;
    for (u32 i = 0; i < m_cards.size(); ++i) {
        if (cardRect(i).contains(point)) return i;
    }
    return kMaxU32;
}

Rect DemoSelector::scrollBar() const {
    const f32 track = m_view.height(), length = max(track * track / max(m_content, 1.0f), 28.0f * m_unit), most = max(m_content - track, 1.0f);
    const f32 width = 8.0f * m_unit;
    return Rect::at({m_extent.x - width - 4.0f * m_unit, m_view.min.y + (track - length) * m_scroll / most}, {width, length});
}

void DemoSelector::scrollTo(f32 offset, bool atOnce) {
    m_scrollGoal = clamp(offset, 0.0f, max(m_content - m_view.height(), 0.0f));
    if (atOnce) m_scroll = m_scrollGoal;
}

// The chosen card, with the name of its group if it is in the first row
void DemoSelector::reveal(bool atOnce) {
    const Rect& card = m_cards[m_selected];
    u32 first = m_selected;
    while (first > 0 && sameGroup(first, first - 1)) --first;
    const f32 above = m_cards[first].min.y == card.min.y ? kHeading * m_unit : 0.0f, edge = kGap * m_unit;
    f32 goal = m_scrollGoal;
    if (card.max.y + edge > goal + m_view.height()) goal = card.max.y + edge - m_view.height();
    if (card.min.y - above < goal) goal = card.min.y - above;
    scrollTo(goal, atOnce);
}

// --- What the player does -------------------------------------------------------------------------------------------------

void DemoSelector::select(u32 index) {
    if (index >= demos().size()) return;
    choose(index);
    m_typed.clear();
    m_mouseKnown = false; // it was somewhere else in the meantime
}

void DemoSelector::choose(u32 index) {
    m_selected = index;
    m_keyboard = true;
    m_wheeled = false;
    m_mouseAtKey = m_mouse;
    m_reveal = true;
    if (index < m_cards.size()) m_column = m_cards[index].center().x;
}

// To other rows, as straight up or down as there are cards
void DemoSelector::step(i32 rows, bool around) {
    if (m_cards.empty()) return;
    const f32 column = m_column;
    u32 at = m_selected;
    for (i32 n = abs(rows); n > 0; --n) {
        f32 row = 0.0f;
        bool found = false;
        for (u32 pass = 0; pass < (around ? 2u : 1u) && !found; ++pass) { // the second time from the other end
            for (const Rect& card : m_cards) {
                const f32 y = card.min.y;
                const bool beyond = pass == 1 || (rows > 0 ? y > m_cards[at].min.y : y < m_cards[at].min.y);
                if (beyond && (!found || (rows > 0 ? y < row : y > row))) row = y, found = true;
            }
        }
        if (!found) break;
        f32 nearest = kMaxF32;
        for (u32 i = 0; i < m_cards.size(); ++i) {
            const f32 distance = abs(m_cards[i].center().x - column);
            if (m_cards[i].min.y == row && distance < nearest) nearest = distance, at = i;
        }
    }
    choose(at);
    m_column = column;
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

DemoSelector::Action DemoSelector::onEvent(const platform::Event& event) {
    using platform::EventType, platform::Key;
    const u32 count = static_cast<u32>(demos().size());
    switch (event.type) {
    case EventType::KeyDown: {
        const Key key = event.key.key;
        if (event.key.modifiers & (platform::kModifierControl | platform::kModifierAlt | platform::kModifierSuper)) break;
        switch (key) {
        case Key::Left: choose((m_selected + count - 1) % count); break;
        case Key::Right: choose((m_selected + 1) % count); break;
        case Key::Up: step(-1, true); break;
        case Key::Down: step(1, true); break;
        case Key::PageUp: step(-3, false); break;
        case Key::PageDown: step(3, false); break;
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
    case EventType::MouseMove: {
        m_mouse = {static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)};
        if (m_dragsBar) {
            const f32 track = m_view.height() - scrollBar().height();
            scrollTo(m_dragScroll + (m_mouse.y - m_dragFrom) * (m_content - m_view.height()) / max(track, 1.0f), true);
            m_wheeled = true;
            break;
        }
        if (!m_mouseKnown) m_mouseAtKey = m_mouse, m_mouseKnown = true;
        if (m_keyboard && length(m_mouse - m_mouseAtKey) <= kStill * m_unit) break;
        m_keyboard = false;
        if (const u32 at = cardAt(m_mouse); at != kMaxU32) m_selected = at, m_column = m_cards[at].center().x;
        break;
    }
    case EventType::MouseButtonDown: {
        if (event.mouseButton.button != platform::MouseButton::Left) break;
        const Vec2 at{static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        if (scrolls() && m_view.contains(at) && at.x >= scrollBar().min.x - 4.0f * m_unit) {
            const Rect bar = scrollBar();
            if (at.y < bar.min.y || at.y > bar.max.y) scrollTo(m_scrollGoal + (at.y < bar.min.y ? -0.9f : 0.9f) * m_view.height(), false), m_wheeled = true;
            else m_dragsBar = true, m_dragFrom = at.y, m_dragScroll = m_scroll;
            break;
        }
        if (const u32 card = cardAt(at); card != kMaxU32) return {Action::Type::Launch, card};
        break;
    }
    case EventType::MouseButtonUp:
        if (event.mouseButton.button == platform::MouseButton::Left) m_dragsBar = false;
        break;
    case EventType::FocusLost:
        m_dragsBar = m_touching = false;
        break;
    case EventType::MouseWheel:
        if (!scrolls()) break;
        scrollTo(m_scrollGoal - event.mouseWheel.delta * 90.0f * m_unit, false);
        m_wheeled = true;
        break;
    case EventType::TouchBegin:
        if (m_touching) break;
        m_touching = true, m_touchMoved = false, m_finger = event.touch.id;
        m_dragFrom = event.touch.y, m_dragScroll = m_scroll;
        break;
    case EventType::TouchMove:
        if (!m_touching || event.touch.id != m_finger) break;
        m_touchMoved |= abs(event.touch.y - m_dragFrom) > 10.0f * m_unit;
        if (m_touchMoved) scrollTo(m_dragScroll + m_dragFrom - event.touch.y, true), m_wheeled = true;
        break;
    case EventType::TouchEnd:
    case EventType::TouchCancel: {
        if (!m_touching || event.touch.id != m_finger) break;
        m_touching = false;
        const u32 card = event.type == EventType::TouchEnd && !m_touchMoved ? cardAt({event.touch.x, event.touch.y}) : kMaxU32;
        if (card != kMaxU32) return {Action::Type::Launch, card};
        break;
    }
    default: break;
    }
    return {};
}

// --- What it looks like ---------------------------------------------------------------------------------------------------

void DemoSelector::draw(ui::Context& ui, Vec2 extent, f32 deltaSeconds) {
    if (extent.x < 1.0f || extent.y < 1.0f) return;
    const bool first = m_cards.empty();
    const Vec2 before = m_extent;
    arrange(ui, extent);
    if (m_reveal) reveal(first || before != extent);
    m_reveal = false;
    scrollTo(m_scrollGoal, false);
    const f32 rest = m_scrollGoal - m_scroll;
    m_scroll = abs(rest) < 0.5f ? m_scrollGoal : m_scroll + rest * (1.0f - exp(-18.0f * deltaSeconds));
    m_typedAge += deltaSeconds;

    if (m_wheeled) {
        // The choice stays in view: what is under the mouse now, or the nearest one
        const u32 under = m_touching || m_dragsBar ? kMaxU32 : cardAt(m_mouse);
        if (under != kMaxU32) m_selected = under;
        const auto outside = [&](u32 i) {
            const Rect card = cardRect(i);
            return max(m_view.min.y - card.min.y, card.max.y - m_view.max.y);
        };
        if (outside(m_selected) > 0.5f && under == kMaxU32) {
            u32 best = m_selected;
            for (u32 i = 0; i < m_cards.size(); ++i) {
                const bool closer = abs(cardRect(i).center().y - cardRect(m_selected).center().y) < abs(cardRect(best).center().y - cardRect(m_selected).center().y);
                if (outside(i) <= 0.5f && (best == m_selected || closer) && m_cards[i].center().x == m_cards[m_selected].center().x) best = i;
            }
            for (u32 i = 0; i < m_cards.size() && best == m_selected; ++i) {
                if (outside(i) <= 0.5f) best = i;
            }
            m_selected = best;
        }
        m_column = m_cards[m_selected].center().x;
        if (m_scroll == m_scrollGoal) m_wheeled = false;
    }

    ui::DrawList& list = ui.background();
    const f32 u = m_unit;
    const auto centered = [&](f32 y, f32 size, StringView text, Color color) {
        const ui::TextStyle style = textStyle(ui, size * u);
        const Vec2 needs = ui::measureText(style, text);
        // Narrow windows get smaller letters
        const f32 fit = min(1.0f, (extent.x - 2.0f * m_margin) / max(needs.x, 1.0f));
        const ui::TextStyle fitting = textStyle(ui, size * u * fit);
        list.text({floor((extent.x - needs.x * fit) * 0.5f), floor(y - needs.y * fit * 0.5f)}, fitting, text, color);
    };
    centered(32.0f * u, 32.0f, "Nothonics Sandbox", kBright);
    centered(62.0f * u, 14.0f, String::format("%u demos and games", m_cards.size()).view(), kMuted);

    list.pushClip(m_view);
    const f32 shift = m_view.min.y - m_scroll;
    for (const Heading& heading : m_headings) list.text(heading.at + Vec2{0, shift}, textStyle(ui, 14.0f * u), heading.text, kAccent);
    for (u32 i = 0; i < m_cards.size(); ++i) {
        const Rect card = cardRect(i);
        if (!card.overlaps(m_view)) continue;
        const bool chosen = i == m_selected;
        list.box(card, {.fill = chosen ? kChosen : kCard, .border = chosen ? kAccent : kCardEdge, .borderWidth = max(chosen ? 2.0f * u : u, 1.0f), .radius = 7.0f * u});
        const Vec2 at = card.min + Vec2{kPadding * u, 9.0f * u};
        list.text(at, textStyle(ui, kNameSize * u), demos()[i].name, chosen ? kAccent : kBright);
        ui::TextLayout text;
        text.build(textStyle(ui, kTextSize * u), demos()[i].description, card.width() - 2.0f * kPadding * u);
        list.text({at.x, card.min.y + kTextTop * u}, text, chosen ? kBright : kMuted);
    }
    list.popClip();
    if (scrolls()) {
        const Color line = kCardEdge;
        if (m_scroll > 0.5f) list.fill({{0, m_view.min.y - 1.0f}, {extent.x, m_view.min.y}}, line);
        if (m_scroll < m_content - m_view.height() - 0.5f) list.fill({{0, m_view.max.y}, {extent.x, m_view.max.y + 1.0f}}, line);
        const Rect bar = scrollBar();
        list.fill({{bar.min.x, m_view.min.y}, {bar.max.x, m_view.max.y}}, kCard, 4.0f * u);
        list.fill(bar, m_dragsBar ? kAccent : Color::hex(0x59627E), 4.0f * u);
    }
    const f32 low = extent.y - kFooter * 0.5f * u;
    if (!m_typed.empty() && m_typedAge < kTypingPause) centered(low, 15.0f, String::format("Find: %s", m_typed.cStr()).view(), kAccent);
    else centered(low, 14.0f, "Arrow keys or mouse: choose     Enter or click: start     Type a name: find     Esc: quit", kMuted);
}

} // namespace sandbox
