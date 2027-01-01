#pragma once

#include <Nothonics/Customization/Traits.h>

// What goes together and what does not (Rule in Catalog.h): some choices bring others with them, some take others away.
namespace nt::custom {

// What a rule did
struct Fired {
    const Rule* rule;
    bool back; // the last change was taken back in part, instead of changing something else
    Array<Name> changed; // the features
};

// After a change of `changed`: every rule that is broken does its part, until none is. What is in `fixed` (features,
// "category/group", categories) stays as it is if there is a way.
Array<Fired> settle(Config& config, const Catalog& catalog, Span<const Name> changed = {}, Span<const Name> fixed = {});
bool broken(const Rule& rule, const Catalog& catalog, const Sheet& sheet, Span<const Value> values);

// A value from a rule or a preset: plain, or {"share": x} between the default (0) and the end of the range (1, -1)
bool readGiven(const JsonValue& json, const Feature& feature, Value& value);

struct Reason {
    enum class Kind : u8 { Missing, Needs, Rule };
    Kind kind;
    String text; // "Needs Horns: other than None."
    Name rule;
    Array<Name> changed; // what would change if it were chosen all the same
};
// Why a feature, or one option of it, does not go together with the present choices. Empty: it does.
Array<Reason> whyNot(const Config& config, const Catalog& catalog, Name feature, Name option = {});
// "Tail: Smooth or Spiked"
String describe(const Condition& condition, const Catalog& catalog, const Sheet& sheet);

} // namespace nt::custom
