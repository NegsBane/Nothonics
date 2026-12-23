#include <Nothonics/Editor/Curves.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using render::LifeCurve;
using ui::Color;
using ui::Rect;

namespace {

template <typename T>
struct Keys {
    using Key = typename LifeCurve<T>::Key;
    FixedArray<Key, LifeCurve<T>::kMostKeys> keys;

    explicit Keys(const LifeCurve<T>& curve) {
        for (const Key& key : curve.keys()) keys.push(key);
    }
    void apply(LifeCurve<T>& curve) const { curve.setKeys({keys.data(), keys.size()}); }
    u32 add(f32 at, const T& value) {
        u32 i = keys.size();
        keys.push(Key{at, value});
        for (; i > 0 && keys[i - 1].at > at; --i) swap(keys[i], keys[i - 1]);
        return i;
    }
    void remove(u32 index) {
        for (u32 i = index; i + 1 < keys.size(); ++i) keys[i] = keys[i + 1];
        keys.pop();
    }
    // Keys keep their order: one stops at the next.
    void move(u32 i, f32 at) { keys[i].at = clamp(at, i > 0 ? keys[i - 1].at : 0.0f, i + 1 < keys.size() ? keys[i + 1].at : 1.0f); }
};

template <typename T>
u32 keyAt(const Keys<T>& k, const Rect& area, Vec2 mouse, f32 reach, auto&& placeOf) {
    f32 nearest = reach;
    u32 found = k.keys.size();
    for (u32 i = 0; i < k.keys.size(); ++i) {
        const f32 distance = length(placeOf(k.keys[i], area) - mouse);
        if (distance < nearest) nearest = distance, found = i;
    }
    return found;
}

} // namespace

bool curveField(ui::Context& ui, StringView label, LifeCurve<f32>& curve, u32& selected, const char* unit) {
    ui.pushId(label);
    Keys<f32> k(curve);
    bool changed = false;
    if (k.keys.size() == 1) {
        // The same all along: only a number, until there are two
        f32 value = k.keys[0].value;
        const f32 widths[] = {1.0f, 70.0f};
        ui.row(widths);
        if (ui.drag(label, value, max(abs(value), 0.05f) * 0.01f, 0.0f, 1e5f, String::format("%%.3g%s", unit).cStr())) k.keys[0].value = value, changed = true;
        if (ui.button("Curve")) {
            k.keys[0].at = 0.0f;
            k.keys.push({1.0f, value});
            changed = true;
        }
        ui.tooltip("Changes along the life of each particle");
        ui.row(1);
        if (changed) k.apply(curve);
        ui.popId();
        return changed;
    }
    ui.label(label);
    const ui::Style& style = ui.style();
    const f32 unitSize = ui.scale();
    const Rect all = ui.allocate({0.0f, 74.0f * unitSize}), area = all.grown(-7.0f * unitSize);
    const ui::Response response = ui.interact("curve", all);
    f32 highest = 0.0f;
    for (const auto& key : k.keys) highest = max(highest, key.value);
    // While a key is held, the scale stays: otherwise it would run away from the mouse.
    static f32 heldScale = 0.0f;
    if (!response.held) heldScale = 0.0f;
    else if (heldScale == 0.0f) heldScale = max(highest, 1e-3f) * 1.15f;
    const f32 top = heldScale > 0.0f ? heldScale : max(highest, 1e-3f) * 1.15f;
    const auto placeOf = [top](const LifeCurve<f32>::Key& key, const Rect& in) { return Vec2{lerp(in.min.x, in.max.x, key.at), in.max.y - clamp(key.value / top, 0.0f, 1.0f) * in.height()}; };
    ui::DrawList& list = ui.windowList();
    list.fill(all, style.field, style.radius);
    for (u32 i = 1; i < 4; ++i) {
        const f32 x = lerp(area.min.x, area.max.x, static_cast<f32>(i) * 0.25f);
        list.line({x, all.min.y}, {x, all.max.y}, Color::hex(0x8A93A8, 35));
    }
    Array<Vec2> line;
    line.push({area.min.x, placeOf(k.keys[0], area).y});
    for (const auto& key : k.keys) line.push(placeOf(key, area));
    line.push({area.max.x, placeOf(k.keys.back(), area).y});
    list.lines(line.span(), style.accent, 2.0f * unitSize);
    const Vec2 mouse = ui.mouse();
    const u32 hot = response.hovered ? keyAt(k, area, mouse, 9.0f * unitSize, placeOf) : k.keys.size();
    const f32 at = saturate((mouse.x - area.min.x) / max(area.width(), 1.0f)), value = max((area.max.y - mouse.y) / max(area.height(), 1.0f), 0.0f) * top;
    if (response.pressed) {
        selected = hot;
        if (hot == k.keys.size() && k.keys.size() < LifeCurve<f32>::kMostKeys) selected = k.add(at, value), changed = true;
    } else if (response.held && selected < k.keys.size()) {
        k.move(selected, at);
        k.keys[selected].value = value;
        changed = true;
    } else if (response.rightClicked && hot < k.keys.size() && k.keys.size() > 1) {
        k.remove(hot);
        selected = 0;
        if (k.keys.size() == 1) k.keys[0].at = 0.0f;
        changed = true;
    }
    for (u32 i = 0; i < k.keys.size(); ++i) {
        const Vec2 p = placeOf(k.keys[i], area);
        list.circle(p, (i == hot || i == selected ? 5.5f : 4.5f) * unitSize, i == selected ? Color::hex(0xFFFFFF) : style.accentHot);
        list.circle(p, 3.0f * unitSize, style.accent);
    }
    if (selected >= k.keys.size()) selected = 0;
    f32 exact = k.keys[selected].value;
    if (ui.drag(String::format("At %.0f %%", static_cast<f64>(k.keys[selected].at * 100.0f)), exact, max(abs(exact), 0.05f) * 0.01f, 0.0f, 1e5f, String::format("%%.3g%s", unit).cStr())) {
        k.keys[selected].value = exact;
        changed = true;
    }
    if (changed) k.apply(curve);
    ui.popId();
    return changed;
}

bool colorCurveField(ui::Context& ui, StringView label, LifeCurve<LinearColor>& curve, u32& selected) {
    ui.pushId(label);
    ui.label(label);
    Keys<LinearColor> k(curve);
    bool changed = false;
    const ui::Style& style = ui.style();
    const f32 unitSize = ui.scale();
    const Rect all = ui.allocate({0.0f, 40.0f * unitSize});
    const Rect area{{all.min.x + 6.0f * unitSize, all.min.y}, {all.max.x - 6.0f * unitSize, all.max.y - 14.0f * unitSize}};
    const ui::Response response = ui.interact("colors", all);
    ui::DrawList& list = ui.windowList();
    // Squares behind, on which one sees how much light comes through
    const f32 square = area.height() * 0.5f;
    for (f32 x = area.min.x; x < area.max.x; x += square) {
        const u32 odd = static_cast<u32>((x - area.min.x) / square + 0.5f) & 1u;
        for (u32 y = 0; y < 2; ++y) {
            const f32 from = area.min.y + static_cast<f32>(y) * square;
            list.fill({{x, from}, {min(x + square, area.max.x), from + square}}, Color::hex((odd + y) & 1u ? 0x5A5F6C : 0x8A909E));
        }
    }
    constexpr u32 kSteps = 64;
    for (u32 i = 0; i < kSteps; ++i) {
        const f32 a = static_cast<f32>(i) / static_cast<f32>(kSteps), b = static_cast<f32>(i + 1) / static_cast<f32>(kSteps);
        list.fill({{lerp(area.min.x, area.max.x, a), area.min.y}, {lerp(area.min.x, area.max.x, b), area.max.y}}, Color::fromLinear(curve.at((a + b) * 0.5f)));
    }
    const auto placeOf = [&](const LifeCurve<LinearColor>::Key& key, const Rect& in) { return Vec2{lerp(in.min.x, in.max.x, key.at), all.max.y - 6.0f * unitSize}; };
    const Vec2 mouse = ui.mouse();
    // Where the picture is, only the place along it counts.
    const u32 hot = response.hovered ? keyAt(k, area, {mouse.x, all.max.y - 6.0f * unitSize}, 7.0f * unitSize, placeOf) : k.keys.size();
    const f32 at = saturate((mouse.x - area.min.x) / max(area.width(), 1.0f));
    if (response.pressed) {
        selected = hot;
        if (hot == k.keys.size() && k.keys.size() < LifeCurve<LinearColor>::kMostKeys) selected = k.add(at, curve.at(at)), changed = true;
    } else if (response.held && selected < k.keys.size() && k.keys.size() > 1) {
        const f32 before = k.keys[selected].at;
        k.move(selected, at);
        changed = k.keys[selected].at != before;
    } else if (response.rightClicked && hot < k.keys.size() && k.keys.size() > 1) {
        k.remove(hot);
        selected = 0;
        changed = true;
    }
    if (selected >= k.keys.size()) selected = 0;
    for (u32 i = 0; i < k.keys.size(); ++i) {
        const Vec2 p = placeOf(k.keys[i], area);
        LinearColor solid = k.keys[i].value;
        solid.a = 1.0f;
        list.circle(p, (i == hot ? 6.5f : 6.0f) * unitSize, i == selected ? style.accentHot : Color::hex(0xFFFFFF, 160));
        list.circle(p, 4.0f * unitSize, Color::fromLinear(solid));
    }
    changed |= ui.colorEdit(String::format("At %.0f %%", static_cast<f64>(k.keys[selected].at * 100.0f)), k.keys[selected].value, true);
    if (changed) k.apply(curve);
    ui.popId();
    return changed;
}

} // namespace nt::editor
