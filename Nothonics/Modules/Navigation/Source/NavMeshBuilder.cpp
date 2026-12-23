#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>

#include "Polygonize.h"
#include "Weld.h"

namespace nt::navigation {
namespace {

constexpr u32 kNone = ~0u;
constexpr f32 kTouch = 0.01f; // meters; what is nearer above each other is one thing

// Sides of a cell, counterclockwise seen from above: -x, +z, +x, -z.
constexpr i32 kSideX[4] = {-1, 0, 1, 0}, kSideZ[4] = {0, 1, 0, -1};

struct Span3 { // something solid in a column
    f32 bottom, top;
    f32 ground; // in the middle of the cell
    u32 next;
    u8 area; // kBlocked: cannot be walked on
    bool middle;  // the ground is below the middle of the cell
    bool topOnly; // seen from below, this is the back of a triangle
};

struct Cell { // ground with free space above it
    f32 ground = 0.0f, ceiling = 0.0f;
    u32 sides[4] = {kNone, kNone, kNone, kNone};
    u32 region = kNone;
    i32 x = 0, z = 0;
    f32 slopeX = 0.0f, slopeZ = 0.0f;
    u8 area = 0;
    bool removed = false;
};

struct Plane {
    f64 count = 0, x = 0, z = 0, y = 0, xx = 0, xz = 0, zz = 0, xy = 0, zy = 0;
    f64 height = 0, slopeX = 0, slopeZ = 0; // at x = z = 0

    void add(f64 px, f64 pz, f64 py) {
        ++count;
        x += px, z += pz, y += py;
        xx += px * px, xz += px * pz, zz += pz * pz, xy += px * py, zy += pz * py;
    }
    void fit() {
        const f64 a = xx - x * x / count, b = xz - x * z / count, c = zz - z * z / count, d = xy - x * y / count, e = zy - z * y / count;
        const f64 determinant = a * c - b * b;
        if (determinant > 1e-6 * count) {
            slopeX = (d * c - e * b) / determinant;
            slopeZ = (a * e - b * d) / determinant;
        }
        height = (y - slopeX * x - slopeZ * z) / count;
    }
    f64 at(f64 px, f64 pz) const { return height + slopeX * px + slopeZ * pz; }
};

struct Region {
    Plane plane;
    u32 cells = 0;
    u8 area = 0;
};

class TileBuild {
public:
    TileBuild(const NavMeshSettings& settings, i32 tileX, i32 tileZ, i32 cells)
        : m_settings(settings), m_cells(cells), m_margin(static_cast<i32>(ceil(settings.agentRadius / settings.cellSize)) + 3), m_width(cells + 2 * m_margin),
          m_originX(tileX * cells - m_margin), m_originZ(tileZ * cells - m_margin) {
        m_columns.resize(static_cast<u32>(m_width * m_width));
        for (u32& column : m_columns) column = kNone;
    }

    void addTriangle(const Vec3 (&corners)[3], u8 area);
    void addZone(const NavGeometry::Zone& zone) { m_zones.push(&zone); }
    bool make(NavMesh& out);

private:
    bool inside(i32 x, i32 z) const { return x >= m_margin && z >= m_margin && x < m_margin + m_cells && z < m_margin + m_cells; }
    void addSpan(u32 column, Span3 span);
    void findCells();
    void shrink();
    void dropIslands();
    void findRegions();
    void mergeSmallRegions();
    f32 cornerHeight(u32 cell, u32 side, bool& junction) const;
    void trace(u32 cell, u32 side, Array<u8>& traced, Array<OutlinePoint>& outline) const;

    const NavMeshSettings& m_settings;
    const i32 m_cells, m_margin, m_width, m_originX, m_originZ;
    Array<u32> m_columns, m_first; // m_first: into m_ground, one more than there are columns
    Array<Span3> m_spans;
    Array<Cell> m_ground;
    Array<Region> m_regions;
    Array<const NavGeometry::Zone*> m_zones;
};

// Cuts a convex polygon at a line x = at or z = at. What is below goes to `low`.
u32 cutPolygon(const Vec3* in, u32 count, u32 axis, f32 at, Vec3* low, Vec3* high, u32& highCount) {
    u32 lowCount = 0;
    highCount = 0;
    for (u32 i = 0, j = count - 1; i < count; j = i++) {
        const f32 a = in[j][axis] - at, b = in[i][axis] - at;
        if ((a < 0.0f && b > 0.0f) || (a > 0.0f && b < 0.0f)) {
            Vec3 cut = lerp(in[j], in[i], a / (a - b));
            cut[axis] = at;
            low[lowCount++] = cut;
            high[highCount++] = cut;
        }
        if (b <= 0.0f) low[lowCount++] = in[i];
        if (b >= 0.0f) high[highCount++] = in[i];
    }
    return lowCount;
}

void TileBuild::addTriangle(const Vec3 (&corners)[3], u8 area) {
    const f32 size = m_settings.cellSize;
    const Vec3 origin{static_cast<f32>(m_originX) * size, 0.0f, static_cast<f32>(m_originZ) * size};
    Vec3 rest[12], row[12], above[12], cell[12], right[12];
    Aabb box = Aabb::empty();
    for (u32 i = 0; i < 3; ++i) rest[i] = corners[i] - origin, box.expand(rest[i]);
    const Vec3 a = rest[0], b = rest[1], c = rest[2], normal = cross(b - a, c - a);
    if (!(abs(normal.x) + abs(normal.y) + abs(normal.z) > 0.0f)) return;
    const bool level = abs(normal.y) > 0.01f * length(normal);
    const auto cellOf = [&](f32 v) { return static_cast<i32>(clamp(floor(v / size), -1.0f, static_cast<f32>(m_width))); };
    const i32 z0 = max(cellOf(box.min.z), 0), z1 = min(cellOf(box.max.z), m_width - 1);
    u32 restCount = 3;
    if (box.min.z < 0.0f) {
        Vec3 below[12];
        cutPolygon(rest, restCount, 2, 0.0f, below, above, restCount);
        for (u32 i = 0; i < restCount; ++i) rest[i] = above[i];
    }
    for (i32 z = z0; z <= z1 && restCount >= 3; ++z) {
        u32 aboveCount;
        u32 rowCount = cutPolygon(rest, restCount, 2, static_cast<f32>(z + 1) * size, row, above, aboveCount);
        for (u32 i = 0; i < aboveCount; ++i) rest[i] = above[i];
        restCount = aboveCount;
        if (rowCount < 3) continue;
        f32 left = kMaxF32, most = -kMaxF32;
        for (u32 i = 0; i < rowCount; ++i) left = min(left, row[i].x), most = max(most, row[i].x);
        if (most < 0.0f) continue;
        if (left < 0.0f) {
            Vec3 below[12];
            cutPolygon(row, rowCount, 0, 0.0f, below, right, rowCount);
            for (u32 i = 0; i < rowCount; ++i) row[i] = right[i];
        }
        const i32 x0 = max(cellOf(left), 0), x1 = min(cellOf(most), m_width - 1);
        for (i32 x = x0; x <= x1 && rowCount >= 3; ++x) {
            u32 rightCount;
            const u32 cellCount = cutPolygon(row, rowCount, 0, static_cast<f32>(x + 1) * size, cell, right, rightCount);
            for (u32 i = 0; i < rightCount; ++i) row[i] = right[i];
            rowCount = rightCount;
            if (cellCount < 3) continue;
            Span3 span{kMaxF32, -kMaxF32, 0.0f, kNone, area, false, normal.y > 0.0f};
            for (u32 i = 0; i < cellCount; ++i) span.bottom = min(span.bottom, cell[i].y), span.top = max(span.top, cell[i].y);
            span.ground = span.top;
            span.topOnly &= level;
            if (level) {
                const Vec3 middle{(static_cast<f32>(x) + 0.5f) * size, 0.0f, (static_cast<f32>(z) + 0.5f) * size};
                const auto side = [&](Vec3 p, Vec3 q) { return ((q.z - p.z) * (middle.x - p.x) - (q.x - p.x) * (middle.z - p.z)) * normal.y >= 0.0f; };
                span.middle = side(a, b) && side(b, c) && side(c, a);
                span.ground = clamp(a.y - (normal.x * (middle.x - a.x) + normal.z * (middle.z - a.z)) / normal.y, span.bottom, span.top);
            }
            addSpan(static_cast<u32>(z * m_width + x), span);
        }
    }
}

void TileBuild::addSpan(u32 column, Span3 span) {
    u32* link = &m_columns[column];
    while (*link != kNone) {
        Span3& other = m_spans[*link];
        if (other.top < span.bottom - kTouch) {
            link = &other.next;
            continue;
        }
        if (other.bottom > span.top + kTouch) break;
        // They touch: one thing, with the ground of the higher one. Low bumps do not matter on ground that can be walked on.
        const bool walkable = span.area != NavGeometry::kBlocked, otherWalkable = other.area != NavGeometry::kBlocked;
        bool useOther = other.ground > span.ground;
        if (abs(other.ground - span.ground) <= m_settings.climb) {
            if (walkable != otherWalkable) useOther = otherWalkable;
            else if (span.middle != other.middle) useOther = other.middle;
        }
        if (other.bottom < span.bottom - kTouch || (other.bottom <= span.bottom + kTouch && !other.topOnly)) span.topOnly = other.topOnly;
        span.bottom = min(span.bottom, other.bottom);
        span.top = max(span.top, other.top);
        if (useOther) span.ground = other.ground, span.area = other.area, span.middle = other.middle;
        *link = other.next;
    }
    span.next = *link;
    *link = m_spans.size();
    m_spans.push(span);
}

void TileBuild::findCells() {
    m_first.resize(m_columns.size() + 1);
    for (i32 z = 0; z < m_width; ++z) {
        for (i32 x = 0; x < m_width; ++x) {
            const u32 column = static_cast<u32>(z * m_width + x);
            m_first[column] = m_ground.size();
            f32 lastGround = -kMaxF32;
            u8 lastArea = NavGeometry::kBlocked;
            for (u32 i = m_columns[column]; i != kNone; i = m_spans[i].next) {
                Span3& span = m_spans[i];
                // One can step on things that lie on the ground, however steep they are.
                const u8 own = span.area;
                if (own == NavGeometry::kBlocked && lastArea != NavGeometry::kBlocked && span.top - lastGround <= m_settings.climb) span.area = lastArea, span.ground = span.top;
                lastArea = own;
                lastGround = span.ground;
                if (span.area == NavGeometry::kBlocked) continue;
                const f32 ceiling = span.next != kNone ? m_spans[span.next].bottom : kMaxF32;
                if (ceiling - span.ground < m_settings.agentHeight || (m_settings.solid && span.next != kNone && m_spans[span.next].topOnly)) continue;
                u8 area = span.area;
                for (const NavGeometry::Zone* zone : m_zones) {
                    const f32 size = m_settings.cellSize;
                    if (zone->contains({(static_cast<f32>(m_originX + x) + 0.5f) * size, span.ground, (static_cast<f32>(m_originZ + z) + 0.5f) * size})) area = zone->area;
                }
                if (area == NavGeometry::kBlocked) continue;
                Cell& cell = m_ground.emplace();
                cell.ground = span.ground;
                cell.ceiling = ceiling;
                cell.x = x;
                cell.z = z;
                cell.area = area;
            }
        }
    }
    m_first[m_columns.size()] = m_ground.size();
    for (u32 i = 0; i < m_ground.size(); ++i) {
        Cell& cell = m_ground[i];
        for (u32 side = 0; side < 4; ++side) {
            const i32 x = cell.x + kSideX[side], z = cell.z + kSideZ[side];
            if (x < 0 || z < 0 || x >= m_width || z >= m_width) continue;
            const u32 column = static_cast<u32>(z * m_width + x);
            f32 best = m_settings.climb;
            for (u32 other = m_first[column]; other < m_first[column + 1]; ++other) {
                const Cell& next = m_ground[other];
                const f32 step = abs(next.ground - cell.ground);
                if (step > best || min(cell.ceiling, next.ceiling) - max(cell.ground, next.ground) < m_settings.agentHeight) continue;
                best = step;
                cell.sides[side] = other;
            }
        }
    }
    // Only ways that are the same in both directions.
    for (u32 i = 0; i < m_ground.size(); ++i) {
        for (u32 side = 0; side < 4; ++side) {
            u32& other = m_ground[i].sides[side];
            if (other != kNone && m_ground[other].sides[side ^ 2] != i) other = kNone;
        }
    }
}

void TileBuild::shrink() {
    // Distances to the nearest border, in half cells: 2 to a side, 3 to a corner.
    Array<u32> distances;
    distances.resize(m_ground.size());
    for (u32 i = 0; i < m_ground.size(); ++i) {
        const Cell& cell = m_ground[i];
        bool border = false;
        for (u32 side = 0; side < 4; ++side) {
            const i32 x = cell.x + kSideX[side], z = cell.z + kSideZ[side];
            border |= cell.sides[side] == kNone && x >= 0 && z >= 0 && x < m_width && z < m_width;
        }
        distances[i] = border ? 0 : 0xFFFFu;
    }
    const auto pass = [&](u32 i, u32 sideA, u32 sideB) {
        const u32 sides[2] = {sideA, sideB};
        for (const u32 side : sides) {
            const u32 near = m_ground[i].sides[side];
            if (near == kNone) continue;
            distances[i] = min(distances[i], distances[near] + 2);
            const u32 corner = m_ground[near].sides[(side + 1) & 3], other = m_ground[near].sides[(side + 3) & 3];
            if (corner != kNone) distances[i] = min(distances[i], distances[corner] + 3);
            if (other != kNone) distances[i] = min(distances[i], distances[other] + 3);
        }
    };
    for (u32 i = 0; i < m_ground.size(); ++i) pass(i, 0, 3);
    for (u32 i = m_ground.size(); i-- > 0;) pass(i, 1, 2);
    for (u32 i = 0; i < m_ground.size(); ++i) {
        m_ground[i].removed = (static_cast<f32>(distances[i]) * 0.5f + 0.5f) * m_settings.cellSize < m_settings.agentRadius - 1e-4f;
    }
    for (Cell& cell : m_ground) {
        for (u32& side : cell.sides) {
            if (side != kNone && (cell.removed || m_ground[side].removed)) side = kNone;
        }
    }
}

void TileBuild::dropIslands() {
    const f32 smallest = m_settings.smallestArea / (m_settings.cellSize * m_settings.cellSize);
    Array<u8> seen;
    seen.resize(m_ground.size());
    Array<u32> island;
    for (u32 first = 0; first < m_ground.size(); ++first) {
        if (seen[first] || m_ground[first].removed) continue;
        island.clear();
        island.push(first);
        seen[first] = 1;
        bool leads = false; // to another tile
        for (u32 i = 0; i < island.size(); ++i) {
            const Cell& cell = m_ground[island[i]];
            leads |= !inside(cell.x, cell.z);
            for (const u32 side : cell.sides) {
                if (side != kNone && !seen[side]) seen[side] = 1, island.push(side);
            }
        }
        if (leads || static_cast<f32>(island.size()) >= smallest) continue;
        for (const u32 i : island) m_ground[i].removed = true;
    }
}

void TileBuild::findRegions() {
    const f32 size = m_settings.cellSize, steepest = tan(m_settings.maxSlope * kDegreesToRadians);
    for (Cell& cell : m_ground) {
        const auto slope = [&](u32 back, u32 forth) {
            const f32 behind = back == kNone ? cell.ground : m_ground[back].ground, ahead = forth == kNone ? cell.ground : m_ground[forth].ground;
            const f32 steps = static_cast<f32>((back != kNone) + (forth != kNone));
            return steps == 0.0f ? 0.0f : clamp((ahead - behind) / (steps * size), -steepest, steepest);
        };
        cell.slopeX = slope(cell.sides[0], cell.sides[2]);
        cell.slopeZ = slope(cell.sides[3], cell.sides[1]);
    }
    const f64 tolerance = m_settings.heightError;
    Array<u32> queue;
    for (u32 seed = 0; seed < m_ground.size(); ++seed) {
        if (m_ground[seed].removed || m_ground[seed].region != kNone || !inside(m_ground[seed].x, m_ground[seed].z)) continue;
        const u32 number = m_regions.size();
        Region& region = m_regions.emplace();
        region.area = m_ground[seed].area;
        Plane& plane = region.plane;
        plane.slopeX = static_cast<f64>(m_ground[seed].slopeX * size);
        plane.slopeZ = static_cast<f64>(m_ground[seed].slopeZ * size);
        plane.height = static_cast<f64>(m_ground[seed].ground) - plane.slopeX * m_ground[seed].x - plane.slopeZ * m_ground[seed].z;
        queue.clear();
        queue.push(seed);
        m_ground[seed].region = number;
        u32 fitAt = 12;
        for (u32 i = 0; i < queue.size(); ++i) {
            const Cell& cell = m_ground[queue[i]];
            plane.add(cell.x, cell.z, static_cast<f64>(cell.ground));
            if (i + 1 == fitAt) {
                plane.fit();
                fitAt *= 2;
            }
            for (const u32 side : cell.sides) {
                if (side == kNone) continue;
                Cell& next = m_ground[side];
                if (next.region != kNone || next.area != region.area || !inside(next.x, next.z)) continue;
                if (abs(static_cast<f64>(next.ground) - plane.at(next.x, next.z)) > tolerance) continue;
                next.region = number;
                queue.push(side);
            }
        }
        region.cells = queue.size();
        plane.fit();
    }
}

void TileBuild::mergeSmallRegions() {
    constexpr u32 kSmall = 32;
    // The cells of small regions, with those of a region together.
    Array<u32> cells;
    for (u32 i = 0; i < m_ground.size(); ++i) {
        if (m_ground[i].region != kNone && m_regions[m_ground[i].region].cells < kSmall) cells.push(i);
    }
    sort(cells.span(), [&](u32 a, u32 b) { return m_ground[a].region != m_ground[b].region ? m_ground[a].region < m_ground[b].region : a < b; });
    struct Neighbor {
        u32 region, edges;
    };
    Array<Neighbor> neighbors;
    for (u32 begin = 0, end; begin < cells.size(); begin = end) {
        const u32 own = m_ground[cells[begin]].region;
        for (end = begin; end < cells.size() && m_ground[cells[end]].region == own; ++end) {}
        neighbors.clear();
        for (u32 i = begin; i < end; ++i) {
            for (const u32 side : m_ground[cells[i]].sides) {
                if (side == kNone || m_ground[side].region == kNone || m_ground[side].region == own || m_ground[side].area != m_regions[own].area) continue;
                u32 n = 0;
                while (n < neighbors.size() && neighbors[n].region != m_ground[side].region) ++n;
                if (n == neighbors.size()) neighbors.push({m_ground[side].region, 0});
                ++neighbors[n].edges;
            }
        }
        const Neighbor* best = nullptr;
        for (const Neighbor& neighbor : neighbors) {
            const Region& other = m_regions[neighbor.region];
            bool fits = other.cells >= m_regions[own].cells && (!best || neighbor.edges > best->edges);
            for (u32 i = begin; i < end && fits; ++i) {
                const Cell& cell = m_ground[cells[i]];
                fits = abs(static_cast<f64>(cell.ground) - other.plane.at(cell.x, cell.z)) <= static_cast<f64>(m_settings.heightError) * 2.0;
            }
            if (fits) best = &neighbor;
        }
        if (!best) continue;
        for (u32 i = begin; i < end; ++i) m_ground[cells[i]].region = best->region;
        m_regions[best->region].cells += end - begin;
        m_regions[own].cells = 0;
    }
}

// The height at the corner where a side of a cell begins. Every cell around this corner comes to the same result.
f32 TileBuild::cornerHeight(u32 cell, u32 side, bool& junction) const {
    u32 around[4] = {cell, m_ground[cell].sides[side], m_ground[cell].sides[(side + 3) & 3], kNone};
    if (around[1] != kNone) around[3] = m_ground[around[1]].sides[(side + 3) & 3];
    if (around[3] == kNone && around[2] != kNone) around[3] = m_ground[around[2]].sides[side];
    if (around[3] != kNone) {
        if (around[1] == kNone) around[1] = m_ground[around[3]].sides[(side + 1) & 3];
        if (around[2] == kNone) around[2] = m_ground[around[3]].sides[side ^ 2];
    }
    // Where it is, from the middle of the first cell.
    constexpr f32 kCornerX[4] = {-0.5f, -0.5f, 0.5f, 0.5f}, kCornerZ[4] = {-0.5f, 0.5f, 0.5f, -0.5f};
    const f32 x = static_cast<f32>(m_ground[cell].x) + kCornerX[side], z = static_cast<f32>(m_ground[cell].z) + kCornerZ[side];
    f32 sum = 0.0f, count = 0.0f;
    u32 kinds[4], kindCount = 0;
    for (const u32 i : around) {
        const u32 kind = i == kNone ? kNone : inside(m_ground[i].x, m_ground[i].z) ? m_ground[i].region : kNone - 1;
        bool known = false;
        for (u32 k = 0; k < kindCount; ++k) known |= kinds[k] == kind;
        if (!known) kinds[kindCount++] = kind;
        if (i == kNone) continue;
        const Cell& c = m_ground[i];
        sum += c.ground + (c.slopeX * (x - static_cast<f32>(c.x)) + c.slopeZ * (z - static_cast<f32>(c.z))) * m_settings.cellSize;
        count += 1.0f;
    }
    junction = kindCount > 2;
    return sum / count;
}

void TileBuild::trace(u32 cell, u32 side, Array<u8>& traced, Array<OutlinePoint>& outline) const {
    constexpr i32 kBeginX[4] = {0, 0, 1, 1}, kBeginZ[4] = {0, 1, 1, 0};
    const u32 region = m_ground[cell].region, firstCell = cell, firstSide = side;
    outline.clear();
    do {
        const Cell& c = m_ground[cell];
        const u32 other = c.sides[side];
        const bool same = other != kNone && m_ground[other].region == region;
        if (!same) {
            traced[cell] |= static_cast<u8>(1u << side);
            OutlinePoint& point = outline.emplace();
            point.x = c.x + kBeginX[side];
            point.z = c.z + kBeginZ[side];
            point.y = cornerHeight(cell, side, point.keep);
            // Sides at the border of the tile are kept apart from walls.
            point.behind = !inside(c.x + kSideX[side], c.z + kSideZ[side]) ? kNone - 1 - side : other == kNone ? kNone : m_ground[other].region;
            side = (side + 1) & 3;
        } else {
            cell = other;
            side = (side + 3) & 3;
        }
    } while (cell != firstCell || side != firstSide);
}

bool TileBuild::make(NavMesh& out) {
    findCells();
    shrink();
    dropIslands();
    findRegions();
    mergeSmallRegions();
    // (cells of regions that were removed as islands have none)

    Array<Vec3> positions;
    Array<u32> corners;
    Array<u16> counts, areas;
    HashMap<u64, u32> numbers; // of the first corner at a place; m_next: others above or below it
    Array<u32> next;
    const f32 size = m_settings.cellSize;
    const auto number = [&](const OutlinePoint& point) {
        const u64 key = static_cast<u64>(static_cast<u32>(point.x)) << 32 | static_cast<u32>(point.z);
        const u32* first = numbers.find(key);
        for (u32 i = first ? *first : kNone; i != kNone; i = next[i]) {
            if (abs(positions[i].y - point.y) <= m_settings.climb * 0.5f) return i;
        }
        next.push(first ? *first : kNone);
        numbers[key] = positions.size();
        positions.push({static_cast<f32>(point.x + m_originX) * size, point.y, static_cast<f32>(point.z + m_originZ) * size});
        return positions.size() - 1;
    };

    Array<u8> traced;
    traced.resize(m_ground.size());
    Array<Array<Array<OutlinePoint>>> outlines;
    outlines.resize(m_regions.size());
    for (u32 i = 0; i < m_ground.size(); ++i) {
        const Cell& cell = m_ground[i];
        if (cell.region == kNone) continue;
        for (u32 side = 0; side < 4; ++side) {
            const u32 other = cell.sides[side];
            if ((traced[i] >> side & 1) != 0 || (other != kNone && m_ground[other].region == cell.region)) continue;
            trace(i, side, traced, outlines[cell.region].emplace());
        }
    }
    Array<Array<OutlinePoint>> simple;
    Array<ConvexPolygon> polygons;
    for (u32 r = 0; r < outlines.size(); ++r) {
        if (outlines[r].empty()) continue;
        simple.clear();
        for (const Array<OutlinePoint>& outline : outlines[r]) simplify(outline, m_settings.borderError / size, m_settings.heightError, simple.emplace());
        if (!polygonize(simple, m_settings.maxCorners, polygons)) {
            // Borders that crossed each other when they became simpler. As they are in the grid, they cannot.
            simple.clear();
            for (const Array<OutlinePoint>& outline : outlines[r]) simplify(outline, 0.0f, m_settings.heightError, simple.emplace());
            polygonize(simple, m_settings.maxCorners, polygons);
        }
        for (const ConvexPolygon& polygon : polygons) {
            for (const OutlinePoint& point : polygon) corners.push(number(point));
            counts.push(static_cast<u16>(polygon.size()));
            areas.push(m_regions[r].area);
        }
    }
    return !counts.empty() && out.build(move(positions), move(corners), counts.span(), areas.span());
}

} // namespace

bool NavGeometry::Zone::contains(Vec3 point) const {
    const Vec3 p = point - center;
    const f32 c = cos(turn), s = sin(turn);
    return abs(p.x * c - p.z * s) * 2.0f <= size.x && abs(p.y) * 2.0f <= size.y && abs(p.x * s + p.z * c) * 2.0f <= size.z;
}

void NavGeometry::add(Span<const Vec3> corners, Span<const u32> triangles, const Mat4& place, u8 area) {
    const u32 first = positions.size();
    for (const Vec3& corner : corners) positions.push(place.transformPoint(corner));
    // A transform that mirrors turns triangles over.
    const Vec3 x = place.transformVector({1, 0, 0}), y = place.transformVector({0, 1, 0}), z = place.transformVector({0, 0, 1});
    const bool mirrored = dot(cross(x, y), z) < 0.0f;
    for (u32 i = 0; i + 2 < triangles.size(); i += 3) {
        indices.pushAll(first + triangles[i], first + triangles[i + (mirrored ? 2 : 1)], first + triangles[i + (mirrored ? 1 : 2)]);
        areas.push(area);
    }
}

NavMeshBuilder::NavMeshBuilder(const NavMeshSettings& settings, const NavGeometry& geometry) : m_settings(settings), m_geometry(geometry) {
    NavMeshSettings& s = m_settings;
    s.cellSize = max(s.cellSize, 0.01f);
    s.agentRadius = max(s.agentRadius, 0.0f);
    s.agentHeight = max(s.agentHeight, s.cellSize);
    s.maxSlope = clamp(s.maxSlope, 0.0f, 80.0f);
    // Slopes are steps in the grid.
    s.climb = clamp(max(s.climb, s.cellSize * tan(s.maxSlope * kDegreesToRadians) * 1.05f), 0.0f, s.agentHeight);
    s.heightError = clamp(s.heightError, 0.01f, s.agentHeight / 6.0f);
    s.borderError = max(s.borderError, 0.0f);
    s.maxCorners = clamp(s.maxCorners, 3u, 32u);
    m_cells = static_cast<i32>(clamp(floor(s.tileSize / s.cellSize + 0.5f), 8.0f, 1024.0f));
    s.tileSize = static_cast<f32>(m_cells) * s.cellSize;

    Array<Aabb> boxes;
    Aabb all = Aabb::empty();
    for (u32 i = 0; i + 2 < geometry.indices.size(); i += 3) {
        Aabb& box = boxes.emplace(Aabb::empty());
        for (u32 k = 0; k < 3; ++k) box.expand(geometry.positions[geometry.indices[i + k]]);
        all.expand(box);
    }
    m_bvh.build(boxes.span());
    if (all.isEmpty()) return;
    m_first = tileAt(all.min);
    m_last = tileAt(all.max);
}

Vec2i NavMeshBuilder::tileAt(Vec3 position) const {
    const auto tile = [&](f32 v) { return static_cast<i32>(clamp(floor(v / m_settings.tileSize), -1e6f, 1e6f)); };
    return {tile(position.x), tile(position.z)};
}

bool NavMeshBuilder::buildTile(i32 x, i32 z, NavMesh& out) const {
    out.clear();
    TileBuild tile(m_settings, x, z, m_cells);
    const f32 margin = m_settings.agentRadius + 4.0f * m_settings.cellSize, size = m_settings.tileSize;
    const Vec3 low{static_cast<f32>(x) * size - margin, -kMaxF32, static_cast<f32>(z) * size - margin};
    const Vec3 high{static_cast<f32>(x + 1) * size + margin, kMaxF32, static_cast<f32>(z + 1) * size + margin};
    Array<u32> triangles;
    m_bvh.query({low, high}, [&](u32 triangle) { triangles.push(triangle); });
    sort(triangles.span());
    const f32 flattest = cos(m_settings.maxSlope * kDegreesToRadians) - 1e-4f;
    for (const u32 triangle : triangles) {
        const u32* corner = &m_geometry.indices[triangle * 3];
        const Vec3 corners[3] = {m_geometry.positions[corner[0]], m_geometry.positions[corner[1]], m_geometry.positions[corner[2]]};
        const Vec3 normal = cross(corners[1] - corners[0], corners[2] - corners[0]);
        const bool walkable = normal.y > 0.0f && normal.y >= flattest * length(normal);
        tile.addTriangle(corners, walkable ? m_geometry.areas[triangle] : NavGeometry::kBlocked);
    }
    for (const NavGeometry::Zone& zone : m_geometry.zones) {
        const f32 reach = length(Vec2{zone.size.x, zone.size.z}) * 0.5f;
        if (zone.center.x + reach >= low.x && zone.center.x - reach <= high.x && zone.center.z + reach >= low.z && zone.center.z - reach <= high.z) tile.addZone(zone);
    }
    if (triangles.empty() || !tile.make(out)) return false;
    Array<NavArea> named;
    for (const NavArea& area : m_geometry.areaNames) named.push(area);
    out.setAreas(move(named));
    return true;
}

bool NavMeshBuilder::build(NavMesh& out) const {
    out.clear();
    Welder welder;
    Array<u32> corners;
    Array<u16> counts, areas;
    for (i32 z = m_first.y; z <= m_last.y; ++z) {
        for (i32 x = m_first.x; x <= m_last.x; ++x) {
            NavMesh tile;
            if (!buildTile(x, z, tile)) continue;
            Array<u32> numbers;
            for (const Vec3& position : tile.positions()) numbers.push(welder.add(position));
            for (const u32 corner : tile.corners()) corners.push(numbers[corner]);
            for (const NavPolygon& polygon : tile.polygons()) counts.push(polygon.count), areas.push(polygon.area);
        }
    }
    if (counts.empty() || !out.build(move(welder.positions), move(corners), counts.span(), areas.span())) return false;
    Array<NavArea> named;
    for (const NavArea& area : m_geometry.areaNames) named.push(area);
    out.setAreas(move(named));
    return true;
}

} // namespace nt::navigation
