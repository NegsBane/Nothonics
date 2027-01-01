#pragma once

#include <Nothonics/Customization/Rules.h>

// Starting points: those of the catalog, and those that players save and send to each other.
namespace nt::custom {

// Those for this species and sex, of one kind or of all
Array<const Preset*> presetsFor(const Catalog& catalog, Name species, Name sex, Name kind = {});
// Whether somebody looks like it: all that it sets is so
bool wears(const Config& config, const Catalog& catalog, const Preset& preset);
// What this species does not have is left out. What another preset of the same kind had brought goes, if most of it is still there.
Array<Fired> applyPreset(Config& config, const Catalog& catalog, const Preset& preset);

// A preset of a player's own, as JSON: the whole person, or only a part of them (a category, "category/group"). readPreset() reads it.
String makePreset(const Config& config, const Catalog& catalog, StringView id, StringView name, Name scope);

// Text that can be sent to others: "NT1.<what it says>.<whether it came whole>", of a preset or of a configuration
String toCode(StringView json);
// The JSON in it, which may also come as it is. False: it is none, or it did not come whole.
bool fromCode(StringView code, JsonDocument& json);

} // namespace nt::custom
