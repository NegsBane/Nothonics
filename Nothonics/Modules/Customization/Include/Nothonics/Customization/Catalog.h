#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/UniquePtr.h>

// What can be changed about a character, as data: each adjustment has a definition with its range, its default, its name and its
// place in the editor, by species and sex. Nothing here draws anything. A game says which of it there is and adds its own; a
// creator changes a Config (Config.h); whoever draws the character asks the Traits (Traits.h) that come out of both.
//
//   Catalog catalog;
//   catalog.add(bodyJson), catalog.add(faceJson), …, catalog.add(gameJson);
//   if (!catalog.finish()) log(catalog.problems());
//   const Sheet& sheet = *catalog.sheet(Name("elf"), Name("female"));   // all that an elven woman can choose
//
// The files: README.md of this module.
namespace nt::custom {

enum class Kind : u8 { Slider, Choice, Color, Toggle, Layers, Picture };

// Something that has to hold: `{"id": "species.horns", "not": "none"}`, or one of several: `{"any": […]}`
struct Condition {
    enum class Test : u8 { Is, Not, In, NotIn, Above, Below, Any };
    Test test = Test::Is;
    Name id;
    f64 number = 0.0;      // Above, Below; Is and Not of toggles (0 or 1)
    Array<Name> names;     // Is, Not, In, NotIn of choices
    Array<Condition> any;
};

struct Option {
    Name id;
    StringView name;
    Name kind;  // what sort of thing it is, where a list serves several features
    Name theme; // the species that it comes from; anybody may wear it
    const JsonValue* data = nullptr; // all that was written about it: "model", "picture" and what else a game puts there
};

struct Feature {
    Name id; // "hair.length"; fields of layers are without a category: "size"
    Name category, group;
    Kind kind = Kind::Slider;
    StringView name, text, low, high, unit;
    bool available = true; // for this species, and not turned off by the game
    f64 min = 0.0, max = 1.0, step = 0.0; // step 0: as fine as one likes
    f64 number = 0.0; // the default of sliders, toggles (0 or 1) and colors (sRGB, as in 0xF1C7A5)
    Name choice;      // the default of choices
    Array<Option> options; // only those that this species can choose
    Array<u32> swatches;   // suggestions; every other color may be chosen, too
    Array<Condition> when; // without these it changes nothing, and an editor does not show it
    u32 most = 0;          // layers
    Array<Feature> fields; // of a layer
    const JsonValue* random = &JsonValue::null(); // how chance goes about it (Randomize.h)
    const JsonValue* data = nullptr; // the definition as it was written first

    const Option* option(Name wanted) const;
    const Feature* field(Name wanted) const;
};

struct Group {
    Name id;
    StringView name, text;
    Name focus; // where a camera looks while it is changed: body, upper, lower, arms, back, head, side, face, eyes, mouth
    Name expression; // the face that shows it best, such as a grin for teeth
    const JsonValue* data = nullptr;
};
struct Category {
    Name id;
    StringView name, text;
    Name focus;
    f64 order = 0.0;
    Array<Group> groups;
};

struct Species {
    Name id;
    Name like; // whose features and body it has, too
    StringView name;
    Array<Name> sexes;
    f64 adult = 18.0, old = 60.0, oldest = 95.0; // years

    bool is(Name one) const { return id == one || (!like.isEmpty() && like == one); }
    bool isOneOf(const Array<Name>& names) const;
};

// All features as they are for one species and sex, in the order of the catalog
struct Sheet {
    const Species* species = nullptr;
    Name sex;
    Array<Feature> features;
};

// `if` holds and `must` does not: `set` is done, or `back` where the last change was one of those in `set`.
struct Rule {
    Name id;
    StringView text;
    Array<Name> only; // species; empty: all
    Array<Condition> if_, must;
    const JsonValue* set = nullptr;
    const JsonValue* back = nullptr;
};
struct Preset {
    Name id, kind; // kind: height, weight, body, look; "own" for those that players save
    StringView name, text;
    Array<Name> only;
    Name sex;
    Array<Name> clear; // what is reset before: features, "category/group", categories, "*"
    const JsonValue* set = &JsonValue::null();
};
// Colors, or whatever else, that go together: chance takes one of each group
struct Scheme {
    Name id, group;
    Array<Name> only;
    Name sex;
    f64 weight = 1.0;
    const JsonValue* set = &JsonValue::null();
};

// Whether "body.height", "body/overall", "body" or "*" means this feature, too
bool covers(Name scope, const Feature& feature);
// A rule, a preset or a scheme for this species and sex; without a sex it is for each
bool suits(const Array<Name>& only, Name sex, const Sheet& sheet);
// The JSON must outlive it
Preset readPreset(const JsonValue& json);

inline constexpr u32 kNoFeature = 0xFFFFFFFFu;

class Catalog {
public:
    // The text of one file; the order counts for what stands in several. False: it is no JSON.
    bool add(StringView json);
    // After all files. False: something in them is wrong, which problems() names; what is right can be used.
    bool finish();
    const Array<String>& problems() const { return m_problems; }

    const Array<Species>& species() const { return m_species; }
    const Array<Category>& categories() const { return m_categories; }
    const Array<Rule>& rules() const { return m_rules; }
    const Array<Preset>& presets() const { return m_presets; }
    const Array<Scheme>& schemes() const { return m_schemes; }
    // The "random" of the files, which stands over that of the features
    const Array<const JsonValue*>& chances() const { return m_chances; }
    // Null: there is no such species. A sex that it does not have gives its first one.
    const Sheet* sheet(Name species, Name sex) const;
    u32 find(Name feature) const; // its place in the features of each sheet; kNoFeature
    u32 features() const { return m_features.size(); }
    Array<u32> palette(StringView name) const;

private:
    struct Raw {
        Name category;
        bool off; // by the game, for all
        Array<const JsonValue*> written; // the definition, and after it what later files change about it
    };
    struct Switch {
        bool off;
        u32 at;
    };
    Feature read(const Raw& raw, const Species& species, Name sex, Name owner = {});
    void readOptions(const JsonValue& from, const Species& species, Array<Option>& options);
    void readSpecies(const JsonMember& member);
    void readCategory(const JsonValue& file);
    bool turnedOff(Name a, Name b = {}, Name c = {}) const;
    bool turnedOff(StringView a, StringView between, Name b) const;

    Array<UniquePtr<JsonDocument>> m_files;
    Array<String> m_problems;
    Array<Species> m_species;
    Array<Category> m_categories;
    Array<Raw> m_features;
    HashMap<Name, u32> m_places;
    Array<Rule> m_rules;
    Array<Preset> m_presets;
    Array<Scheme> m_schemes;
    Array<const JsonValue*> m_chances;
    HashMap<Name, Switch> m_switches;
    Array<UniquePtr<Sheet>> m_sheets;
};

// "#f1c7a5" as 0xF1C7A5. False: it is no color.
bool readColor(StringView text, u32& color);
String writeColor(u32 color);

} // namespace nt::custom
