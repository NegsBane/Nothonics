#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

namespace sandbox {

// Where a model of the Gallery comes from
enum class GallerySource : nt::u8 {
    Models,     // a kind of the pack Models, from its files: `id` is its number there
    ShipModels, // the parts of the ship in the pack Models, put together as Seafaring does: each version is a whole ship
    Breakable,  // of the pack Medieval, built in code from the parts it breaks into: `id` is its medieval::Kind
    Ship,       // of the pack Seafaring, built in code. id 0: the ship, 1: the figureheads (each version is another one)
    Nature,     // of the pack Nature, built in code: `id` is a NatureThing, and each version another seed
};
enum class NatureThing : nt::u32 { OldTree, Log, Fern, Mushrooms, Boulder, Pine, Oak, Palm, FloatingIsland, Crystal };

struct GalleryItem {
    nt::String name;
    GallerySource source = GallerySource::Models;
    nt::u32 id = 0;
    nt::u32 versions = 1;
};

struct GalleryGroup {
    nt::String pack, name; // "Models", "Trees"
    nt::Array<GalleryItem> items;
};

// Everything that the Gallery can show: the packs with models, their groups, and what is in them. It only lists: nothing
// is loaded or built, and no GPU is needed.
//
// Not here, because they have no models to look at one by one: Basics (surfaces, effects, sounds), Places (whole dungeons,
// towns and country, made of the others: see the demos Halls, Town and Land), Vehicles (one car: the demo Vehicle) and
// Pixels (pictures in 2D).
class GalleryCatalog {
public:
    static constexpr nt::u32 kNone = 0xFFFFFFFFu;
    struct Place {
        nt::u32 group = kNone, item = 0;
        bool found() const { return group != kNone; }
        bool operator==(const Place&) const = default;
    };

    GalleryCatalog();

    nt::u32 groups() const { return m_groups.size(); }
    const GalleryGroup& group(nt::u32 index) const { return m_groups[index]; }
    const GalleryItem& item(Place place) const { return m_groups[place.group].items[place.item]; }
    nt::u32 packs() const { return m_packs.size(); }
    nt::StringView packName(nt::u32 pack) const { return m_groups[m_packs[pack]].pack.view(); }
    nt::u32 firstGroupOf(nt::u32 pack) const { return m_packs[pack]; }
    nt::u32 packOf(nt::u32 group) const;
    nt::u32 models() const; // in all groups

    // "Oak", "Trees/Oak" or "Models/Trees/Oak", in small or large letters. The first that fits.
    Place find(nt::StringView name) const;
    // For typing: the next one whose name begins like this. First in the group of `from`, beginning there (or after it, with
    // `further`) and around, then in the groups after it.
    Place findStart(nt::StringView typed, Place from, bool further) const;
    // What a version is called, where they have names: the figureheads. Empty otherwise.
    nt::StringView versionName(Place place, nt::u32 version) const;

private:
    nt::Array<GalleryGroup> m_groups;
    nt::Array<nt::u32> m_packs; // the first group of each
};

// The version after `by` steps, around: versions go from 1 to `versions`.
nt::u32 stepVersion(nt::u32 version, nt::i32 by, nt::u32 versions);

} // namespace sandbox
