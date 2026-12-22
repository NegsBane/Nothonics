#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Intersection.h>

namespace nt::physics {

// A binary tree of axis-aligned boxes that are inserted, moved and removed one at a time: the
// broadphase. Boxes are stored a little larger than asked for, so that small movements need no
// tree change. Insertion follows the surface area heuristic, and rotations keep the tree balanced.
class DynamicTree {
public:
    static constexpr u32 kNull = 0xFFFFFFFFu;

    explicit DynamicTree(f32 margin = 0.05f) : m_margin(margin) {}

    // Returns the proxy id.
    u32 insert(const Aabb& box, u32 userData);
    void remove(u32 proxy);
    // True if the tree changed: the box had left its enlarged bounds. `displacement` (the expected
    // movement until the next call) enlarges the new bounds in that direction.
    bool move(u32 proxy, const Aabb& box, Vec3 displacement = {});
    void clear();
    void translate(Vec3 offset); // everything

    u32 userData(u32 proxy) const { return m_nodes[proxy].userData; }
    const Aabb& fatBounds(u32 proxy) const { return m_nodes[proxy].box; }
    u32 proxyCount() const { return m_proxyCount; }
    u32 height() const { return m_root == kNull ? 0u : static_cast<u32>(m_nodes[m_root].height) + 1u; }
    // The summed surface area of the inner nodes over the root's: lower is better for queries.
    f32 areaRatio() const;

    // Calls visit(userData) for every proxy whose enlarged bounds overlap `box`; visit returns false
    // to stop.
    template <typename Visit>
    void query(const Aabb& box, Visit&& visit) const {
        if (m_root == kNull) return;
        u32 stack[kStackSize];
        u32 top = 0;
        stack[top++] = m_root;
        while (top > 0) {
            const Node& node = m_nodes[stack[--top]];
            if (!overlaps(node.box, box)) continue;
            if (node.child0 == kNull) {
                if (!visit(node.userData)) return;
            } else {
                NT_ASSERT(top + 2 <= kStackSize, "The tree is too deep");
                stack[top++] = node.child1;
                stack[top++] = node.child0;
            }
        }
    }

    // Calls visit(userData, tMax) for proxies whose bounds, enlarged by `extents`, the ray passes
    // through before tMax. visit returns the new tMax: smaller after a hit to look for closer ones
    // only, 0 to stop.
    template <typename Visit>
    void raycast(Vec3 origin, Vec3 direction, f32 tMax, Vec3 extents, Visit&& visit) const {
        if (m_root == kNull) return;
        const Vec3 inverseDirection{1.0f / direction.x, 1.0f / direction.y, 1.0f / direction.z};
        u32 stack[kStackSize];
        u32 top = 0;
        stack[top++] = m_root;
        while (top > 0) {
            const Node& node = m_nodes[stack[--top]];
            f32 t;
            if (!hits(node, origin, direction, inverseDirection, extents, tMax, t)) continue;
            if (node.child0 == kNull) {
                tMax = visit(node.userData, tMax);
                if (tMax <= 0.0f) return;
                continue;
            }
            NT_ASSERT(top + 2 <= kStackSize, "The tree is too deep");
            // The nearer child first.
            const Vec3 c0 = m_nodes[node.child0].box.center(), c1 = m_nodes[node.child1].box.center();
            const bool firstNearer = dot(c0 - c1, direction) <= 0.0f;
            stack[top++] = firstNearer ? node.child1 : node.child0;
            stack[top++] = firstNearer ? node.child0 : node.child1;
        }
    }

private:
    static constexpr u32 kStackSize = 128;

    struct Node {
        Aabb box;
        u32 parent = kNull; // the next free node while unused
        u32 child0 = kNull; // kNull: a leaf
        u32 child1 = kNull;
        u32 userData = 0;
        i32 height = 0; // 0: leaf
    };

    static bool hits(const Node& node, Vec3 origin, Vec3 direction, Vec3 inverseDirection, Vec3 extents, f32 tMax, f32& t) {
        const Aabb box{node.box.min - extents, node.box.max + extents};
        // Rays parallel to an axis: test that slab directly (0 * infinity is not a number).
        for (u32 axis = 0; axis < 3; ++axis) {
            if (direction[axis] == 0.0f && (origin[axis] < box.min[axis] || origin[axis] > box.max[axis])) return false;
        }
        f32 enter = 0.0f, leave = tMax;
        for (u32 axis = 0; axis < 3; ++axis) {
            if (direction[axis] == 0.0f) continue;
            const f32 a = (box.min[axis] - origin[axis]) * inverseDirection[axis];
            const f32 b = (box.max[axis] - origin[axis]) * inverseDirection[axis];
            enter = max(enter, min(a, b));
            leave = min(leave, max(a, b));
        }
        t = enter;
        return enter <= leave;
    }

    u32 allocateNode();
    void freeNode(u32 index);
    void insertLeaf(u32 leaf);
    void removeLeaf(u32 leaf);
    // Recomputes a node from its children, after swapping a grandchild if that shrinks the tree.
    void refit(u32 index);
    void rotate(u32 index);

    Array<Node> m_nodes;
    u32 m_root = kNull;
    u32 m_free = kNull;
    u32 m_proxyCount = 0;
    f32 m_margin;
};

} // namespace nt::physics
