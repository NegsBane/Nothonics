#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Gamepad.h>
#include <Nothonics/UI/Context.h>

namespace nt::ui {

namespace {

constexpr f32 kFar = -1e6f; // where the pointer is when there is none
constexpr f64 kDoubleClick = 0.4;
constexpr f64 kFirstRepeat = 0.4, kNextRepeat = 0.09; // of a held gamepad direction

Vec2 rounded(Vec2 v) { return {floor(v.x + 0.5f), floor(v.y + 0.5f)}; }

bool readSystemClipboard(String& text, void*) { return platform::clipboardText(text); }
void writeSystemClipboard(StringView text, void*) { platform::setClipboardText(String(text).cStr()); }

} // namespace

// --- Setup -------------------------------------------------------------------------------------------------------

Context::Context() {
    m_ownAtlas = makeUnique<GlyphAtlas>();
    m_atlas = m_ownAtlas.get();
    m_builtin.loadBuiltin();
    m_builtinBold.loadBuiltin(1.5f);
    m_family.fonts.push(&m_builtin);
    m_headings.fonts.push(&m_builtinBold);
    m_writeClipboard = &writeSystemClipboard;
    m_readClipboard = &readSystemClipboard;
    m_style = m_baseStyle;
}

Context::Context(Context& parent) : m_parent(&parent) {
    m_atlas = parent.m_atlas;
    m_family = parent.m_family;
    m_headings = parent.m_headings;
    m_writeClipboard = parent.m_writeClipboard;
    m_readClipboard = parent.m_readClipboard;
    m_clipboardUser = parent.m_clipboardUser;
    m_style = m_baseStyle = parent.m_baseStyle;
}

Context::~Context() = default;

void Context::setFont(const FontFamily& family, const FontFamily& headings) {
    m_family = family;
    m_headings = headings;
    m_ownFonts = true;
    Context& last = m_parent ? *m_parent : *this; // for symbols that the fonts do not have
    m_family.fonts.push(&last.m_builtin);
    m_headings.fonts.push(&last.m_builtinBold);
}

void Context::setClipboard(void (*write)(StringView, void*), bool (*read)(String&, void*), void* user) {
    m_writeClipboard = write;
    m_readClipboard = read;
    m_clipboardUser = user;
}

// --- Input -------------------------------------------------------------------------------------------------------

void Context::press(u32 button, Vec2 position) {
    m_mouse = position;
    m_down[button] = m_pressed[button] = true;
    m_showFocus = false;
    if (button != 0) return;
    m_pressPosition = position;
    m_double = m_time - m_lastPress < kDoubleClick && length(position - m_lastPressPosition) < 6.0f * m_scale;
    m_lastPress = m_double ? -10.0 : m_time; // a third one starts anew
    m_lastPressPosition = position;
}

void Context::release(u32 button, Vec2 position) {
    m_mouse = position;
    if (m_down[button]) m_released[button] = true;
    m_down[button] = false;
}

bool Context::handleEvent(const platform::Event& event) {
    using platform::EventType, platform::Key;
    switch (event.type) {
    case EventType::MouseMove:
        m_touch = false;
        m_mouse = {static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)};
        return m_active != 0;
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp: {
        const u32 button = static_cast<u32>(event.mouseButton.button);
        if (button > 2) return false;
        const Vec2 position{static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        m_touch = false;
        m_modifiers = event.mouseButton.modifiers;
        if (event.type == EventType::MouseButtonUp) {
            // Goes to whoever got the press, wherever it ends
            const bool ours = m_down[button] && m_ours[button];
            release(button, position);
            return ours;
        }
        const bool ours = m_ours[button] = windowAt(position) || !m_popups.empty();
        press(button, position);
        return ours;
    }
    case EventType::MouseWheel:
        if (!windowAt(m_mouse) && m_popups.empty()) return false;
        m_wheel += event.mouseWheel.delta;
        return true;
    case EventType::MouseLeave:
        if (!m_down[0]) m_mouse = Vec2{kFar};
        return false;
    case EventType::TouchBegin: {
        if (m_touch && m_down[0]) return windowAt({event.touch.x, event.touch.y}) != nullptr; // more fingers do nothing
        const Vec2 position{event.touch.x, event.touch.y};
        const bool ours = m_ours[0] = windowAt(position) || !m_popups.empty();
        m_touch = true;
        m_finger = event.touch.id;
        m_fingerGone = false;
        press(0, position);
        return ours;
    }
    case EventType::TouchMove:
        if (!m_touch || event.touch.id != m_finger || !m_down[0]) return false;
        m_mouse = {event.touch.x, event.touch.y};
        return m_active != 0 || m_touchScroll != 0;
    case EventType::TouchEnd:
    case EventType::TouchCancel: {
        if (!m_touch || event.touch.id != m_finger || !m_down[0]) return false;
        const bool ours = m_ours[0];
        if (event.type == EventType::TouchCancel) m_active = 0;
        release(0, event.type == EventType::TouchCancel ? m_mouse : Vec2{event.touch.x, event.touch.y});
        m_fingerGone = true;
        return ours;
    }
    case EventType::KeyDown: {
        const Key key = event.key.key;
        m_modifiers = event.key.modifiers;
        const bool shift = m_modifiers & platform::kModifierShift;
        if (key == Key::Escape && !m_dragKind.empty()) {
            m_dragCancelled = true;
            return true;
        }
        if (m_edit.id != 0) {
            if (key == Key::Tab) m_sequence += shift ? -1 : 1;
            else m_keys.push({key, m_modifiers, m_typed.size()});
            return true;
        }
        if (key == Key::Tab) {
            if (m_items.empty() || (m_modifiers & (platform::kModifierAlt | platform::kModifierControl))) return false;
            navigate(shift ? Navigation::Previous : Navigation::Next);
            return true;
        }
        if (!m_showFocus && m_popups.empty()) return false;
        switch (key) {
        case Key::Up: navigate(Navigation::Up); return true;
        case Key::Down: navigate(Navigation::Down); return true;
        case Key::Left: navigate(Navigation::Left); return true;
        case Key::Right: navigate(Navigation::Right); return true;
        case Key::Enter:
        case Key::NumpadEnter:
        case Key::Space:
            if (!event.key.repeat) navigate(Navigation::Activate);
            return true;
        case Key::Escape: navigate(Navigation::Cancel); return true;
        default: return false;
        }
    }
    case EventType::KeyUp:
        m_modifiers = event.key.modifiers;
        return m_edit.id != 0;
    case EventType::TextInput:
        if (m_edit.id == 0) return false;
        if (event.text.codepoint >= 32 && event.text.codepoint != 127) m_typed.append(StringView(event.text.utf8));
        return true;
    case EventType::TextComposition:
        if (m_edit.id == 0) return false;
        m_composition = event.composition.text;
        m_compositionCursor = min(event.composition.cursor, m_composition.size());
        return true;
    case EventType::FocusLost:
        for (u32 b = 0; b < 3; ++b) m_down[b] = m_pressed[b] = m_released[b] = false;
        m_active = m_touchScroll = 0;
        m_modifiers = 0;
        return false;
    default: return false;
    }
}

void Context::navigate(Navigation action) {
    switch (action) {
    case Navigation::Up: --m_moveY; break;
    case Navigation::Down: ++m_moveY; break;
    case Navigation::Left: --m_moveX; break;
    case Navigation::Right: ++m_moveX; break;
    case Navigation::Next: ++m_sequence; break;
    case Navigation::Previous: --m_sequence; break;
    case Navigation::Activate: m_activate = true; break;
    case Navigation::Cancel: m_cancel = true; break;
    }
}

void Context::navigateWithGamepad(f64 deltaSeconds) {
    using platform::GamepadButton;
    platform::GamepadState pad;
    u32 now = 0;
    for (u32 i = 0; i < platform::kMaxGamepads; ++i) {
        if (!platform::gamepadState(i, pad)) continue;
        const f32 x = pad.axis(platform::GamepadAxis::LeftX), y = pad.axis(platform::GamepadAxis::LeftY);
        now |= pad.pressed(GamepadButton::DPadUp) || y > 0.6f ? 1u : 0u;
        now |= pad.pressed(GamepadButton::DPadDown) || y < -0.6f ? 2u : 0u;
        now |= pad.pressed(GamepadButton::DPadLeft) || x < -0.6f ? 4u : 0u;
        now |= pad.pressed(GamepadButton::DPadRight) || x > 0.6f ? 8u : 0u;
        now |= pad.pressed(GamepadButton::A) ? 16u : 0u;
        now |= pad.pressed(GamepadButton::B) ? 32u : 0u;
        now |= pad.pressed(GamepadButton::LeftShoulder) ? 64u : 0u;
        now |= pad.pressed(GamepadButton::RightShoulder) ? 128u : 0u;
        break;
    }
    u32 fresh = now & ~m_padBefore;
    if ((now & 15u) != (m_padBefore & 15u)) {
        m_repeat = kFirstRepeat;
    } else if (now & 15u) {
        m_repeat -= deltaSeconds;
        if (m_repeat <= 0.0) {
            fresh |= now & 15u;
            m_repeat = kNextRepeat;
        }
    }
    m_padBefore = now;
    constexpr Navigation kActions[] = {Navigation::Up, Navigation::Down, Navigation::Left, Navigation::Right,
                                       Navigation::Activate, Navigation::Cancel, Navigation::Previous, Navigation::Next};
    for (u32 i = 0; i < 8; ++i) {
        if (fresh >> i & 1u) navigate(kActions[i]);
    }
}

bool Context::wantsMouse() const { return m_active != 0 || m_hoveredWindow != nullptr || m_touchScroll != 0 || !m_popups.empty(); }
bool Context::wantsKeyboard() const { return m_edit.id != 0 || !m_popups.empty(); }

void Context::updateWindow(platform::Window* window) {
    if (platform::cursorMode(window) == platform::CursorMode::Normal && (m_hoveredWindow || m_active)) platform::setCursorShape(window, m_cursor);
    if (m_edit.id != 0) {
        if (!platform::textInputActive(window)) platform::startTextInput(window);
        platform::setTextInputArea(window, static_cast<i32>(m_editArea.min.x), static_cast<i32>(m_editArea.min.y), static_cast<i32>(m_editArea.width()),
                                   static_cast<i32>(m_editArea.height()));
    } else if (m_textInputOn) {
        platform::stopTextInput(window);
    }
    m_textInputOn = m_edit.id != 0;
}

// --- Frames ------------------------------------------------------------------------------------------------------

void Context::beginFrame(Vec2 screen, f64 deltaSeconds) {
    NT_ASSERT(!m_inFrame, "beginFrame without the endFrame of the last one");
    m_inFrame = true;
    ++m_frame;
    m_time += deltaSeconds;
    m_delta = static_cast<f32>(clamp(deltaSeconds, 0.0, 0.1));
    m_screen = screen;
    m_scale = clamp(m_nextScale, 0.25f, 8.0f);
    m_style = m_baseStyle.scaled(m_scale);
    if (!m_parent) {
        m_atlas->beginFrame();
    } else if (!m_ownFonts) {
        m_family = m_parent->m_family;
        m_headings = m_parent->m_headings;
    }
    m_foreground.begin(m_atlas, {{0, 0}, screen});
    m_background.begin(m_atlas, {{0, 0}, screen});
    m_ids.clear();
    m_ids.push(0x4E6F74686F6E6963ull);
    m_items.clear();
    m_nextCursor = platform::CursorShape::Arrow;
    m_nextWheelScroll = 0;
    m_activeSeen = m_hoverSeen = m_editSeen = m_focusSeen = false;
    m_submitted = false;
    m_disabled = 0;
    m_newWindows = 0;
    m_window = nullptr;
    m_region = Region();
    m_lastItem = {};
    m_hoveredWindow = windowAt(m_mouse);
    m_pressedNow = m_pressed[0];

    if (m_pressed[0] || m_pressed[1]) {
        // A press outside of the open popups closes them, and does nothing else
        u32 keep = 0;
        for (u32 i = 0; i < m_popups.size(); ++i) {
            bool modal = false;
            for (const Window* w : m_sorted) modal = modal || (w->id == m_popups[i].id && w->modal);
            if ((m_hoveredWindow && m_hoveredWindow->id == m_popups[i].id) || modal) keep = i + 1;
        }
        if (keep < m_popups.size()) {
            closePopupsFrom(keep);
            m_pressed[0] = m_pressed[1] = false;
            m_hoveredWindow = nullptr;
        } else if (m_hoveredWindow && m_hoveredWindow->layer == Layer::Normal && !m_hoveredWindow->splitter) {
            bringToFront(*m_hoveredWindow);
        }
    }

    // Scrolling: the wheel, or a finger that moves up or down
    if (m_wheel != 0.0f && m_wheelScroll != 0) {
        Scroll& s = m_scrolls[m_wheelScroll];
        s.target = clamp(s.target - m_wheel * itemHeight() * 3.0f, 0.0f, s.most());
        s.speed = 0.0f;
    }
    if (m_touch && m_down[0] && m_touchScroll == 0 && m_wheelScroll != 0 && !(m_active != 0 && m_activeKeepsTouch)) {
        const Vec2 moved = m_mouse - m_pressPosition;
        if (abs(moved.y) > 10.0f * m_scale && abs(moved.y) > abs(moved.x)) {
            m_touchScroll = m_wheelScroll;
            m_active = 0;
        }
    }
    if (m_touchScroll != 0) {
        Scroll& s = m_scrolls[m_touchScroll];
        if (m_down[0]) {
            const f32 step = m_mouseBefore.y - m_mouse.y;
            s.offset = s.target = clamp(s.offset + step, 0.0f, s.most());
            if (m_delta > 0.0f) s.speed = lerp(s.speed, step / m_delta, 0.5f);
        } else {
            m_touchScroll = 0;
        }
    }
}

void Context::finishScrolling() {
    for (auto& entry : m_scrolls) {
        Scroll& s = entry.value;
        if (s.toEnd) s.target = s.most();
        s.toEnd = false;
        if (s.speed != 0.0f && entry.key != m_touchScroll) {
            s.offset = s.target = clamp(s.offset + s.speed * m_delta, 0.0f, s.most());
            s.speed *= exp(-4.0f * m_delta);
            if (abs(s.speed) < 20.0f || s.offset <= 0.0f || s.offset >= s.most()) s.speed = 0.0f;
        }
        s.target = clamp(s.target, 0.0f, s.most());
        const f32 rest = s.target - s.offset;
        s.offset = abs(rest) < 1.0f ? s.target : s.offset + rest * (1.0f - exp(-24.0f * m_delta));
    }
    m_wheelScroll = m_down[0] && m_touch ? (m_wheelScroll ? m_wheelScroll : m_nextWheelScroll) : m_nextWheelScroll;
}

void Context::endFrame() {
    NT_ASSERT(m_inFrame && m_windowStack.empty(), "a beginWindow or beginPopup without its end");
    m_inFrame = false;
    // Popups that the program no longer asks for
    for (u32 i = 0; i < m_popups.size(); ++i) {
        const u32 index = [&] {
            for (u32 w = 0; w < m_windows.size(); ++w) {
                if (m_windows[w]->id == m_popups[i].id && m_windows[w]->layer == Layer::Popup) return w;
            }
            return kMaxU32;
        }();
        const bool shown = index != kMaxU32 && m_windows[index]->frame == m_frame;
        if (!shown && m_popups[i].openedFrame + 1 < m_frame) closePopupsFrom(i);
    }

    m_sorted.clear();
    for (const UniquePtr<Window>& w : m_windows) {
        if (w->frame == m_frame) m_sorted.push(w.get());
    }
    sort(m_sorted.span(), [](const Window* a, const Window* b) { return a->layer != b->layer ? a->layer < b->layer : a->docked != b->docked ? a->docked : a->order < b->order; });
    m_frontWindow = 0;
    u32 highest = 0;
    for (const Window* w : m_sorted) {
        if (w->layer != Layer::Normal || !w->input || w->splitter || w->rect.empty() || w->order < highest) continue;
        m_frontWindow = w->id;
        highest = w->order;
    }
    finishNavigation();
    finishScrolling();
    finishDragging();

    finishDocking();

    m_output.begin(m_atlas, {{0, 0}, m_screen});
    m_output.append(m_background);
    for (Window* w : m_sorted) {
        if (w->measured) m_output.append(w->list);
        w->measured = true;
    }
    m_output.append(m_foreground);

    m_cursor = m_nextCursor;
    if (!m_activeSeen || !m_down[0]) m_active = 0;
    if (!m_editSeen && m_edit.id != 0) stopEditing();
    if (!m_hoverSeen) m_hovered = 0;
    if (m_focus != 0 && !m_focusSeen && m_items.empty()) m_focus = 0;
    m_mouseBefore = m_mouse;
    if (m_fingerGone) m_mouse = Vec2{kFar};
    m_fingerGone = false;
    for (u32 b = 0; b < 3; ++b) m_pressed[b] = m_released[b] = false;
    m_double = false;
    m_wheel = 0.0f;
    m_keys.clear();
    m_typed.clear();
    m_activate = m_cancel = false;
    m_sequence = m_moveX = m_moveY = 0;
}

// Moves the focus among the widgets of the window in front, now that all of them are known.
void Context::finishNavigation() {
    if (m_cancel) {
        if (!m_popups.empty()) closePopupsFrom(m_popups.size() - 1);
        else m_showFocus = false;
        return;
    }
    if (m_sequence == 0 && m_moveX == 0 && m_moveY == 0) return;
    const Id scope = m_popups.empty() ? m_frontWindow : m_popups.back().id;
    u32 count = 0, current = kMaxU32;
    for (const FocusItem& item : m_items) {
        if (item.window != scope) continue;
        if (item.id == m_focus) current = count;
        m_items[count++] = item;
    }
    if (count == 0) return;
    if (m_edit.id != 0) stopEditing();
    u32 next = current;
    if (current == kMaxU32) {
        next = m_sequence < 0 ? count - 1 : 0;
    } else if (!m_showFocus && m_sequence == 0) {
        next = current; // shows where it is first
    } else if (m_sequence != 0) {
        const i32 total = static_cast<i32>(count);
        next = static_cast<u32>(((static_cast<i32>(current) + m_sequence) % total + total) % total);
    } else {
        const Rect from = m_items[current].rect;
        const Vec2 direction = m_moveX != 0 ? Vec2{sign(static_cast<f32>(m_moveX)), 0.0f} : Vec2{0.0f, sign(static_cast<f32>(m_moveY))};
        const u32 axis = m_moveX != 0 ? 0 : 1, across = 1 - axis;
        f32 best = 3.4e38f;
        for (u32 i = 0; i < count; ++i) {
            const Rect& to = m_items[i].rect;
            const f32 ahead = direction[axis] > 0.0f ? to.min[axis] - from.max[axis] : from.min[axis] - to.max[axis];
            if (i == current || ahead < -1.0f) continue;
            const f32 aside = max(max(to.min[across] - from.max[across], from.min[across] - to.max[across]), 0.0f);
            const f32 off = abs(to.min[across] - from.min[across]) * 0.05f; // of two in line, the one that starts alike
            const f32 score = ahead + aside * 3.0f + off;
            if (score < best) {
                best = score;
                next = i;
            }
        }
    }
    const FocusItem& item = m_items[next];
    m_focus = item.id;
    m_showFocus = true;
    m_editOnFocus = m_sequence != 0 ? item.id : 0;
    if (Scroll* s = m_scrolls.find(item.scroll)) {
        const f32 above = item.rect.min.y - m_style.spacing - s->top, below = item.rect.max.y + m_style.spacing - (s->top + s->view);
        if (above < 0.0f) s->target = s->offset + above;
        else if (below > 0.0f) s->target = s->offset + below;
    }
}

// --- Ids ---------------------------------------------------------------------------------------------------------

Id Context::makeId(StringView label) const { return combine(m_ids.back(), label); }

Id Context::visibleId(StringView label, StringView& shown) const {
    const usize mark = label.find("##");
    shown = mark == StringView::kNotFound ? label : label.substr(0, mark);
    return makeId(label);
}

void Context::pushId(StringView id) { m_ids.push(makeId(id)); }
void Context::pushId(u64 id) { m_ids.push(hash64(&id, sizeof(id), m_ids.back())); }
void Context::popId() {
    NT_ASSERT(m_ids.size() > 1, "popId without pushId");
    m_ids.pop();
}

void Context::beginDisabled(bool disabled) {
    m_disabledStack.push(disabled);
    if (disabled) ++m_disabled;
}

void Context::endDisabled() {
    NT_ASSERT(!m_disabledStack.empty(), "endDisabled without beginDisabled");
    if (m_disabledStack.back()) --m_disabled;
    m_disabledStack.pop();
}

// --- Windows -----------------------------------------------------------------------------------------------------

Context::Window& Context::findWindow(Id id, Layer layer) {
    for (const UniquePtr<Window>& w : m_windows) {
        if (w->id == id && w->layer == layer) return *w;
    }
    m_windows.push(makeUnique<Window>());
    Window& w = *m_windows.back();
    w.id = id;
    w.layer = layer;
    return w;
}

void Context::bringToFront(Window& window) { window.order = m_nextOrder++; }

void Context::focusWindow(StringView title) {
    u32 node = 0;
    if (DockSpace* space = dockOf(combine(0, title), node)) space->nodes[node].selected = combine(0, title);
    for (const UniquePtr<Window>& w : m_windows) {
        if (w->id == combine(0, title) && w->layer == Layer::Normal) bringToFront(*w);
    }
}

// The window under a point, unless something modal keeps it from reacting.
Context::Window* Context::windowAt(Vec2 point) const {
    for (u32 i = m_sorted.size(); i-- > 0;) {
        Window* w = m_sorted[i];
        if (w->input && w->rect.contains(point)) return w;
        if (w->modal) return nullptr;
    }
    return nullptr;
}

void Context::pushWindow() {
    Frame frame;
    frame.window = m_window;
    frame.region = m_region;
    frame.ids = m_ids.size();
    m_windowStack.push(frame);
}

void Context::popWindow() {
    NT_ASSERT(!m_windowStack.empty(), "an end without its begin");
    m_window = m_windowStack.back().window;
    m_region = m_windowStack.back().region;
    m_ids.resize(m_windowStack.back().ids);
    m_windowStack.pop();
}

bool Context::beginWindow(StringView title, const WindowDesc& desc) {
    pushWindow();
    if (desc.open && !*desc.open) return false;
    StringView shown;
    visibleId(title, shown);
    const Id id = combine(0, title);
    Window& w = findWindow(id, Layer::Normal);
    const bool fresh = !w.placed, appearing = w.frame + 1 != m_frame;
    NT_ASSERT(w.frame != m_frame, "two windows with the same title in one frame");
    if (appearing) {
        bringToFront(w);
        w.measured = w.frame != 0;
    }
    w.frame = m_frame;
    w.input = desc.input;
    w.modal = desc.modal;
    w.title = shown;
    m_window = &w;
    m_ids.push(id);
    if (w.docked) {
        u32 node = 0;
        DockSpace* const space = dockOf(id, node);
        if (space && space->frame == m_frame) return beginDocked(w, desc, *space, node, appearing);
        if (w.rect.empty()) w.rect = Rect::at(w.floatingAt, w.floating);
    }
    const f32 titleHeight = desc.titleBar ? itemHeight() + 2.0f * floor(m_style.itemPadding.y * 0.5f) : 0.0f;
    const bool fitWidth = desc.size.x <= 0.0f, fitHeight = desc.size.y <= 0.0f;

    // Size
    Vec2 size = fresh ? rounded(desc.size * m_scale) : w.rect.size();
    if (fitWidth) size.x = min(max(w.content.x, 80.0f * m_scale), m_screen.x);
    if (fitHeight || w.collapsed) size.y = min(titleHeight + w.content.y, m_screen.y);
    const Vec2 least{100.0f * m_scale, titleHeight + 40.0f * m_scale};
    // Position
    Vec2 position = w.rect.min;
    if (desc.anchored) {
        const Vec2 away = desc.position * m_scale;
        position = rounded((m_screen - size) * desc.anchor + away * Vec2{desc.anchor.x > 0.5f ? -1.0f : 1.0f, desc.anchor.y > 0.5f ? -1.0f : 1.0f});
    } else if (fresh) {
        const f32 step = static_cast<f32>(m_windows.size() % 10) * 28.0f + 20.0f;
        position = rounded(Vec2{desc.position.x < 0.0f ? step : desc.position.x, desc.position.y < 0.0f ? step : desc.position.y} * m_scale);
    }
    w.placed = true;
    w.rect = Rect::at(position, size);
    w.list.begin(m_atlas, {{0, 0}, m_screen});

    const Id moveId = makeId("#move"), resizeId = makeId("#resize"), foldId = makeId("#fold"), closeId = makeId("#close");
    // The edges come first, before what lies under them
    if (desc.resizable && desc.input && !w.collapsed && (!fitWidth || !fitHeight)) {
        const f32 grip = 5.0f * m_scale;
        const Vec2 local = m_mouse - w.rect.min;
        u8 edges = 0;
        if (m_hoveredWindow == &w && w.rect.contains(m_mouse)) {
            if (!fitWidth && local.x > size.x - grip) edges |= 1;
            if (!fitHeight && local.y > size.y - grip) edges |= 2;
            if (!fitWidth && !fitHeight && local.x > size.x - 3.0f * grip && local.y > size.y - 3.0f * grip && local.x + local.y > size.x + size.y - 3.5f * grip) edges = 3;
        }
        if (m_active == resizeId) edges = m_resizing;
        if (edges != 0) {
            const Response r = interactId(resizeId, w.rect, false, true);
            if (r.pressed) {
                m_resizing = edges;
                m_grab = m_mouse - w.rect.max;
            }
            if (r.held) {
                const Vec2 corner = m_mouse - m_grab;
                if (edges & 1) size.x = clamp(floor(corner.x - w.rect.min.x), least.x, max(m_screen.x, least.x));
                if (edges & 2) size.y = clamp(floor(corner.y - w.rect.min.y), least.y, max(m_screen.y, least.y));
                w.rect.max = w.rect.min + size;
            }
            if (r.hovered || r.held) {
                m_nextCursor = edges == 3 ? platform::CursorShape::ResizeDiagonalDown : edges == 1 ? platform::CursorShape::ResizeHorizontal : platform::CursorShape::ResizeVertical;
            }
        }
    }
    Rect titleRect{w.rect.min, {w.rect.max.x, w.rect.min.y + titleHeight}};
    Rect fold, close;
    if (desc.titleBar) {
        const f32 side = titleHeight;
        fold = Rect::at(titleRect.min, {side, side});
        if (interactId(foldId, fold, false).clicked) w.collapsed = !w.collapsed;
        if (desc.open) {
            close = Rect::at({titleRect.max.x - side, titleRect.min.y}, {side, side});
            if (interactId(closeId, close, false).clicked) *desc.open = false;
        }
    }
    if (desc.movable && !desc.anchored && desc.input) {
        // By the title, or anywhere without one
        const Rect handle = desc.titleBar ? titleRect : Rect{};
        const bool moving = m_active == moveId;
        const Response r = interactId(moveId, handle, false, true);
        if (desc.dockable && desc.titleBar && !desc.modal && (r.held || (moving && m_released[0]))) {
            m_dockDrag = id;
            m_dockDrop = !r.held;
        }
        if (r.doubleClicked) w.collapsed = !w.collapsed;
        if (r.pressed) m_grab = m_mouse - w.rect.min;
        if (r.held && (m_mouse.x != m_mouseBefore.x || m_mouse.y != m_mouseBefore.y)) w.rect = Rect::at(rounded(m_mouse - m_grab), w.rect.size());
    }
    if (!desc.anchored) {
        const f32 reach = 50.0f * m_scale;
        const Vec2 kept{clamp(w.rect.min.x, min(reach - w.rect.width(), 0.0f), max(m_screen.x - reach, 0.0f)), clamp(w.rect.min.y, 0.0f, max(m_screen.y - max(titleHeight, reach), 0.0f))};
        w.rect = Rect::at(rounded(kept), w.rect.size());
    }
    if (!w.docked && !w.collapsed) {
        w.floating = w.rect.size();
        w.floatingAt = w.rect.min;
    }
    titleRect = {w.rect.min, {w.rect.max.x, w.rect.min.y + titleHeight}};
    if (w.collapsed && desc.titleBar) w.rect.max.y = titleRect.max.y;

    if (desc.modal) w.list.fill({{0, 0}, m_screen}, m_style.veil);
    if (desc.background) {
        w.list.shadow(w.rect, m_style.shadow, m_style.shadowColor, m_style.windowRadius);
        w.list.box(w.rect, {.fill = m_style.window, .border = m_style.border, .borderWidth = m_style.borderWidth, .radius = m_style.windowRadius});
    }
    if (desc.titleBar) {
        const bool front = m_frontWindow == w.id;
        w.list.pushClip(titleRect);
        // Rounded at the top only
        w.list.box({titleRect.min, {titleRect.max.x, titleRect.max.y + m_style.windowRadius * 2.0f}},
                   {.fill = front ? m_style.titleActive : m_style.title, .border = m_style.border, .borderWidth = m_style.borderWidth, .radius = m_style.windowRadius});
        w.list.line({titleRect.min.x, titleRect.max.y - 0.5f}, {titleRect.max.x, titleRect.max.y - 0.5f}, m_style.border, m_style.borderWidth);
        fold = Rect::at(titleRect.min, fold.size());
        drawArrow(fold.center(), m_style.fontSize * 0.26f, w.collapsed ? 0 : 1, m_hovered == foldId ? m_style.text : m_style.textDim);
        f32 right = titleRect.max.x - m_style.windowPadding;
        if (desc.open) {
            close = Rect::at({titleRect.max.x - fold.width(), titleRect.min.y}, fold.size());
            if (m_hovered == closeId) w.list.fill(close.grown(-4.0f * m_scale), m_style.error, m_style.radius);
            const Vec2 c = close.center();
            const f32 s = m_style.fontSize * 0.24f;
            const Color color = m_hovered == closeId ? Color::hex(0xFFFFFF) : m_style.textDim;
            w.list.line(c - Vec2{s}, c + Vec2{s}, color, 1.5f * m_scale);
            w.list.line(c + Vec2{-s, s}, c + Vec2{s, -s}, color, 1.5f * m_scale);
            right = close.min.x;
        }
        w.list.pushClip({{fold.max.x, titleRect.min.y}, {right, titleRect.max.y}});
        m_layout.build(headingStyle(m_style.fontSize), shown);
        w.list.text({fold.max.x, floor(titleRect.center().y - m_layout.size().y * 0.5f)}, m_layout, front ? m_style.text : m_style.textDim);
        if (fitWidth) w.content.x = max(w.content.x, fold.width() * (desc.open ? 2.0f : 1.0f) + m_layout.size().x + m_style.windowPadding);
        w.list.popClip();
        w.list.popClip();
    }
    if (w.collapsed && desc.titleBar) return false;
    m_windowStack.back().contents = true;
    const f32 border = desc.background ? m_style.borderWidth : 0.0f;
    openWindowContents(w, {{w.rect.min.x + border, titleRect.max.y}, {w.rect.max.x - border, w.rect.max.y - border}}, true);
    return true;
}

void Context::endWindow() {
    if (m_windowStack.back().contents) closeWindowContents(*m_window, true);
    popWindow();
}

void Context::openWindowContents(Window& window, const Rect& body, bool scrolls) {
    const f32 pad = m_style.windowPadding;
    m_region = Region();
    m_region.scroll = scrolls ? window.id : 0;
    m_region.left = body.min.x + pad;
    m_region.right = body.max.x - pad;
    window.list.pushClip(body);
    m_bodies.push(body);
    const f32 offset = scrolls ? beginScrollRegion(window.id, body) : 0.0f;
    m_region.top = m_region.lineTop = m_region.lineBottom = body.min.y + pad - offset;
}

void Context::closeWindowContents(Window& window, bool scrolls) {
    const f32 pad = m_style.windowPadding, height = m_region.lineBottom - m_region.top + 2.0f * pad;
    const Rect body = m_bodies.back();
    m_bodies.pop();
    const f32 border = body.min.x - window.rect.min.x;
    window.content = {ceil(max(m_region.widest - m_region.left, 0.0f) + 2.0f * (pad + border)), ceil(height + (window.rect.max.y - body.max.y))};
    if (scrolls) endScrollRegion(window.id, body, height);
    window.list.popClip();
}

// --- Popups ------------------------------------------------------------------------------------------------------

i32 Context::popupIndex(Id id) const {
    for (u32 i = 0; i < m_popups.size(); ++i) {
        if (m_popups[i].id == id) return static_cast<i32>(i);
    }
    return -1;
}

void Context::closePopupsFrom(u32 index) {
    if (index >= m_popups.size()) return;
    if (m_popups[index].returnFocus != 0) m_focus = m_popups[index].returnFocus;
    m_popups.resize(index);
}

void Context::openPopupAt(Id id, Vec2 position, bool below, f32 width) {
    if (popupIndex(id) >= 0) return;
    // Those opened from the same place before give way
    closePopupsFrom(m_window && m_window->layer == Layer::Popup ? static_cast<u32>(popupIndex(m_window->id) + 1) : 0u);
    Popup popup;
    popup.id = id;
    popup.position = position;
    popup.below = below;
    popup.width = width;
    popup.opener = m_lastRect;
    popup.openedFrame = m_frame;
    popup.returnFocus = m_focus;
    m_popups.push(popup);
    for (const UniquePtr<Window>& w : m_windows) {
        if (w->id == id && w->layer == Layer::Popup) w->measured = false;
    }
}

void Context::openPopup(StringView name) {
    const bool pointer = m_mouse.x > kFar && !m_showFocus;
    openPopupAt(makeId(name), pointer ? m_mouse : Vec2{m_lastRect.min.x, m_lastRect.max.y}, false, 0.0f);
}

void Context::openPopupBelow(StringView name, f32 width) { openPopupAt(makeId(name), {m_lastRect.min.x, m_lastRect.max.y}, true, width); }

bool Context::beginPopup(StringView name) {
    const i32 index = popupIndex(makeId(name));
    return index >= 0 && beginFloating(m_popups[static_cast<u32>(index)], false, {}, 0.0f);
}

bool Context::beginModal(StringView title, f32 width) {
    const i32 index = popupIndex(makeId(title));
    return index >= 0 && beginFloating(m_popups[static_cast<u32>(index)], true, title, width * m_scale);
}

bool Context::beginFloating(Popup& popup, bool modal, StringView title, f32 width) {
    pushWindow();
    const u32 index = static_cast<u32>(popupIndex(popup.id));
    Window& w = findWindow(popup.id, Layer::Popup);
    if (w.frame + 1 != m_frame) w.measured = false;
    w.frame = m_frame;
    w.order = index;
    w.modal = modal;
    m_window = &w;
    m_ids.push(popup.id);
    m_windowStack.back().contents = true;

    const f32 gap = floor(2.0f * m_scale);
    Vec2 size{max(max(w.content.x, popup.width), 40.0f * m_scale), w.content.y + m_style.borderWidth}; // the content counts only the border below it
    if (modal) size.x = min(max(width, 0.0f), m_screen.x);
    size.y = min(size.y, m_screen.y - 2.0f * gap);
    Vec2 position = popup.position;
    if (modal) {
        position = (m_screen - size) * 0.5f;
    } else {
        if (popup.below) position.y += gap;
        if (position.y + size.y > m_screen.y - gap) {
            // Above what opened it, if there is more room
            const f32 above = popup.opener.min.y - gap;
            if (popup.below && above > m_screen.y - position.y) {
                size.y = min(size.y, above - gap);
                position.y = above - size.y;
            } else if (popup.below) {
                size.y = max(m_screen.y - gap - position.y, itemHeight());
            } else {
                position.y = max(m_screen.y - gap - size.y, gap);
            }
        }
        position.x = clamp(position.x, gap, max(m_screen.x - size.x - gap, gap));
    }
    w.rect = Rect::at(rounded(position), rounded(size));
    w.list.begin(m_atlas, {{0, 0}, m_screen});
    if (modal) w.list.fill({{0, 0}, m_screen}, m_style.veil);
    w.list.shadow(w.rect, m_style.shadow, m_style.shadowColor, m_style.windowRadius);
    w.list.box(w.rect, {.fill = m_style.popup, .border = m_style.border, .borderWidth = m_style.borderWidth, .radius = modal ? m_style.windowRadius : m_style.radius});
    const f32 border = m_style.borderWidth;
    openWindowContents(w, w.rect.grown(-border), true);
    if (!modal) {
        // Lists and menus sit closer to the edge
        const f32 closer = m_style.windowPadding - floor(4.0f * m_scale);
        m_region.left -= closer;
        m_region.right += closer;
    }
    if (popup.openedFrame == m_frame - 1 && m_showFocus) m_focusNext = true; // opened by key: on to its first widget
    if (modal && !title.empty()) {
        StringView shown;
        visibleId(title, shown);
        heading(shown);
    }
    return true;
}

void Context::endPopup() {
    Window& w = *m_window;
    closeWindowContents(w, true);
    popWindow();
}

void Context::closePopup() {
    if (!m_window || m_window->layer != Layer::Popup) return;
    const i32 index = popupIndex(m_window->id);
    if (index >= 0) closePopupsFrom(static_cast<u32>(index));
}

void Context::tooltip(StringView text) {
    if (!m_lastItem.hovered || m_active != 0 || m_hovered != m_lastId || m_time - m_hoverStart < static_cast<f64>(m_style.tooltipDelay)) return;
    m_layout.build(textStyle(), text, 340.0f * m_scale);
    f32 widest = 0.0f;
    for (const TextLayout::Line& line : m_layout.lines()) widest = max(widest, line.width);
    const Vec2 pad{8.0f * m_scale, 5.0f * m_scale}, size = Vec2{widest, m_layout.size().y} + pad * 2.0f;
    Vec2 position = m_mouse + Vec2{12.0f, 20.0f} * m_scale;
    if (position.y + size.y > m_screen.y) position.y = m_mouse.y - size.y - 6.0f * m_scale;
    position.x = clamp(position.x, 0.0f, max(m_screen.x - size.x, 0.0f));
    const Rect rect = Rect::at(rounded(position), rounded(size));
    m_foreground.shadow(rect, m_style.shadow * 0.6f, m_style.shadowColor, m_style.radius);
    m_foreground.box(rect, {.fill = m_style.popup, .border = m_style.border, .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    m_foreground.text(rect.min + pad, m_layout, m_style.text);
}

bool Context::beginContextMenu(StringView name) {
    if (m_lastItem.rightClicked) {
        openPopupAt(makeId(name), m_mouse, false, 0.0f);
        const i32 index = popupIndex(makeId(name));
        if (index >= 0) m_popups[static_cast<u32>(index)].menu = true;
    }
    return beginPopup(name);
}

// --- Drag and drop -----------------------------------------------------------------------------------------------

bool Context::dragSource(StringView kind, StringView data, StringView shown) {
    if (m_dragKind.empty() && !m_dragCancelled && m_active == m_lastId && m_active != 0 && m_down[0] && !m_touch) {
        const Vec2 moved = m_mouse - m_pressPosition;
        if (abs(moved.x) + abs(moved.y) > 6.0f * m_scale) {
            m_dragKind = kind;
            m_dragData = data;
            m_dragShown = shown;
            m_dragFrom = m_lastId;
        }
    }
    return m_dragFrom == m_lastId && m_dragFrom != 0;
}

bool Context::dropTarget(StringView kind, const Rect& rect, String& data) {
    if (m_dragKind != kind || m_dragCancelled || m_hoveredWindow != m_window || m_disabled > 0) return false;
    const Rect seen = m_window ? rect.intersected(m_window->list.clip()) : rect;
    if (!seen.contains(m_mouse) || (m_window && m_lastId == m_dragFrom && rect == m_lastRect)) return false;
    (m_window ? m_window->list : m_foreground).frame(seen, m_style.accent, 2.0f * m_scale, m_style.radius);
    if (!m_released[0]) return false;
    data = m_dragData;
    return true;
}

void Context::finishDragging() {
    if (m_dragKind.empty()) {
        if (!m_down[0]) m_dragCancelled = false;
        return;
    }
    if (m_released[0] || !m_down[0] || m_dragCancelled) {
        m_dragKind.clear();
        m_dragData.clear();
        m_dragShown.clear();
        m_dragFrom = 0;
        m_dragCancelled = m_dragCancelled && m_down[0];
        return;
    }
    const Vec2 size = measureText(textStyle(), m_dragShown), pad = m_style.itemPadding;
    const Rect box = Rect::at(m_mouse + Vec2{14.0f, 10.0f} * m_scale, size + pad * 2.0f);
    m_foreground.box(box, {.fill = m_style.popup.faded(0.9f), .border = m_style.accent, .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    m_foreground.text(box.min + pad, textStyle(), m_dragShown, m_style.text);
}

void Context::reveal(f32 top, f32 bottom) {
    Scroll* s = m_scrolls.find(m_region.scroll);
    if (!s) return;
    const f32 above = top - m_style.spacing - s->top, below = bottom + m_style.spacing - (s->top + s->view);
    if (above < 0.0f) s->target = s->offset + above;
    else if (below > 0.0f) s->target = s->offset + below;
}

// --- Layout ------------------------------------------------------------------------------------------------------

f32 Context::textHeight() const { return ceil(m_family.fonts[0]->metrics().lineHeight() * m_style.fontSize); }
f32 Context::itemHeight() const { return textHeight() + 2.0f * m_style.itemPadding.y; }

DrawList& Context::windowList() {
    NT_ASSERT(m_window, "only between beginWindow and endWindow");
    return m_window->list;
}

void Context::newLine() {
    Region& r = m_region;
    if (!r.first) r.lineTop = r.lineBottom + m_style.spacing;
    r.first = false;
    r.lineBottom = r.lineTop;
}

Rect Context::place(Vec2 size, bool fills, f32 smallest) {
    m_fieldLeft = -1.0f;
    NT_ASSERT(m_window, "widgets go between beginWindow and endWindow");
    Region& r = m_region;
    f32 x = 0.0f, width = size.x;
    if (r.cells > 0) {
        if (r.cell == 0) newLine();
        x = r.left + r.indent + r.cellLeft[r.cell];
        width = fills ? r.cellWidth[r.cell] : min(size.x, r.cellWidth[r.cell]);
        r.widest = max(r.widest, x + (fills ? min(smallest, width) : size.x));
        if (++r.cell == r.cells) r.cells = r.cell = 0;
    } else {
        if (r.sameLine) {
            x = r.lastRight + r.sameLineSpacing;
        } else {
            newLine();
            x = r.left + r.indent;
        }
        if (r.nextWidth > 0.0f) width = r.nextWidth;
        else if (fills) width = max(r.right - x, smallest);
        r.widest = max(r.widest, x + (fills && r.nextWidth <= 0.0f ? smallest : width));
    }
    r.nextWidth = 0.0f;
    r.sameLine = false;
    const Rect rect = Rect::at({floor(x), r.lineTop}, {floor(width + 0.5f), ceil(size.y)});
    r.lineBottom = max(r.lineBottom, rect.max.y);
    r.lastRight = rect.max.x;
    return rect;
}

Rect Context::allocate(Vec2 size) {
    const Rect rect = place(size, size.x <= 0.0f, 40.0f * m_scale);
    m_lastRect = rect;
    m_lastItem = {};
    return rect;
}

Response Context::interact(StringView id, const Rect& rect, bool focusable) { return interactId(makeId(id), rect, focusable); }

void Context::sameLine(f32 spacing) {
    m_region.sameLine = !m_region.first;
    m_region.sameLineSpacing = spacing < 0.0f ? m_style.spacing : spacing * m_scale;
}

void Context::row(Span<const f32> widths) {
    Region& r = m_region;
    const u32 count = min(static_cast<u32>(widths.size()), Region::kMaxCells);
    if (count == 0) return;
    f32 fixed = m_style.spacing * static_cast<f32>(count - 1), shares = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        if (widths[i] > 1.0f) fixed += widths[i] * m_scale;
        else shares += widths[i];
    }
    const f32 rest = max(r.right - r.left - r.indent - fixed, 0.0f);
    f32 x = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        const f32 width = widths[i] > 1.0f ? widths[i] * m_scale : shares > 0.0f ? rest * widths[i] / shares : 0.0f;
        r.cellLeft[i] = floor(x + 0.5f);
        r.cellWidth[i] = floor(x + width + 0.5f) - r.cellLeft[i];
        x += width + m_style.spacing;
    }
    r.cells = count;
    r.cell = 0;
    r.sameLine = false;
}

void Context::row(u32 count) {
    f32 widths[Region::kMaxCells];
    count = min(count, Region::kMaxCells);
    for (u32 i = 0; i < count; ++i) widths[i] = 1.0f;
    row({widths, count});
}

void Context::nextWidth(f32 width) { m_region.nextWidth = width <= 1.0f ? floor(availableWidth() * width) : width * m_scale; }

f32 Context::availableWidth() const {
    const Region& r = m_region;
    if (r.cells > 0) return r.cellWidth[r.cell];
    return max(r.right - (r.sameLine ? r.lastRight + r.sameLineSpacing : r.left + r.indent), 0.0f);
}

f32 Context::remainingHeight() const {
    const f32 top = m_region.first ? m_region.lineTop : m_region.lineBottom + m_style.spacing;
    return max(m_bodies.back().max.y - m_style.windowPadding - top, 0.0f);
}

void Context::space(f32 height) {
    newLine();
    m_region.lineBottom = m_region.lineTop + floor(height * m_scale);
}

void Context::separator() {
    const Rect rect = place({0.0f, floor(5.0f * m_scale)}, true);
    windowList().fill(Rect::at({rect.min.x, floor(rect.center().y)}, {rect.width(), m_style.borderWidth}), m_style.border);
}

void Context::indent() { m_region.indent += m_style.indent; }
void Context::unindent() { m_region.indent = max(m_region.indent - m_style.indent, 0.0f); }

// --- Scrolling ---------------------------------------------------------------------------------------------------

f32 Context::beginScrollRegion(Id id, const Rect& view) {
    Scroll& s = m_scrolls[id];
    if (s.frame + 1 < m_frame) s.offset = s.target = min(s.target, s.most());
    s.frame = m_frame;
    s.view = view.height();
    s.top = view.min.y;
    if (s.most() > 0.0f) {
        m_region.right -= m_style.scrollbar;
        if (m_hoveredWindow == m_window && view.intersected(m_window->list.clip()).contains(m_mouse)) m_nextWheelScroll = id;
    }
    return floor(s.offset + 0.5f);
}

void Context::endScrollRegion(Id id, const Rect& view, f32 contentHeight) {
    Scroll& s = m_scrolls[id];
    s.content = contentHeight;
    if (s.most() < 1.0f) {
        s.content = min(s.content, s.view);
        return;
    }
    const f32 inset = floor(2.0f * m_scale), wide = m_style.scrollbar - inset;
    const Rect track{{view.max.x - wide - inset, view.min.y + inset}, {view.max.x - inset, view.max.y - inset}};
    const f32 size = max(track.height() * s.view / s.content, min(24.0f * m_scale, track.height())), room = track.height() - size;
    const Id bar = combine(id, "#scrollbar");
    const Response r = interactId(bar, track.grown(inset), false, true);
    const f32 at = s.most() > 0.0f ? s.offset / s.most() * room : 0.0f;
    if (r.pressed) {
        const f32 local = m_mouse.y - track.min.y - at;
        m_grab.y = local >= 0.0f && local < size ? local : size * 0.5f; // beside the thumb: puts its middle there
    }
    if (r.held && room > 0.0f) {
        s.offset = s.target = clamp((m_mouse.y - track.min.y - m_grab.y) / room, 0.0f, 1.0f) * s.most();
        s.speed = 0.0f;
    }
    const f32 top = floor(track.min.y + s.offset / s.most() * room);
    m_window->list.fill(Rect::at({track.min.x, top}, {wide, size}), r.held ? m_style.accent : r.hovered ? m_style.textDim : m_style.border, wide * 0.5f);
}

void Context::beginScroll(StringView name, f32 height) {
    const Id id = makeId(name);
    f32 pixels = height * m_scale;
    if (pixels <= 0.0f) {
        const f32 top = m_region.first ? m_region.lineTop : m_region.lineBottom + m_style.spacing;
        pixels = max(m_bodies.back().max.y - m_style.windowPadding - top, itemHeight() * 2.0f);
    }
    const Rect view = place({0.0f, pixels}, true, 80.0f * m_scale);
    windowList().box(view, {.fill = m_style.field.faded(0.5f), .border = m_style.border, .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    m_regionStack.push(m_region);
    const f32 pad = floor(5.0f * m_scale);
    m_region = Region();
    m_region.scroll = id;
    m_region.left = view.min.x + pad;
    m_region.right = view.max.x - pad;
    const f32 offset = beginScrollRegion(id, view);
    m_region.top = m_region.lineTop = m_region.lineBottom = view.min.y + pad - offset;
    windowList().pushClip(view.grown(-m_style.borderWidth));
    m_bodies.push(view);
    m_ids.push(id);
}

void Context::endScroll() {
    const f32 pad = floor(5.0f * m_scale);
    const Rect view = m_bodies.back();
    const Id id = m_ids.back();
    m_ids.pop();
    m_bodies.pop();
    endScrollRegion(id, view, m_region.lineBottom - m_region.top + 2.0f * pad);
    windowList().popClip();
    m_region = m_regionStack.back();
    m_regionStack.pop();
}

void Context::scrollToEnd() {
    if (Scroll* s = m_scrolls.find(m_region.scroll)) s->toEnd = true;
}

bool Context::scrolledToEnd() const {
    const Scroll* s = m_scrolls.find(m_region.scroll);
    return !s || s->target >= s->most() - 1.0f;
}

RowRange Context::beginRows(u32 count, f32 rowHeight) {
    const f32 height = rowHeight > 0.0f ? ceil(rowHeight) : itemHeight();
    const bool table = !m_tables.empty() && !m_tables.back().inCell; // its rows touch
    const f32 step = height + (table ? 0.0f : m_style.spacing);
    if (table) m_region.lineTop = m_region.lineBottom;
    else newLine();
    const f32 start = m_region.lineTop;
    m_rowStack.push({start, static_cast<f32>(count) * step});
    const Rect& clip = windowList().clip();
    RowRange range;
    range.begin = min(static_cast<u32>(max((clip.min.y - start) / step, 0.0f)), count);
    range.end = min(static_cast<u32>(max((clip.max.y - start) / step + 1.0f, 0.0f)), count);
    if (range.end < range.begin) range.end = range.begin;
    m_region.lineTop = m_region.lineBottom = start + static_cast<f32>(range.begin) * step;
    m_region.first = true;
    return range;
}

void Context::endRows() {
    const Vec2 rows = m_rowStack.back();
    m_rowStack.pop();
    m_region.lineTop = m_region.lineBottom = max(rows.x + rows.y - (!m_tables.empty() && !m_tables.back().inCell ? 0.0f : m_style.spacing), rows.x);
    m_region.first = false;
}

// --- Items -------------------------------------------------------------------------------------------------------

Response Context::interactId(Id id, const Rect& rect, bool focusable, bool keepsTouch) {
    Response r;
    m_lastId = id;
    m_lastRect = rect;
    m_lastItem = {};
    if (m_disabled > 0 || !m_window) {
        if (m_active == id) m_active = 0;
        return r;
    }
    const bool over = m_hoveredWindow == m_window && rect.intersected(m_window->list.clip()).contains(m_mouse) && (m_active == 0 || m_active == id) && m_touchScroll == 0;
    if (over) {
        r.hovered = true;
        m_hoverSeen = true;
        if (m_hovered != id) {
            m_hovered = id;
            m_hoverStart = m_time;
        }
        r.rightClicked = m_pressed[1];
        if (m_pressed[0] && m_active == 0) {
            m_active = id;
            m_activeKeepsTouch = keepsTouch;
            m_grab = m_mouse - rect.min;
            r.pressed = true;
            r.doubleClicked = m_double;
            m_pressed[0] = false; // taken
            if (focusable) m_focus = id;
        }
    }
    if (m_active == id) {
        m_activeSeen = true;
        r.held = m_down[0];
        if (m_released[0]) {
            r.clicked = over && m_dragFrom != id;
            m_active = 0;
        }
    }
    if (focusable) {
        m_items.push({id, m_window->id, m_region.scroll, rect});
        if (m_fieldLeft >= 0.0f) m_items.back().rect.min.x = min(m_fieldLeft, rect.min.x); // a field is as wide as with its label
        m_fieldLeft = -1.0f;
        if (m_focusNext) {
            m_focusNext = false;
            m_focus = id;
        }
        if (m_focus == id) {
            m_focusSeen = true;
            r.focused = m_showFocus;
            const Id scope = m_popups.empty() ? m_window->id : m_popups.back().id;
            if (m_activate && m_window->id == scope) {
                m_activate = false;
                m_showFocus = true;
                r.clicked = true;
            }
        }
    }
    m_lastItem = r;
    return r;
}

f32 Context::takeStep(Id id) {
    if (m_focus != id || !m_showFocus || m_moveX == 0 || m_disabled > 0) return 0.0f;
    const f32 step = static_cast<f32>(m_moveX);
    m_moveX = 0;
    return step;
}

void Context::drawFocus(Id id, const Rect& rect) {
    if (m_focus == id && m_showFocus && m_disabled == 0) m_window->list.frame(rect.grown(2.0f * m_scale), m_style.focus, 2.0f * m_scale, m_style.radius + 2.0f * m_scale);
}

void Context::drawText(const Rect& rect, StringView text, Color color, TextAlign align) {
    DrawList& list = m_window->list;
    if (!rect.overlaps(list.clip())) return;
    m_layout.build(textStyle(), text);
    const f32 wide = m_layout.size().x;
    const f32 x = align == TextAlign::Left || wide > rect.width() ? rect.min.x : align == TextAlign::Center ? rect.min.x + (rect.width() - wide) * 0.5f : rect.max.x - wide;
    const Vec2 position{floor(x), floor(rect.center().y - m_layout.size().y * 0.5f + 0.5f)};
    const bool cut = wide > rect.width() + 0.5f;
    if (cut) list.pushClip(rect);
    list.text(position, m_layout, dimmed(color));
    if (cut) list.popClip();
}

void Context::drawArrow(Vec2 c, f32 s, u32 direction, Color color) {
    constexpr Vec2 kAhead[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    const Vec2 a = kAhead[direction & 3] * s, side = Vec2{-a.y, a.x} * 1.7f;
    const Vec2 points[] = {c - a + side, c + a, c - a - side};
    m_window->list.lines(points, dimmed(color), 1.6f * m_scale);
}

void Context::drawCheck(const Rect& box, Color color) {
    const Vec2 p = box.min, s = box.size();
    const Vec2 points[] = {p + s * Vec2{0.23f, 0.52f}, p + s * Vec2{0.42f, 0.72f}, p + s * Vec2{0.78f, 0.28f}};
    m_window->list.lines(points, dimmed(color), 2.0f * m_scale);
}

} // namespace nt::ui
