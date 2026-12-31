#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

// The heights of a place that is made of cells: hills, terraces, sunken squares, and the stairs between them. Each cell has a
// level, a whole number of steps of half a meter. Between neighbors one step apart the ground slopes, and everybody walks up. Where
// it is more it breaks off: a wall holds the higher ground, and only stairs lead up there.
//
//   Relief relief;  relief.make(width, height, levels, kinds);   // no levels: all of it is flat
//   relief.at(x, z);                                             // how high somebody stands there, m
//   relief.passes(ax, ay, bx, by);                               // whether one can walk from a cell to the next
//   relief.cell(x, y, quads);                                    // what it looks like, and what bodies bump into
//
// It knows no engine and draws nothing: Place does.
namespace nt::packs::places {

class Relief {
public:
    static constexpr f32 kCell = 3.0f;    // m: as kCell of places
    static constexpr f32 kStep = 0.5f;    // m: how high one level is
    static constexpr i32 kWalkUp = 1;     // levels: so far apart, neighbors are one slope
    static constexpr i32 kStairsMost = 4; // levels that one cell of stairs takes: two meters
    static constexpr i32 kMargin = 8;     // cells beyond the edge in which the ground comes back to level 0

    enum Kind : u8 {
        Loose = 0,  // ground: it bends to what is beside it
        Level = 1,  // a floor, a door, the ground under a well: as flat as a table, and the ground beside it comes up to it
        Stairs = 2, // steps, if there is something to climb beside it
        Shut = 4,   // nobody walks there: stairs neither begin nor end at it. Together with one of the others
        Block = 8   // filled from below the lowest ground up to the ceiling, as a wall under the earth is: it has no ground, nothing
                    // stands at its sides, and the ground beside it goes on to it as if it were not there. Together with Shut
    };

    void make(u32 width, u32 height, Span<const i8> levels, Span<const u8> kinds);
    // One cell is something else now: only the ground around it is worked out again. False: all of it has to be made anew
    bool change(i32 x, i32 y, i32 level, u8 kind);
    void clear() { m_flat = true, m_beyond = false, m_low = m_high = 0.0f, m_wide = 0, m_level.clear(), m_kind.clear(), m_way.clear(), m_corner.clear(), m_normal.clear(); }
    bool flat() const { return m_flat; } // no cell is higher or lower than another: at() is 0 everywhere
    bool beyond() const { return m_beyond; } // the ground at its edge is not at level 0, and comes back to that within kMargin
    f32 low() const { return m_low; }    // the lowest and the highest ground, m
    f32 high() const { return m_high; }

    // In levels. Beyond the edge it is what the ground there comes down to
    f32 level(i32 x, i32 y) const { return m_flat ? 0.0f : m_level[index(x, y)]; }
    f32 floor(i32 x, i32 y) const { return level(x, y) * kStep; } // of a level cell, m
    // Where the stairs on a cell lead up to: 0 north (-z), 1 east, 2 south, 3 west; -1: it has none, or there is nothing to climb
    i32 way(i32 x, i32 y) const { return m_flat ? -1 : m_way[index(x, y)]; }
    bool onCheek(f32 x, f32 z) const; // on one of the low walls along stairs
    // Whether somebody walks from a cell to one of the eight beside it, as far as the heights go
    bool passes(i32 ax, i32 ay, i32 bx, i32 by) const;
    // How high the ground is, m. On stairs: the highest step within `radius` of the point
    f32 at(f32 x, f32 z, f32 radius = 0.0f) const;
    Vec2 slope(f32 x, f32 z) const; // how much it rises to the east and to the south there, m per m
    // Of a cell: 0 north-west, 1 north-east, 2 south-east, 3 south-west. m
    f32 corner(i32 x, i32 y, u32 k) const { return m_flat ? 0.0f : m_corner[index(x, y) * 4 + k]; }
    Vec3 normal(i32 x, i32 y, u32 k) const { return m_flat ? Vec3{0, 1, 0} : m_normal[index(x, y) * 4 + k]; } // of the ground there

    enum class Skin : u8 {
        Ground, // of the cell, sloping or not
        Side,   // what holds the higher ground
        Coping, // the stones on top of that, and along the sides of stairs
        Tread, Riser
    };
    struct Quad { // a, b, c, d around it, with the ground's normals at each. c and d are the same: a triangle
        Vec3 at[4];
        Vec3 normal[4];
        Skin skin;
        i32 x, y; // of the cell it belongs to: the higher one, for what stands between two
    };
    // The ground of a cell with its stairs, and what stands along its northern and western edge. Each edge belongs to one cell only:
    // to have them all, ask for every cell from -kMargin to the width (and the height) + kMargin, or from 0 to the width, if beyond()
    // is false. coping: with the stones on top of the walls
    void cell(i32 x, i32 y, Array<Quad>& out, bool coping = true) const;
    static u32 stepsFor(f32 rise) { return max(static_cast<u32>(rise / 0.18f + 0.5f), 1u); }

private:
    u32 index(i32 x, i32 y) const { return static_cast<u32>(clamp(y + kMargin, 0, m_deep - 1) * m_wide + clamp(x + kMargin, 0, m_wide - 1)); }
    f32 own(u32 cell, u32 corner) const;
    void bend(i32 x, i32 y);
    void light(i32 x, i32 y);
    i32 stairsAt(i32 x, i32 y) const;
    bool sameStairs(i32 x, i32 y, i32 nx, i32 ny) const; // two cells of one broad flight
    bool cheek(i32 x, i32 y, i32 side) const;           // whether these stairs have a low wall along that side
    f32 cheekAt(i32 x, i32 y, f32 part) const;          // how high that is, so far up the stairs
    void edge(i32 x, i32 y, bool west, bool coping, Array<Quad>& out) const;

    bool m_flat = true, m_beyond = false;
    i32 m_wide = 0, m_deep = 0; // with the margin
    f32 m_low = 0.0f, m_high = 0.0f;
    Array<f32> m_level;
    Array<u8> m_kind;
    Array<i8> m_way;
    Array<f32> m_corner;  // four for each cell, m
    Array<Vec3> m_normal; // and the normals there
};

} // namespace nt::packs::places
