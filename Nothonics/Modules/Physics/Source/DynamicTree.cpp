#include <Nothonics/Physics/DynamicTree.h>

namespace nt::physics {

u32 DynamicTree::allocateNode() {
    if (m_free != kNull) {
        const u32 index = m_free;
        m_free = m_nodes[index].parent;
        m_nodes[index] = Node{};
        return index;
    }
    m_nodes.push(Node{});
    return m_nodes.size() - 1;
}

void DynamicTree::freeNode(u32 index) {
    m_nodes[index] = Node{};
    m_nodes[index].height = -1;
    m_nodes[index].parent = m_free;
    m_free = index;
}

u32 DynamicTree::insert(const Aabb& box, u32 userData) {
    const u32 leaf = allocateNode();
    m_nodes[leaf].box = box.inflated(m_margin);
    m_nodes[leaf].userData = userData;
    insertLeaf(leaf);
    ++m_proxyCount;
    return leaf;
}

void DynamicTree::remove(u32 proxy) {
    removeLeaf(proxy);
    freeNode(proxy);
    --m_proxyCount;
}

bool DynamicTree::move(u32 proxy, const Aabb& box, Vec3 displacement) {
    const Aabb& old = m_nodes[proxy].box;
    if (old.contains(box)) {
        // Shrink again once the bounds are far too large (after a fast movement).
        if (old.surfaceArea() <= 4.0f * box.inflated(4.0f * m_margin).surfaceArea()) return false;
    }
    Aabb fat = box.inflated(m_margin);
    fat.min += min(displacement, Vec3{});
    fat.max += max(displacement, Vec3{});
    removeLeaf(proxy);
    m_nodes[proxy].box = fat;
    insertLeaf(proxy);
    return true;
}

void DynamicTree::clear() {
    m_nodes.clear();
    m_root = kNull;
    m_free = kNull;
    m_proxyCount = 0;
}

f32 DynamicTree::areaRatio() const {
    if (m_root == kNull) return 0.0f;
    f32 total = 0.0f;
    for (const Node& node : m_nodes) {
        if (node.height > 0) total += node.box.surfaceArea();
    }
    return total / max(m_nodes[m_root].box.surfaceArea(), 1e-20f);
}

void DynamicTree::insertLeaf(u32 leaf) {
    if (m_root == kNull) {
        m_root = leaf;
        m_nodes[leaf].parent = kNull;
        return;
    }
    // Descend to the sibling that adds the least surface area.
    const Aabb box = m_nodes[leaf].box;
    u32 index = m_root;
    while (m_nodes[index].child0 != kNull) {
        const Node& node = m_nodes[index];
        const f32 combined = node.box.merged(box).surfaceArea();
        const f32 here = 2.0f * combined;                                    // a new parent for this node and the leaf
        const f32 inherited = 2.0f * (combined - node.box.surfaceArea());   // growing this node, if the leaf goes below
        auto descend = [&](u32 child) {
            const Node& c = m_nodes[child];
            const f32 grown = c.box.merged(box).surfaceArea();
            return inherited + (c.child0 == kNull ? grown : grown - c.box.surfaceArea());
        };
        const f32 cost0 = descend(node.child0), cost1 = descend(node.child1);
        if (here < cost0 && here < cost1) break;
        index = cost0 <= cost1 ? node.child0 : node.child1;
    }
    const u32 sibling = index;
    const u32 oldParent = m_nodes[sibling].parent;
    const u32 parent = allocateNode();
    m_nodes[parent].parent = oldParent;
    m_nodes[parent].child0 = sibling;
    m_nodes[parent].child1 = leaf;
    m_nodes[sibling].parent = parent;
    m_nodes[leaf].parent = parent;
    if (oldParent == kNull) {
        m_root = parent;
    } else if (m_nodes[oldParent].child0 == sibling) {
        m_nodes[oldParent].child0 = parent;
    } else {
        m_nodes[oldParent].child1 = parent;
    }
    for (u32 i = parent; i != kNull; i = m_nodes[i].parent) refit(i);
}

void DynamicTree::translate(Vec3 offset) {
    for (Node& node : m_nodes) {
        node.box.min += offset;
        node.box.max += offset;
    }
}

void DynamicTree::removeLeaf(u32 leaf) {
    if (leaf == m_root) {
        m_root = kNull;
        return;
    }
    const u32 parent = m_nodes[leaf].parent;
    const u32 grandparent = m_nodes[parent].parent;
    const u32 sibling = m_nodes[parent].child0 == leaf ? m_nodes[parent].child1 : m_nodes[parent].child0;
    m_nodes[sibling].parent = grandparent;
    if (grandparent == kNull) {
        m_root = sibling;
    } else {
        if (m_nodes[grandparent].child0 == parent) {
            m_nodes[grandparent].child0 = sibling;
        } else {
            m_nodes[grandparent].child1 = sibling;
        }
        for (u32 i = grandparent; i != kNull; i = m_nodes[i].parent) refit(i);
    }
    freeNode(parent);
}

void DynamicTree::refit(u32 index) {
    rotate(index);
    Node& node = m_nodes[index];
    const Node& a = m_nodes[node.child0];
    const Node& b = m_nodes[node.child1];
    node.box = a.box.merged(b.box);
    node.height = 1 + max(a.height, b.height);
}

// Swaps a child with a grandchild on the other side when that reduces the surface area (or, for
// lopsided trees, the height).
void DynamicTree::rotate(u32 index) {
    const u32 children[2] = {m_nodes[index].child0, m_nodes[index].child1};
    u32 bestSide = kNull, bestGrandchild = 0;
    f32 bestGain = 0.0f;
    const i32 imbalance = m_nodes[children[0]].height - m_nodes[children[1]].height;
    for (u32 side = 0; side < 2; ++side) {
        // Move children[side] below the other child, in place of one of its children.
        const u32 other = children[1 - side];
        const Node& o = m_nodes[other];
        if (o.child0 == kNull) continue;
        const f32 area = o.box.surfaceArea();
        for (u32 g = 0; g < 2; ++g) {
            const u32 up = g == 0 ? o.child0 : o.child1, stays = g == 0 ? o.child1 : o.child0;
            f32 gain = area - m_nodes[children[side]].box.merged(m_nodes[stays].box).surfaceArea();
            const i32 otherIsDeeperBy = side == 0 ? -imbalance : imbalance;
            if (otherIsDeeperBy > 4 && m_nodes[up].height > m_nodes[stays].height) gain = max(gain, 0.0f) + area; // forced
            if (otherIsDeeperBy < -1) continue; // would deepen the deeper side
            if (gain > bestGain) {
                bestGain = gain;
                bestSide = side;
                bestGrandchild = g;
            }
        }
    }
    if (bestSide == kNull) return;
    const u32 down = children[bestSide], other = children[1 - bestSide];
    Node& o = m_nodes[other];
    const u32 up = bestGrandchild == 0 ? o.child0 : o.child1;
    if (bestGrandchild == 0) {
        o.child0 = down;
    } else {
        o.child1 = down;
    }
    m_nodes[down].parent = other;
    m_nodes[up].parent = index;
    if (bestSide == 0) {
        m_nodes[index].child0 = up;
    } else {
        m_nodes[index].child1 = up;
    }
    o.box = m_nodes[o.child0].box.merged(m_nodes[o.child1].box);
    o.height = 1 + max(m_nodes[o.child0].height, m_nodes[o.child1].height);
}

} // namespace nt::physics
