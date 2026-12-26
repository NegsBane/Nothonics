#pragma once

#include <Nothonics/Geometry/Model.h>
#include <Nothonics/Packs/Seafaring/ShipModel.h>
#include <Nothonics/Runtime/Breakable.h>

namespace nt::packs::seafaring {

// One version of the ship from the files of the Models pack (Ship.md there), made ready by a loader's job.
struct ShipShape {
    ShipPlan plan;
    runtime::BreakableModel model;
    // What its submeshes mean by `material`: the first kStuffs are Stuff, as everywhere; more follow.
    struct Look {
        String surface; // of the library: "WoodOak"; empty: the program's own
        u32 stuff = kStuffs; // whose color it has; kStuffs: its own
        bool cloth = false, sail = false;
    };
    Array<Look> looks;
    struct Piece {
        String name; // of the node: "yard0", "on328_rug"
        geometry::Mesh mesh;
        Array<geometry::MeshLod> lods;
    };
    Array<Piece> pieces; // that hang on it
    Array<Vec3> lights;  // in the cabin and on the lower deck
    u32 replaced = 0;    // parts of the hull that came from the files
};

// Which file a node is in does not matter: nodes have different names.
inline constexpr const char* kShipFiles[] = {"SideLeft", "SideRight", "Bones", "Stern", "Decks", "Rooms", "Masts", "Fittings", "Cabin", "LowerDeck", "Rigging", "Yards", "Wheel", "Rudder", "Door", "Extras", "RepairPatch"};
inline constexpr u32 kShipVersions = 3;

bool readShip(Span<const geometry::ModelData> files, ShipShape& out);

} // namespace nt::packs::seafaring
