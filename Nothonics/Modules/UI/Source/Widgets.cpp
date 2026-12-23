#include <Nothonics/Core/Format.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Context.h>

namespace nt::ui {

// --- Text --------------------------------------------------------------------------------------------------------

void Context::label(StringView text) { label(text, m_style.text); }

void Context::label(StringView text, Color color) {
    // Beside other widgets their text is on one line
    const bool tall = m_region.sameLine || m_region.cells > 0 || (!m_tables.empty() && m_tables.back().inCell);
    m_layout.build(textStyle(), text);
    const Vec2 size = m_layout.size();
    const bool oneLine = m_layout.lines().size() == 1;
    const Rect rect = place({ceil(size.x), tall && oneLine ? itemHeight() : size.y}, false);
    m_lastRect = rect;
    if (oneLine) {
        drawText({rect.min, {max(rect.max.x, rect.min.x + min(size.x, m_region.right - rect.min.x)), rect.max.y}}, text, color);
    } else {
        m_window->list.text(rect.min, m_layout, dimmed(color));
    }
    m_lastItem = interactId(makeId(text), rect, false);
}

void Context::labelFormat(const char* format, ...) {
    char buffer[1024];
    VaList arguments;
    NT_VA_START(arguments, format);
    formatStringV(buffer, sizeof(buffer), format, arguments);
    NT_VA_END(arguments);
    label(buffer);
}

void Context::paragraph(StringView text) {
    const f32 width = max(availableWidth(), 60.0f * m_scale);
    m_layout.build(textStyle(), text, width);
    const Rect rect = place({0.0f, m_layout.size().y}, true, min(measureText(textStyle(), text).x, 260.0f * m_scale));
    m_lastRect = rect;
    m_window->list.text(rect.min, m_layout, dimmed(m_style.text));
}

void Context::heading(StringView text) {
    m_layout.build(headingStyle(m_style.headingSize), text);
    const Rect rect = place(m_layout.size(), false);
    m_lastRect = rect;
    m_window->list.text(rect.min, m_layout, dimmed(m_style.text));
}

StringView Context::richText(StringView text) {
    // Words with a style each, set one after the other
    const f32 width = max(availableWidth(), 60.0f * m_scale), line = textHeight();
    const f32 space = m_family.fonts[0]->advance(m_family.fonts[0]->glyph(U' ')) * m_style.fontSize;
    const Rect start = place({0.0f, line}, true, 200.0f * m_scale);
    StringView clicked, link;
    Color color = m_style.text;
    bool bold = false;
    f32 x = 0.0f, y = 0.0f;
    u32 word = 0;
    bool gap = false; // a space before the next word
    for (usize i = 0; i < text.size();) {
        const char c = text[i];
        if (c == '\n') {
            x = 0.0f;
            y += line;
            gap = false;
            ++i;
            continue;
        }
        if (c == ' ') {
            gap = x > 0.0f;
            ++i;
            continue;
        }
        if (c == '[' && !text.substr(i).startsWith("[[")) {
            const usize end = text.find(']', i);
            if (end != StringView::kNotFound) {
                const StringView tag = text.substr(i + 1, end - i - 1);
                bool known = true;
                if (tag == "b") bold = true;
                else if (tag == "/b") bold = false;
                else if (tag == "/color") color = m_style.text;
                else if (tag == "/link") link = {};
                else if (tag.startsWith("link=")) link = tag.substr(5);
                else if (tag.startsWith("color=#") && tag.size() == 13) {
                    u32 rgb = 0;
                    for (usize k = 7; k < 13; ++k) {
                        const char h = tag[k];
                        rgb = rgb << 4 | static_cast<u32>(h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0);
                    }
                    color = Color::hex(rgb);
                } else {
                    known = false;
                }
                if (known) {
                    i = end + 1;
                    continue;
                }
            }
        }
        usize end = i + 1;
        const bool bracket = text.substr(i).startsWith("[[");
        if (bracket) ++i, end = i + 1;
        while (end < text.size() && text[end] != ' ' && text[end] != '\n' && text[end] != '[') ++end;
        const StringView piece = text.substr(i, end - i);
        i = end;
        const TextStyle style = bold ? headingStyle(m_style.fontSize) : textStyle();
        m_layout.build(style, piece);
        const f32 wide = m_layout.size().x;
        if (gap) x += space;
        if (x > 0.0f && x + wide > width) {
            x = 0.0f;
            y += line;
        }
        gap = false;
        const Rect rect = Rect::at(start.min + Vec2{x, y}, {wide, line});
        Color shown = link.empty() ? color : m_style.accentHot;
        if (!link.empty()) {
            const Response r = interactId(combine(makeId(link), word), rect, false);
            if (r.clicked) clicked = link;
            if (r.hovered) m_nextCursor = platform::CursorShape::Hand;
            m_window->list.line({rect.min.x, rect.max.y - 2.0f * m_scale}, {rect.max.x, rect.max.y - 2.0f * m_scale}, dimmed(shown.faded(r.hovered ? 1.0f : 0.5f)), m_style.borderWidth);
            m_layout.build(style, piece);
        }
        m_window->list.text(rect.min, m_layout, dimmed(shown));
        x += wide;
        ++word;
    }
    m_region.lineBottom = max(m_region.lineBottom, start.min.y + y + line);
    m_lastRect = {start.min, {start.max.x, start.min.y + y + line}};
    return clicked;
}

Rect Context::placeField(StringView shown, f32 height) {
    const Rect rect = place({0.0f, height > 0.0f ? height : itemHeight()}, true, (shown.empty() ? 110.0f : 240.0f) * m_scale);
    if (shown.empty()) return rect;
    const f32 part = floor(rect.width() * m_style.labelPart);
    m_fieldLeft = rect.min.x;
    drawText(Rect::at(rect.min, {part - m_style.spacing, itemHeight()}), shown, m_style.text);
    return {{rect.min.x + part, rect.min.y}, rect.max};
}

void Context::value(StringView label, StringView text) {
    StringView shown;
    visibleId(label, shown);
    m_lastRect = placeField(shown);
    drawText(m_lastRect, text, m_style.textDim);
}

// --- Buttons -----------------------------------------------------------------------------------------------------

bool Context::buttonLike(StringView label, bool primary) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const f32 wide = measureText(textStyle(), shown).x + 2.0f * m_style.itemPadding.x;
    const Rect rect = place({ceil(wide), itemHeight()}, m_region.cells > 0, wide);
    const Response r = interactId(id, rect, true);
    const Color fill = primary ? (r.held ? m_style.accent.faded(0.8f) : r.hovered ? m_style.accentHot : m_style.accent)
                               : (r.held ? m_style.itemDown : r.hovered ? m_style.itemHot : m_style.item);
    m_window->list.box(rect, {.fill = dimmed(fill), .border = dimmed(m_style.border), .borderWidth = primary ? 0.0f : m_style.borderWidth, .radius = m_style.radius});
    drawFocus(id, rect);
    drawText({{rect.min.x + min(m_style.itemPadding.x, rect.width() * 0.1f), rect.min.y}, {rect.max.x - min(m_style.itemPadding.x, rect.width() * 0.1f), rect.max.y}}, shown,
             primary ? m_style.accentText : m_style.text, TextAlign::Center);
    return r.clicked;
}

bool Context::button(StringView label) { return buttonLike(label, false); }
bool Context::primaryButton(StringView label) { return buttonLike(label, true); }

void Context::image(ImageId image, Vec2 size, Color tint) {
    const Rect rect = place(size * m_scale, false);
    m_window->list.image(image, rect, {{0, 0}, {1, 1}}, dimmed(tint));
    interactId(hashCombine(m_ids.back(), image), rect, false);
}

bool Context::imageButton(StringView id, ImageId image, Vec2 size) {
    const f32 pad = floor(3.0f * m_scale);
    const Rect rect = place(size * m_scale + Vec2{2.0f * pad}, false);
    const Id item = makeId(id);
    const Response r = interactId(item, rect, true);
    m_window->list.box(rect, {.fill = dimmed(r.held ? m_style.itemDown : r.hovered ? m_style.itemHot : m_style.item), .border = dimmed(m_style.border),
                              .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    m_window->list.image(image, rect.grown(-pad), {{0, 0}, {1, 1}}, dimmed({}));
    drawFocus(item, rect);
    return r.clicked;
}

bool Context::checkbox(StringView label, bool& value) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const f32 side = floor(textHeight() * 0.92f), wide = shown.empty() ? 0.0f : measureText(textStyle(), shown).x + m_style.spacing;
    const Rect rect = place({ceil(side + wide), itemHeight()}, false);
    const Response r = interactId(id, rect, true);
    if (r.clicked) value = !value;
    const Rect box = Rect::at({rect.min.x, floor(rect.center().y - side * 0.5f)}, {side, side});
    m_window->list.box(box, {.fill = dimmed(value ? (r.hovered ? m_style.accentHot : m_style.accent) : r.hovered ? m_style.itemHot : m_style.field),
                             .border = dimmed(m_style.border), .borderWidth = value ? 0.0f : m_style.borderWidth, .radius = m_style.radius * 0.8f});
    if (value) drawCheck(box, m_style.accentText);
    drawFocus(id, box);
    drawText({{box.max.x + m_style.spacing, rect.min.y}, rect.max}, shown, m_style.text);
    return r.clicked;
}

bool Context::toggle(StringView label, bool& value) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = placeField(shown);
    const f32 high = floor(textHeight() * 0.95f), wide = floor(high * 1.85f);
    const Rect track = Rect::at({rect.min.x, floor(rect.center().y - high * 0.5f)}, {wide, high});
    const Response r = interactId(id, track, true);
    if (r.clicked) value = !value;
    m_window->list.box(track, {.fill = dimmed(value ? (r.hovered ? m_style.accentHot : m_style.accent) : r.hovered ? m_style.itemHot : m_style.field),
                               .border = dimmed(m_style.border), .borderWidth = value ? 0.0f : m_style.borderWidth, .radius = high * 0.5f});
    const f32 radius = high * 0.5f - 3.0f * m_scale;
    m_window->list.circle({value ? track.max.x - high * 0.5f : track.min.x + high * 0.5f, track.center().y}, radius, dimmed(value ? m_style.accentText : m_style.textDim));
    drawFocus(id, track);
    return r.clicked;
}

bool Context::radio(StringView label, bool selected) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const f32 side = floor(textHeight() * 0.92f);
    const Rect rect = place({ceil(side + measureText(textStyle(), shown).x + m_style.spacing), itemHeight()}, false);
    const Response r = interactId(id, rect, true);
    const Rect box = Rect::at({rect.min.x, floor(rect.center().y - side * 0.5f)}, {side, side});
    m_window->list.box(box, {.fill = dimmed(selected ? m_style.accent : r.hovered ? m_style.itemHot : m_style.field), .border = dimmed(m_style.border),
                             .borderWidth = selected ? 0.0f : m_style.borderWidth, .radius = side * 0.5f});
    if (selected) m_window->list.circle(box.center(), side * 0.2f, dimmed(m_style.accentText));
    drawFocus(id, box);
    drawText({{box.max.x + m_style.spacing, rect.min.y}, rect.max}, shown, m_style.text);
    return r.clicked;
}

bool Context::selectable(StringView label, bool selected) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const f32 pad = floor(m_style.itemPadding.x * 0.7f);
    const Rect rect = place({0.0f, itemHeight()}, true, measureText(textStyle(), shown).x + 2.0f * pad);
    const Response r = interactId(id, rect, true);
    if (selected) m_window->list.fill(rect, dimmed(m_style.accent.faded(r.hovered ? 0.75f : 0.6f)), m_style.radius);
    else if (r.hovered) m_window->list.fill(rect, dimmed(r.held ? m_style.itemDown : m_style.itemHot), m_style.radius);
    drawFocus(id, rect.grown(-2.0f * m_scale));
    drawText({{rect.min.x + pad, rect.min.y}, {rect.max.x - pad, rect.max.y}}, shown, selected ? m_style.accentText : m_style.text);
    if (r.clicked) closeMenus();
    return r.clicked;
}

void Context::progress(f32 part, StringView text) {
    const Rect rect = place({0.0f, floor(itemHeight() * 0.8f)}, true, 120.0f * m_scale);
    m_lastRect = rect;
    m_window->list.box(rect, {.fill = dimmed(m_style.field), .border = dimmed(m_style.border), .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    Rect filled = rect.grown(-m_style.borderWidth);
    filled.max.x = filled.min.x + filled.width() * clamp(part, 0.0f, 1.0f);
    m_window->list.fill(filled, dimmed(m_style.accent), m_style.radius);
    drawText(rect, text, m_style.text, TextAlign::Center);
}

// --- Numbers -----------------------------------------------------------------------------------------------------

void Context::drawField(const Rect& rect, const Response& response, bool editing) {
    m_window->list.box(rect, {.fill = dimmed(m_style.field), .border = dimmed(editing ? m_style.accent : response.hovered ? m_style.textDim : m_style.border),
                              .borderWidth = m_style.borderWidth, .radius = m_style.radius});
}

namespace {

StringView formatNumber(char (&buffer)[64], const char* format, bool integer, f64 value) {
    if (integer) formatString(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
    else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
        formatString(buffer, sizeof(buffer), format, value);
#pragma clang diagnostic pop
    }
    return StringView(buffer);
}

f64 roundedTo(f64 value, bool integer) { return integer ? __builtin_floor(value + 0.5) : value; }

} // namespace

bool Context::sliderField(StringView label, f64& value, f64 low, f64 high, const char* format, bool integer) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = placeField(shown);
    const Response r = interactId(id, rect, true, true);
    const f64 before = value;
    if (numberEntry(id, rect, r, value, format, integer)) {
        value = clamp(value, low, high);
        return value != before;
    }
    if (m_edit.id == id) return false;
    const f64 range = high - low;
    const f32 knob = floor(8.0f * m_scale), room = max(rect.width() - knob, 1.0f);
    if (r.held && m_mouse.x != (r.pressed ? kMaxF32 : m_mouseBefore.x)) {
        value = clamp(roundedTo(low + clamp(static_cast<f64>((m_mouse.x - rect.min.x - knob * 0.5f) / room), 0.0, 1.0) * range, integer), low, high);
    }
    if (const f32 step = takeStep(id); step != 0.0f) {
        const f64 size = integer ? max(__builtin_floor(range / 50.0), 1.0) : range / 50.0;
        value = clamp(value + static_cast<f64>(step) * size, low, high);
    }
    drawField(rect, r, false);
    const f32 part = range > 0.0 ? static_cast<f32>(clamp((value - low) / range, 0.0, 1.0)) : 0.0f;
    const Rect inner = rect.grown(-m_style.borderWidth);
    const f32 at = floor(rect.min.x + part * room);
    m_window->list.fill({inner.min, {at + knob * 0.5f, inner.max.y}}, dimmed(m_style.accent.faded(0.45f)), m_style.radius);
    m_window->list.fill({{max(at, inner.min.x), inner.min.y}, {min(at + knob, inner.max.x), inner.max.y}}, dimmed(r.hovered || r.held ? m_style.accentHot : m_style.accent), m_style.radius * 0.8f);
    drawFocus(id, rect);
    char buffer[64];
    drawText(rect, formatNumber(buffer, format, integer, value), m_style.text, TextAlign::Center);
    return value != before;
}

bool Context::slider(StringView label, f32& value, f32 low, f32 high, const char* format) {
    f64 wide = static_cast<f64>(value);
    const bool changed = sliderField(label, wide, static_cast<f64>(low), static_cast<f64>(high), format, false);
    if (changed) value = static_cast<f32>(wide);
    return changed;
}

bool Context::slider(StringView label, i32& value, i32 low, i32 high) {
    f64 wide = value;
    const bool changed = sliderField(label, wide, low, high, "", true);
    if (changed) value = static_cast<i32>(wide);
    return changed;
}

bool Context::dragField(Id id, const Rect& rect, f64& value, f64 speed, f64 low, f64 high, const char* format, bool integer, StringView prefix, Color prefixColor) {
    const Response r = interactId(id, rect, true, true);
    const f64 before = value;
    if (numberEntry(id, rect, r, value, format, integer)) {
        value = clamp(value, low, high);
        return value != before;
    }
    if (m_edit.id == id) return false;
    if (r.hovered || r.held) m_nextCursor = platform::CursorShape::ResizeHorizontal;
    if (r.pressed) {
        m_dragStart = value;
        m_dragSum = 0.0;
    }
    if (r.held && m_mouse.x != m_mouseBefore.x && !r.pressed) {
        // Shift for precision, Control for speed
        const f64 factor = m_modifiers & platform::kModifierShift ? 0.1 : m_modifiers & platform::kModifierControl ? 10.0 : 1.0;
        m_dragSum += static_cast<f64>((m_mouse.x - m_mouseBefore.x) / m_scale) * speed * factor;
        value = clamp(roundedTo(m_dragStart + m_dragSum, integer), low, high);
    }
    if (const f32 step = takeStep(id); step != 0.0f) value = clamp(value + static_cast<f64>(step) * (integer ? max(__builtin_floor(speed * 5.0), 1.0) : speed * 10.0), low, high);
    drawField(rect, r, false);
    Rect inner = rect;
    if (!prefix.empty()) {
        const f32 mark = floor(4.0f * m_scale);
        m_window->list.fill(Rect::at(rect.min, {mark, rect.height()}), dimmed(prefixColor), m_style.radius * 0.5f);
        inner.min.x += mark;
    }
    drawFocus(id, rect);
    char buffer[64];
    drawText(inner, formatNumber(buffer, format, integer, value), m_style.text, TextAlign::Center);
    return value != before;
}

bool Context::drag(StringView label, f32& value, f32 speed, f32 low, f32 high, const char* format) {
    StringView shown;
    const Id id = visibleId(label, shown);
    f64 wide = static_cast<f64>(value);
    const bool changed = dragField(id, placeField(shown), wide, static_cast<f64>(speed), static_cast<f64>(low), static_cast<f64>(high), format, false);
    if (changed) value = static_cast<f32>(wide);
    return changed;
}

bool Context::drag(StringView label, i32& value, f32 speed, i32 low, i32 high) {
    StringView shown;
    const Id id = visibleId(label, shown);
    f64 wide = value;
    const bool changed = dragField(id, placeField(shown), wide, static_cast<f64>(speed), low, high, "", true);
    if (changed) value = static_cast<i32>(wide);
    return changed;
}

bool Context::dragVector(StringView label, Span<f32> values, f32 speed) {
    constexpr Color kAxes[] = {Color::hex(0xE05252), Color::hex(0x5FB84C), Color::hex(0x4A86E8), Color::hex(0xB0B4C0)};
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = placeField(shown);
    const f32 gap = floor(m_style.spacing * 0.5f), count = static_cast<f32>(values.size()), wide = (rect.width() - gap * (count - 1.0f)) / count;
    bool changed = false;
    for (u32 i = 0; i < values.size(); ++i) {
        const f32 left = floor(rect.min.x + static_cast<f32>(i) * (wide + gap));
        f64 value = static_cast<f64>(values[i]);
        if (dragField(hashCombine(id, i), Rect::at({left, rect.min.y}, {floor(wide), rect.height()}), value, static_cast<f64>(speed), -3.4e38, 3.4e38, "%.2f", false, "x", kAxes[min(i, 3u)])) {
            values[i] = static_cast<f32>(value);
            changed = true;
        }
    }
    return changed;
}

bool Context::drag(StringView label, Vec2& value, f32 speed) {
    f32 values[] = {value.x, value.y};
    const bool changed = dragVector(label, values, speed);
    value = {values[0], values[1]};
    return changed;
}

bool Context::drag(StringView label, Vec3& value, f32 speed) {
    f32 values[] = {value.x, value.y, value.z};
    const bool changed = dragVector(label, values, speed);
    value = {values[0], values[1], values[2]};
    return changed;
}

bool Context::drag(StringView label, Vec4& value, f32 speed) {
    f32 values[] = {value.x, value.y, value.z, value.w};
    const bool changed = dragVector(label, values, speed);
    value = {values[0], values[1], values[2], values[3]};
    return changed;
}

// --- Colors ------------------------------------------------------------------------------------------------------

bool Context::colorEdit(StringView label, LinearColor& color, bool alpha) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = placeField(shown);
    const Response r = interactId(id, rect, true);
    const Color now = Color::fromLinear(color);
    m_window->list.box(rect, {.fill = dimmed({now.r, now.g, now.b, 255}), .border = dimmed(r.hovered ? m_style.text : m_style.border), .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    drawFocus(id, rect);
    char text[16];
    formatString(text, sizeof(text), "#%02X%02X%02X", static_cast<u32>(now.r), static_cast<u32>(now.g), static_cast<u32>(now.b));
    const bool bright = luminance(color) > 0.3f;
    drawText(rect, text, bright ? Color::hex(0x101010) : Color::hex(0xF4F4F4), TextAlign::Center);
    const Id popup = combine(id, "#picker");
    if (r.clicked) openPopupAt(popup, {rect.min.x, rect.max.y}, true, 0.0f);
    const Response own = m_lastItem;
    bool changed = false;
    const i32 index = popupIndex(popup);
    if (index >= 0 && beginFloating(m_popups[static_cast<u32>(index)], false, {}, 0.0f)) {
        changed = colorPicker("##picker", color, alpha);
        endPopup();
    }
    m_lastItem = own;
    m_lastRect = rect;
    return changed;
}

bool Context::colorPicker(StringView label, LinearColor& color, bool alpha) {
    StringView shown;
    const Id id = visibleId(label, shown);
    if (!shown.empty()) this->label(shown);
    const f32 side = floor(170.0f * m_scale), bar = floor(18.0f * m_scale), gap = m_style.spacing;
    const Rect rect = place({side + gap + bar, side}, false);
    const Vec3 encoded = linearToSrgb(Vec3{clamp(color.r, 0.0f, 1.0f), clamp(color.g, 0.0f, 1.0f), clamp(color.b, 0.0f, 1.0f)});
    Vec3 hsv = rgbToHsv(encoded);
    // Gray has no hue and black no saturation: the last ones stay
    Vec3& kept = *m_hues.emplace(id, hsv).value;
    if (hsv.y < 0.004f || hsv.z < 0.004f) hsv.x = kept.x;
    if (hsv.z < 0.004f) hsv.y = kept.y;
    bool changed = false;

    const Rect square = Rect::at(rect.min, {side, side});
    const Response r = interactId(combine(id, "#square"), square, false, true);
    if (r.held) {
        hsv.y = clamp((m_mouse.x - square.min.x) / side, 0.0f, 1.0f);
        hsv.z = 1.0f - clamp((m_mouse.y - square.min.y) / side, 0.0f, 1.0f);
        changed = true;
    }
    const Rect hues = Rect::at({square.max.x + gap, rect.min.y}, {bar, side});
    const Response h = interactId(combine(id, "#hue"), hues, false, true);
    if (h.held) {
        hsv.x = clamp((m_mouse.y - hues.min.y) / side, 0.0f, 0.9999f) * 360.0f;
        changed = true;
    }
    const auto toColor = [](Vec3 c) {
        const Vec3 rgb = hsvToRgb(c);
        return Color{static_cast<u8>(rgb.x * 255.0f + 0.5f), static_cast<u8>(rgb.y * 255.0f + 0.5f), static_cast<u8>(rgb.z * 255.0f + 0.5f), 255};
    };
    DrawList& list = m_window->list;
    constexpr u32 kStrips = 34, kSteps = 12;
    for (u32 i = 0; i < kStrips; ++i) {
        const f32 left = floor(side * static_cast<f32>(i) / kStrips), right = floor(side * static_cast<f32>(i + 1) / kStrips);
        const f32 saturation = static_cast<f32>(i) / (kStrips - 1);
        for (u32 k = 0; k < kSteps; ++k) {
            // In pieces: the GPU blends in linear light, the picker is even to the eye
            const f32 top = floor(side * static_cast<f32>(k) / kSteps), bottom = floor(side * static_cast<f32>(k + 1) / kSteps);
            list.box({square.min + Vec2{left, top}, square.min + Vec2{right, bottom}}, {.fill = toColor({hsv.x, saturation, 1.0f - top / side}),
                     .fillBottom = toColor({hsv.x, saturation, 1.0f - bottom / side}), .gradient = true});
        }
    }
    for (u32 i = 0; i < 6; ++i) {
        const f32 top = floor(side * static_cast<f32>(i) / 6.0f), bottom = floor(side * static_cast<f32>(i + 1) / 6.0f);
        list.box({hues.min + Vec2{0.0f, top}, {hues.max.x, hues.min.y + bottom}}, {.fill = toColor({static_cast<f32>(i) * 60.0f, 1.0f, 1.0f}),
                 .fillBottom = toColor({static_cast<f32>((i + 1) % 6) * 60.0f, 1.0f, 1.0f}), .gradient = true});
    }
    const Vec2 at = square.min + Vec2{hsv.y, 1.0f - hsv.z} * side;
    const f32 ring = 6.0f * m_scale;
    list.frame({at - Vec2{ring + m_scale}, at + Vec2{ring + m_scale}}, Color::hex(0x000000, 160), 3.0f * m_scale, ring + m_scale);
    list.frame({at - Vec2{ring}, at + Vec2{ring}}, Color::hex(0xFFFFFF), 1.5f * m_scale, ring);
    const f32 line = hues.min.y + hsv.x / 360.0f * side;
    list.frame({{hues.min.x - m_scale, line - 2.5f * m_scale}, {hues.max.x + m_scale, line + 2.5f * m_scale}}, Color::hex(0xFFFFFF), 1.5f * m_scale, 2.0f * m_scale);

    if (changed) {
        const Vec3 rgb = srgbToLinear(hsvToRgb(hsv));
        color = {rgb.x, rgb.y, rgb.z, color.a};
        kept = hsv;
    }
    m_ids.push(id);
    i32 channels[3] = {static_cast<i32>(Color::fromLinear(color).r), static_cast<i32>(Color::fromLinear(color).g), static_cast<i32>(Color::fromLinear(color).b)};
    constexpr StringView kNames[] = {"R", "G", "B"};
    for (u32 i = 0; i < 3; ++i) {
        nextWidth((side + gap + bar) / m_scale);
        if (slider(kNames[i], channels[i], 0, 255)) {
            const LinearColor next = colorFromSrgb8(static_cast<u8>(channels[0]), static_cast<u8>(channels[1]), static_cast<u8>(channels[2]));
            color = {next.r, next.g, next.b, color.a};
            changed = true;
        }
    }
    if (alpha) {
        nextWidth((side + gap + bar) / m_scale);
        changed = slider("A", color.a, 0.0f, 1.0f) || changed;
    }
    m_ids.pop();
    return changed;
}

// --- Plots -------------------------------------------------------------------------------------------------------

void Context::plotLines(StringView label, Span<const f32> values, f32 low, f32 high, f32 height) { plot(label, values, low, high, height, false); }
void Context::plotBars(StringView label, Span<const f32> values, f32 low, f32 high, f32 height) { plot(label, values, low, high, height, true); }

void Context::plot(StringView label, Span<const f32> values, f32 low, f32 high, f32 height, bool bars) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = place({0.0f, floor(height * m_scale)}, true, 160.0f * m_scale);
    const Response r = interactId(id, rect, false);
    drawField(rect, r, false);
    const u32 count = static_cast<u32>(values.size());
    if (low >= high && count > 0) {
        low = high = values[0];
        for (const f32 v : values) low = min(low, v), high = max(high, v);
        if (bars) low = min(low, 0.0f);
        if (high <= low) high = low + 1.0f;
    }
    const Rect inner = rect.grown(-3.0f * m_scale);
    const auto y = [&](f32 v) { return inner.max.y - clamp((v - low) / (high - low), 0.0f, 1.0f) * inner.height(); };
    DrawList& list = m_window->list;
    u32 under = kMaxU32;
    if (count > 0 && r.hovered) under = min(static_cast<u32>(max((m_mouse.x - inner.min.x) / inner.width(), 0.0f) * static_cast<f32>(count)), count - 1);
    if (bars) {
        const f32 step = inner.width() / static_cast<f32>(max(count, 1u));
        for (u32 i = 0; i < count; ++i) {
            const f32 left = inner.min.x + step * static_cast<f32>(i), zero = y(clamp(0.0f, low, high)), top = y(values[i]);
            list.fill({{left, min(top, zero)}, {max(left + step - (step > 3.0f ? 1.0f : 0.0f), left + 1.0f), max(max(top, zero), min(top, zero) + 1.0f)}}, dimmed(i == under ? m_style.accentHot : m_style.accent));
        }
    } else if (count > 0) {
        // No more points than pixels, each the extreme of what it stands for
        m_points.clear();
        const u32 most = static_cast<u32>(max(inner.width() * 0.5f, 2.0f)), group = count > most ? (count + most - 1) / most : 1;
        for (u32 i = 0; i < count; i += group) {
            f32 value = values[i];
            for (u32 k = i; k < min(i + group, count); ++k) value = max(value, values[k]);
            m_points.push({inner.min.x + inner.width() * static_cast<f32>(i) / static_cast<f32>(max(count - 1, 1u)), y(value)});
        }
        list.lines(m_points, dimmed(m_style.accent), 1.5f * m_scale);
    }
    const Rect text{rect.min + Vec2{6.0f, 2.0f} * m_scale, {rect.max.x - 6.0f * m_scale, rect.min.y + 2.0f * m_scale + textHeight()}};
    drawText(text, shown, m_style.textDim);
    if (under != kMaxU32) {
        char buffer[48];
        formatString(buffer, sizeof(buffer), "%.4g", static_cast<f64>(values[under]));
        drawText(text, buffer, m_style.text, TextAlign::Right);
    }
}

} // namespace nt::ui
