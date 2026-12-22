#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavWorld.h>

#include "Plane.h"
#include "Weld.h"

namespace nt::navigation {
namespace {

constexpr u32 kTilePolygons = 512; // larger meshes are split: an obstacle only changes its tile
constexpr f32 kShortest = 0.01f;   // meters; narrower passages are none
constexpr f32 kSmallestPiece = 1e-4f; // square meters

bool overlaps(const Aabb& a, const Aabb& b) {
    return a.min.x <= b.max.x && a.max.x >= b.min.x && a.min.y <= b.max.y && a.max.y >= b.min.y && a.min.z <= b.max.z && a.max.z >= b.min.z;
}
f32 distanceSquaredTo(const Aabb& box, Vec3 p) { return lengthSquared(p - nt::min(nt::max(p, box.min), box.max)); }

// The part of two borders that is next to each other, as parts of both.
struct Seam {
    f32 from = 0.0f, to = 0.0f, otherFrom = 0.0f, otherTo = 0.0f;
};
bool findSeam(Vec3 a, Vec3 b, Vec3 otherA, Vec3 otherB, const NavWorldDesc& desc, Seam& seam) {
    const Vec3 way = flat(b - a), otherWay = flat(otherB - otherA);
    const f32 size = length(way), otherSize = length(otherWay);
    if (size < kShortest || otherSize < kShortest || dot(way, otherWay) > -0.985f * size * otherSize) return false;
    const Vec3 direction = way / size, side = rightOf(direction);
    const f32 start = dotFlat(otherA - a, direction), end = dotFlat(otherB - a, direction); // from start down to end
    const f32 from = max(0.0f, end), to = min(size, start);
    if (to - from < kShortest) return false;
    const f32 at[2] = {from, to};
    f32 other[2];
    for (u32 i = 0; i < 2; ++i) {
        other[i] = clamp((at[i] - start) / (end - start), 0.0f, 1.0f);
        const Vec3 between = lerp(otherA, otherB, other[i]) - lerp(a, b, at[i] / size);
        if (abs(dotFlat(between, side)) > desc.seam || abs(between.y) > desc.climb) return false;
    }
    seam = {from / size, to / size, other[1], other[0]};
    return true;
}

// An obstacle as half planes, larger by the radius of those who walk.
struct Cutter {
    Vec3 points[NavObstacle::kMaxCorners], outwards[NavObstacle::kMaxCorners];
    u32 count = 0;
    f32 lowest = 0.0f, highest = 0.0f; // ground between them is cut
    u16 area = 0;
    Aabb box;
};
Cutter makeCutter(const NavObstacle& obstacle, const NavWorldDesc& desc) {
    Cutter cutter;
    const f32 radius = obstacle.area == NavObstacle::kBlocked ? desc.agentRadius : 0.0f;
    const u32 count = min(obstacle.count, NavObstacle::kMaxCorners);
    const auto cornerAt = [&](u32 i) { return Vec3{obstacle.corners[i % count].x, 0.0f, obstacle.corners[i % count].y}; };
    f32 around = 0.0f;
    for (u32 i = 2; i < count; ++i) around += turn(cornerAt(0), cornerAt(i - 1), cornerAt(i));
    for (u32 i = 0; i < count; ++i) {
        const Vec3 a = around > 0.0f ? cornerAt(i) : cornerAt(i + 1), b = around > 0.0f ? cornerAt(i + 1) : cornerAt(i);
        const f32 size = length(b - a);
        if (size < 1e-5f) continue;
        const Vec3 outwards = rightOf((b - a) / size);
        cutter.outwards[cutter.count] = outwards;
        cutter.points[cutter.count++] = a + outwards * radius;
    }
    if (cutter.count < 3) cutter.count = 0;
    cutter.lowest = obstacle.bottom - (obstacle.area == NavObstacle::kBlocked ? desc.agentHeight : desc.climb);
    cutter.highest = obstacle.top - 0.01f; // one can stand on it
    cutter.area = obstacle.area;
    cutter.box = Aabb::empty();
    for (u32 i = 0; i < count; ++i) cutter.box.expand(cornerAt(i));
    cutter.box = cutter.box.inflated(radius * 1.5f); // corners stick out more than edges
    cutter.box.min.y = cutter.lowest;
    cutter.box.max.y = cutter.highest;
    return cutter;
}

struct Corner {
    Vec3 position{};
    u32 number = ~0u; // in the mesh that is cut; ~0: a new one
};
struct Piece {
    Array<Corner> corners;
    u16 area = 0;
};

f32 areaOf(const Array<Corner>& polygon) {
    f32 sum = 0.0f;
    for (u32 i = 2; i < polygon.size(); ++i) sum += turn(polygon[0].position, polygon[i - 1].position, polygon[i].position);
    return sum * 0.5f;
}

// Splits at a line. What is on it belongs to both sides.
void split(const Array<Corner>& polygon, Vec3 point, Vec3 outwards, Array<Corner>& inside, Array<Corner>& outside) {
    inside.clear();
    outside.clear();
    const u32 count = polygon.size();
    const auto distance = [&](u32 i) {
        const f32 d = dotFlat(polygon[i].position - point, outwards);
        return abs(d) < 1e-4f ? 0.0f : d;
    };
    for (u32 i = 0; i < count; ++i) {
        const u32 next = i + 1 < count ? i + 1 : 0;
        const f32 d = distance(i), e = distance(next);
        if (d <= 0.0f) inside.push(polygon[i]);
        if (d >= 0.0f) outside.push(polygon[i]);
        if ((d < 0.0f && e > 0.0f) || (d > 0.0f && e < 0.0f)) {
            // From the same end for both polygons at an edge, so that they get the same corner.
            const bool forwards = d < 0.0f;
            const Vec3 a = polygon[forwards ? i : next].position, b = polygon[forwards ? next : i].position;
            const f32 da = forwards ? d : e, db = forwards ? e : d;
            const Corner cut{lerp(a, b, da / (da - db)), ~0u};
            inside.push(cut);
            outside.push(cut);
        }
    }
}

} // namespace

// --- Obstacles ----------------------------------------------------------------------------------------------

NavObstacle NavObstacle::makeBox(Vec3 center, Vec3 halfExtents, f32 yaw) {
    NavObstacle box;
    f32 s, c;
    sinCos(yaw, s, c);
    const f32 signs[4][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
    for (const auto& corner : signs) {
        const f32 x = corner[0] * halfExtents.x, z = corner[1] * halfExtents.z;
        box.corners[box.count++] = {center.x + c * x + s * z, center.z - s * x + c * z};
    }
    box.bottom = center.y - halfExtents.y;
    box.top = center.y + halfExtents.y;
    return box;
}

NavObstacle NavObstacle::makeCylinder(Vec3 bottomCenter, f32 radius, f32 height) {
    NavObstacle cylinder;
    cylinder.count = 8;
    const f32 outside = radius / cos(kPi / 8.0f); // around the circle
    for (u32 i = 0; i < cylinder.count; ++i) {
        const f32 angle = kTwoPi * (static_cast<f32>(i) + 0.5f) / static_cast<f32>(cylinder.count);
        cylinder.corners[i] = {bottomCenter.x + outside * cos(angle), bottomCenter.z + outside * sin(angle)};
    }
    cylinder.bottom = bottomCenter.y;
    cylinder.top = bottomCenter.y + height;
    return cylinder;
}

void NavWorld::touch(const NavObstacle& obstacle) {
    const Aabb box = makeCutter(obstacle, m_desc).box;
    for (Tile& tile : m_tiles) {
        if (tile.whole.polygons().empty() || !overlaps(tile.whole.bounds(), box)) continue;
        tile.changed = true;
        m_changed = true;
    }
}

Handle NavWorld::addObstacle(const NavObstacle& obstacle) {
    touch(obstacle);
    const Handle handle = m_obstacles.insert(obstacle);
    m_obstacleOrder.push(handle);
    return handle;
}

bool NavWorld::setObstacle(Handle handle, const NavObstacle& changed) {
    NavObstacle* obstacle = m_obstacles.get(handle);
    if (!obstacle) return false;
    touch(*obstacle);
    touch(changed);
    *obstacle = changed;
    return true;
}

void NavWorld::removeObstacle(Handle handle) {
    if (const NavObstacle* obstacle = m_obstacles.get(handle)) {
        touch(*obstacle);
        m_obstacles.remove(handle);
        for (u32 i = 0; i < m_obstacleOrder.size(); ++i) {
            if (m_obstacleOrder[i] == handle) {
                m_obstacleOrder.removeAt(i);
                break;
            }
        }
    }
}

// --- Links --------------------------------------------------------------------------------------------------

Handle NavWorld::addLink(const NavLink& link) {
    const Handle handle = m_links.insert({link, true});
    NavLink& added = m_links.get(handle)->link;
    added.fromPolygon = added.toPolygon = kNone; // update() finds them
    m_linkOrder.push(handle);
    m_linksChanged = true;
    return handle;
}

void NavWorld::removeLink(Handle handle) {
    if (!m_links.remove(handle)) return;
    for (u32 i = 0; i < m_linkOrder.size(); ++i) {
        if (m_linkOrder[i] == handle) {
            m_linkOrder.removeAt(i);
            break;
        }
    }
    m_linksChanged = true;
}

const NavLink* NavWorld::link(Handle handle) const {
    const Link* link = m_links.get(handle);
    return link ? &link->link : nullptr;
}

void NavWorld::setLinkEnabled(Handle handle, bool enabled) {
    if (Link* link = m_links.get(handle)) link->enabled = enabled;
}

bool NavWorld::linkEnabled(Handle handle) const {
    const Link* link = m_links.get(handle);
    return link && link->enabled;
}

Handle NavWorld::findLink(Vec3 position, f32 maxDistance) const {
    Handle best;
    f32 bestDistance = maxDistance * maxDistance;
    forEachLink([&](Handle handle, const NavLink& link) {
        const f32 distance = min(lengthSquared(link.from - position), lengthSquared(link.to - position));
        if (distance <= bestDistance && (distance < bestDistance || !best.valid())) best = handle, bestDistance = distance;
    });
    return best;
}

void NavWorld::placeLinks() {
    m_linkEnds.clear();
    for (const Handle handle : m_linkOrder) {
        NavLink& link = m_links.get(handle)->link;
        link.fromPolygon = nearest(link.from, link.radius).polygon;
        link.toPolygon = nearest(link.to, link.radius).polygon;
        if (link.fromPolygon == kNone || link.toPolygon == kNone) continue; // until there is ground
        m_linkEnds.push({link.fromPolygon, link.toPolygon, handle, false});
        if (link.twoWay) m_linkEnds.push({link.toPolygon, link.fromPolygon, handle, true});
    }
    sort(m_linkEnds.span(), [](const LinkEnd& a, const LinkEnd& b) {
        if (a.polygon != b.polygon) return a.polygon < b.polygon;
        return a.link.index != b.link.index ? a.link.index < b.link.index : a.backwards < b.backwards;
    });
    for (Tile& tile : m_tiles) tile.firstLinkEnd = tile.lastLinkEnd = 0;
    for (u32 i = 0; i < m_linkEnds.size(); ++i) {
        Tile& tile = m_tiles[tileOf(m_linkEnds[i].polygon)];
        if (tile.lastLinkEnd == 0) tile.firstLinkEnd = i;
        tile.lastLinkEnd = i + 1;
    }
}

// --- Meshes -------------------------------------------------------------------------------------------------

Handle NavWorld::add(const NavMesh& mesh, Vec3 offset) {
    const Handle handle = m_groups.emplace();
    Group& group = *m_groups.get(handle);
    const Span<const NavPolygon> polygons = mesh.polygons();
    // Polygons that are near each other, in the order of the numbers.
    Array<u32> order;
    order.resize(static_cast<u32>(polygons.size()));
    for (u32 i = 0; i < order.size(); ++i) order[i] = i;
    Array<Vec3> centers;
    for (u32 i = 0; i < order.size(); ++i) centers.push(mesh.center(i));
    struct Range {
        u32 begin, end;
    };
    Array<Range> open;
    if (!order.empty()) open.push({0, order.size()});
    while (!open.empty()) {
        const Range range = open.back();
        open.pop();
        const Span<u32> part = order.span().subspan(range.begin, range.end - range.begin);
        if (part.size() > kTilePolygons) {
            Aabb box = Aabb::empty();
            for (const u32 i : part) box.expand(centers[i]);
            const bool alongX = box.size().x > box.size().z;
            sort(part, [&](u32 a, u32 b) {
                const f32 pa = alongX ? centers[a].x : centers[a].z, pb = alongX ? centers[b].x : centers[b].z;
                return pa != pb ? pa < pb : a < b;
            });
            const u32 middle = range.begin + (range.end - range.begin) / 2;
            open.push({middle, range.end});
            open.push({range.begin, middle});
            continue;
        }
        sort(part);
        if (m_freeTiles.empty() && m_tiles.size() >= kMaxTiles) break;
        Array<Vec3> positions;
        Array<u32> corners;
        Array<u16> counts, areas;
        HashMap<u32, u32> numbers;
        for (const u32 i : part) {
            for (u32 c = 0; c < polygons[i].count; ++c) {
                const u32 old = mesh.corners()[polygons[i].first + c];
                const u32* known = numbers.find(old);
                if (!known) {
                    positions.push(mesh.positions()[old] + offset);
                    numbers[old] = positions.size() - 1;
                }
                corners.push(known ? *known : positions.size() - 1);
            }
            counts.push(polygons[i].count);
            areas.push(polygons[i].area);
        }
        u32 slot = m_tiles.size();
        if (!m_freeTiles.empty()) {
            slot = m_freeTiles.back();
            m_freeTiles.pop();
        } else {
            m_tiles.emplace();
        }
        Tile& tile = m_tiles[slot];
        if (!tile.whole.build(move(positions), move(corners), counts.span(), areas.span())) {
            m_freeTiles.push(slot);
            continue;
        }
        Array<NavArea> named;
        for (const NavArea& area : mesh.areas()) named.push(area);
        tile.whole.setAreas(move(named));
        tile.changed = true;
        group.tiles.push(slot);
    }
    for (NavLink link : mesh.links()) {
        link.from += offset;
        link.to += offset;
        group.links.push(addLink(link));
    }
    m_changed = true;
    return handle;
}

void NavWorld::remove(Handle handle) {
    Group* group = m_groups.get(handle);
    if (!group) return;
    for (const Handle link : group->links) removeLink(link);
    for (const u32 slot : group->tiles) {
        // Update() lets go of it.
        Tile& tile = m_tiles[slot];
        m_removed.push(tile.whole.bounds());
        tile.whole.clear();
        tile.changed = true;
    }
    m_groups.remove(handle);
    m_changed = true;
}

void NavWorld::shift(Vec3 offset) {
    for (Tile& tile : m_tiles) {
        if (tile.whole.polygons().empty()) continue;
        tile.whole.translate(offset);
        if (tile.isCut) tile.cut.translate(offset);
        for (BorderEdge& edge : tile.border) edge.a += offset, edge.b += offset;
        Array<Aabb> boxes;
        for (const BorderEdge& edge : tile.border) boxes.push({nt::min(edge.a, edge.b), nt::max(edge.a, edge.b)});
        tile.borderTree.refit(boxes.span());
    }
    for (const Handle handle : m_linkOrder) {
        NavLink& link = m_links.get(handle)->link;
        link.from += offset;
        link.to += offset;
    }
    for (const Handle handle : m_obstacleOrder) {
        NavObstacle& obstacle = *m_obstacles.get(handle);
        for (Vec2& corner : obstacle.corners) corner += Vec2{offset.x, offset.z};
        obstacle.bottom += offset.y;
        obstacle.top += offset.y;
    }
    for (Aabb& box : m_removed) box = {box.min + offset, box.max + offset};
    Array<Aabb> boxes;
    for (const u32 tile : m_treeTiles) boxes.push(m_tiles[tile].whole.polygons().empty() ? Aabb{} : m_tiles[tile].whole.bounds());
    m_tree.refit(boxes.span());
    if (!m_bounds.isEmpty()) m_bounds = {m_bounds.min + offset, m_bounds.max + offset};
}

void NavWorld::cut(Tile& tile) {
    tile.isCut = false;
    tile.cut.clear();
    Array<Cutter> cutters;
    for (const Handle handle : m_obstacleOrder) {
        const Cutter cutter = makeCutter(*m_obstacles.get(handle), m_desc);
        if (cutter.count > 0 && overlaps(cutter.box, tile.whole.bounds())) cutters.push(cutter);
    }
    if (cutters.empty()) return;

    // Corners keep their numbers; only new ones are compared with each other.
    Welder welder;
    Array<Vec3> positions;
    for (const Vec3& position : tile.whole.positions()) positions.push(position);
    const u32 known = positions.size();
    Array<u32> corners, polygon;
    Array<u16> counts, areas;
    Array<Piece> pieces, next;
    Array<Corner> rest, inside, outside;
    const Span<const NavPolygon> polygons = tile.whole.polygons();
    for (const NavPolygon& p : polygons) {
        Aabb box = Aabb::empty();
        for (u32 c = 0; c < p.count; ++c) box.expand(positions[tile.whole.corners()[p.first + c]]);
        bool isNear = false;
        for (u32 i = 0; i < cutters.size() && !isNear; ++i) isNear = overlaps(cutters[i].box, box);
        if (!isNear) {
            for (u32 c = 0; c < p.count; ++c) corners.push(tile.whole.corners()[p.first + c]);
            counts.push(p.count);
            areas.push(p.area);
            continue;
        }
        pieces.clear();
        Piece& all = pieces.emplace();
        all.area = p.area;
        for (u32 c = 0; c < p.count; ++c) {
            const u32 number = tile.whole.corners()[p.first + c];
            all.corners.push({positions[number], number});
        }
        for (const Cutter& cutter : cutters) {
            if (!overlaps(cutter.box, box)) continue;
            next.clear();
            for (Piece& piece : pieces) {
                const u32 before = next.size();
                rest = piece.corners;
                bool hit = piece.corners.size() + cutter.count <= NavMesh::kMaxCorners;
                for (u32 e = 0; e < cutter.count && hit; ++e) {
                    split(rest, cutter.points[e], cutter.outwards[e], inside, outside);
                    if (outside.size() >= 3 && areaOf(outside) > kSmallestPiece) next.push({outside, piece.area});
                    hit = inside.size() >= 3 && areaOf(inside) > kSmallestPiece;
                    swap(rest, inside);
                }
                f32 low = kMaxF32, high = -kMaxF32;
                for (u32 c = 0; c < rest.size() && hit; ++c) low = min(low, rest[c].position.y), high = max(high, rest[c].position.y);
                if (!hit || low >= cutter.highest || high <= cutter.lowest) {
                    next.resize(before); // the obstacle is beside, above or below it
                    next.push(move(piece));
                } else if (cutter.area != NavObstacle::kBlocked) {
                    next.push({rest, static_cast<u16>(min<u32>(cutter.area, NavMesh::kMaxAreas - 1))});
                }
            }
            swap(pieces, next);
        }
        for (const Piece& piece : pieces) {
            polygon.clear();
            for (const Corner& corner : piece.corners) {
                const u32 number = corner.number != ~0u ? corner.number : known + welder.add(corner.position);
                if (polygon.empty() || (polygon.back() != number && polygon[0] != number)) polygon.push(number);
            }
            if (polygon.size() < 3) continue;
            for (const u32 number : polygon) corners.push(number);
            counts.push(static_cast<u16>(polygon.size()));
            areas.push(piece.area);
        }
    }
    for (const Vec3& position : welder.positions) positions.push(position);
    if (counts.size() > indexOf(~0u) || !tile.cut.build(move(positions), move(corners), counts.span(), areas.span())) return;
    Array<NavArea> named;
    for (const NavArea& area : tile.whole.areas()) named.push(area);
    tile.cut.setAreas(move(named));
    tile.isCut = true;
}

void NavWorld::findBorder(Tile& tile) {
    tile.border.clear();
    tile.areaSums.clear();
    const NavMesh& mesh = tile.mesh();
    Array<Aabb> boxes;
    f32 sum = 0.0f;
    for (u32 i = 0; i < mesh.polygons().size(); ++i) {
        const NavPolygon& p = mesh.polygons()[i];
        const auto at = [&](u32 c) { return mesh.positions()[mesh.corners()[p.first + c % p.count]]; };
        for (u32 e = 0; e < p.count; ++e) {
            if (e >= 2) sum += length(cross(at(e - 1) - at(0), at(e) - at(0))) * 0.5f;
            if (mesh.neighbors()[p.first + e] != kNone) continue;
            const BorderEdge& edge = tile.border.push({i, e, at(e), at(e + 1)});
            boxes.push({nt::min(edge.a, edge.b), nt::max(edge.a, edge.b)});
        }
        tile.areaSums.push(sum);
    }
    tile.borderTree.build(boxes.span());
}

void NavWorld::connect(u32 index, Span<const Aabb> changes) {
    Tile& tile = m_tiles[index];
    const Array<NavConnection> before = move(tile.seams);
    const Array<u32> beforeFirst = move(tile.seamFirst);
    tile.seams.clear();
    tile.seamFirst.clear();
    tile.seamFirst.resize(static_cast<u32>(tile.mesh().polygons().size()) + 1);
    const Vec3 reach{m_desc.seam, m_desc.climb, m_desc.seam};
    Array<u32> near;
    const Aabb around{tile.whole.bounds().min - reach, tile.whole.bounds().max + reach};
    for (u32 other = 0; other < m_tiles.size(); ++other) {
        if (m_tiles[other].alive && overlaps(m_tiles[other].whole.bounds(), around)) near.push(other);
    }
    u32 polygon = 0;
    for (const BorderEdge& edge : tile.border) { // in the order of their polygons
        while (polygon < edge.polygon) tile.seamFirst[++polygon] = tile.seams.size();
        const Aabb box{nt::min(edge.a, edge.b) - reach, nt::max(edge.a, edge.b) + reach};
        if (!tile.isNew) { // away from the changes, everything is as before
            bool changed = false;
            for (u32 c = 0; c < changes.size() && !changed; ++c) changed = overlaps(changes[c], box);
            if (!changed) {
                for (u32 i = beforeFirst[edge.polygon]; i < beforeFirst[edge.polygon + 1]; ++i) {
                    if (before[i].edge == edge.edge) tile.seams.push(before[i]);
                }
                continue;
            }
        }
        const u64 name = static_cast<u64>(polygonAt(index, edge.polygon)) << 32 | edge.edge;
        for (const u32 other : near) {
            if (!overlaps(m_tiles[other].whole.bounds(), box)) continue;
            m_tiles[other].borderTree.query(box, [&](u32 i) {
                const BorderEdge& candidate = m_tiles[other].border[i];
                const u64 otherName = static_cast<u64>(polygonAt(other, candidate.polygon)) << 32 | candidate.edge;
                if (name >> 32 == otherName >> 32) return;
                // Both tiles must come to the same result, so they ask in the same order.
                Seam seam;
                const bool first = name < otherName;
                if (first ? !findSeam(edge.a, edge.b, candidate.a, candidate.b, m_desc, seam) : !findSeam(candidate.a, candidate.b, edge.a, edge.b, m_desc, seam)) return;
                NavConnection& connection = tile.seams.emplace();
                connection.polygon = polygonAt(other, candidate.polygon);
                connection.edge = edge.edge;
                connection.from = first ? seam.from : seam.otherFrom;
                connection.to = first ? seam.to : seam.otherTo;
            });
        }
    }
    while (polygon + 1 < tile.seamFirst.size()) tile.seamFirst[++polygon] = tile.seams.size();
}

bool NavWorld::update() {
    if (!m_changed && !m_linksChanged) return false;
    ++m_revision;
    if (m_changed) {
        Array<Aabb> places = move(m_removed);
        m_removed.clear();
        for (u32 i = 0; i < m_tiles.size(); ++i) {
            Tile& tile = m_tiles[i];
            if (!tile.changed) continue;
            tile.changed = false;
            tile.revision = m_revision;
            if (tile.whole.polygons().empty()) {
                tile = Tile();
                tile.revision = m_revision;
                m_freeTiles.push(i);
                continue;
            }
            tile.alive = true;
            tile.connect = tile.isNew = true;
            cut(tile);
            findBorder(tile);
            places.push(tile.whole.bounds());
        }
        const Vec3 reach{m_desc.seam, m_desc.climb, m_desc.seam};
        m_nodeCount = 0;
        m_treeTiles.clear();
        m_bounds = Aabb::empty();
        Array<Aabb> boxes;
        for (u32 i = 0; i < m_tiles.size(); ++i) {
            Tile& tile = m_tiles[i];
            if (!tile.alive) continue;
            const Aabb around{tile.whole.bounds().min - reach, tile.whole.bounds().max + reach};
            for (u32 p = 0; p < places.size() && !tile.connect; ++p) tile.connect = overlaps(places[p], around);
            if (tile.connect) connect(i, places.span());
            tile.connect = tile.isNew = false;
            tile.firstNode = m_nodeCount;
            m_nodeCount += static_cast<u32>(tile.mesh().polygons().size());
            m_treeTiles.push(i);
            boxes.push(tile.whole.bounds());
            m_bounds.expand(boxes.back());
        }
        m_tree.build(boxes.span());
    }
    placeLinks();
    m_changed = m_linksChanged = false;
    return true;
}

// --- Polygons -----------------------------------------------------------------------------------------------

bool NavWorld::exists(u32 polygon) const {
    if (polygon == kNone || tileOf(polygon) >= m_tiles.size()) return false;
    const Tile& tile = m_tiles[tileOf(polygon)];
    return tile.alive && indexOf(polygon) < tile.mesh().polygons().size();
}

Vec3 NavWorld::corner(u32 polygon, u32 index) const {
    const NavMesh& mesh = m_tiles[tileOf(polygon)].mesh();
    const NavPolygon& p = mesh.polygons()[indexOf(polygon)];
    return mesh.positions()[mesh.corners()[p.first + index % p.count]];
}

f32 NavWorld::cost(u32 polygon, const NavFilter& filter) const {
    const NavMesh& mesh = m_tiles[tileOf(polygon)].mesh();
    return max(1.0f, mesh.cost(indexOf(polygon)) * filter.factors[mesh.polygons()[indexOf(polygon)].area]);
}

bool NavWorld::across(u32 polygon, u32 edge, f32 at, const NavFilter& filter, NavConnection& out) const {
    const Tile& tile = m_tiles[tileOf(polygon)];
    const NavMesh& mesh = tile.mesh();
    const NavPolygon& p = mesh.polygons()[indexOf(polygon)];
    if (const u32 other = mesh.neighbors()[p.first + edge]; other != kNone) {
        out = {polygonAt(tileOf(polygon), other), edge, 0.0f, 1.0f, {}, false};
        return filter.allows(area(out.polygon));
    }
    for (u32 i = tile.seamFirst[indexOf(polygon)]; i < tile.seamFirst[indexOf(polygon) + 1]; ++i) {
        const NavConnection& seam = tile.seams[i];
        if (seam.edge != edge || at < seam.from - 1e-3f || at > seam.to + 1e-3f || !filter.allows(area(seam.polygon))) continue;
        out = seam;
        return true;
    }
    return false;
}

u32 NavWorld::ahead(u32 polygon, Vec3 place, Vec3 step, const NavFilter& filter) const {
    // How far the next place is outside of a polygon, and how much farther than this one: meshes that are connected can
    // have a small gap, which does not count.
    struct Outside {
        f32 farther, all;
        bool operator<(const Outside& other) const { return farther != other.farther ? farther < other.farther : all < other.all; }
    };
    const auto outside = [&](u32 p) {
        const u32 count = cornerCount(p);
        f32 before = 0.0f, after = -kMaxF32;
        for (u32 e = 0; e < count; ++e) {
            const Vec3 a = corner(p, e), outwards = rightOf(flat(corner(p, e + 1) - a));
            const f32 size = max(length(outwards), 1e-6f);
            before = max(before, dotFlat(place - a, outwards) / size);
            after = max(after, dotFlat(place + step - a, outwards) / size);
        }
        return Outside{max(after - before, 0.0f), after};
    };
    // At a corner, all polygons around it are looked at.
    constexpr u32 kMost = 32;
    u32 around[kMost], count = 1, best = kNone;
    around[0] = polygon;
    Outside least = outside(polygon);
    for (u32 i = 0; i < count; ++i) {
        const u32 current = around[i], corners = cornerCount(current);
        for (u32 e = 0; e < corners; ++e) {
            const Vec3 a = corner(current, e), edge = flat(corner(current, e + 1) - a);
            const f32 along = clamp(dotFlat(place - a, edge) / max(lengthSquared(edge), 1e-12f), 0.0f, 1.0f);
            if (lengthFlat(a + edge * along - place) > 1e-2f) continue;
            NavConnection way;
            if (!across(current, e, along, filter, way)) continue;
            bool known = count == kMost;
            for (u32 k = 0; k < count && !known; ++k) known = around[k] == way.polygon;
            if (known) continue;
            around[count++] = way.polygon;
            if (const Outside off = outside(way.polygon); off < least) least = off, best = way.polygon;
        }
        if (best != kNone && least.all <= 0.0f) break;
    }
    return best;
}

// --- Questions ----------------------------------------------------------------------------------------------

NavPoint NavWorld::nearest(Vec3 point, f32 maxDistance, const NavFilter& filter) const {
    NavPoint best;
    for (f32 reach = min(0.25f, maxDistance);; reach = min(reach * 4.0f, maxDistance)) {
        f32 bestDistance = reach;
        m_tree.query({point - Vec3{reach}, point + Vec3{reach}}, [&](u32 i) {
            const u32 tile = m_treeTiles[i];
            if (distanceSquaredTo(m_tiles[tile].whole.bounds(), point) > bestDistance * bestDistance) return;
            const NavPoint found = m_tiles[tile].mesh().nearest(point, bestDistance, filter.allowed);
            if (!found.valid()) return;
            const f32 distance = length(found.position - point);
            const u32 polygon = polygonAt(tile, found.polygon);
            if (best.valid() && (distance > bestDistance || (distance == bestDistance && polygon > best.polygon))) return;
            best = {polygon, found.position};
            bestDistance = distance;
        });
        if (best.valid() || !(reach < maxDistance)) return best;
    }
}

f32 NavWorld::heightAt(u32 polygon, Vec3 point) const {
    // On the triangle that has the point, or on the one that is nearest to having it.
    const u32 count = cornerCount(polygon);
    const Vec3 a = corner(polygon, 0);
    f32 height = a.y, best = -kMaxF32;
    for (u32 i = 2; i < count; ++i) {
        const Vec3 b = corner(polygon, i - 1), c = corner(polygon, i);
        const f32 all = turn(a, b, c);
        if (all <= 1e-9f) continue;
        const f32 u = turn(b, c, point) / all, v = turn(c, a, point) / all, w = 1.0f - u - v;
        if (const f32 inside = min(u, min(v, w)); inside > best) {
            best = inside;
            const f32 cu = max(u, 0.0f), cv = max(v, 0.0f), cw = max(w, 0.0f);
            height = (a.y * cu + b.y * cv + c.y * cw) / (cu + cv + cw);
        }
    }
    return height;
}

NavHit NavWorld::raycast(const NavPoint& from, Vec3 to, const NavFilter& filter) const {
    NavHit hit;
    hit.end = from;
    if (!exists(from.polygon)) {
        hit.blocked = true;
        hit.fraction = 0.0f;
        return hit;
    }
    const Vec3 way = flat(to - from.position);
    const f32 distance = length(way);
    const f32 tolerance = 1e-3f / max(distance, 1e-6f);
    u32 polygon = from.polygon;
    f32 walked = 0.0f;
    for (u32 step = 0; step < 65536; ++step) {
        const NavMesh& mesh = m_tiles[tileOf(polygon)].mesh();
        const NavPolygon& p = mesh.polygons()[indexOf(polygon)];
        const auto at = [&](u32 c) { return mesh.positions()[mesh.corners()[p.first + (c < p.count ? c : c - p.count)]]; };
        f32 exits[NavMesh::kMaxCorners], leaves = kMaxF32;
        for (u32 e = 0; e < p.count; ++e) {
            const Vec3 a = at(e), outwards = rightOf(flat(at(e + 1) - a));
            const f32 speed = dotFlat(way, outwards);
            exits[e] = speed > 2e-5f * distance * length(outwards) ? dotFlat(a - from.position, outwards) / speed : kMaxF32;
            leaves = min(leaves, exits[e]);
        }
        const f32 price = cost(polygon, filter);
        if (leaves >= 1.0f - tolerance) {
            hit.cost += (1.0f - walked) * distance * price;
            hit.end = {polygon, {to.x, 0.0f, to.z}};
            hit.end.position.y = heightAt(polygon, hit.end.position);
            return hit;
        }
        const f32 until = max(leaves, walked);
        hit.cost += (until - walked) * distance * price;
        walked = until;
        const Vec3 place = from.position + way * walked;
        const u32 next = ahead(polygon, place, way * (min(0.003f / distance, 1.0f - walked)), filter);
        if (next == kNone) {
            hit.blocked = true;
            hit.fraction = walked;
            hit.end = {polygon, place};
            hit.end.position.y = heightAt(polygon, place);
            // The edge that is there, not another one on the same line.
            u32 wall = 0;
            f32 best = kMaxF32;
            for (u32 e = 0; e < p.count; ++e) {
                if (exits[e] > leaves + tolerance) continue;
                const Vec3 a = at(e), edge = flat(at(e + 1) - a);
                const f32 along = clamp(dotFlat(place - a, edge) / max(lengthSquared(edge), 1e-12f), 0.0f, 1.0f);
                if (const f32 off = lengthFlat(a + edge * along - place); off < best) best = off, wall = e;
            }
            const Vec3 outwards = rightOf(flat(at(wall + 1) - at(wall)));
            hit.normal = outwards / -max(length(outwards), 1e-12f);
            return hit;
        }
        polygon = next;
    }
    hit.blocked = true; // does not happen
    hit.fraction = walked;
    hit.end = {polygon, closestPoint(polygon, from.position + way * walked)};
    return hit;
}

NavPoint NavWorld::walk(const NavPoint& from, Vec3 to, const NavFilter& filter) const {
    NavPoint at = from;
    if (!exists(from.polygon)) return at;
    for (u32 i = 0; i < 4; ++i) {
        const NavHit hit = raycast(at, to, filter);
        at = hit.end;
        if (!hit.blocked) return at;
        // A little away from the border: rounding must not put one behind it.
        at.position = closestPoint(at.polygon, at.position + hit.normal * 1e-3f);
        Vec3 rest = flat(to - at.position);
        rest -= hit.normal * min(dot(rest, hit.normal), 0.0f);
        if (lengthSquared(rest) < 1e-8f) return at;
        to = at.position + rest;
    }
    return at;
}

void NavWorld::walls(const NavPoint& from, f32 radius, Array<NavWall>& out, const NavFilter& filter) const {
    if (!exists(from.polygon)) return;
    struct Part {
        f32 from, to;
    };
    Array<u32> seen;
    Array<Part> parts;
    seen.push(from.polygon);
    const auto isNear = [&](Vec3 a, Vec3 b) {
        const Vec3 way = flat(b - a);
        const f32 t = clamp(dotFlat(from.position - a, way) / max(lengthSquared(way), 1e-12f), 0.0f, 1.0f);
        return lengthFlat(a + way * t - from.position) <= radius;
    };
    for (u32 next = 0; next < seen.size(); ++next) {
        const u32 polygon = seen[next], count = cornerCount(polygon);
        for (u32 e = 0; e < count; ++e) {
            const Vec3 a = corner(polygon, e), b = corner(polygon, e + 1);
            if (!isNear(a, b)) continue;
            parts.clear();
            forEachConnection(polygon, [&](const NavConnection& way) {
                if (way.link.valid() || way.edge != e || !filter.allows(area(way.polygon))) return;
                parts.push({way.from, way.to});
                for (const u32 known : seen) {
                    if (known == way.polygon) return;
                }
                if (isNear(lerp(a, b, way.from), lerp(a, b, way.to))) seen.push(way.polygon);
            });
            sort(parts.span(), [](const Part& x, const Part& y) { return x.from < y.from; });
            const f32 shortest = kShortest / max(lengthFlat(b - a), kShortest);
            f32 open = 0.0f;
            for (u32 i = 0; i <= parts.size(); ++i) {
                const f32 until = i < parts.size() ? parts[i].from : 1.0f;
                if (until - open > shortest && isNear(lerp(a, b, open), lerp(a, b, until))) out.push({lerp(a, b, open), lerp(a, b, until)});
                if (i < parts.size()) open = max(open, parts[i].to);
            }
        }
    }
}

bool NavWorld::nearestWall(const NavPoint& from, f32 radius, Vec3& point, const NavFilter& filter) const {
    Array<NavWall> near;
    walls(from, radius, near, filter);
    f32 best = kMaxF32;
    for (const NavWall& wall : near) {
        const Vec3 way = flat(wall.b - wall.a);
        const Vec3 candidate = lerp(wall.a, wall.b, clamp(dotFlat(from.position - wall.a, way) / max(lengthSquared(way), 1e-12f), 0.0f, 1.0f));
        if (const f32 distance = lengthFlat(candidate - from.position); distance < best) best = distance, point = candidate;
    }
    return best < kMaxF32;
}

NavPoint NavWorld::randomPoint(Pcg32& random, const NavFilter& filter) const {
    f32 total = 0.0f;
    for (const u32 tile : m_treeTiles) total += m_tiles[tile].areaSums.empty() ? 0.0f : m_tiles[tile].areaSums.back();
    for (u32 attempt = 0; attempt < 64 && total > 0.0f; ++attempt) {
        f32 at = random.nextFloat() * total;
        for (const u32 index : m_treeTiles) {
            const Tile& tile = m_tiles[index];
            if (tile.areaSums.empty()) continue;
            if (at > tile.areaSums.back()) {
                at -= tile.areaSums.back();
                continue;
            }
            u32 low = 0, high = tile.areaSums.size() - 1;
            while (low < high) {
                const u32 middle = (low + high) / 2;
                if (tile.areaSums[middle] < at) low = middle + 1;
                else high = middle;
            }
            const u32 polygon = polygonAt(index, low), count = cornerCount(polygon);
            if (!filter.allows(area(polygon))) break;
            // One of its triangles, by area.
            const Vec3 a = corner(polygon, 0);
            f32 size = 0.0f;
            for (u32 i = 2; i < count; ++i) size += length(cross(corner(polygon, i - 1) - a, corner(polygon, i) - a));
            f32 pick = random.nextFloat() * size;
            u32 i = 2;
            for (; i + 1 < count; ++i) {
                const f32 part = length(cross(corner(polygon, i - 1) - a, corner(polygon, i) - a));
                if (pick < part) break;
                pick -= part;
            }
            const f32 u = sqrt(random.nextFloat()), v = random.nextFloat();
            return {polygon, a * (1.0f - u) + corner(polygon, i - 1) * (u * (1.0f - v)) + corner(polygon, i) * (u * v)};
        }
    }
    return {};
}

} // namespace nt::navigation
