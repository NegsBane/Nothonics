#include <Nothonics/Creator/CreatorPanel.h>

#include <Nothonics/Customization/Chance.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::custom {

using ui::Color;
using ui::Rect;

namespace {

constexpr f32 kIcon = 26.0f;

// Whether there is something to choose about it
bool offers(const Feature& feature) { return feature.available && !(feature.kind == Kind::Choice && feature.options.size() < 2); }
bool offers(const Sheet& sheet, Name category, Name group) {
    for (const Feature& one : sheet.features) {
        if (one.category == category && (group.isEmpty() || one.group == group) && offers(one)) return true;
    }
    return false;
}
Name within(Name category, Name group) { return Name(String::format("%s/%s", category.cStr(), group.cStr()).view()); }

// The first of several things, where there is no room for all: "Tattoos" of "Tattoos and piercings", "Jaw" of "Jaw, chin and cheeks"
StringView shortly(StringView name, usize room) {
    if (name.size() <= room) return name;
    for (usize i = 1; i + 5 < name.size(); ++i) {
        if (name[i] == ',' || name.substr(i, 5) == " and ") return name.substr(0, i);
    }
    return name;
}

// "female" as "Female"
String capital(StringView text) {
    String out(text);
    if (!out.empty() && out[0u] >= 'a' && out[0u] <= 'z') out[0u] = static_cast<char>(out[0u] - 'a' + 'A');
    return out;
}
// Words inside a format for a number
void escape(String& out, StringView words) {
    for (usize i = 0; i < words.size(); ++i) {
        if (words[i] == '%') out.append('%');
        out.append(words[i]);
    }
}
// "183 cm", "+35  Broad shoulders", "Usual"
String numberFormat(const Feature& feature, f64 number) {
    String format;
    if (!feature.unit.empty() || feature.step >= 1.0) {
        format = "%.0f";
        if (!feature.unit.empty()) format.append(' '), escape(format, feature.unit);
        return format;
    }
    format = "%.2f";
    const StringView words = number < feature.number ? feature.low : number > feature.number ? feature.high : StringView();
    if (!words.empty()) format.append("  "), escape(format, words);
    return format;
}

} // namespace

bool CreatorPanel::icon(ui::Context& ui, StringView id, Icon which, StringView tip, bool on) {
    const Rect rect = ui.allocate({0.0f, max(ui.lastRect().height(), floor(20.0f * ui.scale()))});
    const ui::Response r = ui.interact(id, rect, true);
    ui.tooltip(tip);
    const ui::Style& style = ui.style();
    ui::DrawList& list = ui.windowList();
    const f32 s = ui.scale(), line = max(1.5f * s, 1.0f), h = floor(min(rect.width(), rect.height()) * 0.26f);
    const Vec2 c{floor(rect.center().x) + 0.5f, floor(rect.center().y) + 0.5f};
    if (r.hovered || r.held || on) list.fill(rect, r.held ? style.itemDown : r.hovered ? style.itemHot : style.item, style.radius);
    if (r.focused) list.frame(rect, style.focus, line, style.radius);
    const Color color = on ? style.warning : r.hovered ? style.text : style.textDim;
    const auto arc = [&](Vec2 middle, f32 radius, f32 from, f32 to) {
        Vec2 points[13];
        for (u32 i = 0; i < 13; ++i) {
            const f32 a = from + (to - from) * static_cast<f32>(i) / 12.0f;
            points[i] = middle + Vec2{cos(a), sin(a)} * radius;
        }
        list.lines(points, color, line);
    };
    switch (which) {
        case Icon::Reset:
            arc(c, h, -2.2f, 2.6f);
            list.line(c + Vec2{cos(-2.2f), sin(-2.2f)} * h, c + Vec2{-h * 1.35f, -h * 0.25f}, color, line);
            list.line(c + Vec2{cos(-2.2f), sin(-2.2f)} * h, c + Vec2{0.05f * h, -h * 0.45f}, color, line);
            break;
        case Icon::Lock:
            list.fill({c + Vec2{-h, -0.1f * h}, c + Vec2{h, 1.2f * h}}, color, line);
            arc(c + Vec2{on ? 0.0f : 0.55f * h, -0.15f * h}, h * 0.65f, -kPi, 0.0f);
            break;
        case Icon::Dice:
            list.frame({c - Vec2{h * 1.15f}, c + Vec2{h * 1.15f}}, color, line, 2.0f * s);
            for (i32 i = -1; i < 2; ++i) list.circle(c + Vec2{static_cast<f32>(i) * 0.5f * h}, max(1.3f * s, 1.0f), color);
            break;
        case Icon::Up:
        case Icon::Down: {
            const f32 y = which == Icon::Up ? -0.5f * h : 0.5f * h;
            list.line(c + Vec2{-h, -y}, c + Vec2{0.0f, y}, color, line), list.line(c + Vec2{0.0f, y}, c + Vec2{h, -y}, color, line);
            break;
        }
        case Icon::Previous:
        case Icon::Next: {
            const f32 x = which == Icon::Previous ? -0.5f * h : 0.5f * h;
            list.line(c + Vec2{-x, -h}, c + Vec2{x, 0.0f}, color, line), list.line(c + Vec2{x, 0.0f}, c + Vec2{-x, h}, color, line);
            break;
        }
        case Icon::Copy:
            list.frame({c + Vec2{-h, -h}, c + Vec2{0.4f * h, 0.4f * h}}, color, line), list.frame({c + Vec2{-0.4f * h, -0.4f * h}, c + Vec2{h, h}}, color, line);
            break;
        case Icon::Remove: list.line(c - Vec2{h * 0.8f}, c + Vec2{h * 0.8f}, color, line), list.line(c + Vec2{-h, h} * 0.8f, c + Vec2{h, -h} * 0.8f, color, line); break;
    }
    return r.clicked;
}

Rect CreatorPanel::rectOf(Name feature) const {
    for (const Place& one : m_placesBefore) {
        if (one.feature == feature) return one.rect;
    }
    return {};
}

void CreatorPanel::show(const Editor& editor, Name what) {
    if (what.view() == "presets") m_presetTab = presets;
    for (const Category& category : editor.catalog().categories()) {
        if (category.id == what) m_category = what, m_group = {}, m_presetTab = false;
        for (const Group& group : category.groups) {
            if (within(category.id, group.id) == what) m_category = category.id, m_group = group.id, m_presetTab = false;
        }
    }
    if (const u32 place = editor.catalog().find(what); place != kNoFeature) m_category = editor.sheet().features[place].category, m_group = editor.sheet().features[place].group, m_presetTab = false;
}

CreatorPanel::Asked CreatorPanel::draw(ui::Context& ui, Editor& editor, const ui::WindowDesc& desc) {
    Asked asked = Asked::Nothing;
    if (ui.beginWindow("Character", desc)) asked = contents(ui, editor);
    ui.endWindow();
    return asked;
}

CreatorPanel::Asked CreatorPanel::contents(ui::Context& ui, Editor& editor) {
    Asked asked = Asked::Nothing;
    m_placesBefore = move(m_places), m_places.clear();
    top(ui, editor, asked);
    tabs(ui, editor);
    ui.row(1u); // the last row may have had room for more
    const f32 foot = done.empty() ? 30.0f : 64.0f;
    ui.beginScroll(m_presetTab ? StringView("presets") : m_group.view(), max(ui.remainingHeight() / ui.scale() - foot, 80.0f));
    if (m_presetTab) presetTab(ui, editor);
    else {
        for (const Category& category : editor.catalog().categories()) {
            for (const Group& group : category.groups) {
                if (!(category.id == m_category) || !(group.id == m_group)) continue;
                groupHead(ui, editor, category, group);
                for (const Feature& one : editor.sheet().features) {
                    if (one.category == m_category && one.group == m_group && offers(one) && editor.traits().shown(one)) feature(ui, editor, one);
                }
            }
        }
    }
    ui.endScroll();
    message(ui, editor);
    if (!done.empty() && ui.primaryButton(done)) asked = Asked::Done;
    // All that happens until the mouse lets go is one step
    if (editor.dragging() && !ui.busy()) editor.end();
    return asked;
}

void CreatorPanel::top(ui::Context& ui, Editor& editor, Asked& asked) {
    const Array<Species>& all = editor.catalog().species();
    if (species && all.size() > 1) {
        if (ui.beginCombo("Species", editor.sheet().species->name)) {
            for (const Species& one : all) {
                if (ui.selectable(one.name, one.id == editor.config().species) && !(one.id == editor.config().species)) editor.become(one.id, editor.config().sex);
            }
            ui.endCombo();
        }
    }
    const Array<Name>& known = editor.sheet().species->sexes;
    if (sexes && known.size() > 1) {
        ui.row(known.size());
        for (const Name sex : known) {
            const String name = capital(sex.view());
            const bool now = sex == editor.config().sex;
            if ((now ? ui.primaryButton(name) : ui.button(name)) && !now) {
                editor.become(editor.config().species, sex);
                break; // the list is that of another species now
            }
        }
    }
    ui.row(files ? 6u : 4u);
    ui.beginDisabled(!editor.canUndo());
    if (ui.button("Undo")) editor.undo();
    if (editor.canUndo()) ui.tooltip(editor.undoName());
    ui.endDisabled();
    ui.beginDisabled(!editor.canRedo());
    if (ui.button("Redo")) editor.redo();
    if (editor.canRedo()) ui.tooltip(editor.redoName());
    ui.endDisabled();
    if (ui.button("Reset")) ui.openPopupBelow("reset");
    if (ui.beginPopup("reset")) {
        if (ui.menuItem("This group")) editor.reset(within(m_category, m_group));
        if (ui.menuItem("This tab")) editor.reset(m_category);
        if (ui.menuItem("Everything")) editor.reset(Name("*"));
        ui.endPopup();
    }
    ui.beginDisabled(!random);
    if (ui.button("Random")) ui.openPopupBelow("random", 260.0f * ui.scale());
    ui.endDisabled();
    if (ui.beginPopup("random")) {
        const auto roll = [&](Name scope) {
            RandomOptions options;
            options.seed = seed, options.strength = strength;
            if (!scope.isEmpty()) options.scope = {&scope, 1};
            seed = seed * 1664525u + 1013904223u;
            editor.random(options);
        };
        if (ui.primaryButton("Somebody else")) roll({});
        if (ui.button("Only this tab")) roll(m_category);
        if (ui.button("Only this group")) roll(within(m_category, m_group));
        f32 wild = static_cast<f32>(strength);
        if (ui.slider("How wild", wild, 0.0f, 1.0f)) strength = static_cast<f64>(wild);
        if (!editor.locks().empty()) {
            ui.labelFormat("%u locked", editor.locks().size());
            ui.sameLine();
            if (ui.button("Unlock all")) {
                while (!editor.locks().empty()) editor.lock(Name(editor.locks().back()), false);
            }
        }
        ui.endPopup();
    }
    if (files) {
        if (editor.changedSinceSaved() ? ui.primaryButton("Save") : ui.button("Save")) asked = Asked::Save;
        if (ui.button("Load")) asked = Asked::Load;
    }
}

void CreatorPanel::tabs(ui::Context& ui, Editor& editor) {
    const Sheet& sheet = editor.sheet();
    Array<const Category*> shown;
    for (const Category& one : editor.catalog().categories()) {
        if (offers(sheet, one.id, {})) shown.push(&one);
    }
    const Category* now = nullptr;
    for (const Category* const one : shown) {
        if (one->id == m_category) now = one;
    }
    if (!now && !shown.empty()) now = shown[0], m_category = now->id, m_group = {};
    const u32 count = shown.size() + (presets ? 1 : 0), across = count > 5 ? 4u : max(count, 1u);
    ui.separator();
    for (u32 i = 0; i < count; ++i) {
        if (i % across == 0) ui.row(across);
        const bool first = presets && i == 0;
        const Category* const one = first ? nullptr : shown[i - (presets ? 1 : 0)];
        const bool chosen = first ? m_presetTab : !m_presetTab && one == now;
        const StringView name = first ? StringView("Presets") : shortly(one->name, 12);
        ui.pushId(first ? StringView("presets") : one->id.view());
        if (chosen ? ui.primaryButton(name) : ui.button(name)) {
            m_presetTab = first;
            if (one && one != now) now = one, m_category = one->id, m_group = {};
        }
        if (one && !one->text.empty()) ui.tooltip(one->text);
        ui.popId();
    }
    m_focus = Name("body"), m_expression = {};
    if (m_presetTab || !now) return;
    Array<const Group*> groups;
    const Group* open = nullptr;
    for (const Group& one : now->groups) {
        if (!offers(sheet, now->id, one.id)) continue;
        groups.push(&one);
        if (one.id == m_group) open = &one;
    }
    if (!open && !groups.empty()) open = groups[0];
    ui.row(1u);
    ui.separator();
    if (groups.size() > 1) {
        const u32 side = groups.size() == 4 ? 4u : min(groups.size(), 3u);
        for (u32 i = 0; i < groups.size(); ++i) {
            if (i % side == 0) ui.row(side);
            ui.pushId(groups[i]->id.view());
            const StringView name = shortly(groups[i]->name, 16);
            if (groups[i] == open ? ui.primaryButton(name) : ui.button(name)) open = groups[i];
            if (name.size() < groups[i]->name.size()) ui.tooltip(groups[i]->name);
            ui.popId();
        }
    }
    if (!open) return;
    m_group = open->id, m_focus = open->focus, m_expression = open->expression;
}

void CreatorPanel::groupHead(ui::Context& ui, Editor& editor, const Category& category, const Group& group) {
    const Name scope = within(category.id, group.id);
    ui.pushId(scope.view());
    const f32 widths[] = {1.0f, kIcon, kIcon, kIcon};
    ui.row(widths);
    ui.label(group.name);
    if (random) {
        if (icon(ui, "dice", Icon::Dice, "Something else, by chance")) {
            RandomOptions options;
            options.seed = seed, options.strength = strength, options.scope = {&scope, 1};
            seed = seed * 1664525u + 1013904223u;
            editor.random(options, group.name);
        }
    } else ui.label("");
    if (icon(ui, "lock", Icon::Lock, "Chance and rules leave this group alone", editor.lockedAs(scope))) editor.lock(scope, !editor.lockedAs(scope));
    if (icon(ui, "reset", Icon::Reset, "As it was at first")) editor.reset(scope, group.name);
    ui.popId();
    if (!group.text.empty()) ui.paragraph(group.text);
}

bool CreatorPanel::single(ui::Context& ui, const Editor& editor, const Feature& feature, Value& value, bool inLayer, FunctionRef<void()> beside) {
    switch (feature.kind) {
        case Kind::Slider: {
            f32 number = static_cast<f32>(value.number);
            const String format = numberFormat(feature, value.number);
            const bool changed = ui.slider(feature.name, number, static_cast<f32>(feature.min), static_cast<f32>(feature.max), format.cStr());
            beside();
            // Not finer than the eye can see, so that files stay short
            const f64 wide = static_cast<f64>(number);
            if (changed) value.number = fitted(feature, feature.step > 0.0 ? wide : floor(wide * 100.0 + 0.5) / 100.0);
            return changed;
        }
        case Kind::Toggle: {
            bool on = value.number != 0.0;
            const bool changed = ui.toggle(feature.name, on);
            beside();
            value.number = on ? 1.0 : 0.0;
            return changed;
        }
        case Kind::Picture: {
            const bool changed = ui.textField(feature.name, value.text, "File name");
            beside();
            return changed;
        }
        case Kind::Color: {
            const u32 before = static_cast<u32>(value.number);
            LinearColor color = colorFromHex(before);
            bool changed = ui.colorEdit(feature.name, color);
            if (changed) {
                const Color byte = Color::fromLinear(color);
                value.number = static_cast<f64>(static_cast<u32>(byte.r) << 16 | static_cast<u32>(byte.g) << 8 | byte.b);
            }
            beside();
            if (feature.swatches.empty()) return changed;
            const f32 s = ui.scale(), side = floor(20.0f * s), gap = floor(4.0f * s), wide = ui.availableWidth();
            const u32 across = max(static_cast<u32>((wide + gap) / (side + gap)), 1u), rows = (feature.swatches.size() + across - 1) / across;
            const Rect place = ui.allocate({0.0f, static_cast<f32>(rows) * (side + gap)});
            for (u32 i = 0; i < feature.swatches.size(); ++i) {
                const Rect rect = Rect::at(place.min + Vec2{static_cast<f32>(i % across), static_cast<f32>(i / across)} * (side + gap), {side, side});
                ui.pushId(static_cast<u64>(i));
                const ui::Response r = ui.interact("swatch", rect, true);
                ui.popId();
                const bool chosen = feature.swatches[i] == before;
                ui.windowList().box(rect, {.fill = Color::hex(feature.swatches[i]), .border = chosen ? ui.style().focus : r.hovered || r.focused ? ui.style().text : ui.style().border, .borderWidth = max((chosen ? 2.0f : 1.0f) * s, 1.0f), .radius = ui.style().radius});
                if (r.clicked) value.number = feature.swatches[i], changed = true;
            }
            return changed;
        }
        case Kind::Choice: {
            const Name chosen(value.text);
            const Option* const now = feature.option(chosen);
            u32 at = 0;
            for (u32 i = 0; i < feature.options.size(); ++i) {
                if (feature.options[i].id == chosen) at = i;
            }
            const auto choose = [&](u32 i) { value.text = feature.options[i].id.view(); };
            bool changed = false;
            if (ui.beginCombo(feature.name, now ? now->name : StringView("-"))) {
                // Asked once for each opening: every option is tried
                if (!inLayer && (!(m_asked == feature.id) || m_askedLooks != editor.looks())) {
                    m_asked = feature.id, m_askedLooks = editor.looks(), m_against.clear();
                    for (const Option& one : feature.options) {
                        String& text = m_against.emplace();
                        if (one.id == chosen) continue;
                        for (const Reason& reason : editor.whyNot(feature.id, one.id)) text.append(text.empty() ? "" : " ").append(reason.text);
                    }
                }
                for (u32 i = 0; i < feature.options.size(); ++i) {
                    const bool against = !inLayer && m_asked == feature.id && i < m_against.size() && !m_against[i].empty();
                    ui.pushId(static_cast<u64>(i));
                    const String name = String::format("%s%s", String(feature.options[i].name).cStr(), against ? "  *" : "");
                    if (ui.selectable(name, i == at)) choose(i), changed = true, ui.closePopup();
                    if (against) ui.tooltip(m_against[i]);
                    ui.popId();
                }
                ui.endCombo();
            }
            const u32 count = feature.options.size();
            if (icon(ui, "previous", Icon::Previous, "The one before")) choose((at + count - 1) % count), changed = true;
            if (icon(ui, "next", Icon::Next, "The next one")) choose((at + 1) % count), changed = true;
            beside();
            return changed;
        }
        case Kind::Layers: break;
    }
    return false;
}

void CreatorPanel::feature(ui::Context& ui, Editor& editor, const Feature& feature) {
    if (feature.kind == Kind::Layers) return layers(ui, editor, feature);
    ui.pushId(feature.id.view());
    const u32 at = editor.catalog().find(feature.id);
    Value value = editor.traits().values()[at];
    const f32 plain[] = {1.0f, kIcon, kIcon}, choice[] = {1.0f, kIcon * 0.8f, kIcon * 0.8f, kIcon, kIcon};
    if (feature.kind == Kind::Choice) ui.row(choice);
    else ui.row(plain);
    Rect rect;
    const auto beside = [&] {
        rect = ui.lastRect();
        // Long names do not fit before the field
        const String more = feature.name.size() > 18 ? String::format("%s%s%s", String(feature.name).cStr(), feature.text.empty() ? "" : ": ", String(feature.text).cStr()) : String(feature.text);
        if (!more.empty() && feature.kind != Kind::Choice) ui.tooltip(more);
        if (icon(ui, "lock", Icon::Lock, "Chance and rules leave it alone", editor.lockedAs(feature.id))) editor.lock(feature.id, !editor.lockedAs(feature.id));
        if (editor.config().find(feature.id)) {
            if (icon(ui, "reset", Icon::Reset, "As usual")) editor.reset(feature.id, feature.name);
        } else ui.label("");
    };
    const bool changed = single(ui, editor, feature, value, false, beside);
    m_places.push(Place{feature.id, feature.kind == Kind::Choice ? Rect{} : rect});
    if (changed) {
        if (ui.busy()) editor.begin(feature.name);
        editor.set(feature.id, move(value));
    }
    ui.popId();
}

void CreatorPanel::layers(ui::Context& ui, Editor& editor, const Feature& feature) {
    ui.pushId(feature.id.view());
    const Array<Layer> all = [&] {
        const Value* const value = editor.config().find(feature.id);
        return value ? value->layers : Array<Layer>();
    }();
    u32& open = *m_layer.emplace(feature.id, 0u).value;
    if (!feature.text.empty()) ui.paragraph(feature.text);
    const f32 widths[] = {1.0f, kIcon, kIcon, kIcon, kIcon};
    bool stirred = false; // the list is another one now: the rest of it waits for the next frame
    for (u32 i = 0; i < all.size() && !stirred; ++i) {
        ui.pushId(static_cast<u64>(i));
        // By its first two choices: "2. Rose, Left cheek"
        const Layer whole = completeLayer(feature, all[i]);
        String title = String::format("%u.", i + 1);
        u32 words = 0;
        for (const Feature& field : feature.fields) {
            if (field.kind != Kind::Choice || words == 2) continue;
            if (const Option* const option = field.option(Name(textOf(whole, field.id.cStr())))) title.append(words++ ? ", " : " ").append(option->name);
        }
        ui.row(widths);
        if (ui.selectable(title, i == open)) open = i;
        if (icon(ui, "up", Icon::Up, "Below the one before")) open = static_cast<u32>(max(editor.moveLayer(feature.id, i, static_cast<i32>(i) - 1), 0)), stirred = true;
        if (icon(ui, "down", Icon::Down, "Over the next one")) open = static_cast<u32>(max(editor.moveLayer(feature.id, i, static_cast<i32>(i) + 1), 0)), stirred = true;
        if (icon(ui, "copy", Icon::Copy, "Another one like it")) {
            if (const i32 at = editor.copyLayer(feature.id, i); at >= 0) open = static_cast<u32>(at), stirred = true;
        }
        if (icon(ui, "remove", Icon::Remove, "Take it away")) editor.removeLayer(feature.id, i), stirred = true;
        if (i == open && !stirred) {
            // The camera goes where the open one is
            for (const Feature& field : feature.fields) {
                const Option* const option = field.kind == Kind::Choice ? field.option(Name(textOf(whole, field.id.cStr()))) : nullptr;
                if (option && (*option->data)["focus"].isString()) m_focus = Name((*option->data)["focus"].asString());
            }
            ui.indent();
            for (const Feature& field : feature.fields) {
                if (!offers(field) || !holds(field.when.span(), feature, whole)) continue;
                ui.pushId(field.id.view());
                Value value;
                for (const Setting& one : whole) {
                    if (one.id == field.id) value.number = one.number, value.text = one.text;
                }
                const f32 choice[] = {1.0f, kIcon * 0.8f, kIcon * 0.8f};
                if (field.kind == Kind::Choice) ui.row(choice);
                const auto nothing = [] {};
                if (single(ui, editor, field, value, true, nothing)) {
                    if (ui.busy()) editor.begin(String::format("%s: %s", String(feature.name).cStr(), String(field.name).cStr()).view());
                    editor.setLayer(feature.id, i, field.id, value.number, value.text.view());
                }
                ui.popId();
            }
            ui.unindent();
        }
        ui.popId();
    }
    ui.beginDisabled(all.size() >= feature.most);
    if (ui.button(String::format("Add (%u of %u)", all.size(), feature.most).view())) {
        if (const i32 at = editor.addLayer(feature.id); at >= 0) open = static_cast<u32>(at);
    }
    ui.endDisabled();
    m_places.push(Place{feature.id, ui.lastRect()});
    ui.popId();
}

void CreatorPanel::presetTab(ui::Context& ui, Editor& editor) {
    const Name kin = editor.config().species, sex = editor.config().sex;
    struct Sort {
        const char *kind, *name;
    };
    constexpr Sort kSorts[] = {{"look", "Looks"}, {"body", "Body types"}, {"height", "Height"}, {"weight", "Weight"}};
    for (const Sort& sort : kSorts) {
        const Array<const Preset*> all = presetsFor(editor.catalog(), kin, sex, Name(sort.kind));
        if (all.empty()) continue;
        ui.row(1u); // a line of its own, wherever the last row ended
        ui.label(sort.name, ui.style().textDim);
        for (u32 i = 0; i < all.size(); ++i) {
            if (i % 3 == 0) ui.row(3u);
            ui.pushId(all[i]->id.view());
            const bool now = wears(editor.config(), editor.catalog(), *all[i]);
            if (now ? ui.primaryButton(all[i]->name) : ui.button(all[i]->name)) editor.preset(*all[i]);
            if (!all[i]->text.empty()) ui.tooltip(all[i]->text);
            ui.popId();
        }
    }
    ui.row(1u);
    ui.separator();
    ui.label("Your own", ui.style().textDim);
    for (u32 i = 0; i < own.size(); ++i) {
        JsonDocument json;
        if (!json.parse(own[i].view())) continue;
        const Preset preset = readPreset(json.root());
        ui.pushId(static_cast<u64>(i));
        const f32 widths[] = {1.0f, kIcon, kIcon};
        ui.row(widths);
        if (ui.button(preset.name)) editor.preset(preset);
        if (icon(ui, "copy", Icon::Copy, "As text that can be sent to others")) m_code = toCode(own[i].view());
        const bool gone = icon(ui, "remove", Icon::Remove, "Forget it");
        ui.popId();
        if (gone) {
            own.removeAt(i), ownChanged = true;
            break;
        }
    }
    ui.textField("Name", m_name, "Of a new one");
    ui.beginDisabled(m_name.empty());
    ui.row(2u);
    const auto keep = [&](Name scope) { own.push(makePreset(editor.config(), editor.catalog(), String::format("own.%u", hash32(editor.config().toJson(editor.catalog()).view())).view(), m_name.view(), scope)), ownChanged = true, m_name.clear(); };
    if (ui.button("Keep everything")) keep(Name("*"));
    if (ui.button(String::format("Keep only: %s", m_category.isEmpty() ? "" : capital(m_category.view()).cStr()).view())) keep(m_category);
    ui.endDisabled();
    ui.textField("As text", m_code, "NT1. ...");
    ui.beginDisabled(m_code.empty());
    if (ui.button("Read this text")) {
        JsonDocument json;
        if (!fromCode(m_code.view(), json)) m_said = "This text did not come whole.";
        else if (json.root()["species"].isString()) {
            if (Config read; repair(json.root(), editor.catalog(), read)) editor.load(move(read)), m_code.clear(), m_said.clear();
            else m_said = "There is no such species here.";
        } else {
            String text;
            JsonWriter writer(text);
            writeJson(writer, json.root());
            own.push(move(text)), ownChanged = true, m_code.clear(), m_said.clear();
        }
    }
    ui.endDisabled();
    if (ui.button("This person as text")) m_code = toCode(editor.config().toJson(editor.catalog()).view());
}

// What rules did, and what got lost: the user should not have to look for it
void CreatorPanel::message(ui::Context& ui, const Editor& editor) {
    String text(m_said);
    for (const Fired& one : editor.fired()) {
        text.append(text.empty() ? "" : " ").append(one.rule->text);
        const u32 place = one.changed.empty() ? kNoFeature : editor.catalog().find(one.changed[0]);
        if (place != kNoFeature) text.append(" (").append(editor.sheet().features[place].name).append(")");
    }
    if (!editor.lost().empty()) {
        text.append(text.empty() ? "Not taken along: " : " Not taken along: ");
        for (u32 i = 0; i < min(editor.lost().size(), 3u); ++i) {
            const u32 place = editor.catalog().find(editor.lost()[i]);
            text.append(i ? ", " : "").append(place == kNoFeature ? editor.lost()[i].view() : editor.sheet().features[place].name);
        }
        text.append(editor.lost().size() > 3 ? ", ..." : ".");
    }
    ui.label(text, ui.style().warning);
    ui.tooltip(text);
}

} // namespace nt::custom
