#pragma once

#include <Nothonics/Customization/Rules.h>

// Whether a configuration is right, making it so, and taking it along to another species or sex.
namespace nt::custom {

struct Issue {
    enum class Fault : u8 { Json, Version, Species, Sex, Unknown, Missing, Kind, Range, Option, Layers, Rule };
    Fault fault;
    String id;   // the feature, "deco.tattoos.size" for the field of a layer, or the rule
    String text; // for people
};
const char* faultName(Issue::Fault fault); // "range"

// Everything that is wrong with a configuration as it was written. Empty: nothing.
Array<Issue> validate(const JsonValue& json, const Catalog& catalog);
Array<Issue> validate(StringView text, const Catalog& catalog);

struct Changed {
    Array<Fired> fired; // what rules did
    Array<Name> lost;   // the features whose choice does not exist any more
};
// What can be used of it. False: there is no such species.
bool repair(const JsonValue& json, const Catalog& catalog, Config& config, Changed* changed = nullptr);
// Of another species or sex. A tall elf becomes a tall dwarf; choices stay where they exist. False: there is no such species.
bool convert(Config& config, const Catalog& catalog, Name species, Name sex, Changed* changed = nullptr);

} // namespace nt::custom
