#pragma once

// All the ground that characters can walk on. Navigation meshes are added and removed as a level streams in and out;
// meshes whose borders touch are connected. Obstacles cut holes into them, and links lead from one place to another.
//
//   NavWorld world;
//   world.add(mesh);
//   Handle crate = world.addObstacle(NavObstacle::makeBox({4, 0, 2}, {0.5f, 0.5f, 0.5f}, 0.3f));
//   world.update();                             // once per frame: applies what changed
//   NavPath path;
//   PathFinder finder;                          // see PathFinder.h
//   finder.find(world, world.nearest(from), world.nearest(to), path);
//
// Between two calls of update(), any number of threads may ask at the same time.

#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/SlotMap.h>
#include <Nothonics/Navigation/NavMesh.h>

namespace nt::navigation {

// Who walks: which areas they may use, and what those cost them.
struct NavFilter {
    NavFilter() {
        for (f32& f : factors) f = 1.0f;
    }
    u64 allowed = ~0ull;            // one bit for each area
    f32 factors[NavMesh::kMaxAreas]; // times the cost of the area
    bool allows(u32 area) const { return (allowed >> area & 1) != 0; }
};

// Something that stands in the way, as a convex prism. With an area it blocks nothing, but the ground there belongs to that
// area: a fire that costs more to walk through, or water that some cannot enter.
struct NavObstacle {
    static constexpr u32 kMaxCorners = 12;
    static constexpr u16 kBlocked = 0xFFFF;

    Vec2 corners[kMaxCorners]{}; // x and z, in any order that goes around
    u32 count = 0;
    f32 bottom = 0.0f, top = 0.0f;
    u16 area = kBlocked;

    static NavObstacle makeBox(Vec3 center, Vec3 halfExtents, f32 yaw = 0.0f); // yaw: around the y axis, as a Quat turns
    static NavObstacle makeCylinder(Vec3 bottomCenter, f32 radius, f32 height);
};

struct NavWorldDesc {
    f32 agentRadius = 0.4f; // obstacles keep this distance; meshes should already have it to walls
    f32 agentHeight = 1.8f; // one cannot pass below obstacles that are lower
    f32 climb = 0.4f;       // borders connect if the step is not higher
    f32 seam = 0.05f;       // and if they are this near, seen from above
};

// Where a straight walk ends.
struct NavHit {
    bool blocked = false; // before it got there
    NavPoint end;
    f32 fraction = 1.0f; // of the way
    Vec3 normal{};       // of the border, horizontal, towards the walker
    f32 cost = 0.0f;     // of what was walked
};

// How one gets from a polygon to another.
struct NavConnection {
    u32 polygon = NavMesh::kNone;
    u32 edge = 0;             // of the polygon that is left, if there is no link
    f32 from = 0.0f, to = 1.0f; // the part of this edge that both share
    Handle link;
    bool backwards = false; // the link is taken from `to`
};

struct NavWall {
    Vec3 a{}, b{}; // the walkable side is on the left, seen from above
};

class NavWorld {
public:
    static constexpr u32 kNone = NavMesh::kNone;
    static constexpr u32 kPolygonBits = 18; // the lower bits of a polygon's number; the others are the tile
    static constexpr u32 kMaxTiles = 1u << (32 - kPolygonBits);

    explicit NavWorld(const NavWorldDesc& desc = {}) : m_desc(desc) {}
    const NavWorldDesc& desc() const { return m_desc; }

    // --- What there is. Changes are seen after update(). ---

    // Copies the mesh; large ones are split into tiles. All meshes of a world should number their areas alike.
    Handle add(const NavMesh& mesh, Vec3 offset = {});
    void remove(Handle mesh);
    Handle addObstacle(const NavObstacle& obstacle);
    bool setObstacle(Handle obstacle, const NavObstacle& changed);
    void removeObstacle(Handle obstacle);
    const NavObstacle* obstacle(Handle handle) const { return m_obstacles.get(handle); }
    // Links of the meshes are here too.
    Handle addLink(const NavLink& link);
    void removeLink(Handle link);
    const NavLink* link(Handle link) const;
    void setLinkEnabled(Handle link, bool enabled); // a door that is locked; at once
    bool linkEnabled(Handle link) const;
    // The link that begins or ends nearest.
    Handle findLink(Vec3 position, f32 maxDistance = 1.0f) const;
    // Moves everything, for games whose origin follows the player. Polygons keep their numbers, paths must be moved too.
    void shift(Vec3 offset);

    // Applies the changes. False if there were none.
    bool update();
    // Counts the updates that changed something.
    u32 revision() const { return m_revision; }
    // Of the update that last changed the polygons of this one's tile. Their numbers mean others after that.
    u32 revisionOf(u32 polygon) const { return m_tiles[tileOf(polygon)].revision; }

    // --- Polygons ---

    static constexpr u32 tileOf(u32 polygon) { return polygon >> kPolygonBits; }
    static constexpr u32 indexOf(u32 polygon) { return polygon & ((1u << kPolygonBits) - 1); }
    static constexpr u32 polygonAt(u32 tile, u32 index) { return tile << kPolygonBits | index; }
    u32 tileCount() const { return m_tiles.size(); }
    const NavMesh* tile(u32 index) const { return m_tiles[index].alive ? &m_tiles[index].mesh() : nullptr; } // with its holes
    bool exists(u32 polygon) const;
    u32 cornerCount(u32 polygon) const { return polygonOf(polygon).count; }
    Vec3 corner(u32 polygon, u32 index) const;
    u32 area(u32 polygon) const { return polygonOf(polygon).area; }
    f32 cost(u32 polygon, const NavFilter& filter) const; // of a meter, at least 1
    // Every polygon has a place of its own in arrays of nodeCount() elements, until the next update.
    u32 nodeCount() const { return m_nodeCount; }
    u32 nodeOf(u32 polygon) const { return m_tiles[tileOf(polygon)].firstNode + indexOf(polygon); }

    // visit(const NavConnection&), for every way out of a polygon.
    template <typename Visit>
    void forEachConnection(u32 polygon, Visit&& visit) const {
        const Tile& tile = m_tiles[tileOf(polygon)];
        const u32 index = indexOf(polygon);
        const NavMesh& mesh = tile.mesh();
        const NavPolygon& p = mesh.polygons()[index];
        for (u32 e = 0; e < p.count; ++e) {
            if (const u32 other = mesh.neighbors()[p.first + e]; other != kNone) visit(NavConnection{polygonAt(tileOf(polygon), other), e, 0.0f, 1.0f, {}, false});
        }
        for (u32 i = tile.seamFirst[index]; i < tile.seamFirst[index + 1]; ++i) visit(tile.seams[i]);
        for (u32 i = tile.firstLinkEnd; i < tile.lastLinkEnd; ++i) {
            const LinkEnd& end = m_linkEnds[i];
            if (end.polygon == polygon && linkEnabled(end.link)) visit(NavConnection{end.other, 0, 0.0f, 1.0f, end.link, end.backwards});
        }
    }

    // --- Questions ---

    NavPoint nearest(Vec3 point, f32 maxDistance = 2.0f, const NavFilter& filter = {}) const;
    Vec3 closestPoint(u32 polygon, Vec3 point) const { return m_tiles[tileOf(polygon)].mesh().closestPoint(indexOf(polygon), point); }
    f32 heightAt(u32 polygon, Vec3 point) const; // of the ground below or above the point
    // Walks straight towards `to` (its height does not matter). Links are not used.
    NavHit raycast(const NavPoint& from, Vec3 to, const NavFilter& filter = {}) const;
    // Walks towards `to`, and along borders that are in the way.
    NavPoint walk(const NavPoint& from, Vec3 to, const NavFilter& filter = {}) const;
    // The borders that are near, on the ground that can be reached from there without going farther away.
    void walls(const NavPoint& from, f32 radius, Array<NavWall>& out, const NavFilter& filter = {}) const;
    // The nearest border. False if none is within the radius.
    bool nearestWall(const NavPoint& from, f32 radius, Vec3& point, const NavFilter& filter = {}) const;
    // Everywhere is as likely.
    NavPoint randomPoint(Pcg32& random, const NavFilter& filter = {}) const;

    const Aabb& bounds() const { return m_bounds; }
    template <typename Visit>
    void forEachLink(Visit&& visit) const { // visit(Handle, const NavLink&)
        for (const Handle handle : m_linkOrder) visit(handle, m_links.get(handle)->link);
    }
    template <typename Visit>
    void forEachObstacle(Visit&& visit) const { // visit(const NavObstacle&)
        for (const Handle handle : m_obstacleOrder) visit(*m_obstacles.get(handle));
    }

private:
    struct BorderEdge {
        u32 polygon = 0, edge = 0;
        Vec3 a{}, b{};
    };
    struct Tile {
        NavMesh whole, cut;
        bool alive = false, isCut = false;
        bool changed = false; // cut again and connect
        bool connect = false; // something beside it has changed
        bool isNew = false;   // it has other borders than before
        u32 revision = 0, firstNode = 0;
        u32 firstLinkEnd = 0, lastLinkEnd = 0; // in m_linkEnds
        Array<BorderEdge> border;
        geometry::Bvh borderTree;
        Array<u32> seamFirst; // one more than there are polygons
        Array<NavConnection> seams;
        Array<f32> areaSums;
        const NavMesh& mesh() const { return isCut ? cut : whole; }
    };
    struct Group {
        Array<u32> tiles;
        Array<Handle> links;
    };
    struct Link {
        NavLink link;
        bool enabled = true;
    };
    struct LinkEnd {
        u32 polygon = 0, other = 0;
        Handle link;
        bool backwards = false;
    };

    const NavPolygon& polygonOf(u32 polygon) const { return m_tiles[tileOf(polygon)].mesh().polygons()[indexOf(polygon)]; }
    void touch(const NavObstacle& obstacle);
    void cut(Tile& tile);
    void findBorder(Tile& tile);
    void connect(u32 tile, Span<const Aabb> changes);
    void placeLinks();
    // The way out of a polygon at a place on its edge.
    bool across(u32 polygon, u32 edge, f32 at, const NavFilter& filter, NavConnection& out) const;
    // The polygon that a walk comes to from a place at the border of one.
    u32 ahead(u32 polygon, Vec3 place, Vec3 step, const NavFilter& filter) const;

    NavWorldDesc m_desc;
    Array<Tile> m_tiles;
    Array<u32> m_freeTiles;
    SlotMap<Group> m_groups;
    SlotMap<NavObstacle> m_obstacles;
    SlotMap<Link> m_links;
    Array<Handle> m_obstacleOrder, m_linkOrder; // in the order in which they came
    Array<LinkEnd> m_linkEnds;                  // sorted by polygon
    geometry::Bvh m_tree;                       // of the tiles
    Array<u32> m_treeTiles;
    Array<Aabb> m_removed; // where tiles were, since the last update
    Aabb m_bounds = Aabb::empty();
    u32 m_revision = 0, m_nodeCount = 0;
    bool m_changed = false, m_linksChanged = false;
};

} // namespace nt::navigation
