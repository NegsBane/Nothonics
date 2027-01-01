#pragma once

#include <Nothonics/Customization/Catalog.h>

// What somebody chose: a species, a sex, and only what differs from the usual. It can be saved, sent and changed without knowing
// how it is drawn.
//
//   {"v": 1, "species": "elf", "sex": "female", "seed": 71, "set": {"body.height": 183, "hair.style": "braid", "hair.color": "#c45a26",
//    "deco.tattoos": [{"design": "leafVine", "place": "shoulderR", "size": 0.8}]}}
namespace nt::custom {

// Of sliders and toggles the number, of colors sRGB as a number, of choices the text; pictures are text, too.
struct Setting {
    Name id;
    f64 number = 0.0;
    String text;
};
using Layer = Array<Setting>;

struct Value {
    f64 number = 0.0;
    String text;
    Array<Layer> layers;
};
struct Change {
    Name id;
    Value value;
};
bool same(const Value& a, const Value& b);

struct Config {
    static constexpr u32 kVersion = 1;

    Name species, sex;
    u32 seed = 0; // for what is left to chance: where freckles sit
    Array<Change> set;

    // The kinds of values are those of the catalog; what it does not know is left out, and what is out of range is moved into it.
    // False: there is no such species.
    // Written in the order of the catalog, so that equal ones have the same text.
    bool read(const JsonValue& json, const Catalog& catalog);
    bool parse(StringView text, const Catalog& catalog);
    void write(JsonWriter& writer, const Catalog& catalog) const;
    String toJson(const Catalog& catalog) const;

    const Value* find(Name id) const;
    Value& change(Name id); // makes it if it is not there
    void reset(Name id);
    // The same, but what is as usual is not kept
    void put(const Feature& feature, Value value);
};
// The same person: the order of the choices does not count
bool same(const Config& a, const Config& b);

// Into the range and onto the steps of the slider
f64 fitted(const Feature& feature, f64 number);
// How far a number is from the default: -1 at the smallest, 0, 1 at the largest; and back
f64 shareOf(const Feature& feature, f64 number);
f64 fromShare(const Feature& feature, f64 share);
Value usual(const Feature& feature);

// Values as they stand in files. False: this is no value for it. Numbers out of range are moved into it.
bool readValue(const JsonValue& json, const Feature& feature, Value& value);
Layer readLayer(const JsonValue& json, const Feature& feature); // what is no value for its field is left out
void writeValue(JsonWriter& writer, const Feature& feature, const Value& value);

} // namespace nt::custom
