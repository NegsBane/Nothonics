#include <Nothonics/Customization/Traits.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::custom {

namespace {

bool matches(const Condition& condition, f64 number, StringView text) {
    using Test = Condition::Test;
    if (condition.test == Test::Above) return number > condition.number;
    if (condition.test == Test::Below) return number < condition.number;
    bool among = condition.names.empty() && number == condition.number;
    for (const Name one : condition.names) among = among || text == one.view();
    return among == (condition.test == Test::Is || condition.test == Test::In);
}

bool holds(const Condition& condition, const Feature& feature, const Layer& layer) {
    if (condition.test == Condition::Test::Any) {
        for (const Condition& one : condition.any) {
            if (holds(one, feature, layer)) return true;
        }
        return false;
    }
    const Feature* const field = feature.field(condition.id);
    if (!field) return false;
    for (const Setting& one : layer) {
        if (one.id == condition.id) return matches(condition, one.number, one.text.view());
    }
    return matches(condition, field->number, field->choice.view());
}

} // namespace

Layer completeLayer(const Feature& feature, const Layer& written) {
    Layer whole;
    whole.reserve(feature.fields.size());
    for (const Feature& field : feature.fields) {
        Setting& setting = whole.emplace();
        setting.id = field.id, setting.number = field.number;
        if (field.kind == Kind::Choice) setting.text = String(field.choice.view());
        for (const Setting& one : written) {
            if (one.id == field.id) setting = one;
        }
    }
    return whole;
}

bool holds(const Condition& condition, const Catalog& catalog, const Sheet& sheet, Span<const Value> values) {
    if (condition.test == Condition::Test::Any) {
        for (const Condition& one : condition.any) {
            if (holds(one, catalog, sheet, values)) return true;
        }
        return false;
    }
    const u32 place = catalog.find(condition.id);
    if (place == kNoFeature) return false;
    const Value& value = values[place];
    return matches(condition, sheet.features[place].kind == Kind::Layers ? static_cast<f64>(value.layers.size()) : value.number, value.text.view());
}

bool holds(Span<const Condition> all, const Catalog& catalog, const Sheet& sheet, Span<const Value> values) {
    for (const Condition& one : all) {
        if (!holds(one, catalog, sheet, values)) return false;
    }
    return true;
}
bool holds(Span<const Condition> all, const Feature& feature, const Layer& layer) {
    for (const Condition& one : all) {
        if (!holds(one, feature, layer)) return false;
    }
    return true;
}

Array<Value> resolve(const Catalog& catalog, const Sheet& sheet, const Config& config) {
    Array<Value> values;
    values.reserve(sheet.features.size());
    for (const Feature& feature : sheet.features) values.push(usual(feature));
    for (const Change& one : config.set) {
        const u32 place = catalog.find(one.id);
        if (place == kNoFeature || !sheet.features[place].available) continue;
        values[place] = one.value;
        for (Layer& layer : values[place].layers) layer = completeLayer(sheet.features[place], layer);
    }
    // What stands on something that is not there falls, and what stands on that: a few rounds, since they may be in any order
    for (u32 round = 0; round < 4; ++round) {
        bool changed = false;
        for (u32 i = 0; i < values.size(); ++i) {
            const Feature& feature = sheet.features[i];
            if (feature.when.empty() || holds(feature.when.span(), catalog, sheet, values.span())) continue;
            const bool same = values[i].number == feature.number && values[i].layers.empty() && (feature.kind == Kind::Choice ? values[i].text.view() == feature.choice.view() : values[i].text.empty());
            if (!same) values[i] = usual(feature), changed = true;
        }
        if (!changed) break;
    }
    return values;
}

Traits::Traits(const Catalog& catalog, const Config& config) : m_catalog(&catalog), m_sheet(catalog.sheet(config.species, config.sex)), m_config(config) {
    if (m_sheet) m_values = resolve(catalog, *m_sheet, config);
}

bool Traits::shown(const Feature& feature) const { return m_sheet && feature.available && holds(feature.when.span(), *m_catalog, *m_sheet, m_values.span()); }

const Feature& Traits::feature(const char* id) const {
    static const Feature kNone;
    const u32 place = m_catalog ? m_catalog->find(Name(id)) : kNoFeature;
    return place == kNoFeature ? kNone : m_sheet->features[place];
}

const Value* Traits::value(const char* id, const Feature*& feature) const {
    const u32 place = m_catalog && m_sheet ? m_catalog->find(Name(id)) : kNoFeature;
    if (place == kNoFeature) return nullptr;
    feature = &m_sheet->features[place];
    return &m_values[place];
}

f32 Traits::number(const char* id) const {
    const Feature* feature = nullptr;
    const Value* const v = value(id, feature);
    return v ? static_cast<f32>(v->number) : 0.0f;
}
f32 Traits::share(const char* id) const {
    const Feature* feature = nullptr;
    const Value* const v = value(id, feature);
    if (!v) return 0.0f;
    return static_cast<f32>(shareOf(*feature, v->number));
}
StringView Traits::choice(const char* id) const {
    const Feature* feature = nullptr;
    const Value* const v = value(id, feature);
    return v ? v->text.view() : StringView();
}
u32 Traits::color(const char* id) const {
    const Feature* feature = nullptr;
    const Value* const v = value(id, feature);
    return v ? static_cast<u32>(v->number) : 0u;
}
Span<const Layer> Traits::layers(const char* id) const {
    const Feature* feature = nullptr;
    const Value* const v = value(id, feature);
    return v ? v->layers.span() : Span<const Layer>();
}

f32 Traits::aged() const {
    if (!m_sheet) return 0.0f;
    const Species& species = *m_sheet->species;
    const f32 years = number("general.age"), adult = static_cast<f32>(species.adult), old = static_cast<f32>(species.old), oldest = static_cast<f32>(species.oldest);
    // Old age begins at .6 of the way: until there it goes slowly
    const f32 share = years <= old ? 0.6f * clamp((years - adult) / max(old - adult, 1.0f), 0.0f, 1.0f) : 0.6f + 0.4f * clamp((years - old) / max(oldest - old, 1.0f), 0.0f, 1.0f);
    return clamp(share + number("general.ageLook") * 0.5f, 0.0f, 1.0f);
}

f32 numberOf(const Layer& layer, const char* field, f32 otherwise) {
    for (const Setting& one : layer) {
        if (one.id == Name(field)) return static_cast<f32>(one.number);
    }
    return otherwise;
}
StringView textOf(const Layer& layer, const char* field) {
    for (const Setting& one : layer) {
        if (one.id == Name(field)) return one.text.view();
    }
    return {};
}
u32 colorOf(const Layer& layer, const char* field) { return static_cast<u32>(numberOf(layer, field)); }

} // namespace nt::custom
