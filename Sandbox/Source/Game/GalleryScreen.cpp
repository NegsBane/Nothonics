#include <Game/GalleryScreen.h>

#include <Game/Look.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace look;
using ui::Color, ui::Rect;

namespace {

// In units, which are pixels on a display at 100%
constexpr f32 kMargin = 24.0f, kHeader = 54.0f, kFooter = 34.0f, kGap = 12.0f;
constexpr f32 kLeastBeside = 700.0f; // narrower than this, the view goes above the lists
constexpr f32 kSwitchHigh = 26.0f, kSwitchGap = 6.0f, kStep = 30.0f, kStepText = 76.0f, kInfoPad = 14.0f;
constexpr f32 kTurnsBy = 0.35f;      // of the turntable, radians per second
constexpr Color kBack = Color::hex(0x0E1018); // of the window, behind the panels

const char* const kPartNames[] = {"5 Outside", "5 With rooms", "5 From afar"};
const char* const kStyleNames[render::kArtStyles] = {"6 Realistic", "6 Anime", "6 Pixel art"};

// 12345 -> "12,345"
String counted(u32 number) {
    String digits = String::format("%u", number), out;
    for (u32 i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out.append(',');
        out.append(digits[i]);
    }
    return out;
}

} // namespace

GalleryScreen::GalleryScreen() {
    const char* pack = "";
    for (u32 g = 0; g < m_catalog.groups(); ++g) {
        const GalleryGroup& group = m_catalog.group(g);
        if (group.pack.view() != StringView(pack)) m_groups.heading(group.pack.view());
        pack = group.pack.cStr();
        m_groups.add(group.name.view(), String::format("%u", group.items.size()).view());
    }
    m_shown.place = {0, 0};
    fillNames();
}

void GalleryScreen::fillNames() {
    m_names.clear();
    if (m_shown.place.group >= m_catalog.groups()) return;
    for (const GalleryItem& one : m_catalog.group(m_shown.place.group).items) {
        m_names.add(one.name.view(), one.versions > 1 ? String::format("\xC3\x97%u", one.versions).view() : StringView()); // "×4": four versions
    }
}

// --- What is shown --------------------------------------------------------------------------------------------------------

void GalleryScreen::show(Place place, u32 version) {
    if (place.group >= m_catalog.groups() || place.item >= m_catalog.group(place.group).items.size()) return;
    const bool group = place.group != m_shown.place.group;
    m_shown.place = place;
    m_shown.version = clamp(version, 1u, m_catalog.item(place).versions);
    m_shown.part = Part::Outside;
    if (group) fillNames();
    m_groups.select(place.group);
    m_names.select(place.item);
}

void GalleryScreen::stepVersion(i32 by) { m_shown.version = sandbox::stepVersion(m_shown.version, by, item().versions); }

void GalleryScreen::stepGroup(i32 by) {
    const i32 count = static_cast<i32>(m_catalog.groups());
    show({static_cast<u32>(((static_cast<i32>(m_shown.place.group) + by) % count + count) % count), 0});
}

void GalleryScreen::find(char letter) {
    if (m_typedAge > kTypingPause) m_typed.clear();
    m_typedAge = 0.0f;
    m_typed.append(letter);
    // More letters of the one that is chosen, or another one
    if (m_typed.size() > 1) {
        if (const Place place = m_catalog.findStart(m_typed.view(), m_shown.place, false); place.found()) {
            if (place != m_shown.place) show(place);
            return;
        }
    }
    // The first letter, also of something new: the same again goes on to the next one
    m_typed.clear();
    m_typed.append(letter);
    if (const Place place = m_catalog.findStart(m_typed.view(), m_shown.place, true); place.found() && place != m_shown.place) show(place);
}

void GalleryScreen::resetView() {
    const OrbitCamera fresh;
    camera.yaw = fresh.yaw, camera.pitch = fresh.pitch;
    if (!m_bounds.isEmpty() && m_aspect > 0.0f) camera.frame(m_bounds, kFovY, m_aspect), camera.zoom(closer);
    m_moved = false;
}

void GalleryScreen::grab() { turns = false; }

Vec3 GalleryScreen::personFeet(const Aabb& bounds) { return bounds.isEmpty() ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{bounds.max.x + 0.3f + kPersonWide * 0.5f, 0.0f, bounds.center().z}; }

Aabb GalleryScreen::withPerson(const Aabb& bounds) {
    if (bounds.isEmpty()) return bounds;
    Aabb both = bounds;
    const Vec3 feet = personFeet(bounds);
    both.expand(feet - Vec3{kPersonWide * 0.5f, 0.0f, kPersonWide * 0.5f});
    both.expand(feet + Vec3{kPersonWide * 0.5f, kPersonHigh, kPersonWide * 0.5f});
    return both;
}

const char* GalleryScreen::switchName(u32 which) const {
    switch (which) {
    case kGrid: return "1 Grid";
    case kPerson: return "2 Person";
    case kTurn: return "3 Turn";
    case kSky: return "4 Sky";
    case kPart: return kPartNames[static_cast<u32>(m_shown.part)];
    case kStyle: return kStyleNames[static_cast<u32>(artStyle)];
    default: return "0 Reset view";
    }
}

bool GalleryScreen::switchOn(u32 which) const {
    switch (which) {
    case kGrid: return grid;
    case kPerson: return person;
    case kTurn: return turns;
    case kSky: return sky;
    case kPart: return m_shown.part != Part::Outside;
    case kStyle: return artStyle != render::ArtStyle::Realistic;
    default: return false;
    }
}

void GalleryScreen::toggle(u32 which) {
    switch (which) {
    case kGrid: grid = !grid; break;
    case kPerson: person = !person; break;
    case kTurn: turns = !turns; break;
    case kSky: sky = !sky; break;
    case kPart: // the next one that there is
        if (m_shown.part == Part::Outside) m_shown.part = m_hasRooms ? Part::WithRooms : m_hasFar ? Part::Far : Part::Outside;
        else if (m_shown.part == Part::WithRooms) m_shown.part = m_hasFar ? Part::Far : Part::Outside;
        else m_shown.part = Part::Outside;
        break;
    case kStyle: artStyle = static_cast<render::ArtStyle>((static_cast<u32>(artStyle) + 1) % render::kArtStyles); break;
    default: resetView(); break;
    }
}

// --- What the player does -------------------------------------------------------------------------------------------------

void GalleryScreen::key(const platform::KeyEvent& event) {
    using platform::Key;
    const Key pressed = event.key;
    if (event.modifiers & (platform::kModifierAlt | platform::kModifierSuper)) return;
    const bool shift = event.modifiers & platform::kModifierShift, control = event.modifiers & platform::kModifierControl;
    if (pressed == Key::Left || pressed == Key::Right || pressed == Key::Up || pressed == Key::Down) {
        const f32 x = pressed == Key::Left ? -1.0f : pressed == Key::Right ? 1.0f : 0.0f, y = pressed == Key::Up ? 1.0f : pressed == Key::Down ? -1.0f : 0.0f;
        if (shift) camera.orbit(x * 0.15f, y * 0.15f), grab();
        else if (control) camera.pan({-x * 0.06f, y * 0.06f}), m_moved = true, grab();
        else if (x != 0.0f) stepVersion(x > 0.0f ? 1 : -1);
        else (void)m_names.key(pressed);
        return;
    }
    if (control) return;
    if (m_names.key(pressed)) return; // Page Up, Page Down, Home, End
    switch (pressed) {
    case Key::Tab: stepGroup(shift ? -1 : 1); break;
    case Key::Equals:
    case Key::NumpadAdd: camera.zoom(1.0f), m_moved = true; break;
    case Key::Minus:
    case Key::NumpadSubtract: camera.zoom(-1.0f), m_moved = true; break;
    default: break;
    }
    if (event.repeat) return;
    switch (pressed) {
    case Key::Space: toggle(kTurn); break;
    case Key::Num1: toggle(kGrid); break;
    case Key::Num2: toggle(kPerson); break;
    case Key::Num3: toggle(kTurn); break;
    case Key::Num4: toggle(kSky); break;
    case Key::Num5: toggle(kPart); break;
    case Key::Num6: toggle(kStyle); break;
    case Key::Num0: toggle(kReset); break;
    default:
        if (pressed >= Key::A && pressed <= Key::Z) find(static_cast<char>('a' + (static_cast<u32>(pressed) - static_cast<u32>(Key::A))));
        break;
    }
}

void GalleryScreen::press(Vec2 at, platform::MouseButton button, bool shift, bool finger) {
    using platform::MouseButton;
    m_mouse = at, m_mouseKnown = !finger;
    if (button == MouseButton::Left) {
        m_groups.press(at, finger);
        m_names.press(at, finger);
        for (u32 i = 0; i < kSwitches; ++i) {
            if (m_switches[i].contains(at)) return toggle(i);
        }
        if (item().versions > 1 && (m_steps[0].contains(at) || m_steps[1].contains(at))) return stepVersion(m_steps[1].contains(at) ? 1 : -1);
    }
    if (!m_view.contains(at)) return;
    if (button == MouseButton::Left && !shift) {
        // The second click of two puts the view back
        if (m_clickAge < kDoubleClick && length(at - m_clickAt) < 6.0f * m_unit) {
            m_clickAge = 10.0f;
            return resetView();
        }
        m_clickAt = at, m_clickAge = 0.0f;
        m_drag = Drag::Turn;
        grab();
    } else if (button == MouseButton::Left || button == MouseButton::Right || button == MouseButton::Middle) {
        m_drag = Drag::Move;
        grab();
    }
}

void GalleryScreen::moveTo(Vec2 to) {
    const Vec2 by = (to - m_mouse) / max(m_view.height(), 1.0f); // in heights of the view
    m_mouse = to;
    m_groups.move(to);
    m_names.move(to);
    // The model follows the hand: the camera goes the other way around it, and over it when the hand comes down
    if (m_drag == Drag::Turn) camera.orbit(-by.x * kPi, by.y * kPi);
    else if (m_drag == Drag::Move) camera.pan(by), m_moved = true;
}

void GalleryScreen::release() {
    m_drag = Drag::None;
    m_groups.release();
    m_names.release();
}

void GalleryScreen::onEvent(const platform::Event& event) {
    using platform::EventType;
    switch (event.type) {
    case EventType::KeyDown: key(event.key); break;
    case EventType::MouseMove:
        moveTo({static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)});
        m_mouseKnown = true;
        break;
    case EventType::MouseButtonDown:
        press({static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)}, event.mouseButton.button, event.mouseButton.modifiers & platform::kModifierShift, false);
        break;
    case EventType::MouseButtonUp: release(); break;
    case EventType::MouseWheel:
        if (m_mouseKnown && m_groups.panel().contains(m_mouse)) m_groups.wheel(event.mouseWheel.delta);
        else if (m_mouseKnown && m_names.panel().contains(m_mouse)) m_names.wheel(event.mouseWheel.delta);
        else if (!m_mouseKnown || m_view.contains(m_mouse)) camera.zoom(event.mouseWheel.delta), m_moved = true;
        break;
    case EventType::FocusLost:
        m_drag = Drag::None, m_touching = false;
        m_groups.leave(), m_names.leave();
        break;
    case EventType::TouchBegin:
        if (m_touching) break;
        m_touching = true, m_finger = event.touch.id;
        press({event.touch.x, event.touch.y}, platform::MouseButton::Left, false, true);
        break;
    case EventType::TouchMove:
        if (m_touching && event.touch.id == m_finger) moveTo({event.touch.x, event.touch.y});
        break;
    case EventType::TouchEnd:
    case EventType::TouchCancel:
        if (!m_touching || event.touch.id != m_finger) break;
        m_touching = false;
        release();
        break;
    default: break;
    }
    // What the lists have chosen
    if (m_groups.selected() != m_shown.place.group) show({m_groups.selected(), 0});
    else if (m_names.selected() != m_shown.place.item) show({m_shown.place.group, m_names.selected()});
}

// --- Where everything is --------------------------------------------------------------------------------------------------

void GalleryScreen::arrange(ui::Context& ui, Vec2 extent, const Facts& facts) {
    const bool part = facts.hasRooms || facts.hasFar;
    m_hasRooms = facts.hasRooms, m_hasFar = facts.hasFar;
    if (extent == m_extent && ui.scale() == m_scale && part == m_arrangedPart) return;
    m_extent = extent, m_scale = ui.scale(), m_arrangedPart = part;
    // Larger on large windows, as the start screen
    m_unit = m_scale * clamp(min(extent.x / (1280.0f * m_scale), extent.y / (720.0f * m_scale)), 1.0f, 1.6f);
    const f32 u = m_unit;
    m_margin = min(kMargin * u, extent.x * 0.04f);
    const f32 top = min(kHeader * u, extent.y * 0.16f), bottom = max(extent.y - min(kFooter * u, extent.y * 0.12f), top + 1.0f);
    const f32 left = m_margin, right = max(extent.x - m_margin, left + 1.0f), gap = min(kGap * u, extent.x * 0.03f);
    m_stacked = right - left < kLeastBeside * u;
    Rect groups, names;
    if (m_stacked) {
        m_panel = {{left, top}, {right, top + (bottom - top) * 0.56f}};
        const f32 below = min(m_panel.max.y + gap, bottom - 1.0f);
        groups = {{left, below}, {left + (right - left - gap) * 0.42f, bottom}};
        names = {{groups.max.x + gap, below}, {right, bottom}};
    } else {
        const f32 all = right - left;
        groups = {{left, top}, {left + clamp(all * 0.16f, 140.0f * u, 200.0f * u), bottom}};
        names = {{groups.max.x + gap, top}, {groups.max.x + gap + clamp(all * 0.21f, 170.0f * u, 260.0f * u), bottom}};
        m_panel = {{names.max.x + gap, top}, {right, bottom}};
    }
    m_groups.place(groups, u);
    m_names.place(names, u);

    // The view, and below it what is known about the model
    const f32 high = min((m_stacked ? 68.0f : 88.0f) * u, m_panel.height() * 0.4f);
    m_info = {{m_panel.min.x, m_panel.max.y - high}, m_panel.max};
    m_view = {m_panel.min, {m_panel.max.x, max(m_info.min.y - gap, m_panel.min.y + 1.0f)}};
    const f32 pad = min(kInfoPad * u, m_info.width() * 0.05f), step = min(kStep * u, high * 0.5f);
    m_steps[1] = Rect::at({m_info.max.x - pad - step, m_info.center().y - step * 0.5f}, {step, step});
    m_steps[0] = m_steps[1].moved({-(step + kStepText * u), 0});

    // The switches, in rows at the top of the view
    const f32 inset = 8.0f * u;
    Vec2 at = m_view.min + Vec2{inset};
    for (u32 i = 0; i < kSwitches; ++i) {
        m_switches[i] = {};
        if (i == kPart && !part) continue;
        f32 wide = ui::measureText(textStyle(ui, 12.5f * u), switchName(i)).x;
        if (i == kPart) {
            for (const char* const name : kPartNames) wide = max(wide, ui::measureText(textStyle(ui, 12.5f * u), name).x);
        } else if (i == kStyle) {
            for (const char* const name : kStyleNames) wide = max(wide, ui::measureText(textStyle(ui, 12.5f * u), name).x);
        }
        wide += 18.0f * u;
        if (at.x + wide > m_view.max.x - inset && at.x > m_view.min.x + inset) at = {m_view.min.x + inset, at.y + (kSwitchHigh + kSwitchGap) * u};
        m_switches[i] = Rect::at(at, {wide, kSwitchHigh * u});
        at.x += wide + kSwitchGap * u;
    }
}

// --- What it looks like ---------------------------------------------------------------------------------------------------

void GalleryScreen::draw(ui::Context& ui, Vec2 extent, f32 deltaSeconds, const Facts& facts) {
    if (extent.x < 1.0f || extent.y < 1.0f) return;
    arrange(ui, extent, facts);
    m_typedAge += deltaSeconds, m_clickAge += deltaSeconds;
    if (m_shown.part == Part::WithRooms && !facts.hasRooms) m_shown.part = Part::Outside;
    if (m_shown.part == Part::Far && !facts.hasFar) m_shown.part = Part::Outside;

    // The camera: a new model is all in the picture, and stays so when the window changes, until the player says otherwise
    const f32 aspect = m_view.width() / max(m_view.height(), 1.0f);
    const Aabb whole = person ? withPerson(facts.bounds) : facts.bounds;
    const bool other = !whole.isEmpty() && (m_bounds.isEmpty() || whole.min != m_bounds.min || whole.max != m_bounds.max);
    if (other || (!m_bounds.isEmpty() && aspect != m_aspect && !m_moved)) {
        if (other) m_bounds = whole;
        m_aspect = aspect;
        camera.frame(m_bounds, kFovY, aspect);
        camera.zoom(closer);
        m_moved = false;
    }
    if (turns && m_drag == Drag::None) camera.orbit(kTurnsBy * deltaSeconds, 0.0f);

    ui::DrawList& list = ui.background();
    const f32 u = m_unit, line = max(u, 1.0f);
    const GalleryGroup& group = m_catalog.group(m_shown.place.group);
    const GalleryItem& what = item();

    // Above: what this is, and what is being typed
    const f32 header = m_groups.panel().min.y < m_panel.min.y ? m_groups.panel().min.y : m_panel.min.y;
    const ui::TextStyle title = textStyle(ui, min(24.0f * u, header * 0.6f));
    const Vec2 titleNeeds = ui::measureText(title, "Gallery");
    list.text({m_margin, floor((header - titleNeeds.y) * 0.5f)}, title, "Gallery", kBright);
    const ui::TextStyle beside = textStyle(ui, 13.0f * u);
    const String count = !typed().empty() ? String::format("Find: %s", m_typed.cStr()) : String::format("%u models in %u packs", m_catalog.models(), m_catalog.packs());
    if (const Vec2 needs = ui::measureText(beside, count.view()); m_margin + titleNeeds.x + 16.0f * u + needs.x < extent.x - m_margin) {
        list.text({m_margin + titleNeeds.x + 16.0f * u, floor((header - needs.y) * 0.5f + 3.0f * u)}, beside, count.view(), typed().empty() ? kMuted : kAccent);
    }

    m_groups.draw(ui, deltaSeconds);
    m_names.draw(ui, deltaSeconds);

    // The view: the model is drawn below this, so only its border, with round corners over the picture's square ones
    const f32 round = 8.0f * u, mask = 3.0f * u;
    list.box(m_view.grown(mask), {.border = kBack, .borderWidth = mask + line, .radius = round + mask});
    list.frame(m_view, kEdge, line, round);
    const bool known = m_mouseKnown && !m_touching && m_drag == Drag::None;
    for (u32 i = 0; i < kSwitches; ++i) {
        const Rect& box = m_switches[i];
        if (box.empty()) continue;
        const bool on = switchOn(i), over = known && box.contains(m_mouse);
        list.box(box, {.fill = (on ? kChosen : over ? kHover : kPanel).faded(0.92f), .border = on ? kBar : kEdge, .borderWidth = line, .radius = 6.0f * u});
        const ui::TextStyle style = textStyle(ui, 12.5f * u);
        const Vec2 needs = ui::measureText(style, switchName(i));
        list.text({floor(box.center().x - needs.x * 0.5f), floor(box.center().y - needs.y * 0.5f)}, style, switchName(i), on ? kAccent : kSoft);
    }
    if (facts.state != Facts::State::Ready) {
        const bool failed = facts.state == Facts::State::Failed;
        const StringView words = failed ? StringView("This model could not be read.") : StringView("Loading ...");
        const ui::TextStyle style = textStyle(ui, 15.0f * u);
        const Vec2 needs = ui::measureText(style, words);
        const Rect plate = Rect::at({floor(m_view.center().x - needs.x * 0.5f - 12.0f * u), floor(m_view.max.y - needs.y - 26.0f * u)}, {needs.x + 24.0f * u, needs.y + 12.0f * u});
        if (plate.min.x > m_view.min.x && plate.min.y > m_view.min.y) {
            list.box(plate, {.fill = kPanel.faded(0.92f), .border = kEdge, .borderWidth = line, .radius = 6.0f * u});
            list.text({plate.min.x + 12.0f * u, plate.min.y + 6.0f * u}, style, words, failed ? kAccent : kSoft);
        }
    }

    // Below it: what the model is
    list.box(m_info, {.fill = kPanel, .border = kEdge, .borderWidth = line, .radius = round});
    const f32 pad = m_steps[1].max.x < m_info.max.x ? m_info.max.x - m_steps[1].max.x : 0.0f, small = m_stacked ? 0.84f : 1.0f;
    const bool steps = what.versions > 1 && m_steps[0].min.x > m_info.min.x + pad + 60.0f * u;
    list.pushClip({m_info.min, {steps ? m_steps[0].min.x - 8.0f * u : m_info.max.x - pad, m_info.max.y}});
    const f32 x = m_info.min.x + pad;
    f32 y = m_info.min.y + min(pad, 11.0f * u) * small;
    list.text({x, y}, textStyle(ui, 12.5f * u * small), String::format("%s  \xC2\xB7  %s", group.pack.cStr(), group.name.cStr()).view(), kAccent);
    y += 18.0f * u * small;
    list.text({x, y}, textStyle(ui, 25.0f * u * small), what.name.view(), kBright);
    y += 34.0f * u * small;
    String about;
    if (const StringView named = m_catalog.versionName(m_shown.place, m_shown.version); !named.empty()) about.appendFormat("%s    ", String(named).cStr());
    if (!facts.bounds.isEmpty()) {
        const Vec3 size = facts.bounds.size();
        about.appendFormat(m_stacked ? "%.2f \xC3\x97 %.2f \xC3\x97 %.2f m" : "%.2f \xC3\x97 %.2f \xC3\x97 %.2f m wide, high, deep", static_cast<f64>(size.x), static_cast<f64>(size.y), static_cast<f64>(size.z));
    }
    if (facts.triangles > 0) about.appendFormat("    %s triangles", counted(facts.triangles).cStr());
    list.text({x, y}, textStyle(ui, 13.0f * u * small), about.view(), kMuted);
    list.popClip();
    if (steps) {
        const ui::TextStyle arrow = textStyle(ui, 16.0f * u), number = textStyle(ui, 13.0f * u);
        for (u32 i = 0; i < 2; ++i) {
            const bool over = known && m_steps[i].contains(m_mouse);
            list.box(m_steps[i], {.fill = over ? kChosen : kHover, .border = kEdge, .borderWidth = line, .radius = 6.0f * u});
            const char* const sign = i == 0 ? "<" : ">";
            const Vec2 needs = ui::measureText(arrow, sign);
            list.text({floor(m_steps[i].center().x - needs.x * 0.5f), floor(m_steps[i].center().y - needs.y * 0.5f)}, arrow, sign, kBright);
        }
        const String which = String::format("%u of %u", m_shown.version, what.versions);
        const Vec2 needs = ui::measureText(number, which.view());
        const f32 middle = (m_steps[0].max.x + m_steps[1].min.x) * 0.5f;
        list.text({floor(middle - needs.x * 0.5f), floor(m_steps[0].center().y - needs.y * 0.5f)}, number, which.view(), kSoft);
    }

    // At the bottom: the keys, in letters that fit
    const StringView keys = m_stacked ? StringView("Arrows: model, version     Tab: group     Drag: turn     Wheel: zoom     Esc: back")
                                      : StringView("Up, Down: model     Left, Right: version     Tab: group     Type a name: find     Drag: turn     Right drag: move     Wheel: zoom     Esc: back");
    const Vec2 needs = ui::measureText(textStyle(ui, 13.0f * u), keys);
    const f32 fit = min(1.0f, (extent.x - 2.0f * m_margin) / max(needs.x, 1.0f)), low = (max(m_panel.max.y, m_groups.panel().max.y) + extent.y) * 0.5f;
    list.text({floor((extent.x - needs.x * fit) * 0.5f), floor(low - needs.y * fit * 0.5f)}, textStyle(ui, 13.0f * u * fit), keys, kMuted);
}

} // namespace sandbox
