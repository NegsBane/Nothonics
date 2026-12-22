#pragma once

// Where characters can walk: convex polygons that share edges. Paths lead from polygon to polygon.

#include <Nothonics/Core/String.h>
#include <Nothonics/Geometry/Bvh.h>

namespace nt::navigation {

// Kinds of ground. Characters avoid the ones that cost more, and can be forbidden to use some.
struct NavArea {
    String name;
    f32 cost = 1.0f; // of a meter, at least 1
};

struct NavPolygon {
    u32 first = 0; // in corners() and neighbors()
    u16 count = 0;
    u16 area = 0;
};

// A way between two places that are not next to each other: a jump, a ladder, a door.
struct NavLink {
    Vec3 from{}, to{};
    f32 radius = 0.5f; // how near one must be to use it
    u16 area = 0;
    bool twoWay = true;
    u32 fromPolygon = 0xFFFFFFFFu, toPolygon = 0xFFFFFFFFu; // build() finds them; kNone: too far away
};

struct NavPoint {
    u32 polygon = 0xFFFFFFFFu;
    Vec3 position{};
    bool valid() const { return polygon != 0xFFFFFFFFu; }
};

class NavMesh {
public:
    static constexpr u32 kNone = 0xFFFFFFFFu;
    static constexpr u32 kMaxAreas = 64;
    static constexpr u32 kMaxCorners = 64; // of a polygon

    // Polygon i has the next corners[] of cornerCounts[i], counterclockwise seen from above. `areas`: of each polygon, or
    // empty for all 0. False if an index is out of range, or a polygon has too few or too many corners.
    bool build(Array<Vec3>&& positions, Array<u32>&& corners, Span<const u16> cornerCounts, Span<const u16> areas = {});
    void setAreas(Array<NavArea>&& areas) { m_areas = move(areas); }
    void setLinks(Array<NavLink>&& links); // after build()
    void clear();
    void translate(Vec3 offset); // all of it

    Span<const Vec3> positions() const { return m_positions.span(); }
    Span<const NavPolygon> polygons() const { return m_polygons.span(); }
    Span<const u32> corners() const { return m_corners.span(); }
    // Of the edge from a corner to the next one: the polygon on the other side, kNone at the border.
    Span<const u32> neighbors() const { return m_neighbors.span(); }
    Span<const NavArea> areas() const { return m_areas.span(); } // area 0 is there even if this is empty
    Span<const NavLink> links() const { return m_links.span(); }
    const Aabb& bounds() const { return m_bounds; }
    u64 sizeInBytes() const;

    // The point on the mesh that is nearest, up to a distance. `allowed`: one bit for each area.
    NavPoint nearest(Vec3 point, f32 maxDistance = 2.0f, u64 allowed = ~0ull) const;
    Vec3 closestPoint(u32 polygon, Vec3 point) const;
    Vec3 center(u32 polygon) const;
    f32 cost(u32 polygon) const { const u32 a = m_polygons[polygon].area; return a < m_areas.size() ? m_areas[a].cost : 1.0f; }

private:
    Array<Vec3> m_positions;
    Array<NavPolygon> m_polygons;
    Array<u32> m_corners, m_neighbors;
    Array<NavArea> m_areas;
    Array<NavLink> m_links;
    geometry::Bvh m_bvh;
    Aabb m_bounds{};
};

} // namespace nt::navigation
