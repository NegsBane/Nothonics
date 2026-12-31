#include <Nothonics/Packs/Places/Place.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>

#include "GroundSeam.material.h"

namespace nt::packs::places {

using namespace runtime;

namespace {
// Two things are still made of simple bodies
enum Paint : u8 { Wood, Dark, Iron, Red, Glow, Paints };
enum Form : u8 { Box, Can };
struct Piece {
    Form form;
    Paint paint;
    Vec3 at, size; // of the whole: boxes; cans: radius, height, radius at the top
};
#define PIECES(name, ...) constexpr Piece name[] = {__VA_ARGS__}
PIECES(kWard, {Can, Glow, {0, 0.015f, 0}, {1.05f, 0.02f, 1.05f}}, {Can, Dark, {0, 0.02f, 0}, {0.92f, 0.025f, 0.92f}}, {Can, Glow, {0, 0.03f, 0}, {0.3f, 0.02f, 0.3f}});
PIECES(kWeapons, {Box, Dark, {0, 1.0f, -0.2f}, {2.2f, 1.7f, 0.08f}}, {Box, Wood, {0, 0.1f, 0}, {2.2f, 0.2f, 0.5f}}, {Box, Iron, {-0.7f, 1.0f, -0.12f}, {0.07f, 1.3f, 0.03f}}, {Box, Iron, {-0.2f, 1.0f, -0.12f}, {0.07f, 1.3f, 0.03f}}, {Can, Wood, {0.3f, 1.0f, -0.12f}, {0.025f, 1.7f, 0.025f}}, {Can, Red, {0.8f, 1.1f, -0.13f}, {0.05f, 0.4f, 0.05f}});

struct Cell {
    const char* name;
    What what;
    Ground ground;       // Count: that of its neighbors
    const char* models = nullptr; // kinds of the library, for chance to choose from
    bool leans = false;  // stands with its back against a wall, if there is one
    Span<const Piece> pieces = {};
    i32 thing = -1;      // a medieval::Kind that breaks
};
using G = Ground;
constexpr auto kAsAround = Ground::Count;
i32 k(medieval::Kind kind) { return static_cast<i32>(kind); }
Span<const Cell> cells() {
    using enum What;
    using MK = medieval::Kind;
    static const Cell kCells[] = {
        {"void", Nothing, kAsAround},
        {"floor", Floor, G::Flags},
        {"wall", Wall, kAsAround},
        {"door", Door, G::Flags},
        {"secret_door", Door, G::Flags},
        {"stairs_up", Ornament, G::Flags, "Buildings/StairsUp"},
        {"stairs_down", Ornament, G::Flags, "Buildings/StairsDown"},
        {"hatch_up", Ornament, G::Flags, "Buildings/Ladder"},
        {"hatch_down", Ornament, G::Flags, "Buildings/Hatch"},
        {"elevator_up", Ornament, G::Flags, "Works/Lift"},
        {"elevator_down", Ornament, G::Flags, "Works/Lift"},
        {"tunnel", Ornament, G::Flags, "Buildings/Arch"},
        {"pit_down", Hazard, G::Pit},
        {"entrance", Ornament, G::Flags, "Buildings/Arch"},
        {"exit", Ornament, G::Flags, "Buildings/Arch"},
        {"grass", Floor, G::Grass},
        {"sand", Floor, G::Sand},
        {"snow", Floor, G::Snow},
        {"path", Floor, G::Paving},
        {"water", Hazard, G::Water},
        {"rubble", Ornament, kAsAround, "Rocks/Rubble"},
        {"rock", Wall, kAsAround},
        {"masonry", Wall, kAsAround},
        {"warped", Wall, kAsAround},
        {"silt", Floor, G::Cave},
        {"mosaic", Floor, G::Mosaic},
        {"lava", Hazard, G::Lava},
        {"ice", Hazard, G::Ice},
        {"crystal", Thing, kAsAround, "Rocks/Crystal"},
        {"fungus", Thing, G::Cave, "Plants/Fungus"},
        {"roots", Thing, G::Cave, "Plants/Roots"},
        {"webbing", Ornament, kAsAround, "Plants/Web"},
        {"warding", Ornament, kAsAround, nullptr, false, kWard},
        {"tree", Thing, G::Grass, "Trees/Oak Trees/Beech Trees/Birch Trees/Oak Trees/Willow"},
        {"hedge", Thing, G::Grass, "Plants/Hedge"},
        {"flowers", Ornament, G::Grass, "Plants/Flowers"},
        {"fence", Thing, G::Grass, "Works/Fence"},
        {"table", Thing, kAsAround, nullptr, true, {}, k(MK::Table)},
        {"counter", Thing, kAsAround, "Furniture/Counter"},
        {"bed", Thing, kAsAround, "Furniture/Bed", true},
        {"hearth", Thing, kAsAround, "Furniture/Hearth", true},
        {"machine", Thing, kAsAround, "Works/Machine"},
        {"altar", Thing, kAsAround, "Rocks/Altar"},
        {"bench", Thing, kAsAround, "Furniture/Bench", true},
        {"shelf", Thing, kAsAround, nullptr, true, {}, k(MK::Shelf)},
        {"crate", Thing, kAsAround, nullptr, true, {}, k(MK::Crate)},
        {"barrel", Thing, kAsAround, nullptr, true, {}, k(MK::Barrel)},
        {"statue", Thing, kAsAround, "Rocks/Statue"},
        {"grave", Thing, G::Grass, "Rocks/Grave"},
        {"sign", Thing, kAsAround, "Furniture/Sign"},
        {"tent", Thing, kAsAround, "Works/Tent"},
        {"campfire", Thing, kAsAround, "Works/Campfire"},
        {"chest", Thing, kAsAround, nullptr, true, {}, k(MK::Chest)},
        {"bedroll", Thing, kAsAround, "Furniture/Bedroll"},
        {"dirt", Floor, G::Dirt},
        {"planks", Floor, G::Planks},
        {"gravel", Floor, G::Gravel},
        {"cobbles", Floor, G::Cobbles},
        {"timber_wall", Wall, kAsAround},
        {"iron_wall", Wall, kAsAround},
        {"reinforced_door", Door, G::Flags},
        {"iron_door", Door, G::Flags},
        {"gate", Door, G::Cobbles},
        {"fence_gate", Floor, G::Grass},
        {"lumber_rack", Thing, kAsAround, "Works/Rack", true},
        {"ore_bin", Thing, kAsAround, "Works/Bin", true},
        {"granary", Thing, kAsAround, "Works/Granary"},
        {"workbench", Thing, kAsAround, "Works/Workbench", true},
        {"sawmill", Thing, kAsAround, "Works/Sawmill"},
        {"forge", Thing, kAsAround, "Works/Forge"},
        {"kiln", Thing, kAsAround, "Works/Kiln"},
        {"loom", Thing, kAsAround, "Works/Loom", true},
        {"alchemy_table", Thing, kAsAround, "Furniture/AlchemyTable", true},
        {"quarry", Thing, kAsAround, "Rocks/Quarry"},
        {"mine", Thing, kAsAround, "Works/Mine"},
        {"lumber_yard", Thing, kAsAround, "Works/Woodpile"},
        {"clay_pit", Thing, kAsAround, "Rocks/ClayPit"},
        {"smelter", Thing, kAsAround, "Works/Smelter"},
        {"tannery", Thing, kAsAround, "Works/Tannery", true},
        {"glassworks", Thing, kAsAround, "Works/Glassworks"},
        {"well", Thing, kAsAround, "Works/Well"},
        {"fishing_pier", Thing, G::Planks, "Works/Pier"},
        {"garden_plot", Ornament, G::Soil, "Plants/Vegetables"},
        {"wall_torch", Wall, kAsAround},
        {"lantern_post", Thing, kAsAround, "Furniture/LanternPost"},
        {"brazier", Thing, kAsAround, nullptr, true, {}, k(MK::Brazier)},
        {"glow_crystal", Thing, kAsAround, "Rocks/GlowCrystal"},
        {"support", Ornament, kAsAround, "Works/Support"},
        {"pump", Thing, kAsAround, "Works/Pump"},
        {"drain", Floor, G::Gravel},
        {"vent_shaft", Thing, kAsAround, "Works/Vent"},
        {"watchtower", Ornament, kAsAround, "Works/Watchtower"},
        {"guard_post", Ornament, G::Planks, "Works/Posts"},
        {"spike_pit", Ornament, G::Dirt, "Works/Spikes"},
        {"snare", Ornament, kAsAround, "Plants/Web"},
        {"trap", Ornament, kAsAround, "Works/FloorTrap"},         // Blender/FloorTraps.py: see Place::spikes
        {"sprung_trap", Ornament, kAsAround, "Works/FloorTrap"},
        {"disarmed_trap", Ornament, kAsAround, "Works/FloorTrap"},
        {"alarm_bell", Thing, kAsAround, "Furniture/Bell"},
        {"rally_point", Ornament, kAsAround, "Furniture/Banner"},
        {"local_waystone", Thing, kAsAround, "Rocks/Waystone"},
        {"base_waystone", Thing, kAsAround, "Rocks/Waystone"},
        {"dirt_road", Floor, G::Dirt},
        {"cart_track", Floor, G::Gravel},
        {"rail", Ornament, G::Gravel, "Works/Rail"},
        {"minecart", Ornament, G::Gravel, "Works/Minecart"},
        {"winch", Thing, kAsAround, nullptr, true, {}, k(MK::Winch)},
        {"stable", Thing, kAsAround, "Works/Stable"},
        {"cart_shed", Thing, kAsAround, "Works/Shed"},
        {"dock", Ornament, G::Planks, "Works/Posts"},
        {"bridge", Ornament, G::Planks, "Works/Posts"},
        {"pier", Ornament, G::Planks, "Works/Posts"},
        {"tilled_soil", Floor, G::Soil},
        {"grain_field", Ornament, G::Soil, "Plants/Grain"},
        {"vegetable_field", Ornament, G::Soil, "Plants/Vegetables"},
        {"herb_field", Ornament, G::Soil, "Plants/Herbs"},
        {"mushroom_bed", Ornament, G::Soil, "Plants/MushroomBed"},
        {"berry_bushes", Ornament, G::Grass, "Plants/BerryBush"},
        {"vine_rows", Ornament, G::Soil, "Plants/Vines"},
        {"desert_orchard", Ornament, G::Sand, "Plants/DesertShrub"},
        {"irrigation_channel", Floor, G::Gravel},
        {"coop", Thing, kAsAround, "Works/Coop"},
        {"barn", Thing, kAsAround, "Works/Shed"},
        {"glass_wall", Wall, kAsAround},
        {"crystal_wall", Wall, kAsAround},
        {"banner", Thing, kAsAround, "Furniture/Banner"},
        {"pennants", Ornament, kAsAround, "Plants/Garland"},
        {"trophy", Thing, kAsAround, "Furniture/Trophy", true},
        {"ornamental_tree", Thing, G::Grass, "Trees/OrnamentalTree"},
        {"potted_plant", Thing, kAsAround, "Plants/PottedPlant"},
        {"rug", Ornament, G::Planks, "Furniture/Rug"},
        {"tapestry", Thing, kAsAround, "Furniture/Tapestry", true},
        {"candelabrum", Thing, kAsAround, "Furniture/Candles", true},
        {"bookshelf", Thing, kAsAround, nullptr, true, {}, k(MK::Shelf)},
        {"weapon_rack", Thing, kAsAround, nullptr, false, kWeapons},
        {"spice_shelf", Thing, kAsAround, nullptr, true, {}, k(MK::Shelf)},
        {"guild_sign", Thing, kAsAround, "Furniture/Sign"},
        {"fountain", Thing, G::Paving, "Works/Fountain"},
        {"ornamental_pond", Hazard, G::Water},
        {"lantern_string", Ornament, kAsAround, "Furniture/LightString"},
        {"crystal_lamp", Thing, kAsAround, "Rocks/GlowCrystal"},
        {"wreath", Ornament, kAsAround, "Plants/Garland"},
        {"midwinter_lights", Ornament, kAsAround, "Furniture/LightString"},
        {"garland", Ornament, kAsAround, "Plants/Garland"},
        {"bunting", Ornament, kAsAround, "Plants/Garland"},
        {"portcullis", Door, G::Flags},
        {"vase", Thing, kAsAround, nullptr, true, {}, k(MK::Vase)},
        {"urn", Thing, kAsAround, nullptr, true, {}, k(MK::Urn)},
        {"box", Thing, kAsAround, nullptr, true, {}, k(MK::Box)},
        {"stool", Thing, kAsAround, nullptr, true, {}, k(MK::Stool)},
        {"palm", Thing, G::Sand, "Trees/Palm"},
        {"pine", Thing, G::Grass, "Trees/Pine Trees/Spruce Trees/Cedar"},
        {"site_city", Thing, kAsAround, "Landmarks/City"},
        {"site_dungeon", Thing, kAsAround, "Landmarks/Dungeon"},
        {"site_poi", Thing, kAsAround, "Landmarks/StoneCircle Landmarks/Ruin Landmarks/Shrine Landmarks/TowerFar Landmarks/Mill"},
        {"site_base", Thing, kAsAround, "Landmarks/Camp"},
        {"site_bridge", Thing, kAsAround, "Landmarks/Bridge"},
        {"node_ore", Thing, kAsAround, "Rocks/OreIron Rocks/OreCopper Rocks/OreGold Rocks/OreSilver Rocks/OreGem"},
        {"node_herbs", Thing, kAsAround, "Plants/Heather Plants/Nettle Plants/WildFlowers"},
        {"node_mushrooms", Thing, kAsAround, "Plants/Mushrooms"},
        {"node_berries", Thing, kAsAround, "Plants/BerryBush"},
        {"node_game", Thing, kAsAround, "Works/Bones"}, // what a hunter reads: something ate here, and comes back
        {"node_fish", Thing, kAsAround, "Plants/Cattail Plants/Reeds"},
        {"node_pool", Thing, kAsAround, "Works/Pond"},
        {"node_wood", Thing, kAsAround, "Plants/LogPile Plants/Log"},
        {"open_chest", Thing, kAsAround, nullptr, true, {}, k(MK::Chest)}, // somebody has opened it: its lid is up. A `chest` that becomes one lifts it
        // On the wall beside it, or standing on the floor: Place::addThing. People walk past it. Pulled: its handle is on the other side
        {"lever", Ornament, kAsAround, "Works/Lever"},
        {"pulled_lever", Ornament, kAsAround, "Works/Lever"},
        // Stairs up to higher ground, of stone or of timber: PlacePlan::heights. Where there is nothing to climb they are paving
        {"steps", Floor, G::Paving},
        {"timber_steps", Floor, G::Planks},
        // What stands about in streets, yards and fields
        {"stone_fence", Thing, G::Grass, "Works/StoneFence"},
        {"fruit_tree", Thing, G::Grass, "Trees/FruitTree"},
        {"market_stall", Thing, kAsAround, "Works/MarketStall"},
        {"cart", Thing, kAsAround, "Works/Cart"},
        {"wagon", Thing, kAsAround, "Works/Wagon"},
        {"wheelbarrow", Thing, kAsAround, "Works/Wheelbarrow"},
        {"haystack", Thing, kAsAround, "Works/Haystack"},
        {"beehives", Thing, kAsAround, "Works/Beehives"},
        {"trough", Thing, kAsAround, "Works/Trough"},
        {"sacks", Thing, kAsAround, "Furniture/Sacks"},
        {"signpost", Thing, kAsAround, "Works/Signpost"},
        // Ground that nobody has explored: Place::addThing and Place::updateMist make its trees and its fog
        {"mist", Thing, kAsAround},
        // A clearing: tall grass and flowers that somebody could cut. Place::addThing
        {"meadow", Ornament, G::Grass},
        {"notice_board", Thing, kAsAround, "Furniture/NoticeBoard", true},
        // As `watchtower`, but on four piers of stone: people walk through under it, too
        {"stone_watchtower", Ornament, kAsAround, "Works/StoneWatchtower"},
        // Wild ground that is in the way until somebody clears it: Place::addThing. Nobody walks through, arrows fly over
        {"shrubs", Thing, kAsAround, "Plants/Bush"},
        {"cactus", Thing, kAsAround, "Plants/Cactus"},
        {"reeds", Thing, kAsAround, "Plants/Reeds"},
        {"drift", Thing, kAsAround}, // a dune on sand, a bank of snow elsewhere: driftBank()
        {"tar_pool", Hazard, G::Water}, // a pond of black tar
        // What stands in halls, crypts, mines and caves. Pillars reach from the floor to the ceiling, however high that is
        {"pillar", Thing, kAsAround, "Rocks/Column"},
        {"broken_pillar", Thing, kAsAround, "Rocks/ColumnBroken"},
        {"cave_pillar", Thing, kAsAround, "Rocks/CaveColumn"},
        {"stalagmites", Thing, kAsAround}, // a few of them: Place::addThing
        {"boulder", Thing, kAsAround, "Rocks/Boulder"},
        {"giant_mushroom", Thing, kAsAround, "Trees/GiantMushroom"},
        {"tomb", Thing, kAsAround, "Rocks/Tomb"},
        {"idol", Thing, kAsAround, "Rocks/Idol", true},
        {"obelisk", Thing, kAsAround, "Rocks/Obelisk"},
        {"throne", Thing, kAsAround, "Furniture/Throne", true},
        {"cauldron", Thing, kAsAround, "Furniture/Cauldron"},
        {"cook_spit", Thing, kAsAround, "Works/CookSpit"},
        {"armor_stand", Thing, kAsAround, "Furniture/ArmorStand", true},
        {"tool_rack", Thing, kAsAround, "Furniture/ToolRack", true},
        {"trunk", Thing, kAsAround, "Furniture/Trunk", true},
        {"desk", Thing, kAsAround, "Furniture/Desk", true},
        {"cupboard", Thing, kAsAround, "Furniture/Cupboard", true},
        {"bookstand", Thing, kAsAround, "Furniture/Bookstand"},
        {"gong", Thing, kAsAround, "Furniture/Gong", true},
        {"stocks", Thing, kAsAround, "Works/Stocks"},
        {"cage", Thing, kAsAround, "Works/Cage"},
        {"millstone", Thing, kAsAround, "Works/Millstone"},
        {"press", Thing, kAsAround, "Works/Press", true},
        {"charcoal", Thing, kAsAround, "Works/CharcoalPile"},
        // What lies on a floor, and people walk over it: Place::addThing strews it
        {"bones", Ornament, kAsAround},
        {"skeleton", Ornament, kAsAround},
        {"pebbles", Ornament, kAsAround},
        {"mushrooms", Ornament, kAsAround},
        {"litter", Ornament, kAsAround},
        {"papers", Ornament, kAsAround},
        {"candles", Ornament, kAsAround},
        {"straw_mats", Ornament, kAsAround},
        {"stalactites", Ornament, kAsAround}, // they hang from the ceiling
        {"cobwebs", Ornament, kAsAround},     // high up in a corner, where there is one
    };
    return kCells;
}
} // namespace

u32 placeCells() { return static_cast<u32>(cells().size()); }
u32 placeCell(StringView name) {
    const Span<const Cell> all = cells();
    for (u32 i = 0; i < all.size(); ++i) {
        if (name == all[i].name) return i;
    }
    return 1;
}
const char* placeCellName(u32 cell) { return cells()[min(cell, placeCells() - 1)].name; }
What whatIs(u32 cell) { return cells()[min(cell, placeCells() - 1)].what; }
Ground groundOf(u32 cell) { return cells()[min(cell, placeCells() - 1)].ground; }
bool sameThing(u32 before, u32 after) {
    constexpr const char* kPairs[][2] = {{"chest", "open_chest"}, {"lever", "pulled_lever"}};
    if (before == after) return true;
    for (const auto& pair : kPairs) {
        const u32 a = placeCell(pair[0]), b = placeCell(pair[1]);
        if ((before == a && after == b) || (before == b && after == a)) return true;
    }
    return false;
}
bool walkable(u32 cell) {
    const What what = whatIs(cell);
    return what == What::Floor || what == What::Door || what == What::Ornament;
}
i32 brokenAs(u32 cell) { return cells()[min(cell, placeCells() - 1)].thing; }

bool leansOn(u32 cell) { return cells()[min(cell, placeCells() - 1)].leans; }
bool hidden(u32 cell) {
    static const u32 mist = placeCell("mist");
    return cell == mist;
}

void PlaceKit::create(Engine& engine) {
    m_engine = &engine;
    m_paints.clear(), m_drawn.clear(), m_plain.clear();
    for (render::MaterialId& m : m_waters) m = render::kInvalidId;
    m_drawn.resize(placeCells());
    for (render::MeshId& mesh : m_drawn) mesh = render::kInvalidMesh;
    if (!library.create(engine)) NT_LOG_ERROR("Places", "The models are not there: places stay empty");
    fire = basics::makeCampfire(), embers = basics::makeFlames();
    mist = basics::makeFogBank(kCell), parting = basics::makeFogBank(kCell, true);
    rest();
}

void PlaceKit::rest() {
    if (m_engine && !m_engine->headless()) {
        for (const Seam& seam : m_seams) m_engine->scene().removeMaterial(seam.material);
    }
    m_seams.clear();
    library.clear();
    m_paints.clear();
    if (!m_engine || m_engine->headless()) return void(m_paints.resize(Paints));
    m_paints.pushAll(library.material("WoodOak"), library.material("WoodDark"), library.material("Steel"), library.material("Cloth", 0xA8443A), glow(0xFFD9A0));
}

u32 PlaceKit::kindFor(u32 cell, u32 luck) const {
    const char* const models = cells()[min(cell, placeCells() - 1)].models;
    if (!models) return models::kNoKind;
    Array<StringView> names;
    for (StringView rest = models; !rest.empty();) {
        const usize space = rest.find(" ");
        names.push(space == StringView::kNotFound ? rest : rest.substr(0, static_cast<u32>(space)));
        rest = space == StringView::kNotFound ? StringView() : rest.substr(static_cast<u32>(space) + 1);
    }
    return models::findKind(names[models::mixLuck(luck, 77) % names.size()]);
}

// Surfaces that shine or that nothing else has
render::MaterialId PlaceKit::plain(u32 color, f32 roughness, f32 nits) {
    if (!m_engine || m_engine->headless()) return {};
    for (const Plain& p : m_plain) {
        if (p.color == color && p.roughness == roughness && p.nits == nits) return p.material;
    }
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(color), desc.roughness = roughness;
    if (nits > 0.0f) desc.emissive = desc.baseColor, desc.emissiveIntensity = nits;
    m_plain.push(Plain{color, roughness, nits, m_engine->scene().addMaterial(desc)});
    return m_plain.back().material;
}

namespace {
render::MaterialDesc lookOf(PlaceKit::Water kind, f32 ice) {
    render::WaterSheetLook look;
    look.told = true, look.walled = kind != PlaceKit::Water::River, look.ice = ice;
    if (kind == PlaceKit::Water::River) look.scattering = {0.016f, 0.082f, 0.092f, 1}, look.absorption = {1.7f, 0.85f, 0.75f};
    else if (kind == PlaceKit::Water::Pond) look.scattering = {0.014f, 0.060f, 0.058f, 1}, look.absorption = {1.9f, 1.05f, 1.1f};
    else look.scattering = {0.012f, 0.030f, 0.025f, 1}, look.absorption = {1.3f, 0.85f, 0.95f}, look.sky = 0.0f, look.ice = 0.0f; // dark, and no sky in it
    return render::waterSheet(look);
}
} // namespace

render::MaterialId PlaceKit::water(Water kind) {
    if (!m_engine || m_engine->headless()) return {};
    render::MaterialId& material = m_waters[static_cast<u32>(kind)];
    if (material == render::kInvalidId) material = m_engine->scene().addMaterial(lookOf(kind, m_ice));
    return material;
}

render::MaterialId PlaceKit::grime(bool stone, bool inside, Ground around, u32 luck) {
    if (!inside && (around == Ground::Snow || around == Ground::Sand)) return ground(around, 0, luck);
    return !stone || (inside ? luck / 3 % 3 : luck / 3 % 4) == 0 ? library.material("Ground_Dirt_1", 0x9CA4B0) : library.material("Moss", inside ? 0xD8D8C0 : 0xC8CCB0);
}

render::MaterialId PlaceKit::crumbs() { return library.material("Ground_Gravel_2", 0x8C857A); }

render::MaterialId PlaceKit::wetStone() { return library.material("Ground_Cave_1", 0x6E7478); }

void PlaceKit::frost(f32 much) {
    library.frost(much);
    if (much == m_ice) return;
    m_ice = much;
    for (u32 i = 0; i < static_cast<u32>(Water::Count); ++i) {
        if (m_waters[i] != render::kInvalidId) m_engine->scene().setMaterial(m_waters[i], lookOf(static_cast<Water>(i), m_ice));
    }
}

render::MaterialId PlaceKit::version(const char* name, u32 luck, u32 color) {
    // A color of the plan is how the stones look on the whole. They have a color already, so they only lean towards it
    u32 tint = 0xFFFFFF;
    if (color) {
        const u32 r = color >> 16 & 255, g = color >> 8 & 255, b = color & 255, most = max(max(r, g), max(b, 1u));
        const auto soft = [&](u32 c) { return (255 + c * 255 / most) / 2; };
        tint = soft(r) << 16 | soft(g) << 8 | soft(b);
    }
    return library.material(String::format("%s_%u", name, 1 + luck % 3).view(), tint);
}

render::MaterialId PlaceKit::ground(Ground kind, u32 color, u32 luck) {
    static constexpr const char* const kNames[] = {"Ground_Flags", "Ground_Grass", "Ground_Sand", "Ground_Snow", "Ground_Paving", "Ground_Cave", "Ground_Mosaic", "Ground_Dirt", "Ground_Planks", "Ground_Gravel",
                                                   "Ground_Cobbles", "Ground_Soil", nullptr, "Ground_Lava", "Ground_Ice", nullptr, nullptr};
    if (const char* const name = kNames[static_cast<u32>(kind)]) return version(name, luck, color);
    return kind == Ground::Water ? plain(0x2A5570, 0.05f) : plain(0x050507, 1.0f);
}

render::MaterialId PlaceKit::seam(const render::MaterialId (&grounds)[3], u32 kinds, u32 laid, f32 wander) {
    if (!m_engine || m_engine->headless()) return {};
    for (const Seam& s : m_seams) {
        if (s.of[0] == grounds[0] && s.of[1] == grounds[1] && s.of[2] == grounds[2] && s.kinds == kinds && s.wander == wander) return s.material;
    }
    if (m_seamShader == render::kStandardShader) m_seamShader = m_engine->renderer().addMaterialShader(kGroundSeamMaterial, "Ground seam");
    render::MaterialDesc desc; // (for what does not run the shader, as light that bounces)
    desc.baseColor = {0.25f, 0.22f, 0.16f, 1}, desc.roughness = 0.9f, desc.ground = true, desc.shader = m_seamShader;
    f32 number[3], dark[3];
    for (u32 i = 0; i < 3; ++i) {
        const bool any = grounds[i] != render::kInvalidId;
        number[i] = any ? static_cast<f32>(grounds[i]) : -1.0f, dark[i] = !any ? 0.0f : wander == 0.0f ? 0.0f : laid >> i & 1 ? 0.9f : 0.3f; // (joints between stones fill first)
    }
    desc.custom[0] = {number[0], number[1], number[2], static_cast<f32>(kinds)}, desc.custom[1] = {dark[0], dark[1], dark[2], wander};
    m_seams.push(Seam{{grounds[0], grounds[1], grounds[2]}, kinds, wander, m_engine->scene().addMaterial(desc)});
    return m_seams.back().material;
}

render::MaterialId PlaceKit::wall(u32 cell, u32 color, u32 luck) {
    static constexpr struct {
        const char *cell, *material;
    } kWalls[] = {{"rock", "Wall_Rock"}, {"roots", "Wall_Roots"}, {"masonry", "Wall_Masonry"}, {"timber_wall", "Wall_Timber"}, {"iron_wall", "Wall_Iron"}, {"warped", "Wall_Warped"},
                  {"glass_wall", "Wall_Glass"}, {"crystal_wall", "Wall_Crystal"}, {"plaster", "Wall_Plaster"}};
    const StringView name = placeCellName(cell);
    for (const auto& w : kWalls) {
        if (name == w.cell) return version(w.material, luck, color);
    }
    return version("Wall_Dungeon", luck, color);
}

render::MaterialId PlaceKit::roof(u32 luck) {
    return roofing(luck).cover;
}

// Thatch is a hand thick and more and steep, so that the rain runs off; what is laid in courses is thin and lies flatter
PlaceKit::Roofing PlaceKit::roofing(u32 luck) {
    static constexpr struct {
        const char *cover, *edge;
        f32 thick, edgeHigh, pitch;
    } kRoofings[] = {{"RoofTile", "RoofTile", 0.17f, 0.09f, 0.5f}, {"RoofShingle", "RoofShingle", 0.14f, 0.06f, 0.55f}, {"RoofSlate", "RoofSlate", 0.13f, 0.05f, 0.5f}, {"RoofThatch", "Straw", 0.38f, 0.3f, 0.72f}, {"RoofTile", "RoofTile", 0.17f, 0.09f, 0.5f}};
    const auto& r = kRoofings[luck % 5];
    return {library.material(r.cover), library.material(r.edge), r.thick, r.edgeHigh, r.pitch};
}

render::MeshId PlaceKit::drawn(u32 cell) {
    if (m_drawn[cell] != render::kInvalidMesh) return m_drawn[cell];
    const Span<const Piece> pieces = cells()[cell].pieces;
    if (pieces.empty() || m_engine->headless()) return render::kInvalidMesh;
    geometry::Mesh all;
    for (const Piece& piece : pieces) {
        geometry::Mesh shape = piece.form == Box ? geometry::makeCube(piece.size).toMesh(1.0f) : geometry::makeCylinder(1.0f, 1.0f, 20).toMesh(1.0f);
        shape.submeshes.clear();
        shape.submeshes.push(geometry::Submesh{0, shape.indices.size(), piece.paint});
        all.append(shape, Mat4::translation(piece.at) * Mat4::scale(piece.form == Box ? Vec3{1.0f} : Vec3{piece.size.x, piece.size.y, piece.size.x}));
    }
    return m_drawn[cell] = m_engine->scene().addMesh(all, "Drawn cell");
}

} // namespace nt::packs::places
