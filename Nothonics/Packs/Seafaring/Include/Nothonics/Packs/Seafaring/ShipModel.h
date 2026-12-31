#pragma once

// A ship of three masts and eight cannons, 22 m long: built of the planks, beams and spars that it falls into, and of what
// swims, sails and floods by the same lines. ShipKit (Ship.h) makes ships of it that can be sailed.
//
// People of up to 2.1 m can walk on three levels: the deck with the higher ones at both ends, the captain's cabin below the
// quarterdeck, and the lower deck, down the stair of the companionway.
//
// And smaller vessels (ShipKind), which are made of files alone: the program reads their parts, their lines and the places on
// them. A ShipPlan says of each what is where, so that Ship and Voyage sail all of them alike.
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

// Models/Blender/Vessels.py builds all but the first
enum class ShipKind : u8 {
    GreatShip,   // three masts, eight cannons
    FishingBoat, // open, a lug sail and two pairs of oars
    Cog,         // high, one square sail, a castle aft
    Unireme,     // a long low galley with a bank of oars a side
    Bireme,      // a larger one, with two
    RowBoat,     // for two: one pulls a pair of oars, the other sits at the stern
    Canoe,       // for two, who paddle
    Count
};
const char* shipName(ShipKind kind);

inline constexpr f32 kDeckHeight = 1.3f, kQuarterdeck = 3.6f, kForecastle = 2.15f, kLowerDeck = -1.05f;
inline constexpr f32 kQuarterFront = 4.5f, kForecastleEnd = -6.6f; // z, where the higher decks begin
inline constexpr f32 kLowerEnd = 6.0f;                 // z, of the lower deck, to both sides of the middle
inline constexpr f32 kStairFront = -4.45f, kStairBack = -1.77f, kStairHalf = 0.6f; // the opening of the companionway
inline constexpr f32 kDoorWide = 0.8f, kDoorHigh = 2.12f; // of each half of the cabin's door
inline constexpr u32 kMasts = 3, kGuns = 8, kSails = 6; // the most that any has

// How wide a hull is, by height and place, for those that no formula describes.
struct HullTable {
    static constexpr u32 kUp = 24, kAlong = 48;
    Aabb box{};
    Array<f32> half; // kAlong for each height, from the lowest up
    f32 at(f32 y, f32 z) const; // 0 outside; above it as wide as its edge
};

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
        Quat lean{};                // of the furled sail, when the yard is not level
    };
    struct Gun {
        Vec3 at{};                  // the pivot of the barrel
        f32 side = 1;               // 1: to the right
        u32 part = 0;               // its carriage
    };
    ShipKind kind = ShipKind::GreatShip;
    u32 mastCount = kMasts, sailCount = kSails, gunCount = kGuns, doorCount = 2, flagCount = 2; // that it has of those below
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
    u32 flagMast = 1;

    // Where people are, in the ship, and how it feels to be there
    f32 deck = kDeckHeight;
    Vec3 helmFeet{0, kQuarterdeck, 6.0f}, ropes{}; // of whoever steers, and of who works the sails
    Array<Vec3> posts;                 // of the hands
    Array<Vec3> boarding;              // where those stand first who come over the rail
    f32 climbFront = -5.5f, climbBack = 1.8f, climbIn = 1.6f; // where somebody climbs aboard out of the water: z, and how far inside
    f32 front = -11.5f, back = 10.8f;  // z, between which one is aboard
    bool rooms = true;                 // it has some below the deck, with ways to them
    // Of the smaller ones: the floors below the main deck, from the upper one down; the ways between them, from the feet of who is about
    // to go down to those of who has come down; and the front of the cabin, in the middle of its floor
    Array<f32> floors;
    struct Way {
        Vec3 top{}, foot{};
    };
    Array<Way> ways;
    Vec3 cabin{};
    bool hasCabin = false;
    Way castle{};                      // up to the deck over the cabin: here `top` is up there
    u32 deckOf(f32 y) const;           // 0: the main deck or above it; else the number of the floor, from 1 on, that somebody at y is on
    f32 room = 8.0f, lift = 2.6f;      // for a camera behind whoever steers: how far off, and how much higher

    // What only the smaller ones have
    struct Rudder {
        Transform place;               // turns around its own y
        u32 part = 0;
    };
    Array<Rudder> rudders;
    struct Oar {
        Vec3 lock{};                   // where it turns
        f32 side = 1;
        u32 bank = 0;                  // 0: the lowest
    };
    Array<Oar> oars;
    u32 oarPart = 0;
    f32 oarLength[2] = {3.0f, 3.0f};   // outside of its lock, by bank
    f32 oarInside[2] = {0.9f, 0.9f};   // and inside of it: where the hands are, or the upper one on a paddle
    bool rowsAlways = false;           // a galley: they help the sail. Others take them in while they sail
    // A small boat without a sail. Those in it do not walk about, but sit; its oars are theirs
    struct Seat {
        Vec3 at{};                     // of the hips
        f32 yaw = 0.0f;                // which way they look, compared with the boat
        f32 floor = 0.0f;              // below their feet
    };
    Array<Seat> seats;
    bool paddled = false;              // each has a paddle of their own, by the number of the seat; else the first has all oars
    bool oarsOnly() const { return !seats.empty(); }
    struct Line {                      // a rope from the sail to the hull: moves along with both
        u32 from = 0;                  // a corner as in SailSpot, or 4, 5: the left or right end of the yard
        Vec3 to{};
    };
    Array<Line> lines;
    HullTable table;
    Array<physics::FloatCell> cells;   // of its lines, for describeVessel
    f32 width(f32 y, f32 z) const;     // half of it: hullWidth, or the table's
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

// Half the width of the great ship's hull at a height and a place along the ship.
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

// What drives and holds it: every kind has its own way to sail. Also of the plans of files.
void describeVessel(const ShipPlan& plan, physics::VesselDesc& desc);
// How the crew of one with oars rows: the speed that they reach by themselves in m/s, and how fast they get there.
struct Rowing {
    f32 speed = 0.0f, power = 0.0f; // m/s and m/s^2
    f32 seconds = 2.0f;             // for a stroke, when they pull as hard as they can
};
Rowing rowingOf(ShipKind kind);

} // namespace nt::packs::seafaring
