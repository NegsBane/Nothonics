#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Context.h>

namespace nt::ui {

namespace {

constexpr StringView kBullet = "\xE2\x80\xA2";

enum class Sort { Space, Word, Other };
Sort sortOf(char c) {
    if (c == ' ' || c == '\t' || c == '\n') return Sort::Space;
    const bool word = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || static_cast<u8>(c) >= 0x80;
    return word ? Sort::Word : Sort::Other;
}

u32 nextWord(StringView text, u32 at) {
    if (at >= text.size()) return at;
    const Sort sort = sortOf(text[at]);
    while (at < text.size() && sortOf(text[at]) == sort) ++at;
    while (at < text.size() && sortOf(text[at]) == Sort::Space) ++at;
    return at;
}

u32 previousWord(StringView text, u32 at) {
    while (at > 0 && sortOf(text[at - 1]) == Sort::Space) --at;
    if (at == 0) return 0;
    const Sort sort = sortOf(text[at - 1]);
    while (at > 0 && sortOf(text[at - 1]) == sort) --at;
    return at;
}

} // namespace

void Context::startEditing(Id id, StringView text, bool number, bool selectAll) {
    m_edit = Edit();
    m_edit.id = id;
    m_edit.number = number;
    m_edit.before = text;
    if (number) m_edit.buffer = text;
    m_edit.cursor = static_cast<u32>(text.size());
    m_edit.anchor = selectAll ? 0 : m_edit.cursor;
    m_edit.blink = m_time;
    m_editSeen = true;
    m_composition.clear();
    m_typed.clear();
    m_keys.clear();
}

void Context::stopEditing() {
    m_endedText = m_edit.buffer;
    m_edit = Edit();
    m_composition.clear();
}

bool Context::takeTab() {
    if (m_edit.id == 0 || m_sequence <= 0) return false;
    m_sequence = 0;
    return true;
}

void Context::replaceSelection(String& text, StringView with) {
    const u32 begin = min(m_edit.cursor, m_edit.anchor), end = max(m_edit.cursor, m_edit.anchor);
    String result(text.view().substr(0, begin));
    result.append(with);
    result.append(text.view().substr(end));
    text = move(result);
    m_edit.cursor = m_edit.anchor = begin + static_cast<u32>(with.size());
}

u8 Context::editText(Id id, const Rect& rect, const Response& response, String& text, bool multiline, bool password, StringView hint) {
    using platform::Key;
    const Vec2 pad = {floor(m_style.itemPadding.x * 0.7f), m_style.itemPadding.y};
    const Rect inner{rect.min + pad, rect.max - pad};
    const bool editing = m_edit.id == id;
    u8 events = kEditNothing;
    m_submitted = false;
    m_lineStep = 0;
    DrawList& list = m_window->list;
    if (response.hovered) m_nextCursor = platform::CursorShape::IBeam;

    // What is shown: bullets for a password, and the text that an input method is composing
    String shown;
    const auto rebuild = [&] {
        if (password) {
            shown.clear();
            for (usize i = 0; i < text.size();) {
                decodeUtf8(text, i);
                shown.append(kBullet);
            }
        } else {
            shown = text;
        }
        if (editing && !m_composition.empty() && !password) {
            String with(shown.view().substr(0, m_edit.cursor));
            with.append(m_composition);
            with.append(shown.view().substr(m_edit.cursor));
            shown = move(with);
        }
        m_layout.build(textStyle(), shown, multiline ? inner.width() : 0.0f);
    };
    const auto toShown = [&](u32 offset) { return password ? static_cast<u32>(codePointCount(text.view().substr(0, offset)) * kBullet.size()) : offset; };
    const auto fromShown = [&](u32 offset) {
        if (!password) return min(offset, text.size());
        usize at = 0;
        for (u32 i = 0; i < offset / kBullet.size() && at < text.size(); ++i) decodeUtf8(text, at);
        return static_cast<u32>(at);
    };

    if (editing) {
        m_editSeen = true;
        m_edit.cursor = min(m_edit.cursor, text.size());
        m_edit.anchor = min(m_edit.anchor, text.size());
        rebuild();
        // The pointer
        const Vec2 origin = inner.min - m_edit.scroll;
        if (response.pressed) {
            const u32 at = fromShown(m_layout.offsetAt(m_mouse - origin));
            m_edit.cursor = at;
            if (!(m_modifiers & platform::kModifierShift)) m_edit.anchor = at;
            if (response.doubleClicked) {
                m_edit.anchor = at < text.size() && sortOf(text[at]) == Sort::Word ? previousWord(text, nextCaret(text, at)) : at;
                u32 end = at;
                while (end < text.size() && sortOf(text[end]) == Sort::Word) ++end;
                m_edit.cursor = end;
                m_edit.justStarted = true; // keeps the word while the button is still down
            }
            m_edit.blink = m_time;
        } else if (response.held && !m_edit.justStarted) {
            m_edit.cursor = fromShown(m_layout.offsetAt(m_mouse - origin));
        }
        if (!m_down[0]) m_edit.justStarted = false;

        // Keys and typed text in their order: in a slow frame there may be both
        u32 inserted = 0;
        const auto insertUntil = [&](u32 end) {
            if (end <= inserted) return;
            replaceSelection(text, m_typed.view().substr(inserted, end - inserted));
            inserted = end;
            m_edit.blink = m_time;
            m_edit.wantedX = -1.0f;
            events |= kEditChanged;
        };
        const auto jump = [&](u32 to, bool select) {
            m_edit.cursor = to;
            if (!select) m_edit.anchor = to;
            m_edit.wantedX = -1.0f;
        };
        for (u32 k = 0; k < m_keys.size() && !(events & kEditEnded); ++k) {
            const KeyPress press = m_keys[k];
            insertUntil(press.typed);
            const bool shift = press.modifiers & platform::kModifierShift, control = press.modifiers & (platform::kModifierControl | platform::kModifierSuper);
            const bool selected = m_edit.cursor != m_edit.anchor;
            m_edit.blink = m_time;
            switch (press.key) {
            case Key::Left:
                if (selected && !shift) jump(min(m_edit.cursor, m_edit.anchor), false);
                else jump(control ? previousWord(text, m_edit.cursor) : previousCaret(text, m_edit.cursor), shift);
                break;
            case Key::Right:
                if (selected && !shift) jump(max(m_edit.cursor, m_edit.anchor), false);
                else jump(control ? nextWord(text, m_edit.cursor) : nextCaret(text, m_edit.cursor), shift);
                break;
            case Key::Up:
            case Key::Down: {
                if (!multiline) {
                    m_lineStep = press.key == Key::Up ? -1 : 1;
                    break;
                }
                rebuild();
                const Vec2 caret = m_layout.caretAt(m_edit.cursor);
                const f32 x = m_edit.wantedX >= 0.0f ? m_edit.wantedX : caret.x;
                const f32 y = caret.y + m_layout.lineHeight() * (press.key == Key::Up ? -0.5f : 1.5f);
                if (y < 0.0f) jump(0, shift);
                else if (y >= m_layout.size().y) jump(text.size(), shift);
                else jump(m_layout.offsetAt({x, y}), shift);
                m_edit.wantedX = x;
                break;
            }
            case Key::Home:
            case Key::End: {
                rebuild();
                const TextLayout::Line& line = m_layout.lines()[m_layout.lineOf(toShown(m_edit.cursor))];
                if (press.key == Key::Home) jump(control || !multiline ? 0 : line.begin, shift);
                else jump(control || !multiline ? text.size() : line.end, shift);
                break;
            }
            case Key::Backspace:
            case Key::Delete:
                if (!selected) {
                    if (press.key == Key::Backspace) m_edit.anchor = control ? previousWord(text, m_edit.cursor) : previousCaret(text, m_edit.cursor);
                    else m_edit.anchor = control ? nextWord(text, m_edit.cursor) : nextCaret(text, m_edit.cursor);
                }
                if (m_edit.cursor != m_edit.anchor) {
                    replaceSelection(text, {});
                    events |= kEditChanged;
                }
                break;
            case Key::A:
                if (!control) break;
                m_edit.anchor = 0;
                m_edit.cursor = text.size();
                break;
            case Key::C:
            case Key::X:
                if (!control || !selected || password) break;
                m_writeClipboard(text.view().substr(min(m_edit.cursor, m_edit.anchor), max(m_edit.cursor, m_edit.anchor) - min(m_edit.cursor, m_edit.anchor)), m_clipboardUser);
                if (press.key == Key::X) {
                    replaceSelection(text, {});
                    events |= kEditChanged;
                }
                break;
            case Key::V: {
                String pasted;
                if (!control || !m_readClipboard(pasted, m_clipboardUser)) break;
                String clean;
                for (const char c : pasted.view()) {
                    if (c == '\r') continue;
                    if (c == '\n' && !multiline) clean.append(' ');
                    else if (static_cast<u8>(c) >= 32 || c == '\n' || c == '\t') clean.append(c);
                }
                replaceSelection(text, clean);
                events |= kEditChanged;
                break;
            }
            case Key::Enter:
            case Key::NumpadEnter:
                if (multiline && !control) {
                    replaceSelection(text, "\n");
                    events |= kEditChanged;
                } else {
                    m_submitted = true;
                    events |= kEditEnded;
                }
                break;
            case Key::Escape:
                if (!m_composition.empty()) break; // the input method's
                if (!(text == m_edit.before.view())) events |= kEditChanged;
                text = m_edit.before;
                events |= kEditEnded | kEditCancelled;
                break;
            default: break;
            }
        }
        if (!(events & kEditEnded)) insertUntil(m_typed.size());
        m_keys.clear();
        m_typed.clear();
        if ((m_pressedNow && !response.pressed && !rect.contains(m_mouse)) || m_sequence != 0) events |= kEditEnded;
    }

    rebuild();
    list.pushClip(rect.grown(-m_style.borderWidth));
    if (editing) {
        const u32 caretOffset = m_composition.empty() || password ? toShown(m_edit.cursor) : m_edit.cursor + m_compositionCursor;
        const Vec2 caret = m_layout.caretAt(caretOffset);
        // Keep the caret in view
        const Vec2 room = inner.size();
        m_edit.scroll.x = clamp(m_edit.scroll.x, caret.x - room.x + 2.0f * m_scale, max(caret.x, 0.0f));
        m_edit.scroll.x = clamp(m_edit.scroll.x, 0.0f, max(m_layout.size().x - room.x + 2.0f * m_scale, 0.0f));
        m_edit.scroll.y = multiline ? clamp(m_edit.scroll.y, max(caret.y + m_layout.lineHeight() - room.y, 0.0f), caret.y) : 0.0f;
        const Vec2 origin{floor(inner.min.x - m_edit.scroll.x), floor(multiline ? inner.min.y - m_edit.scroll.y : rect.center().y - m_layout.size().y * 0.5f + 0.5f)};
        const u32 from = toShown(min(m_edit.cursor, m_edit.anchor)), to = toShown(max(m_edit.cursor, m_edit.anchor));
        const auto mark = [&](u32 begin, u32 end, bool under) {
            m_layout.ranges(begin, end, m_ranges);
            // An end of line in it shows too
            for (u32 l = m_layout.lineOf(begin); !under && l + 1 < m_layout.lines().size() && m_layout.lines()[l].end < end; ++l) {
                const TextLayout::Line& line = m_layout.lines()[l];
                const f32 after = 4.0f * m_scale;
                m_ranges.push(line.rightToLeft ? TextRange{line.x - after, line.x, l} : TextRange{line.x + line.width, line.x + line.width + after, l});
            }
            for (const TextRange& range : m_ranges) {
                const Rect box = Rect::at(origin + Vec2{range.left, m_layout.lines()[range.line].top}, {range.right - range.left, m_layout.lineHeight()});
                if (under) list.line({box.min.x, box.max.y - 1.0f}, {box.max.x, box.max.y - 1.0f}, m_style.text, m_style.borderWidth);
                else list.fill(box, m_style.selection);
            }
        };
        if (from != to && m_composition.empty()) mark(from, to, false);
        list.text(origin, m_layout, m_style.text);
        if (!m_composition.empty() && !password) mark(m_edit.cursor, m_edit.cursor + m_composition.size(), true);
        const f64 phase = m_time - m_edit.blink;
        const Vec2 at = origin + caret;
        if (phase - __builtin_floor(phase) < 0.55) list.fill(Rect::at({floor(at.x), at.y}, {max(floor(1.5f * m_scale), 1.0f), m_layout.lineHeight()}), m_style.text);
        m_editArea = Rect::at(at, {2.0f, m_layout.lineHeight()});
    } else {
        const Vec2 origin{inner.min.x, floor(multiline ? inner.min.y : rect.center().y - m_layout.size().y * 0.5f + 0.5f)};
        if (text.empty() && !hint.empty()) {
            m_layout.build(textStyle(), hint);
            list.text(origin, m_layout, dimmed(m_style.textDim.faded(0.7f)));
        } else {
            list.text(origin, m_layout, dimmed(m_style.text));
        }
    }
    list.popClip();
    if (events & kEditEnded) stopEditing();
    return events;
}

bool Context::textField(StringView label, String& text, StringView hint, bool password) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = placeField(shown);
    const bool given = m_focusNext && m_disabled == 0;
    const Response r = interactId(id, rect, true);
    const bool reached = given || (m_editOnFocus == id && m_focus == id);
    if (m_edit.id != id && (r.pressed || (r.clicked && r.focused) || reached)) {
        startEditing(id, text, false, !r.pressed);
        if (reached) m_editOnFocus = 0;
    }
    drawField(rect, r, m_edit.id == id);
    if (m_edit.id != id) drawFocus(id, rect);
    return (editText(id, rect, r, text, false, password, hint) & kEditChanged) != 0;
}

bool Context::textArea(StringView label, String& text, f32 height) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const Rect rect = placeField(shown, floor(height * m_scale));
    const Response r = interactId(id, rect, true);
    const bool reached = m_editOnFocus == id && m_focus == id;
    if (m_edit.id != id && (r.pressed || (r.clicked && r.focused) || reached)) {
        startEditing(id, text, false, false);
        if (reached) m_editOnFocus = 0;
    }
    drawField(rect, r, m_edit.id == id);
    if (m_edit.id != id) drawFocus(id, rect);
    return (editText(id, rect, r, text, true, false, {}) & kEditChanged) != 0;
}

// For sliders and drag fields. True when a new number has been typed.
bool Context::numberEntry(Id id, const Rect& rect, const Response& response, f64& value, const char* format, bool integer) {
    if (m_edit.id != id) {
        const bool pointer = response.doubleClicked || (response.pressed && (m_modifiers & platform::kModifierControl));
        if (!pointer && !(response.clicked && response.focused)) return false;
        String text;
        if (integer) {
            text.appendFormat("%lld", static_cast<long long>(value));
        } else {
            NT_UNUSED(format);
            text.appendFormat("%.6g", value);
        }
        m_active = 0;
        startEditing(id, text, true, true);
    }
    drawField(rect, response, true);
    Response calm = response;
    if (m_edit.blink == m_time) calm.pressed = calm.held = false; // the press that started it selects everything
    const u8 events = editText(id, rect, calm, m_edit.buffer, false, false, {});
    if (!(events & kEditEnded) || (events & kEditCancelled)) return false;
    f64 typed = 0.0;
    if (!parseF64(m_endedText.view().trimmed(), typed) || !(typed > -1e300 && typed < 1e300)) return false;
    value = integer ? __builtin_floor(typed + 0.5) : typed;
    return true;
}

} // namespace nt::ui
