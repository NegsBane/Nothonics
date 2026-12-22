#pragma once

// Ways over a grid of cells, for games made of tiles and for large crowds with one goal. Cells are (x, y) of any plane.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/IntVector.h>
#include <Nothonics/Math/Vector.h>

namespace nt::navigation {

class NavWorld;

class GridMap {
public:
    static constexpr u8 kBlocked = 0;

    GridMap() = default;
    GridMap(u32 width, u32 height, u8 cost = 1) { resize(width, height, cost); }
    void resize(u32 width, u32 height, u8 cost = 1);

    u32 width() const { return m_width; }
    u32 height() const { return m_height; }
    bool contains(Vec2i cell) const { return cell.x >= 0 && cell.y >= 0 && static_cast<u32>(cell.x) < m_width && static_cast<u32>(cell.y) < m_height; }
    u32 indexOf(Vec2i cell) const { return static_cast<u32>(cell.y) * m_width + static_cast<u32>(cell.x); }
    Vec2i cellOf(u32 index) const { return {static_cast<i32>(index % m_width), static_cast<i32>(index / m_width)}; }
    // What a step onto a cell costs: 1 or more, or kBlocked. Cells outside are blocked.
    u8 cost(Vec2i cell) const { return contains(cell) ? m_costs[indexOf(cell)] : kBlocked; }
    void setCost(Vec2i cell, u8 cost);
    void fill(Vec2i first, Vec2i last, u8 cost); // including both
    u32 revision() const { return m_revision; }  // counts changes

private:
    Array<u8> m_costs;
    u32 m_width = 0, m_height = 0, m_revision = 0;
};

struct GridPathOptions {
    bool diagonal = true;    // steps to cells that only share a corner
    bool cutCorners = false; // such steps past a blocked cell
    u32 size = 1;            // cells that the character takes, along x and y; its place is the one with the smallest x and y
    u32 maxCells = ~0u;      // looked at
};

class GridPathFinder {
public:
    // From `from` to `to`, both included. False if there is no way; then this is the way to the nearest cell that can be
    // reached (empty if not even `from` is free).
    bool find(const GridMap& map, Vec2i from, Vec2i to, Array<Vec2i>& path, const GridPathOptions& options = {});

private:
    struct Entry {
        u32 total, left, cell;
    };
    Array<u32> m_stamps, m_costs, m_parents;
    Array<Entry> m_heap;
    u32 m_stamp = 0;
};

// Whether one can walk straight from the middle of a cell to that of another, over cells of the same cost.
bool gridLineOfSight(const GridMap& map, Vec2i from, Vec2i to, u32 size = 1);
// Leaves only the cells where a path must turn.
void smoothGridPath(const GridMap& map, Array<Vec2i>& path, u32 size = 1);

// For every cell, the way to the nearest goal. One of these moves any number of characters.
class FlowField {
public:
    static constexpr f32 kUnreachable = 1e30f;

    void build(const GridMap& map, Span<const Vec2i> goals, const GridPathOptions& options = {});
    bool empty() const { return m_distances.empty(); }
    // The cost of the way from there, 0 at a goal.
    f32 distance(Vec2i cell) const;
    // The next cell; the same one at a goal and where there is no way.
    Vec2i next(Vec2i cell) const;
    // Where to go from anywhere, one cell being 1 wide: a direction, or zero. Smooth between the cells.
    Vec2 direction(Vec2 position) const;

private:
    Vec2 slope(Vec2i cell) const;
    Array<f32> m_distances;
    Array<u8> m_next; // a direction; 8: none
    u32 m_width = 0, m_height = 0;
    GridPathOptions m_options;
};

// The ground of a world as a grid: cell (0, 0) begins at the smallest x and z of the box, y counts along z. Where several
// floors are above each other, the one that is nearest to the middle of the box counts.
GridMap gridFromWorld(const NavWorld& world, const Aabb& box, f32 cellSize);

} // namespace nt::navigation
