#include <Nothonics/Editor/Timeline.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using ui::Color;
using ui::Rect;

void Timeline::show(f32 duration) {
    m_from = 0.0f;
    m_across = max(duration, 0.1f) * 1.08f;
}

f32 Timeline::snapped(ui::Context& ui, f32 at) const {
    if (snap <= 0.0f || (ui.modifiers() & platform::kModifierAlt)) return at;
    return floor(at / snap + 0.5f) * snap;
}

TimelineAction Timeline::draw(ui::Context& ui, StringView id, Span<const TimelineRow> rows, f32 duration) {
    TimelineAction action;
    const ui::Style& style = ui.style();
    ui::DrawList& list = ui.windowList();
    const f32 unit = ui.scale(), rulerHeight = 22.0f * unit, rowHeight = 22.0f * unit, reach = 6.0f * unit;
    const Rect all = ui.allocate({0.0f, max(ui.remainingHeight(), rulerHeight + rowHeight * 2.0f)});
    const ui::Response response = ui.interact(id, all);
    m_rowHeight = rowHeight;
    const f32 left = min(names * unit, all.width() * 0.4f);
    const Rect ruler{{all.min.x + left, all.min.y}, {all.max.x, all.min.y + rulerHeight}};
    m_area = {{all.min.x + left, ruler.max.y}, all.max};
    const Vec2 mouse = ui.mouse();
    m_across = max(m_across, 0.05f);
    m_scale = max(m_area.width(), 1.0f) / m_across;
    const auto timeAt = [&](f32 x) { return m_from + (x - m_area.min.x) / m_scale; };

    // What is seen
    const f32 total = static_cast<f32>(rows.size()) * rowHeight, most = max(total - m_area.height(), 0.0f);
    if (response.hovered) {
        if (const f32 wheel = ui.wheel(); wheel != 0.0f) {
            if (most > 0.0f && !(ui.modifiers() & platform::kModifierControl)) {
                m_scroll -= wheel * rowHeight * 2.0f;
            } else {
                const f32 at = timeAt(mouse.x);
                m_across = clamp(m_across * pow(0.85f, wheel), 0.05f, 36000.0f);
                m_from = at - (mouse.x - m_area.min.x) / max(m_area.width(), 1.0f) * m_across;
            }
        }
    }
    const bool pans = ui.mouseDown(platform::MouseButton::Middle) && (m_pans || response.hovered);
    if (pans && m_pans) m_from -= (mouse.x - m_mouse.x) / m_scale, m_scroll -= mouse.y - m_mouse.y;
    m_pans = pans;
    m_mouse = mouse;
    m_from = max(m_from, -m_across * 0.05f);
    m_scroll = clamp(m_scroll, 0.0f, most);
    m_scale = max(m_area.width(), 1.0f) / m_across;

    list.pushClip(all);
    list.fill(all, style.field, style.radius);
    list.fill(ruler, style.item);
    const ui::TextStyle small{ui.fontFamily(), style.fontSize * 0.85f};

    // The ruler: steps of 1, 2 or 5, wide enough for the numbers
    f32 step = 0.001f;
    for (u32 i = 0; step * m_scale < 64.0f * unit && i < 40; ++i) step *= i % 3 == 1 ? 2.5f : 2.0f;
    for (i64 i = static_cast<i64>(floor(max(m_from, 0.0f) / step)); static_cast<f32>(i) * step < m_from + m_across; ++i) {
        const f32 x = pixelOf(static_cast<f32>(i) * step);
        if (x < m_area.min.x - 60.0f * unit) continue;
        list.line({x, ruler.max.y - 6.0f * unit}, {x, all.max.y}, Color::hex(0x8A93A8, 40));
        list.text({x + 3.0f * unit, ruler.min.y + 3.0f * unit}, small, String::format("%.4g", static_cast<f64>(static_cast<f32>(i) * step)), style.textDim);
    }

    // The rows
    list.pushClip({{all.min.x, m_area.min.y}, all.max});
    u32 hotRow = kNone, hotItem = kNone;
    Hold hotPart = Hold::Nothing;
    f32 nearest = reach;
    for (u32 r = 0; r < rows.size(); ++r) {
        const f32 top = m_area.min.y - m_scroll + static_cast<f32>(r) * rowHeight;
        const Rect line{{all.min.x, top}, {all.max.x, top + rowHeight}};
        if (!line.overlaps(all)) continue;
        if (rows[r].title) list.fill(line, style.title);
        else if (r == row) list.fill(line, style.selection.faded(0.4f));
        const bool over = response.hovered && line.contains(mouse) && m_area.contains(mouse);
        if (over) hotRow = r;
        for (u32 i = 0; over && i < rows[r].items.size(); ++i) {
            const TimelineItem& it = rows[r].items[i];
            const f32 a = pixelOf(it.start), b = pixelOf(it.start + it.length);
            if (it.length <= 0.0f) {
                if (abs(mouse.x - a) < nearest) nearest = abs(mouse.x - a), hotItem = i, hotPart = Hold::Item;
            } else if (mouse.x >= a - reach * 0.5f && mouse.x <= b + reach * 0.5f && nearest >= reach) {
                hotItem = i;
                hotPart = !it.stretches || it.fixed ? Hold::Item : mouse.x > b - reach && b - a > reach * 3.0f ? Hold::End : mouse.x < a + reach && b - a > reach * 3.0f ? Hold::Start : Hold::Item;
            }
        }
        list.line({all.min.x, line.max.y}, {all.max.x, line.max.y}, Color::hex(0x8A93A8, 30));
    }
    list.pushClip(m_area);
    if (const f32 end = pixelOf(duration); end < all.max.x) list.fill({{max(end, m_area.min.x), m_area.min.y}, all.max}, Color::hex(0x000000, 90));
    for (u32 r = 0; r < rows.size(); ++r) {
        const f32 top = m_area.min.y - m_scroll + static_cast<f32>(r) * rowHeight, middle = top + rowHeight * 0.5f;
        if (top > all.max.y || top + rowHeight < m_area.min.y) continue;
        for (u32 i = 0; i < rows[r].items.size(); ++i) {
            const TimelineItem& it = rows[r].items[i];
            const f32 a = pixelOf(it.start), b = pixelOf(it.start + it.length);
            if (b < m_area.min.x - 20.0f * unit || a > all.max.x + 20.0f * unit) continue;
            const bool chosen = r == row && i == item, hot = r == hotRow && i == hotItem;
            const Color edge = chosen ? Color::hex(0xFFFFFF) : hot ? Color::hex(0xFFFFFF, 160) : Color::hex(0x000000, 120);
            if (it.length > 0.0f) {
                const Rect bar{{a, top + 3.0f * unit}, {max(b, a + 2.0f * unit), top + rowHeight - 3.0f * unit}};
                list.box(bar, {.fill = it.color.faded(rows[r].dim ? 0.35f : 0.75f), .border = edge, .borderWidth = (chosen ? 2.0f : 1.0f) * unit, .radius = 3.0f * unit});
                if (it.fadeIn > 0.0f) list.line({bar.min.x, bar.max.y}, {min(pixelOf(it.start + it.fadeIn), bar.max.x), bar.min.y}, Color::hex(0xFFFFFF, 130), unit);
                if (it.fadeOut > 0.0f) list.line({max(pixelOf(it.start + it.length - it.fadeOut), bar.min.x), bar.min.y}, {bar.max.x, bar.max.y}, Color::hex(0xFFFFFF, 130), unit);
                list.pushClip(bar.intersected(m_area));
                list.text({max(bar.min.x, m_area.min.x) + 5.0f * unit, top + 4.0f * unit}, small, it.label, Color::hex(0xFFFFFF));
                list.popClip();
            } else {
                const f32 size = (chosen || hot ? 6.0f : 5.0f) * unit;
                list.circle({a, middle}, size + (chosen ? 2.0f : 1.0f) * unit, edge);
                list.circle({a, middle}, size, it.color);
                if (!it.label.empty()) list.text({a + size + 3.0f * unit, top + 4.0f * unit}, small, it.label, style.textDim);
            }
        }
    }
    list.popClip();
    for (u32 r = 0; r < rows.size(); ++r) {
        const f32 top = m_area.min.y - m_scroll + static_cast<f32>(r) * rowHeight;
        const Rect name{{all.min.x, top}, {all.min.x + left - 4.0f * unit, top + rowHeight}};
        if (!name.overlaps(all)) continue;
        list.pushClip(name.intersected({{all.min.x, m_area.min.y}, all.max}));
        list.text({name.min.x + (rows[r].title ? 6.0f : 14.0f) * unit, top + 3.0f * unit}, {ui.fontFamily(), style.fontSize * 0.9f}, rows[r].label, rows[r].dim ? style.textDim : style.text);
        list.popClip();
    }
    list.popClip();
    list.line({m_area.min.x, all.min.y}, {m_area.min.x, all.max.y}, style.border, unit);

    // The mouse
    if (response.hovered && (hotPart == Hold::Start || hotPart == Hold::End)) ui.setCursor(platform::CursorShape::ResizeHorizontal);
    if (response.pressed) {
        ++m_drags;
        m_moved = false;
        m_pressed = mouse;
        m_grabbed = timeAt(mouse.x);
        m_hold = Hold::Nothing;
        if (ruler.contains(mouse) || (m_area.contains(mouse) && hotItem == kNone && hotRow == kNone)) {
            m_hold = Hold::Time;
        } else {
            for (u32 r = 0; r < rows.size() && mouse.y > m_area.min.y; ++r) {
                const f32 top = m_area.min.y - m_scroll + static_cast<f32>(r) * rowHeight;
                if (mouse.y < top || mouse.y >= top + rowHeight) continue;
                row = r;
                item = hotItem;
                action.kind = TimelineAction::Kind::Select;
            }
            if (item != kNone && hotItem != kNone) {
                const TimelineItem& it = rows[row].items[item];
                m_hold = it.fixed ? Hold::Nothing : hotPart;
                m_start = it.start;
                m_length = it.length;
            }
        }
    }
    if (response.doubleClicked && hotRow != kNone && hotItem == kNone && !rows[hotRow].title) {
        action.kind = TimelineAction::Kind::Add;
        action.start = max(snapped(ui, timeAt(mouse.x)), 0.0f);
        row = hotRow;
        m_hold = Hold::Nothing;
    }
    if (!response.held) m_hold = Hold::Nothing;
    if (m_hold == Hold::Time) {
        const f32 now = max(snapped(ui, timeAt(mouse.x)), 0.0f);
        action.scrubbed = now != time || response.pressed;
        time = now;
    } else if (m_hold != Hold::Nothing) {
        if (length(mouse - m_pressed) > 3.0f * unit) m_moved = true; // not a mere click
        const f32 by = timeAt(mouse.x) - m_grabbed;
        if (m_moved) {
            action.kind = TimelineAction::Kind::Move;
            action.start = m_start;
            action.length = m_length;
            if (m_hold == Hold::Item) {
                action.start = max(snapped(ui, m_start + by), 0.0f);
            } else if (m_hold == Hold::End) {
                action.length = max(snapped(ui, m_start + m_length + by) - m_start, 0.02f);
            } else {
                action.start = clamp(snapped(ui, m_start + by), 0.0f, m_start + m_length - 0.02f);
                action.length = m_start + m_length - action.start;
            }
        }
    }
    action.row = row;
    action.item = item;
    action.drag = m_drags;

    if (const f32 x = pixelOf(time); x >= m_area.min.x - unit && x <= all.max.x) {
        list.line({x, all.min.y}, {x, all.max.y}, style.accentHot, 1.5f * unit);
        list.fill({{x - 5.0f * unit, ruler.min.y + 2.0f * unit}, {x + 5.0f * unit, ruler.min.y + 9.0f * unit}}, style.accentHot, 2.0f * unit);
    }
    list.popClip();
    return action;
}

} // namespace nt::editor
