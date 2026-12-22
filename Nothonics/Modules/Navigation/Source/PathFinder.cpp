#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/PathFinder.h>

#include "Plane.h"

namespace nt::navigation {
namespace {

// Where a way from a to b goes through a segment if it is as short as possible, seen from above.
Vec3 crossing(Vec3 left, Vec3 right, Vec3 a, Vec3 b) {
    const Vec3 edge = right - left;
    const f32 sideA = edge.z * (a.x - left.x) - edge.x * (a.z - left.z), sideB = edge.z * (b.x - left.x) - edge.x * (b.z - left.z);
    if (sideA * sideB > 0.0f) { // both are on one side: as light in a mirror
        const f32 scale = 2.0f * sideB / dotFlat(edge, edge);
        b.x -= edge.z * scale;
        b.z += edge.x * scale;
    }
    const Vec3 way = b - a;
    const f32 across = edge.z * way.x - edge.x * way.z;
    f32 t;
    if (abs(across) < 1e-6f) {
        t = dotFlat(a - left, edge) / max(dotFlat(edge, edge), 1e-12f);
    } else {
        // Where the lines meet, or the end that is on this side.
        t = ((a.z - left.z) * way.x - (a.x - left.x) * way.z) / across;
    }
    return left + edge * clamp(t, 0.0f, 1.0f);
}

struct Portal {
    Vec3 left{}, right{};
    u32 polygon = NavMesh::kNone; // behind it
};

// The shortest line through the portals. Adds its corners, and the end, but not the start.
void pullString(Vec3 start, u32 startPolygon, Vec3 end, const Array<Portal>& portals, Array<NavPathPoint>& out) {
    Vec3 apex = start, left = start, right = start;
    u32 leftAt = 0, rightAt = 0, apexAt = 0; // the number of portals up to there
    const u32 count = portals.size() + 1;
    const auto add = [&](Vec3 position, u32 at) {
        if (lengthSquared(position - (out.empty() ? start : out.back().position)) < 1e-8f) return;
        NavPathPoint& point = out.emplace();
        point.position = position;
        point.polygon = at == 0 ? startPolygon : portals[min(at, portals.size()) - 1].polygon;
    };
    for (u32 i = 1; i <= count; ++i) {
        const Vec3 nextLeft = i < count ? portals[i - 1].left : end, nextRight = i < count ? portals[i - 1].right : end;
        const auto same = [&](Vec3 a, Vec3 b) { return lengthSquared(flat(a - b)) < 1e-10f; };
        // The right side moves inwards, if it does.
        if (turn(apex, right, nextRight) >= 0.0f) {
            if (same(apex, right) || turn(apex, left, nextRight) < 0.0f) {
                right = nextRight;
                rightAt = i;
            } else { // it crosses the left side: that is a corner
                apex = left;
                apexAt = leftAt;
                add(apex, apexAt);
                right = apex;
                rightAt = apexAt;
                left = apex;
                leftAt = apexAt;
                i = apexAt;
                continue;
            }
        }
        if (turn(apex, left, nextLeft) <= 0.0f) {
            if (same(apex, left) || turn(apex, right, nextLeft) > 0.0f) {
                left = nextLeft;
                leftAt = i;
            } else {
                apex = right;
                apexAt = rightAt;
                add(apex, apexAt);
                left = apex;
                leftAt = apexAt;
                right = apex;
                rightAt = apexAt;
                i = apexAt;
                continue;
            }
        }
    }
    add(end, portals.size());
}

} // namespace

f32 NavPath::length() const {
    f32 sum = 0.0f;
    for (u32 i = 1; i < points.size(); ++i) sum += distance(points[i - 1].position, points[i].position);
    return sum;
}

bool isCurrent(const NavWorld& world, const NavPath& path) {
    for (const NavPathPoint& point : path.points) {
        if (point.link.valid() && !world.linkEnabled(point.link)) return false;
    }
    if (path.revision == world.revision()) return true;
    for (const u32 polygon : path.polygons) {
        if (!world.exists(polygon) || world.revisionOf(polygon) > path.revision) return false;
    }
    for (const NavPathPoint& point : path.points) {
        if (!world.exists(point.polygon) || world.revisionOf(point.polygon) > path.revision) return false;
    }
    return true;
}

// --- Search -------------------------------------------------------------------------------------------------

void PathFinder::begin(const NavPoint& from, const NavPoint& to, const NavFilter& filter, const NavPathOptions& options) {
    m_from = from;
    m_to = to;
    m_filter = filter;
    m_options = options;
    m_started = false;
}

void PathFinder::restart(const NavWorld& world, bool changed) {
    m_revision = world.revision();
    m_started = true;
    m_nodes.clear();
    m_heap.clear();
    m_looked = 0;
    m_best = 0;
    if (m_stamps.size() < world.nodeCount()) {
        m_stamps.resize(world.nodeCount());
        m_nodeOf.resize(world.nodeCount());
    }
    if (++m_stamp == 0) { // after 4 billion searches
        for (u32& stamp : m_stamps) stamp = 0;
        m_stamp = 1;
    }
    if (changed || !world.exists(m_from.polygon)) {
        if (const NavPoint again = world.nearest(m_from.position); again.valid()) m_from = again;
    }
    if (m_to.valid() && (changed || !world.exists(m_to.polygon))) {
        if (const NavPoint again = world.nearest(m_to.position, 2.0f, m_filter); again.valid()) m_to = again;
    }
    if (!world.exists(m_from.polygon)) return;
    Node& start = m_nodes.emplace();
    start.position = m_from.position;
    start.total = distance(m_from.position, m_to.position);
    start.polygon = m_from.polygon;
    start.heapIndex = 0;
    m_heap.push(0);
    m_stamps[world.nodeOf(start.polygon)] = m_stamp;
    m_nodeOf[world.nodeOf(start.polygon)] = 0;
}

void PathFinder::rise(u32 at) {
    const u32 node = m_heap[at];
    while (at > 0) {
        const u32 parent = (at - 1) / 2;
        if (m_nodes[m_heap[parent]].total <= m_nodes[node].total) break;
        m_heap[at] = m_heap[parent];
        m_nodes[m_heap[at]].heapIndex = at;
        at = parent;
    }
    m_heap[at] = node;
    m_nodes[node].heapIndex = at;
}

void PathFinder::sink(u32 at) {
    const u32 node = m_heap[at], count = m_heap.size();
    for (u32 child = 2 * at + 1; child < count; child = 2 * at + 1) {
        if (child + 1 < count && m_nodes[m_heap[child + 1]].total < m_nodes[m_heap[child]].total) ++child;
        if (m_nodes[node].total <= m_nodes[m_heap[child]].total) break;
        m_heap[at] = m_heap[child];
        m_nodes[m_heap[at]].heapIndex = at;
        at = child;
    }
    m_heap[at] = node;
    m_nodes[node].heapIndex = at;
}

void PathFinder::reach(const NavWorld& world, u32 parent, const NavConnection& way) {
    if (!m_filter.allows(world.area(way.polygon))) return;
    const Node& from = m_nodes[parent];
    Vec3 position;
    f32 cost = from.cost;
    const f32 price = world.cost(from.polygon, m_filter);
    if (way.link.valid()) {
        const NavLink& link = *world.link(way.link);
        if (!m_filter.allows(link.area)) return;
        const NavMesh& mesh = *world.tile(NavWorld::tileOf(from.polygon));
        const f32 linkPrice = max(1.0f, (link.area < mesh.areas().size() ? mesh.areas()[link.area].cost : 1.0f) * m_filter.factors[link.area]);
        cost += distance(from.position, way.backwards ? link.to : link.from) * price + distance(link.from, link.to) * linkPrice;
        position = way.backwards ? link.from : link.to;
    } else {
        const Vec3 a = world.corner(from.polygon, way.edge), b = world.corner(from.polygon, way.edge + 1);
        position = crossing(lerp(a, b, way.to), lerp(a, b, way.from), from.position, m_to.position);
        cost += distance(from.position, position) * price;
    }
    const f32 total = cost + (way.polygon == m_to.polygon ? distance(position, m_to.position) * world.cost(way.polygon, m_filter) : distance(position, m_to.position));
    const u32 place = world.nodeOf(way.polygon);
    if (m_stamps[place] == m_stamp) {
        const u32 index = m_nodeOf[place];
        Node& node = m_nodes[index];
        if (node.heapIndex == ~0u || total >= node.total) return;
        node.position = position;
        node.cost = cost;
        node.total = total;
        node.parent = parent;
        node.way = way;
        rise(node.heapIndex);
        return;
    }
    const u32 index = m_nodes.size();
    m_stamps[place] = m_stamp;
    m_nodeOf[place] = index;
    m_nodes.push({position, cost, total, way.polygon, parent, way, m_heap.size()});
    m_heap.push(index);
    rise(m_heap.size() - 1);
}

bool PathFinder::step(const NavWorld& world, u32 polygons, NavPath& path, u32* used) {
    if (used) *used = 0;
    if (!m_started || m_revision != world.revision()) restart(world, m_started);
    for (u32 i = 0;; ++i) {
        if (m_heap.empty() || m_looked >= m_options.maxPolygons) {
            write(world, m_best, path);
            break;
        }
        if (i >= polygons) return false;
        const u32 current = m_heap[0];
        const u32 last = m_heap.back();
        m_heap.pop();
        if (!m_heap.empty()) {
            m_heap[0] = last;
            sink(0);
        }
        m_nodes[current].heapIndex = ~0u;
        ++m_looked;
        if (used) ++*used;
        const u32 polygon = m_nodes[current].polygon;
        if (polygon == m_to.polygon) {
            write(world, current, path);
            break;
        }
        const auto left = [&](u32 node) { return lengthSquared(m_nodes[node].position - m_to.position); };
        if (left(current) < left(m_best)) m_best = current;
        world.forEachConnection(polygon, [&](const NavConnection& way) { reach(world, current, way); });
    }
    m_started = false;
    return true;
}

bool PathFinder::find(const NavWorld& world, const NavPoint& from, const NavPoint& to, NavPath& path, const NavFilter& filter, const NavPathOptions& options) {
    begin(from, to, filter, options);
    restart(world, false);
    if (m_nodes.empty() || !m_to.valid()) {
        m_started = false;
        path.clear();
        path.revision = world.revision();
        return false;
    }
    step(world, ~0u, path);
    return !path.empty();
}

void PathFinder::write(const NavWorld& world, u32 last, NavPath& path) const {
    path.clear();
    path.revision = m_revision;
    if (m_nodes.empty()) return;
    path.complete = m_nodes[last].polygon == m_to.polygon;
    path.cost = m_nodes[last].total;
    Array<u32> order;
    for (u32 node = last; node != ~0u; node = m_nodes[node].parent) order.push(node);
    for (u32 i = order.size(); i-- > 0;) path.polygons.push(m_nodes[order[i]].polygon);

    Vec3 end = path.complete ? m_to.position : world.closestPoint(m_nodes[last].polygon, m_to.position);
    // From link to link, or to the end.
    path.points.push({m_from.position, m_from.polygon, {}, false});
    Array<Portal> portals;
    Vec3 start = m_from.position;
    u32 startPolygon = m_from.polygon;
    for (u32 i = order.size() - 1; i-- > 0;) {
        const Node& node = m_nodes[order[i]];
        const u32 before = m_nodes[order[i + 1]].polygon;
        if (node.way.link.valid()) {
            const NavLink& link = *world.link(node.way.link);
            const Vec3 enter = node.way.backwards ? link.to : link.from, leave = node.way.backwards ? link.from : link.to;
            pullString(start, startPolygon, enter, portals, path.points);
            path.points.back().link = node.way.link;
            path.points.back().backwards = node.way.backwards;
            path.points.push({leave, node.polygon, {}, false});
            portals.clear();
            start = leave;
            startPolygon = node.polygon;
            continue;
        }
        const Vec3 a = world.corner(before, node.way.edge), b = world.corner(before, node.way.edge + 1);
        portals.push({lerp(a, b, node.way.to), lerp(a, b, node.way.from), node.polygon}); // walking out, the edge runs from right to left
    }
    pullString(start, startPolygon, end, portals, path.points);
    if (!m_options.straighten) return;

    // The polygons may have led around something on the wrong side. Whatever can be walked straight, should be.
    Array<NavPathPoint> straight;
    for (u32 i = 0; i < path.points.size();) {
        straight.push(path.points[i]);
        if (path.points[i].link.valid() || i + 2 >= path.points.size()) {
            ++i;
            continue;
        }
        u32 next = i + 1;
        f32 walked = 0.0f;
        NavPoint from{path.points[i].polygon, path.points[i].position};
        for (u32 j = i + 1; j < path.points.size() && j < i + 16; ++j) {
            const NavPoint before{path.points[j - 1].polygon, path.points[j - 1].position};
            const NavHit part = world.raycast(before, path.points[j].position, m_filter);
            walked += part.blocked ? distance(before.position, path.points[j].position) : part.cost;
            if (j > i + 1) {
                const NavHit hit = world.raycast(from, path.points[j].position, m_filter);
                if (!hit.blocked && hit.cost <= walked * 1.0001f && abs(hit.end.position.y - path.points[j].position.y) < world.desc().climb + 0.1f) next = j;
            }
            if (path.points[j].link.valid()) break;
        }
        i = next;
    }
    path.points = move(straight);
}

// --- Curves -------------------------------------------------------------------------------------------------

void roundCorners(const NavWorld& world, NavPath& path, f32 radius, const NavFilter& filter) {
    if (path.points.size() < 3) return;
    Array<NavPathPoint> round;
    round.push(path.points[0]);
    for (u32 i = 1; i + 1 < path.points.size(); ++i) {
        const NavPathPoint& corner = path.points[i];
        const Vec3 before = path.points[i - 1].position, after = path.points[i + 1].position;
        const f32 in = lengthFlat(corner.position - before), out = lengthFlat(after - corner.position);
        bool done = false;
        if (!corner.link.valid() && !path.points[i - 1].link.valid() && in > 1e-3f && out > 1e-3f) {
            // A corner is at a border on its inner side: the curve goes around on the outer one, and touches the corner.
            const Vec3 a = flat(corner.position - before) / in, b = flat(after - corner.position) / out;
            const Vec3 along = a + b;
            if (const f32 size = length(along); size > 0.2f) {
                const Vec3 tangent = along / size;
                for (f32 reach = min(radius, min(in, out) * 0.5f); reach > 0.05f && !done; reach *= 0.5f) {
                    // From a point on the way in, past the corner in the direction of the tangent, to one on the way out.
                    const Vec3 from = corner.position - a * reach, to = corner.position + b * reach;
                    const f32 handle = reach * 0.4f;
                    constexpr u32 kPieces = 4; // on each side
                    NavPathPoint curve[2 * kPieces + 1];
                    const NavHit entry = world.raycast({path.points[i - 1].polygon, before}, from, filter);
                    NavPoint at = entry.end;
                    done = !entry.blocked;
                    curve[0] = {at.position, at.polygon, {}, false};
                    for (u32 k = 1; k <= 2 * kPieces && done; ++k) {
                        const bool second = k > kPieces;
                        const f32 t = static_cast<f32>(second ? k - kPieces : k) / static_cast<f32>(kPieces), s = 1.0f - t;
                        const Vec3 p0 = second ? corner.position : from, p3 = second ? to : corner.position;
                        const Vec3 p1 = second ? corner.position + tangent * handle : from + a * handle, p2 = second ? to - b * handle : corner.position - tangent * handle;
                        const NavHit hit = world.raycast(at, p0 * (s * s * s) + p1 * (3.0f * s * s * t) + p2 * (3.0f * s * t * t) + p3 * (t * t * t), filter);
                        done = !hit.blocked;
                        at = hit.end;
                        curve[k] = {at.position, at.polygon, {}, false};
                    }
                    if (!done) continue;
                    for (const NavPathPoint& point : curve) {
                        if (lengthSquared(point.position - round.back().position) > 1e-6f) round.push(point); // two curves can meet
                    }
                }
            }
        }
        if (!done) round.push(corner);
    }
    round.push(path.points.back());
    path.points = move(round);
}

} // namespace nt::navigation
