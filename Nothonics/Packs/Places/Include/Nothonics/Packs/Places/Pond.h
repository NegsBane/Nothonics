#pragma once

#include <Nothonics/Packs/Places/Place.h>

// Water in open ground: a pond with soft banks, however many cells it has. The ground of a cell of water sinks from its edge to
// the bed, along a shore that is round at the corners and nowhere quite straight, and cells beside each other are one water. Where
// something is laid beside it, a street or a quay, it has a wall there instead, which Place makes.
namespace nt::packs::places {

inline constexpr f32 kPondLevel = -0.2f; // m: the surface below the ground around
inline constexpr f32 kPondBed = -0.97f;  // and the bed, where it is deepest

// What of a neighbor of a cell of water is shore, and what is a wall
enum class Shore : u8 { Water, Soft, Hard };
Shore shoreAt(const PlacePlan& plan, i32 x, i32 y);

// How far a point of a cell of water is from its shore, m: 0 on the edge of the ground, more on the way to the middle
f32 pondDepth(const PlacePlan& plan, i32 x, i32 y, Vec2 at);
// The bank of one cell, m, in the space of the place at height 0; empty in the middle of a wide water, whose bed is flat (kPondBed)
struct PondBank {
    Array<Vec3> at, normals;
    Array<u32> indices;
};
void pondBank(const PlacePlan& plan, i32 x, i32 y, PondBank& out);

// How far a point of a cell of water is from the edge of the water that is seen, m: below 0 beyond it. All that is no water is
// its shore: a pond's bank, the stones around a basin (`rim` m wide), a wall. No more than 2.5
f32 shoreFar(const PlacePlan& plan, i32 x, i32 y, Vec2 at, f32 rim);
// The surface over one cell, added to a mesh that render::waterSheet() draws. Cells beside each other fit
void pondSurface(const PlacePlan& plan, i32 x, i32 y, f32 level, f32 rim, geometry::Mesh& out);

// The opposite of a pond: what the wind has heaped up. Cells of "drift" beside each other are one dune, or one bank of snow, that
// rises from the ground at its edge to about the height of a man's chest. The ground of one cell, as pondBank gives it
f32 driftHeight(const PlacePlan& plan, i32 x, i32 y, Vec2 at);
void driftBank(const PlacePlan& plan, i32 x, i32 y, PondBank& out);

} // namespace nt::packs::places
