#pragma once

#include <Nothonics/Customization/Config.h>

// How somebody is, when all is said: each feature has a value. What the species does not have, what the game has turned off and
// what does not come to bear (Feature::when) has its plain default: no horns, no glow.
//
//   const Traits traits(catalog, config);
//   const f32 taller = traits.share("body.height");       // -1 … 1, 0 is usual for the species
//   if (traits.is("species.tail", "spade")) …
//
// The catalog must outlive them.
namespace nt::custom {

class Traits {
public:
    Traits() = default;
    Traits(const Catalog& catalog, const Config& config);
    explicit operator bool() const { return m_sheet != nullptr; }

    Name species() const { return m_config.species; }
    Name sex() const { return m_config.sex; }
    // Also for a species that is like the other one
    bool isSpecies(const char* id) const { return m_sheet ? m_sheet->species->is(Name(id)) : m_config.species == Name(id); }
    bool female() const { return m_config.sex == Name("female"); }
    u32 seed() const { return m_config.seed; }
    const Config& config() const { return m_config; }
    const Sheet& sheet() const { return *m_sheet; }
    const Feature& feature(const char* id) const; // an empty one if there is none

    f32 number(const char* id) const;       // as the slider says: centimeters, 0 … 1, -1 … 1
    f32 share(const char* id) const;        // how far from the default: -1 at the smallest, 0, 1 at the largest
    bool on(const char* id) const { return number(id) != 0.0f; }
    StringView choice(const char* id) const;
    bool is(const char* id, StringView option) const { return choice(id) == option; }
    u32 color(const char* id) const;        // sRGB, as in 0xF1C7A5
    Span<const Layer> layers(const char* id) const; // complete: each has all its fields
    // Of all features, in the order of the sheet
    Span<const Value> values() const { return m_values.span(); }
    // Whether it can be changed now: this species has it, and what it stands on is there
    bool shown(const Feature& feature) const;
    // Whether it was chosen, and not left as it is
    bool changed(const char* id) const { return m_config.find(Name(id)) != nullptr; }
    // From 0 (just grown up) to 1 (as old as it gets), with "general.ageLook"
    f32 aged() const;

private:
    const Value* value(const char* id, const Feature*& feature) const;

    const Catalog* m_catalog = nullptr;
    const Sheet* m_sheet = nullptr;
    Config m_config;
    Array<Value> m_values; // of all features, in their order
};

// Fields of a layer
f32 numberOf(const Layer& layer, const char* field, f32 otherwise = 0.0f);
StringView textOf(const Layer& layer, const char* field);
u32 colorOf(const Layer& layer, const char* field);

// The values of all features, in the order of the sheet
Array<Value> resolve(const Catalog& catalog, const Sheet& sheet, const Config& config);
// A layer with all of its fields: those that were not written have their defaults
Layer completeLayer(const Feature& feature, const Layer& written);

// Whether conditions hold, with the values of all features in their order. Toggles count as 0 or 1, layers by how many there are.
bool holds(const Condition& condition, const Catalog& catalog, const Sheet& sheet, Span<const Value> values);
bool holds(Span<const Condition> all, const Catalog& catalog, const Sheet& sheet, Span<const Value> values);
// The same for the fields of a layer, among each other
bool holds(Span<const Condition> all, const Feature& feature, const Layer& layer);

} // namespace nt::custom
