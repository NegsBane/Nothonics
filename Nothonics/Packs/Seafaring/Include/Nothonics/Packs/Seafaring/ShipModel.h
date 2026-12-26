#pragma once

// A ship of three masts and eight cannons, 22 m long: built of the planks, beams and spars that it falls into, and of what
// swims, sails and floods by the same lines. ShipKit (Ship.h) makes ships of it that can be sailed.
//
// People of up to 2.1 m can walk on three levels: the deck with the higher ones at both ends, the captain's cabin below the
// quarterdeck, and the lower deck, down the stair of the companionway.
//
// The space of the ship: -z is ahead, y up, and the water at rest is at 0.

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Math/DrySpace.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Physics/Vessel.h>

namespace nt::packs::seafaring {

// Materials of the parts, and of what hangs on them.
enum Stuff : u32 {
    kHull,   // planks of the sides
    kBottom, // and below the water
    kBand,   // the painted ones along the guns: once from the deck to the rail, see kStripeLength in Looks.h
    kDeck,
    kTimber, // masts, beams, stairs
    kDark,   // rails, wales
    kGold,
    kIron,
    kGlass,
    kSplit,  // inside
    kRope,
    kPaint,    // the color of the band, without its pattern: lids, walls, railings
    kCarriage, // of the guns
    kGun,
    kGunTrim,
    kFigure,   // at the bow
    kPatch,    // new boards, where something has been mended
    kStuffs,
};

inline constexpr f32 kDeckHeight = 1.3f, kQuarterdeck = 3.6f, kForecastle = 2.15f, kLowerDeck = -1.05f;
inline constexpr f32 kQuarterFront = 4.5f, kForecastleEnd = -6.6f; // z, where the higher decks begin
inline constexpr f32 kLowerEnd = 6.0f;                 // z, of the lower deck, to both sides of the middle
inline constexpr f32 kStairFront = -4.45f, kStairBack = -1.77f, kStairHalf = 0.6f; // the opening of the companionway
inline constexpr f32 kDoorWide = 0.8f, kDoorHigh = 2.12f; // of each half of the cabin's door
inline constexpr u32 kMasts = 3, kGuns = 8, kSails = 6;

struct ShipPlan {
    struct Mast {
        Vec3 foot{};          // on the deck
        f32 joint = 0, top = 0; // heights: where the topmast begins, and ends
        f32 radius = 0.2f;
        u32 lower = 0, upper = 0; // parts: from the deck to the joint, and the topmast
    };
    // A sail hangs on a yard that turns around the mast.
    struct SailSpot {
        u32 mast = 0, part = 0;     // the part of the mast that carries it
        Vec3 pivot{};               // the yard's middle
        Vec3 corners[4]{};          // from there: top left, top right, bottom left, bottom right, as set
        f32 yard = 0;               // half its length; 0: a sail between ropes
        bool square = true;         // turns with the braces; others swing a little by themselves
        u32 columns = 9, rows = 7;
    };
    struct Gun {
        Vec3 at{};                  // the pivot of the barrel
        f32 side = 1;               // 1: to the right
        u32 part = 0;               // its carriage
    };
    Mast masts[kMasts];
    SailSpot sails[kSails];
    Gun guns[kGuns];
    // The cabin's door has two leaves, that are not parts of the ship but hang on it.
    struct Door {
        Vec3 hinge{};               // its foot
        f32 side = 1;               // 1: hangs at the right
        u32 part = 0;               // the wall above it
    };
    Door doors[2];
    Vec3 helm{};   // the middle of the wheel
    u32 helmPart = 0;
    Vec3 rudder{}; // the top of its post
    u32 rudderPart = 0;
    Vec3 figure{}; // the place of the figurehead
    u32 figurePart = 0;
    Vec3 lanterns[2]{};
    Vec3 flags[2]{}; // foot of the flag: on the mainmast and at the stern
    Array<f32> skin; // for runtime::SailingVessel
    DrySpace dry;    // too: the hold with the lower deck, and the cabin
    // How somebody mends a part who stands nearby.
    enum class Mending : u8 {
        No,    // it takes a shipyard
        Yes,   // it comes back, of new wood
        Boards // and battens are nailed across, at `patch`
    };
    struct Repair {
        Mending how = Mending::No;
        Aabb box{}; // of the part
        Transform patch; // the middle of its outer face: x along it, y across, z out of it
        Vec2 size{};     // half of the face
        bool inside = false; // can be seen from there, too
    };
    Array<Repair> repairs; // for each part
};

// Half the width of the hull at a height and a place along the ship.
f32 hullWidth(f32 y, f32 z);
// The parts, in the order that the plan's numbers mean; meshes must stay as long as the parts are used.
struct ShipParts {
    Array<UniquePtr<geometry::Mesh>> meshes;
    Array<geometry::FracturePart> parts;
};
void buildShip(ShipParts& out, ShipPlan& plan);
// The hull up to the deck as one closed mesh, for makeFloatCells.
void buildFloat(geometry::Mesh& mesh);
// Shrouds and stays of a mast, down to the hull; submesh materials are Stuff.
void buildRigging(const ShipPlan& plan, u32 mast, geometry::Mesh& mesh);
// The rest that hangs on a ship, each around its own pivot
geometry::Mesh buildYard(f32 half);             // along x
geometry::Mesh buildSpars(const ShipPlan::SailSpot& spot); // of a sail behind a mast: above and below it
geometry::Mesh buildBundle(f32 half);           // a sail that is taken in, below the yard
geometry::Mesh buildBarrel();                   // muzzle towards -z, turns around the origin
geometry::Mesh buildPatch(const ShipPlan& plan, u32 part); // what is nailed over a part that has been mended; empty for some
geometry::Mesh buildHammer();                   // held at the origin, its head up
geometry::Mesh buildWheel();                    // turns around z
geometry::Mesh buildDoor(f32 side);             // a leaf, turns around y at its hinge, closed as built; side as in ShipPlan::Door
geometry::Mesh buildRudder();                   // turns around y, reaches towards +z
inline constexpr f32 kMuzzle = 1.42f;           // from the barrel's pivot

void describeVessel(const ShipPlan& plan, physics::VesselDesc& desc);

} // namespace nt::packs::seafaring
