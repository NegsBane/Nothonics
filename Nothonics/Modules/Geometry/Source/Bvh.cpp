#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::geometry {

namespace {

constexpr u32 kBins = 12;

// Also for boxes without a place (NaN) or too far away, which damaged files can have.
u32 binOf(f32 place) { return place > 0.0f ? (place < static_cast<f32>(kBins) ? static_cast<u32>(place) : kBins - 1) : 0; }

f32 halfArea(Vec3 lo, Vec3 hi) {
    const Vec3 d = max(hi - lo, Vec3{});
    return d.x * d.y + d.y * d.z + d.z * d.x;
}

// Slab test: entry distance, or a value > tMax on a miss.
f32 intersectBox(const BvhNode& node, Vec3 origin, Vec3 inverse, f32 tMax) {
    const f32 tx1 = (node.min.x - origin.x) * inverse.x, tx2 = (node.max.x - origin.x) * inverse.x;
    f32 tmin = min(tx1, tx2), tmax = max(tx1, tx2);
    const f32 ty1 = (node.min.y - origin.y) * inverse.y, ty2 = (node.max.y - origin.y) * inverse.y;
    tmin = max(tmin, min(ty1, ty2));
    tmax = min(tmax, max(ty1, ty2));
    const f32 tz1 = (node.min.z - origin.z) * inverse.z, tz2 = (node.max.z - origin.z) * inverse.z;
    tmin = max(tmin, min(tz1, tz2));
    tmax = min(tmax, max(tz1, tz2));
    return (tmax >= max(tmin, 0.0f) && tmin < tMax) ? max(tmin, 0.0f) : 3.4e38f;
}

} // namespace

void Bvh::clear() {
    m_nodes.clear();
    m_primitives.clear();
}

bool Bvh::restore(Array<BvhNode>&& nodes, Array<u32>&& primitives) {
    clear();
    const u32 count = primitives.size();
    if (nodes.empty() != primitives.empty()) return false;
    for (const u32 p : primitives) {
        if (p >= count) return false;
    }
    // Children come after their parents, so that no path leads in a circle; and the stacks below have 64 entries.
    Array<u8> depths;
    depths.resize(nodes.size());
    for (u8& d : depths) d = 0;
    for (u32 i = 0; i < nodes.size(); ++i) {
        const BvhNode& n = nodes[i];
        if (n.leaf()) {
            if (static_cast<u64>(n.leftOrFirst) + n.count > count) return false;
            continue;
        }
        if (n.leftOrFirst <= i || static_cast<u64>(n.leftOrFirst) + 1 >= nodes.size() || depths[i] >= 60) return false;
        for (u32 k = 0; k < 2; ++k) depths[n.leftOrFirst + k] = max(depths[n.leftOrFirst + k], static_cast<u8>(depths[i] + 1));
    }
    m_nodes = move(nodes);
    m_primitives = move(primitives);
    return true;
}

void Bvh::build(Span<const Aabb> bounds, u32 maxLeafSize) {
    clear();
    const u32 n = bounds.size();
    if (n == 0) return;
    maxLeafSize = max(maxLeafSize, 1u);
    m_primitives.resize(n);
    Array<Vec3> centers;
    centers.resize(n);
    for (u32 i = 0; i < n; ++i) {
        m_primitives[i] = i;
        centers[i] = (bounds[i].min + bounds[i].max) * 0.5f;
    }
    m_nodes.reserve(n * 2);
    m_nodes.push(BvhNode{{}, 0, {}, n});
    Array<u32> stack;
    stack.push(0);
    while (!stack.empty()) {
        const u32 index = stack.back();
        stack.pop();
        const u32 first = m_nodes[index].leftOrFirst, count = m_nodes[index].count;
        Vec3 lo{3.4e38f, 3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f, -3.4e38f};
        Vec3 clo = lo, chi = hi;
        for (u32 i = first; i < first + count; ++i) {
            const Aabb& b = bounds[m_primitives[i]];
            lo = min(lo, b.min);
            hi = max(hi, b.max);
            clo = min(clo, centers[m_primitives[i]]);
            chi = max(chi, centers[m_primitives[i]]);
        }
        m_nodes[index].min = lo;
        m_nodes[index].max = hi;
        if (count <= maxLeafSize) continue;
        // Binned SAH over the centroid bounds.
        f32 bestCost = static_cast<f32>(count) * halfArea(lo, hi); // as a leaf
        u32 bestAxis = 3, bestSplit = 0;
        for (u32 axis = 0; axis < 3; ++axis) {
            const f32 cmin = (&clo.x)[axis], cmax = (&chi.x)[axis];
            if (cmax - cmin < 1e-12f) continue;
            struct Bin {
                Vec3 lo{3.4e38f, 3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f, -3.4e38f};
                u32 count = 0;
            } bins[kBins];
            const f32 scale = static_cast<f32>(kBins) / (cmax - cmin);
            for (u32 i = first; i < first + count; ++i) {
                const u32 p = m_primitives[i];
                const u32 b = binOf(((&centers[p].x)[axis] - cmin) * scale);
                bins[b].lo = min(bins[b].lo, bounds[p].min);
                bins[b].hi = max(bins[b].hi, bounds[p].max);
                ++bins[b].count;
            }
            f32 leftArea[kBins - 1], rightArea[kBins - 1];
            u32 leftCount[kBins - 1], rightCount[kBins - 1];
            Vec3 l0 = bins[0].lo, l1 = bins[0].hi, r0 = bins[kBins - 1].lo, r1 = bins[kBins - 1].hi;
            u32 lc = 0, rc = 0;
            for (u32 i = 0; i < kBins - 1; ++i) {
                lc += bins[i].count;
                l0 = min(l0, bins[i].lo);
                l1 = max(l1, bins[i].hi);
                leftArea[i] = lc ? halfArea(l0, l1) : 0.0f;
                leftCount[i] = lc;
                const u32 j = kBins - 1 - i;
                rc += bins[j].count;
                r0 = min(r0, bins[j].lo);
                r1 = max(r1, bins[j].hi);
                rightArea[j - 1] = rc ? halfArea(r0, r1) : 0.0f;
                rightCount[j - 1] = rc;
            }
            for (u32 i = 0; i < kBins - 1; ++i) {
                if (leftCount[i] == 0 || rightCount[i] == 0) continue;
                const f32 cost = 0.5f * halfArea(lo, hi) + static_cast<f32>(leftCount[i]) * leftArea[i] + static_cast<f32>(rightCount[i]) * rightArea[i];
                if (cost < bestCost) {
                    bestCost = cost;
                    bestAxis = axis;
                    bestSplit = i;
                }
            }
        }
        u32 mid;
        if (bestAxis == 3) {
            if (count <= maxLeafSize * 4) continue; // SAH prefers a leaf
            // Many identical centroids: split by count.
            mid = first + count / 2;
        } else {
            const f32 cmin = (&clo.x)[bestAxis], cmax = (&chi.x)[bestAxis];
            const f32 scale = static_cast<f32>(kBins) / (cmax - cmin);
            u32 i = first, j = first + count;
            while (i < j) {
                const u32 p = m_primitives[i];
                const u32 b = binOf(((&centers[p].x)[bestAxis] - cmin) * scale);
                if (b <= bestSplit) {
                    ++i;
                } else {
                    --j;
                    m_primitives[i] = m_primitives[j];
                    m_primitives[j] = p;
                }
            }
            mid = i;
            if (mid == first || mid == first + count) mid = first + count / 2;
        }
        const u32 left = m_nodes.size();
        m_nodes.push(BvhNode{{}, first, {}, mid - first});
        m_nodes.push(BvhNode{{}, mid, {}, first + count - mid});
        m_nodes[index].leftOrFirst = left;
        m_nodes[index].count = 0;
        stack.push(left);
        stack.push(left + 1);
    }
}

void Bvh::refit(Span<const Aabb> bounds) {
    // Children always follow their parent, so reverse order visits children first.
    for (u32 i = m_nodes.size(); i > 0; --i) {
        BvhNode& node = m_nodes[i - 1];
        if (node.leaf()) {
            Vec3 lo{3.4e38f, 3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f, -3.4e38f};
            for (u32 k = node.leftOrFirst; k < node.leftOrFirst + node.count; ++k) {
                lo = min(lo, bounds[m_primitives[k]].min);
                hi = max(hi, bounds[m_primitives[k]].max);
            }
            node.min = lo;
            node.max = hi;
        } else {
            const BvhNode& l = m_nodes[node.leftOrFirst];
            const BvhNode& r = m_nodes[node.leftOrFirst + 1];
            node.min = min(l.min, r.min);
            node.max = max(l.max, r.max);
        }
    }
}

u32 Bvh::depth() const {
    if (m_nodes.empty()) return 0;
    struct Item {
        u32 node, depth;
    };
    Array<Item> stack;
    stack.push(Item{0, 1});
    u32 deepest = 0;
    while (!stack.empty()) {
        const Item it = stack.back();
        stack.pop();
        deepest = max(deepest, it.depth);
        const BvhNode& n = m_nodes[it.node];
        if (!n.leaf()) {
            stack.push(Item{n.leftOrFirst, it.depth + 1});
            stack.push(Item{n.leftOrFirst + 1, it.depth + 1});
        }
    }
    return deepest;
}

void Bvh::query(const Aabb& box, FunctionRef<void(u32)> visit) const {
    if (m_nodes.empty()) return;
    u32 stack[64];
    u32 top = 0;
    stack[top++] = 0;
    while (top > 0) {
        const BvhNode& n = m_nodes[stack[--top]];
        if (n.max.x < box.min.x || n.min.x > box.max.x || n.max.y < box.min.y || n.min.y > box.max.y || n.max.z < box.min.z ||
            n.min.z > box.max.z) {
            continue;
        }
        if (n.leaf()) {
            for (u32 k = n.leftOrFirst; k < n.leftOrFirst + n.count; ++k) visit(m_primitives[k]);
        } else if (top + 2 <= 64) {
            stack[top++] = n.leftOrFirst;
            stack[top++] = n.leftOrFirst + 1;
        }
    }
}

bool Bvh::raycast(Vec3 origin, Vec3 direction, f32 maxT, FunctionRef<f32(u32, f32)> intersect, f32& hitT, u32& hitPrimitive) const {
    if (m_nodes.empty()) return false;
    const Vec3 inverse{1.0f / direction.x, 1.0f / direction.y, 1.0f / direction.z};
    f32 best = min(maxT, 3.4e38f); // the "no hit" value must never count as nearer
    u32 bestPrimitive = kMaxU32;
    u32 stack[64];
    u32 top = 0;
    if (intersectBox(m_nodes[0], origin, inverse, best) < best) stack[top++] = 0;
    while (top > 0) {
        const BvhNode& n = m_nodes[stack[--top]];
        if (n.leaf()) {
            for (u32 k = n.leftOrFirst; k < n.leftOrFirst + n.count; ++k) {
                const f32 t = intersect(m_primitives[k], best);
                if (t < best) {
                    best = t;
                    bestPrimitive = m_primitives[k];
                }
            }
            continue;
        }
        // Near child last on the stack (visited first).
        const u32 a = n.leftOrFirst, b = n.leftOrFirst + 1;
        const f32 ta = intersectBox(m_nodes[a], origin, inverse, best);
        const f32 tb = intersectBox(m_nodes[b], origin, inverse, best);
        if (top + 2 > 64) continue;
        if (ta <= tb) {
            if (tb < best) stack[top++] = b;
            if (ta < best) stack[top++] = a;
        } else {
            if (ta < best) stack[top++] = a;
            if (tb < best) stack[top++] = b;
        }
    }
    if (bestPrimitive == kMaxU32) return false;
    hitT = best;
    hitPrimitive = bestPrimitive;
    return true;
}

void buildTriangleBvh(Bvh& bvh, Span<const Vec3> positions, Span<const u32> indices, u32 maxLeafSize) {
    Array<Aabb> boxes;
    boxes.resize(indices.size() / 3);
    for (u32 t = 0; t < boxes.size(); ++t) {
        const Vec3 a = positions[indices[t * 3]], b = positions[indices[t * 3 + 1]], c = positions[indices[t * 3 + 2]];
        boxes[t] = Aabb{min(a, min(b, c)), max(a, max(b, c))};
    }
    bvh.build(boxes.span(), maxLeafSize);
}

bool raycastTriangles(const Bvh& bvh, Span<const Vec3> positions, Span<const u32> indices, Vec3 origin, Vec3 direction, f32 maxT, RayHit& hit) {
    f32 bestU = 0.0f, bestV = 0.0f;
    f32 t = 0.0f;
    u32 triangle = 0;
    auto test = [&](u32 tri, f32 tMax) -> f32 {
        const Vec3 a = positions[indices[tri * 3]], b = positions[indices[tri * 3 + 1]], c = positions[indices[tri * 3 + 2]];
        const Vec3 e1 = b - a, e2 = c - a;
        const Vec3 p = cross(direction, e2);
        const f32 det = dot(e1, p);
        if (abs(det) < 1e-20f) return 3.4e38f;
        const f32 inv = 1.0f / det;
        const Vec3 s = origin - a;
        const f32 u = dot(s, p) * inv;
        if (u < 0.0f || u > 1.0f) return 3.4e38f;
        const Vec3 q = cross(s, e1);
        const f32 v = dot(direction, q) * inv;
        if (v < 0.0f || u + v > 1.0f) return 3.4e38f;
        const f32 dist = dot(e2, q) * inv;
        if (dist < 0.0f || dist >= tMax) return 3.4e38f;
        bestU = u;
        bestV = v;
        return dist;
    };
    // The callback records barycentrics of the latest accepted hit; recompute for the winner.
    if (!bvh.raycast(origin, direction, maxT, test, t, triangle)) return false;
    test(triangle, 3.4e38f);
    hit.t = t;
    hit.triangle = triangle;
    hit.u = bestU;
    hit.v = bestV;
    return true;
}

} // namespace nt::geometry
