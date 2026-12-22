#pragma once

// Finds ways through a NavWorld: A* over its polygons and links, and the shortest line through what it finds.

#include <Nothonics/Navigation/NavWorld.h>

namespace nt::navigation {

struct NavPathPoint {
    Vec3 position{};
    u32 polygon = NavMesh::kNone;
    // A link begins here and leads to the next point. Characters jump, climb or open a door on this part.
    Handle link;
    bool backwards = false; // it is taken from its `to` to its `from`
};

struct NavPath {
    Array<NavPathPoint> points; // from the start to the goal, with a corner wherever the way turns
    Array<u32> polygons;        // that it was found through
    f32 cost = 0.0f;
    bool complete = false;      // false: the goal cannot be reached; this leads to the nearest place that can
    u32 revision = 0;           // of the world

    bool empty() const { return points.empty(); }
    f32 length() const;
    void clear() { *this = NavPath(); }
    void shift(Vec3 offset) { // with the world
        for (NavPathPoint& point : points) point.position += offset;
    }
};

// False if the ground along the path has changed since it was found, or one of its links is gone or closed.
bool isCurrent(const NavWorld& world, const NavPath& path);

struct NavPathOptions {
    bool straighten = true;     // looks for direct ways where the polygons led to a detour
    u32 maxPolygons = 1u << 20; // looked at; the path is not complete if that was not enough
};

// Remembers its memory: keep one for many searches (each thread needs its own).
class PathFinder {
public:
    // False if there is not even the beginning of a path: the start is not on the ground.
    bool find(const NavWorld& world, const NavPoint& from, const NavPoint& to, NavPath& path, const NavFilter& filter = {}, const NavPathOptions& options = {});

    // The same in small steps, for long ways that must not take the time of a frame. If the world changes, the search
    // starts again by itself.
    void begin(const NavPoint& from, const NavPoint& to, const NavFilter& filter = {}, const NavPathOptions& options = {});
    // Looks at some more polygons. True when it is done; `used` says how many they were.
    bool step(const NavWorld& world, u32 polygons, NavPath& path, u32* used = nullptr);

private:
    struct Node {
        Vec3 position{};
        f32 cost = 0.0f, total = 0.0f;
        u32 polygon = 0, parent = ~0u;
        NavConnection way; // how it was entered
        u32 heapIndex = ~0u; // ~0: closed
    };
    void restart(const NavWorld& world, bool changed);
    void reach(const NavWorld& world, u32 parent, const NavConnection& way);
    void rise(u32 at);
    void sink(u32 at);
    void write(const NavWorld& world, u32 last, NavPath& path) const;

    Array<Node> m_nodes;
    Array<u32> m_heap;
    Array<u32> m_stamps, m_nodeOf; // for each node of the world: valid if the stamp is that of this search
    u32 m_stamp = 0;
    NavPoint m_from, m_to;
    NavFilter m_filter;
    NavPathOptions m_options;
    u32 m_revision = 0, m_looked = 0, m_best = 0;
    bool m_started = false;
};

// Replaces corners by curves of up to this radius where the ground has the room for them.
void roundCorners(const NavWorld& world, NavPath& path, f32 radius, const NavFilter& filter = {});

} // namespace nt::navigation
