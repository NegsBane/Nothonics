#include <Nothonics/Customization/Editor.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::custom {

namespace {
constexpr u32 kSteps = 200;
}

Editor::Editor(const Catalog& catalog, Config config) : m_catalog(&catalog), m_now(move(config)), m_saved(m_now), m_traits(catalog, m_now) { NT_ASSERT(m_traits, "There is no such species"); }

bool Editor::set(Name id, Value value) {
    const u32 place = m_catalog->find(id);
    if (place == kNoFeature || !sheet().features[place].available) return false;
    const Feature& feature = sheet().features[place];
    switch (feature.kind) {
        case Kind::Slider: value.number = fitted(feature, value.number); break;
        case Kind::Toggle: value.number = value.number != 0.0 ? 1.0 : 0.0; break;
        case Kind::Color: value.number = clamp(floor(value.number), 0.0, 16777215.0); break;
        case Kind::Choice:
            if (!feature.option(Name(value.text))) return false;
            break;
        case Kind::Picture: break;
        case Kind::Layers:
            while (value.layers.size() > feature.most) value.layers.pop();
            break;
    }
    Config next = m_now;
    next.put(feature, move(value));
    settled(move(next), feature.name, {&id, 1});
    return true;
}
bool Editor::setNumber(Name id, f64 number) {
    if (!feature(id, Kind::Slider) && !feature(id, Kind::Toggle)) return false;
    Value value;
    value.number = number;
    return set(id, move(value));
}
bool Editor::setColor(Name id, u32 color) {
    if (!feature(id, Kind::Color)) return false;
    Value value;
    value.number = color;
    return set(id, move(value));
}
bool Editor::setChoice(Name id, StringView option) {
    if (!feature(id, Kind::Choice) && !feature(id, Kind::Picture)) return false;
    Value value;
    value.text = option;
    return set(id, move(value));
}

void Editor::reset(Name scope, StringView name) {
    Config next = m_now;
    Array<Name> changed;
    for (const Feature& feature : sheet().features) {
        if (next.find(feature.id) && covers(scope, feature)) next.reset(feature.id), changed.push(feature.id);
    }
    settled(move(next), name, changed.span(), false);
}

void Editor::begin(StringView name) {
    if (!m_dragging) m_dragging = true, m_drag = Step{String(name), m_now};
}
void Editor::end() {
    if (m_dragging && !same(m_drag.config, m_now)) keep(move(m_drag));
    m_dragging = false, ++m_revision;
}
void Editor::cancel() {
    if (m_dragging) show(m_drag.config);
    m_dragging = false;
}

const Feature* Editor::feature(Name id, Kind kind) const {
    const u32 place = m_catalog->find(id);
    return place != kNoFeature && sheet().features[place].available && sheet().features[place].kind == kind ? &sheet().features[place] : nullptr;
}
Array<Layer> Editor::layers(Name id) const {
    const Value* const value = m_now.find(id);
    return value ? value->layers : Array<Layer>();
}

i32 Editor::addLayer(Name id, const Layer& layer) {
    const Feature* const of = feature(id, Kind::Layers);
    Array<Layer> all = layers(id);
    if (!of || all.size() >= of->most) return -1;
    all.push(layer);
    const i32 at = static_cast<i32>(all.size()) - 1;
    return lay(*of, move(all), String::format("Add: %s", String(of->name).cStr())), at;
}
i32 Editor::copyLayer(Name id, u32 at) {
    const Feature* const of = feature(id, Kind::Layers);
    Array<Layer> all = layers(id);
    if (!of || at >= all.size() || all.size() >= of->most) return -1;
    Layer copy = all[at];
    all.push(move(copy));
    for (u32 i = all.size() - 1; i > at + 1; --i) swap(all[i], all[i - 1]);
    return lay(*of, move(all), String::format("Copy: %s", String(of->name).cStr())), static_cast<i32>(at) + 1;
}
bool Editor::removeLayer(Name id, u32 at) {
    const Feature* const of = feature(id, Kind::Layers);
    Array<Layer> all = layers(id);
    if (!of || at >= all.size()) return false;
    all.removeAt(at);
    return lay(*of, move(all), String::format("Remove: %s", String(of->name).cStr())), true;
}
i32 Editor::moveLayer(Name id, u32 from, i32 to) {
    const Feature* const of = feature(id, Kind::Layers);
    Array<Layer> all = layers(id);
    if (!of || from >= all.size()) return -1;
    const u32 place = static_cast<u32>(clamp(to, 0, static_cast<i32>(all.size()) - 1));
    for (; from < place; ++from) swap(all[from], all[from + 1]);
    for (; from > place; --from) swap(all[from], all[from - 1]);
    return lay(*of, move(all), String::format("Move: %s", String(of->name).cStr())), static_cast<i32>(place);
}
bool Editor::setLayer(Name id, u32 at, Name field, f64 number, StringView text) {
    const Feature* const of = feature(id, Kind::Layers);
    const Feature* const part = of ? of->field(field) : nullptr;
    Array<Layer> all = layers(id);
    if (!part || !part->available || at >= all.size() || (part->kind == Kind::Choice && !part->option(Name(text)))) return false;
    Value value;
    if (part->kind == Kind::Choice || part->kind == Kind::Picture) value.text = text;
    else value.number = part->kind == Kind::Slider ? fitted(*part, number) : number;
    Layer& layer = all[at];
    layer.removeIf([&](const Setting& one) { return one.id == field; });
    if (!same(value, usual(*part))) layer.push(Setting{field, value.number, move(value.text)});
    return lay(*of, move(all), String::format("%s: %s", String(of->name).cStr(), String(part->name).cStr())), true;
}
void Editor::lay(const Feature& feature, Array<Layer> layers, String&& name) {
    Config next = m_now;
    Value value;
    value.layers = move(layers);
    next.put(feature, move(value));
    settled(move(next), name, {&feature.id, 1});
}

void Editor::lock(Name scope, bool on) {
    m_locks.removeIf([&](Name one) { return one == scope; });
    if (on) m_locks.push(scope);
    ++m_revision;
}
bool Editor::lockedAs(Name scope) const {
    for (const Name one : m_locks) {
        if (one == scope) return true;
    }
    return false;
}
bool Editor::locked(const Feature& feature) const {
    for (const Name one : m_locks) {
        if (covers(one, feature)) return true;
    }
    return false;
}

void Editor::random(const RandomOptions& options, StringView name) {
    RandomOptions mine = options;
    Array<Name> locks = m_locks;
    for (const Name one : options.locks) locks.push(one);
    mine.locks = locks.span();
    Config next = m_now;
    Array<Fired> fired = randomize(next, *m_catalog, mine);
    change(move(next), name, move(fired));
}
void Editor::preset(const Preset& preset) {
    Config next = m_now;
    Array<Fired> fired = applyPreset(next, *m_catalog, preset);
    change(move(next), preset.name, move(fired));
}
bool Editor::become(Name species, Name sex) {
    Config next = m_now;
    Changed changed;
    if (!convert(next, *m_catalog, species, sex, &changed)) return false;
    const StringView name = species == m_now.species ? StringView("Sex") : m_catalog->sheet(species, sex)->species->name;
    change(move(next), name, move(changed.fired));
    m_lost = move(changed.lost);
    return true;
}
void Editor::load(Config config, StringView name) {
    if (m_catalog->sheet(config.species, config.sex)) change(move(config), name, {});
}

void Editor::settled(Config next, StringView name, Span<const Name> changed, bool keepLocks) {
    Array<Fired> fired = settle(next, *m_catalog, changed, keepLocks ? m_locks.span() : Span<const Name>());
    change(move(next), name, move(fired));
}
void Editor::change(Config next, StringView name, Array<Fired> fired) {
    m_fired = move(fired), m_lost.clear();
    if (m_dragging) {
        if (m_drag.name.empty()) m_drag.name = name;
    } else if (!same(m_now, next)) keep(Step{String(name), m_now});
    show(next);
}
void Editor::keep(Step&& step) {
    m_done.push(move(step));
    if (m_done.size() > kSteps) m_done.removeAt(0);
    m_undone.clear();
}
void Editor::show(const Config& config) {
    ++m_revision;
    if (same(m_now, config)) return;
    m_now = config, m_traits = Traits(*m_catalog, m_now), ++m_looks;
}
bool Editor::go(Array<Step>& from, Array<Step>& to) {
    if (m_dragging) end();
    if (from.empty()) return false;
    Step step = move(from.back());
    from.pop();
    to.push(Step{move(step.name), m_now});
    m_fired.clear(), m_lost.clear();
    return show(step.config), true;
}

} // namespace nt::custom
