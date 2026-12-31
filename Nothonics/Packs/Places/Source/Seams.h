#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/Packs/Places/Place.h>

// The ground of a cell, cut where another ground meets it, so that the line between the two can wander: nothing in a world ends
// along a ruler. Along such a border lies a strip that is half of each, and the shader GroundSeam decides where in it the line runs.
// Whoever has the same corner of a cell cuts there in the same way, so that all pieces fit whatever is made first.
//
// It knows no engine: Place gives the pieces their materials.
namespace nt::packs::places {

inline constexpr f32 kSeam = 0.6f;       // m: how far on both sides of a border the line can get
inline constexpr f32 kSeamAtWall = 0.5f; // m: how far from a thin wall what lies at its foot can get
inline constexpr f32 kThinWall = 0.25f;  // m: half of a wall of a house

struct SeamGround {
    static constexpr u8 kNone = 0xFF; // nothing is drawn there: water, a pit, stairs
    static constexpr u8 kWall = 0xFE; // it is filled up to the ceiling
    static constexpr u8 kCrumbs = 0x30; // no Ground, but what lies at the foot of a wall under the earth: small stones and dust
    static constexpr u8 kBeyond = 0x40; // and a Ground: that goes on there as one large plate, so the line stays on this side of its edge
    // What lies on the quarter of a cell in that corner (bit 0: to the east, bit 1: to the south): a Ground, kNone or kWall
    FunctionRef<u8(i32 x, i32 y, u32 corner)> of;
    // What gathers at the foot of walls: a Ground, or kNone where floors are swept
    FunctionRef<u8(i32 x, i32 y, u32 corner)> foot;
    FunctionRef<bool(i32 x, i32 y)> thin; // a wall of a house stands on the cell
    // And whether it goes on slantwise from the middle to that corner (as for `of`): then the ground on both sides of it is another
    FunctionRef<bool(i32 x, i32 y, u32 corner)> slants;
};

// A piece of ground: a triangle or a quad, and how much there is of each of up to three grounds at its corners
struct SeamPiece {
    Vec3 at[4];
    Vec3 normal[4];
    f32 much[4][3]; // sums up to 1
    u8 ground[3];   // the lower one first: snow lies on grass, grass grows over stone. kNone: there are fewer
    bool seam() const { return ground[1] != SeamGround::kNone; }
};

// arms: of a cell with a thin wall, to which sides it goes on: bits 0 north, 1 east, 2 south, 3 west. 16: no thin wall is there
void seamCell(i32 x, i32 y, const Relief& relief, u32 arms, const SeamGround& ground, Array<SeamPiece>& out);
// Of stones or boards. Where two such floors meet there is a joint, as straight as the floors: each ends at its own border
bool seamLaid(u8 ground);
inline constexpr f32 kSeamOwn = 0.52f; // so much of its own ground a cell has there at its border
// Which of two grounds lies on the other: the one with the larger number
u32 seamRank(Ground ground);

} // namespace nt::packs::places
