#include <Game/GalleryCatalog.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Medieval/Breakables.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Packs/Seafaring/Looks.h>
#include <Nothonics/Packs/Seafaring/Ship.h>

namespace sandbox {

using namespace nt;
namespace models = nt::packs::models;
namespace medieval = nt::packs::medieval;
namespace seafaring = nt::packs::seafaring;

namespace {

bool startsLike(StringView name, StringView typed) { return typed.size() <= name.size() && name.substr(0, typed.size()).equalsIgnoreCase(typed); }

String capital(StringView word) {
    String out(word);
    if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - ('a' - 'A'));
    return out;
}

} // namespace

GalleryCatalog::GalleryCatalog() {
    const auto begin = [&](const char* pack, StringView name) -> GalleryGroup& {
        GalleryGroup& group = m_groups.emplace();
        group.pack = String(pack), group.name = String(name);
        if (m_groups.size() == 1 || m_groups[m_groups.size() - 2].pack.view() != group.pack.view()) m_packs.push(m_groups.size() - 1);
        return m_groups.back();
    };
    const auto add = [](GalleryGroup& group, StringView name, GallerySource source, u32 id, u32 versions) {
        GalleryItem& item = group.items.emplace();
        item.name = String(name), item.source = source, item.id = id, item.versions = max(versions, 1u);
    };

    // The pack Models: "Trees/Oak" is the kind Oak of the group Trees. Kinds of a group follow each other in its list
    for (u32 kind = 0; kind < models::kinds(); ++kind) {
        const StringView whole = models::kindName(kind);
        const usize slash = whole.find('/');
        if (slash == StringView::kNotFound) continue;
        const StringView group = whole.substr(0, slash);
        if (m_groups.empty() || m_groups.back().name.view() != group) begin("Models", group);
        add(m_groups.back(), whole.substr(slash + 1), GallerySource::Models, kind, models::versionsOf(kind));
    }

    GalleryGroup& breakables = begin("Medieval", "Breakables");
    for (u32 kind = 0; kind < medieval::kKinds; ++kind) add(breakables, capital(medieval::infoOf(static_cast<medieval::Kind>(kind)).name).view(), GallerySource::Breakable, kind, 1);

    GalleryGroup& ships = begin("Seafaring", "Ship");
    add(ships, "Ship", GallerySource::Ship, 0, 1);
    add(ships, "Ship of models", GallerySource::ShipModels, 0, seafaring::ShipKit::kVersions);
    add(ships, "Figurehead", GallerySource::Ship, 1, 7); // of figureNames(): the two after these are only in the pack Models (Ship/FigureSeaKing, Ship/FigureSpirit)

    const auto nature = [&](GalleryGroup& group, const char* name, NatureThing thing, u32 seeds) { add(group, name, GallerySource::Nature, static_cast<u32>(thing), seeds); };
    GalleryGroup& forest = begin("Nature", "Forest");
    nature(forest, "Old tree", NatureThing::OldTree, 4);
    nature(forest, "Log", NatureThing::Log, 4);
    nature(forest, "Fern", NatureThing::Fern, 4);
    nature(forest, "Mushrooms", NatureThing::Mushrooms, 4);
    nature(forest, "Boulder", NatureThing::Boulder, 4);
    GalleryGroup& plants = begin("Nature", "Plants");
    nature(plants, "Pine", NatureThing::Pine, 1);
    nature(plants, "Oak", NatureThing::Oak, 1);
    nature(plants, "Palm", NatureThing::Palm, 4);
    GalleryGroup& rocks = begin("Nature", "Rocks");
    nature(rocks, "Floating island", NatureThing::FloatingIsland, 4);
    nature(rocks, "Crystal", NatureThing::Crystal, 1);
}

u32 GalleryCatalog::packOf(u32 group) const {
    u32 pack = 0;
    while (pack + 1 < m_packs.size() && m_packs[pack + 1] <= group) ++pack;
    return pack;
}

u32 GalleryCatalog::models() const {
    u32 count = 0;
    for (const GalleryGroup& group : m_groups) count += group.items.size();
    return count;
}

GalleryCatalog::Place GalleryCatalog::find(StringView name) const {
    // The last word is the model; those before it are its group, or its pack and group
    StringView before[2];
    u32 words = 0;
    for (usize slash = name.find('/'); slash != StringView::kNotFound; slash = name.find('/')) {
        if (words == 2) return {};
        before[words++] = name.substr(0, slash);
        name = name.substr(slash + 1);
    }
    for (u32 g = 0; g < m_groups.size(); ++g) {
        const GalleryGroup& group = m_groups[g];
        const bool fits = words == 0 || (words == 1 && (group.name.view().equalsIgnoreCase(before[0]) || group.pack.view().equalsIgnoreCase(before[0]))) ||
                          (words == 2 && group.pack.view().equalsIgnoreCase(before[0]) && group.name.view().equalsIgnoreCase(before[1]));
        for (u32 i = 0; fits && i < group.items.size(); ++i) {
            if (group.items[i].name.view().equalsIgnoreCase(name)) return {g, i};
        }
    }
    return {};
}

GalleryCatalog::Place GalleryCatalog::findStart(StringView typed, Place from, bool further) const {
    if (typed.empty() || m_groups.empty()) return {};
    if (!from.found() || from.group >= m_groups.size()) from = {0, 0}, further = false;
    const u32 count = m_groups[from.group].items.size();
    for (u32 i = further ? 1 : 0; i < count + (further ? 1u : 0u); ++i) {
        const u32 at = (from.item + i) % max(count, 1u);
        if (at < count && startsLike(m_groups[from.group].items[at].name.view(), typed)) return {from.group, at};
    }
    for (u32 g = 1; g < m_groups.size(); ++g) {
        const u32 group = (from.group + g) % m_groups.size();
        for (u32 i = 0; i < m_groups[group].items.size(); ++i) {
            if (startsLike(m_groups[group].items[i].name.view(), typed)) return {group, i};
        }
    }
    return {};
}

StringView GalleryCatalog::versionName(Place place, u32 version) const {
    const GalleryItem& what = item(place);
    if (what.source != GallerySource::Ship || what.id != 1 || version == 0 || version > what.versions) return {};
    return seafaring::figureNames()[version - 1];
}

u32 stepVersion(u32 version, i32 by, u32 versions) {
    if (versions <= 1) return 1;
    const i32 count = static_cast<i32>(versions);
    const i32 at = ((static_cast<i32>(clamp(version, 1u, versions)) - 1 + by) % count + count) % count;
    return static_cast<u32>(at) + 1;
}

} // namespace sandbox
