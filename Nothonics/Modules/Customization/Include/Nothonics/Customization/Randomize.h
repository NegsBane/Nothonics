#pragma once

#include <Nothonics/Customization/Rules.h>

// People by chance. How each feature goes about it is data: "random" of the feature, "random" of the files (rules.json), and what
// a caller asks for. The same seed gives the same person, here and on web pages. Each feature has chance of its own, so that a new
// one, or a lock, does not turn everything else over. The keys: README.md of this module.
namespace nt::custom {

struct RandomOptions {
    u32 seed = 0;
    f64 strength = 0.5;     // 0 modest, 0.5 as people are, 1 wild
    Span<const Name> scope{}; // features, "category/group", categories; without it everything
    Span<const Name> locks{}; // the same: these stay
    // {"body.height": {"min": 160}, "hair.style": {"not": ["mohawk"]}, "hair.beard": "none", "makeup.paint": false}
    const JsonValue* constraints = nullptr;
};

// Somebody else, or another part of them. Rules are kept, and what is locked stays.
Array<Fired> randomize(Config& config, const Catalog& catalog, const RandomOptions& options);
// Somebody new. False: there is no such species.
bool randomPerson(Config& config, const Catalog& catalog, Name species, Name sex, const RandomOptions& options);

} // namespace nt::custom
