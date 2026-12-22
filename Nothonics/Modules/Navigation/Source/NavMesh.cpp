#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMesh.h>

namespace nt::navigation {

void NavMesh::clear() { *this = NavMesh(); }

bool NavMesh::build(Array<Vec3>&& positions, Array<u32>&& corners, Span<const u16> cornerCounts, Span<const u16> areas) {
    clear();
    if (!areas.empty() && areas.size() != cornerCounts.size()) return false;
    u64 total = 0;
    for (const u16 count : cornerCounts) {
        if (count < 3 || count > kMaxCorners) return false;
        total += count;
    }
    if (total != corners.size()) return false;
    for (const u32 corner : corners) {
        if (corner >= positions.size()) return false;
    }
    for (const u16 area : areas) {
        if (area >= kMaxAreas) return false;
    }
    for (const Vec3& p : positions) { // (NaN fails too)
        if (!(abs(p.x) < 1e12f && abs(p.y) < 1e12f && abs(p.z) < 1e12f)) return false;
    }
    m_positions = move(positions);
    m_corners = move(corners);
    m_bounds = Aabb::empty();
    Array<Aabb> boxes;
    u32 first = 0;
    for (u32 i = 0; i < cornerCounts.size(); ++i) {
        m_polygons.push({first, cornerCounts[i], areas.empty() ? static_cast<u16>(0) : areas[i]});
        Aabb box = Aabb::empty();
        for (u32 c = 0; c < cornerCounts[i]; ++c) box.expand(m_positions[m_corners[first + c]]);
        boxes.push(box);
        m_bounds.expand(box);
        first += cornerCounts[i];
    }
    m_bvh.build(boxes.span());

    // A shared edge runs the other way in the polygon on its other side.
    struct Edge {
        u32 corner = kNone, polygon = kNone;
    };
    HashMap<u64, Edge> open;
    m_neighbors.resize(m_corners.size());
    for (u32& n : m_neighbors) n = kNone;
    for (u32 i = 0; i < m_polygons.size(); ++i) {
        const NavPolygon& polygon = m_polygons[i];
        for (u32 c = 0; c < polygon.count; ++c) {
            const u32 corner = polygon.first + c;
            const u64 a = m_corners[corner], b = m_corners[polygon.first + (c + 1) % polygon.count];
            if (Edge* other = open.find(b << 32 | a); other && other->polygon != kNone) {
                m_neighbors[corner] = other->polygon;
                m_neighbors[other->corner] = i;
                other->polygon = kNone; // a third polygon at this edge stays unconnected
            } else {
                open[a << 32 | b] = {corner, i};
            }
        }
    }
    return true;
}

void NavMesh::setLinks(Array<NavLink>&& links) {
    m_links = move(links);
    for (NavLink& link : m_links) {
        link.fromPolygon = nearest(link.from, link.radius).polygon;
        link.toPolygon = nearest(link.to, link.radius).polygon;
    }
}

void NavMesh::translate(Vec3 offset) {
    for (Vec3& p : m_positions) p += offset;
    for (NavLink& link : m_links) link.from += offset, link.to += offset;
    Array<Aabb> boxes;
    m_bounds = Aabb::empty();
    for (const NavPolygon& polygon : m_polygons) {
        Aabb& box = boxes.emplace(Aabb::empty());
        for (u32 c = 0; c < polygon.count; ++c) box.expand(m_positions[m_corners[polygon.first + c]]);
        m_bounds.expand(box);
    }
    m_bvh.refit(boxes.span());
}

u64 NavMesh::sizeInBytes() const {
    return sizeof(NavMesh) + m_positions.size() * sizeof(Vec3) + m_polygons.size() * sizeof(NavPolygon) + (m_corners.size() + m_neighbors.size()) * 4ull +
           m_links.size() * sizeof(NavLink) + m_bvh.nodes().size() * sizeof(geometry::BvhNode) + m_bvh.primitives().size() * 4;
}

Vec3 NavMesh::closestPoint(u32 polygon, Vec3 point) const {
    const NavPolygon& p = m_polygons[polygon];
    Vec3 best{};
    f32 bestDistance = kMaxF32;
    for (u32 c = 2; c < p.count; ++c) {
        const Triangle triangle{m_positions[m_corners[p.first]], m_positions[m_corners[p.first + c - 1]], m_positions[m_corners[p.first + c]]};
        const Vec3 candidate = nt::closestPoint(triangle, point);
        if (const f32 distance = lengthSquared(candidate - point); distance < bestDistance) best = candidate, bestDistance = distance;
    }
    return best;
}

Vec3 NavMesh::center(u32 polygon) const {
    const NavPolygon& p = m_polygons[polygon];
    Vec3 sum{};
    for (u32 c = 0; c < p.count; ++c) sum += m_positions[m_corners[p.first + c]];
    return sum / static_cast<f32>(p.count);
}

NavPoint NavMesh::nearest(Vec3 point, f32 maxDistance, u64 allowed) const {
    NavPoint best;
    // Most points are on the mesh or just above it: a small search usually is enough.
    for (f32 reach = min(0.25f, maxDistance);; reach = min(reach * 4.0f, maxDistance)) {
        f32 bestDistance = reach * reach;
        m_bvh.query({point - Vec3{reach}, point + Vec3{reach}}, [&](u32 polygon) {
            if ((allowed >> m_polygons[polygon].area & 1) == 0) return;
            const Vec3 candidate = closestPoint(polygon, point);
            const f32 distance = lengthSquared(candidate - point);
            if (distance > bestDistance || (distance == bestDistance && best.valid() && best.polygon < polygon)) return;
            best = {polygon, candidate};
            bestDistance = distance;
        });
        if (best.valid() || !(reach < maxDistance)) return best;
    }
}

} // namespace nt::navigation
