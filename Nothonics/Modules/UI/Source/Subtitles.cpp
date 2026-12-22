#include <Nothonics/UI/Subtitles.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::ui {

f32 Subtitles::readingTime(StringView text) {
    u32 characters = 0;
    for (usize i = 0; i < text.size(); ++i) characters += (static_cast<u8>(text[i]) & 0xC0) != 0x80;
    return clamp(1.0f + static_cast<f32>(characters) / 15.0f, 1.5f, 10.0f);
}

void Subtitles::add(Entry&& entry) {
    if (entry.left <= 0.0f) entry.left = readingTime(entry.text.view());
    m_entries.push(move(entry));
    while (m_entries.size() > max(maxEntries, 1u)) m_entries.removeAt(0);
}

void Subtitles::show(StringView speaker, StringView text, f32 seconds, u64 source) {
    if (!enabled || text.empty()) return;
    add(Entry{String(speaker), String(text), seconds, 0.0f, false, source});
}

void Subtitles::caption(StringView text, f32 seconds, f32 side, u64 source) {
    if (!captions || text.empty()) return;
    add(Entry{String(), String(text), seconds, side, true, source});
}

void Subtitles::clear(u64 source) {
    for (u32 i = m_entries.size(); i-- > 0;) {
        if (m_entries[i].source == source) m_entries.removeAt(i);
    }
}

void Subtitles::setSpeakerColor(StringView speaker, Color color) {
    for (Speaker& s : m_colors) {
        if (s.name.view() != speaker) continue;
        s.color = color;
        return;
    }
    m_colors.push(Speaker{String(speaker), color});
}

void Subtitles::update(f32 deltaSeconds) {
    for (u32 i = m_entries.size(); i-- > 0;) {
        m_entries[i].left -= deltaSeconds;
        if (m_entries[i].left <= 0.0f) m_entries.removeAt(i);
    }
}

String Subtitles::textOf(const Entry& entry) const {
    String text;
    if (entry.sound) {
        text.append(entry.side < -0.3f ? "[< " : "[");
        text.append(entry.text.view());
        text.append(entry.side > 0.3f ? " >]" : "]");
        return text;
    }
    if (speakers && !entry.speaker.empty()) {
        text.append(entry.speaker.view());
        text.append(": ");
    }
    text.append(entry.text.view());
    return text;
}

void Subtitles::draw(DrawList& list, const FontFamily& family, const Rect& screen, f32 scale) const {
    if (m_entries.empty() || screen.empty()) return;
    // As large as it looks on a screen with 1080 lines, but not smaller than the user's scale asks for
    const f32 pixels = max(size * max(screen.height() / 1080.0f, scale), 8.0f);
    const TextStyle style{&family, pixels};
    const Vec2 padding{pixels * 0.45f, pixels * 0.2f};
    f32 y = screen.max.y - screen.height() * bottom;
    for (u32 i = m_entries.size(); i-- > 0;) {
        const Entry& entry = m_entries[i];
        TextLayout layout;
        layout.build(style, textOf(entry).view(), max(screen.width() * clamp(width, 0.1f, 1.0f) - padding.x * 2.0f, pixels), TextAlign::Center);
        // Centered text has the width it may have; the box fits the lines.
        f32 left = 3.4e38f, right = -3.4e38f;
        for (const TextLayout::Line& line : layout.lines()) {
            left = min(left, line.x);
            right = max(right, line.x + line.width);
        }
        const f32 height = layout.size().y;
        y -= height + padding.y * 2.0f;
        const Vec2 at{floor(screen.center().x - (left + right) * 0.5f), floor(y + padding.y)};
        Color color;
        if (entry.sound) color = Color::hex(0xD5D9E3);
        for (const Speaker& s : m_colors) {
            if (!entry.sound && s.name.view() == entry.speaker.view()) color = s.color;
        }
        const f32 dark = clamp(background, 0.0f, 1.0f);
        if (dark > 0.0f) {
            list.fill({{at.x + left - padding.x, y}, {at.x + right + padding.x, y + height + padding.y * 2.0f}}, Color::hex(0x000000, static_cast<u8>(dark * 255.0f + 0.5f)), pixels * 0.2f);
        }
        if (dark < 0.5f) {
            const f32 edge = max(floor(pixels / 14.0f + 0.5f), 1.0f);
            for (i32 dy = -1; dy <= 1; ++dy) {
                for (i32 dx = -1; dx <= 1; ++dx) {
                    if (dx || dy) list.text(at + Vec2{static_cast<f32>(dx), static_cast<f32>(dy)} * edge, layout, Color::hex(0x000000));
                }
            }
        }
        list.text(at, layout, color);
        y -= pixels * 0.2f;
        if (y < screen.min.y) break;
    }
}

} // namespace nt::ui
