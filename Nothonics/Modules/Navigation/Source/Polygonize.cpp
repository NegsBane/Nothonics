#include "Polygonize.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::navigation {
namespace {

using Point = OutlinePoint;

bool samePlace(const Point& a, const Point& b) { return a.x == b.x && a.z == b.z; }
bool before(const Point& a, const Point& b) { return a.x != b.x ? a.x < b.x : a.z < b.z; }

// Twice the area; positive if c is on the left of the way from a to b.
i64 turn(const Point& a, const Point& b, const Point& c) {
    return static_cast<i64>(b.z - a.z) * (c.x - a.x) - static_cast<i64>(b.x - a.x) * (c.z - a.z);
}
i64 areaOf(const Array<Point>& outline) {
    i64 sum = 0;
    for (u32 i = 2; i < outline.size(); ++i) sum += turn(outline[0], outline[i - 1], outline[i]);
    return sum;
}

// How much of the allowed error leaving out p would use, squared; more than 1 is too much.
f32 errorOf(const Point& p, const Point& a, const Point& b, f32 error, f32 heightError) {
    const f32 wx = static_cast<f32>(b.x - a.x), wz = static_cast<f32>(b.z - a.z), px = static_cast<f32>(p.x - a.x), pz = static_cast<f32>(p.z - a.z);
    const f32 size = wx * wx + wz * wz;
    const f32 t = size > 0.0f ? clamp((px * wx + pz * wz) / size, 0.0f, 1.0f) : 0.0f;
    const f32 dx = px - wx * t, dz = pz - wz * t, dy = p.y - lerp(a.y, b.y, t);
    return max((dx * dx + dz * dz) / max(error * error, 1e-6f), dy * dy / max(heightError * heightError, 1e-6f));
}

// Douglas-Peucker for points first to last (they may go around the end). Marks what is kept.
void simplifyPart(const Array<Point>& outline, u32 first, u32 last, f32 error, f32 heightError, Array<u8>& kept) {
    const u32 count = outline.size();
    struct Part {
        u32 first, last;
    };
    Array<Part> open;
    open.push({first, last});
    while (!open.empty()) {
        const Part part = open.back();
        open.pop();
        if (part.last - part.first < 2) continue;
        // In the same direction from both sides, or rounding could decide differently.
        const Point *a = &outline[part.first % count], *b = &outline[part.last % count];
        if (before(*b, *a)) swap(a, b);
        f32 worst = 1.0f;
        u32 at = ~0u;
        for (u32 i = part.first + 1; i < part.last; ++i) {
            const Point& p = outline[i % count];
            const f32 e = errorOf(p, *a, *b, error, heightError);
            if (e > worst || (e == worst && at != ~0u && before(p, outline[at % count]))) worst = e, at = i;
        }
        if (at == ~0u) continue;
        kept[at % count] = 1;
        open.push({part.first, at});
        open.push({at, part.last});
    }
}

// --- Triangles ------------------------------------------------------------------------------------------------

bool between(const Point& a, const Point& b, const Point& p) { // p is on the line through a and b
    return min(a.x, b.x) <= p.x && p.x <= max(a.x, b.x) && min(a.z, b.z) <= p.z && p.z <= max(a.z, b.z);
}
bool intersect(const Point& a, const Point& b, const Point& c, const Point& d) {
    const i64 abc = turn(a, b, c), abd = turn(a, b, d), cda = turn(c, d, a), cdb = turn(c, d, b);
    if (((abc > 0 && abd < 0) || (abc < 0 && abd > 0)) && ((cda > 0 && cdb < 0) || (cda < 0 && cdb > 0))) return true;
    return (abc == 0 && between(a, b, c)) || (abd == 0 && between(a, b, d)) || (cda == 0 && between(c, d, a)) || (cdb == 0 && between(c, d, b));
}
// Whether the way from `at` to p begins inside of the corner.
bool inCorner(const Point& previous, const Point& at, const Point& next, const Point& p) {
    if (turn(previous, at, next) >= 0) return turn(at, p, previous) > 0 && turn(p, at, next) > 0;
    return !(turn(at, p, next) >= 0 && turn(p, at, previous) >= 0);
}
bool touches(const Array<Point>& outline, const Point& a, const Point& b) {
    for (u32 i = 0; i < outline.size(); ++i) {
        const Point &c = outline[i], &d = outline[i + 1 < outline.size() ? i + 1 : 0];
        if (samePlace(a, c) || samePlace(a, d) || samePlace(b, c) || samePlace(b, d)) continue;
        if (intersect(a, b, c, d)) return true;
    }
    return false;
}

// Connects a hole with the outline around it, by a cut that is walked in both directions.
bool joinHole(Array<Point>& outline, const Array<Point>& hole, const Array<const Array<Point>*>& others) {
    u32 start = 0;
    for (u32 i = 1; i < hole.size(); ++i) {
        if (before(hole[i], hole[start])) start = i;
    }
    struct Candidate {
        u32 at;
        i64 distance;
    };
    Array<Candidate> candidates;
    for (u32 attempt = 0; attempt < hole.size(); ++attempt) {
        const u32 h = (start + attempt) % hole.size();
        const Point& from = hole[h];
        const Point &holePrevious = hole[(h + hole.size() - 1) % hole.size()], &holeNext = hole[(h + 1) % hole.size()];
        candidates.clear();
        for (u32 i = 0; i < outline.size(); ++i) {
            const Point &previous = outline[(i + outline.size() - 1) % outline.size()], &next = outline[(i + 1) % outline.size()];
            const i64 dx = outline[i].x - from.x, dz = outline[i].z - from.z;
            if (samePlace(outline[i], from) || (inCorner(previous, outline[i], next, from) && inCorner(holePrevious, from, holeNext, outline[i]))) candidates.push({i, dx * dx + dz * dz});
        }
        sort(candidates.span(), [](const Candidate& a, const Candidate& b) { return a.distance != b.distance ? a.distance < b.distance : a.at < b.at; });
        for (const Candidate& candidate : candidates) {
            const Point to = outline[candidate.at];
            bool free = candidate.distance == 0 || (!touches(outline, from, to) && !touches(hole, from, to));
            for (u32 o = 0; o < others.size() && free && candidate.distance > 0; ++o) free = !touches(*others[o], from, to);
            if (!free) continue;
            Array<Point> joined;
            for (u32 i = 0; i <= candidate.at; ++i) joined.push(outline[i]);
            const u32 same = candidate.distance == 0 ? 1 : 0; // they touch: no cut is needed
            for (u32 i = same; i + same <= hole.size(); ++i) joined.push(hole[(h + i) % hole.size()]);
            for (u32 i = candidate.at; i < outline.size(); ++i) joined.push(outline[i]);
            outline = move(joined);
            return true;
        }
    }
    return false;
}

struct Triangle3 {
    u32 corners[3];
};

bool triangulate(const Array<Point>& outline, Array<Triangle3>& out) {
    Array<u32> rest;
    for (u32 i = 0; i < outline.size(); ++i) rest.push(i);
    const auto isEar = [&](u32 at) { // cutting off the point at + 1
        const u32 count = rest.size();
        const Point &a = outline[rest[at]], &b = outline[rest[(at + 1) % count]], &c = outline[rest[(at + 2) % count]];
        if (turn(a, b, c) <= 0 || samePlace(a, c)) return false;
        const Point &beforeA = outline[rest[(at + count - 1) % count]], &afterC = outline[rest[(at + 3) % count]];
        if (!inCorner(beforeA, a, b, c) || !inCorner(b, c, afterC, a)) return false;
        for (u32 i = 0; i < count; ++i) {
            const Point &p = outline[rest[i]], &q = outline[rest[i + 1 < count ? i + 1 : 0]];
            if (samePlace(p, a) || samePlace(p, c) || samePlace(q, a) || samePlace(q, c)) {
                // An edge that begins at one end can still run along the cut.
                const Point& other = samePlace(p, a) || samePlace(p, c) ? q : p;
                if (samePlace(other, a) || samePlace(other, c) || turn(a, c, other) != 0 || !between(a, c, other)) continue;
                return false;
            }
            if (intersect(a, c, p, q)) return false;
        }
        return true;
    };
    Array<u8> ears;
    for (u32 i = 0; i < rest.size(); ++i) ears.push(rest.size() > 3 && isEar(i));
    bool again = false;
    while (rest.size() > 3) {
        const u32 count = rest.size();
        u32 best = ~0u;
        i64 shortest = 0;
        for (u32 i = 0; i < count; ++i) {
            if (!ears[i]) continue;
            const Point &a = outline[rest[i]], &c = outline[rest[(i + 2) % count]];
            const i64 dx = c.x - a.x, dz = c.z - a.z, size = dx * dx + dz * dz;
            if (best == ~0u || size < shortest) best = i, shortest = size;
        }
        if (best == ~0u && !again) { // something that was in the way may be gone
            for (u32 i = 0; i < count; ++i) ears[i] = isEar(i);
            again = true;
            continue;
        }
        again = false;
        if (best == ~0u) { // what is left may have no area at all
            i64 area = 0;
            for (u32 i = 2; i < count; ++i) area += turn(outline[rest[0]], outline[rest[i - 1]], outline[rest[i]]);
            return area == 0;
        }
        const u32 tip = (best + 1) % count;
        out.push({{rest[best], rest[tip], rest[(best + 2) % count]}});
        rest.removeAt(tip);
        ears.removeAt(tip);
        const u32 left = rest.size(), at = tip < best ? best - 1 : best;
        for (u32 k = 0; k < 3 && left > 3; ++k) ears[(at + left - 2 + k) % left] = isEar((at + left - 2 + k) % left);
        if (left > 3) ears[(at + 1) % left] = isEar((at + 1) % left);
    }
    if (turn(outline[rest[0]], outline[rest[1]], outline[rest[2]]) > 0) out.push({{rest[0], rest[1], rest[2]}});
    return true;
}

} // namespace

void simplify(const Array<Point>& outline, f32 error, f32 heightError, Array<Point>& out) {
    const u32 count = outline.size();
    Array<u8> kept;
    Array<u32> fixed;
    kept.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const u32 last = i > 0 ? i - 1 : count - 1;
        kept[i] = outline[i].keep || outline[i].behind != outline[last].behind;
        if (kept[i]) fixed.push(i);
    }
    if (fixed.size() < 2) { // the same thing is all around it
        u32 first = fixed.empty() ? 0 : fixed[0];
        for (u32 i = 1; i < count && fixed.empty(); ++i) {
            if (before(outline[i], outline[first])) first = i;
        }
        u32 far = first;
        f32 farthest = 0.0f;
        for (u32 i = 0; i < count; ++i) {
            const f32 dx = static_cast<f32>(outline[i].x - outline[first].x), dz = static_cast<f32>(outline[i].z - outline[first].z), d = dx * dx + dz * dz;
            if (d > farthest || (d == farthest && d > 0.0f && before(outline[i], outline[far]))) far = i, farthest = d;
        }
        kept[first] = kept[far] = 1;
        fixed.clear();
        fixed.pushAll(min(first, far), max(first, far));
    }
    for (u32 i = 0; i < fixed.size(); ++i) {
        simplifyPart(outline, fixed[i], i + 1 < fixed.size() ? fixed[i + 1] : fixed[0] + count, error, heightError, kept);
    }
    out.clear();
    for (u32 i = 0; i < count; ++i) {
        if (kept[i]) out.push(outline[i]);
    }
}

bool polygonize(const Array<Array<Point>>& outlines, u32 maxCorners, Array<ConvexPolygon>& out) {
    out.clear();
    Array<Point> outline;
    Array<const Array<Point>*> holes;
    for (const Array<Point>& o : outlines) {
        const i64 area = areaOf(o);
        if (area > 0) {
            if (!outline.empty()) return false;
            outline = o;
        } else if (area < 0) {
            holes.push(&o);
        }
    }
    if (outline.size() < 3) return holes.empty();
    const auto leftmost = [](const Array<Point>& o) {
        u32 best = 0;
        for (u32 i = 1; i < o.size(); ++i) {
            if (before(o[i], o[best])) best = i;
        }
        return o[best];
    };
    sort(holes.span(), [&](const Array<Point>* a, const Array<Point>* b) { return before(leftmost(*a), leftmost(*b)); });
    while (!holes.empty()) {
        const Array<Point>* hole = holes[0];
        holes.removeAt(0);
        if (!joinHole(outline, *hole, holes)) return false;
    }
    Array<Triangle3> triangles;
    if (!triangulate(outline, triangles)) return false;
    // The triangles must have the area of the outline: if it crosses itself, they do not.
    i64 area = 0;
    for (const Triangle3& t : triangles) area += turn(outline[t.corners[0]], outline[t.corners[1]], outline[t.corners[2]]);
    if (area != areaOf(outline)) return false;

    // Into larger polygons, across the longest edges first.
    struct Edge {
        u32 a, b; // polygons
        i64 size;
        Point from, to; // as polygon a has it
    };
    const auto placeKey = [](const Point& from, const Point& to) {
        const auto place = [](const Point& p) { return static_cast<u64>(static_cast<u32>(p.x) & 0xFFFFu) << 16 | (static_cast<u32>(p.z) & 0xFFFFu); };
        return place(from) << 32 | place(to);
    };
    Array<Edge> edges;
    HashMap<u64, u32> open;
    Array<u32> parent;
    for (u32 i = 0; i < triangles.size(); ++i) {
        ConvexPolygon& polygon = out.emplace();
        for (const u32 corner : triangles[i].corners) polygon.push(outline[corner]);
        parent.push(i);
        for (u32 e = 0; e < 3; ++e) {
            const Point &from = polygon[e], &to = polygon[(e + 1) % 3];
            if (const u32* other = open.find(placeKey(to, from))) {
                const i64 dx = to.x - from.x, dz = to.z - from.z;
                edges.push({i, *other, dx * dx + dz * dz, from, to});
            } else {
                open[placeKey(from, to)] = i;
            }
        }
    }
    sort(edges.span(), [](const Edge& x, const Edge& y) { return x.size != y.size ? x.size > y.size : x.a != y.a ? x.a < y.a : x.b < y.b; });
    const auto root = [&](u32 i) {
        while (parent[i] != i) i = parent[i];
        return i;
    };
    const auto find = [](const ConvexPolygon& polygon, const Point& from, const Point& to) {
        for (u32 i = 0; i < polygon.size(); ++i) {
            if (samePlace(polygon[i], from) && samePlace(polygon[(i + 1) % polygon.size()], to)) return i;
        }
        return ~0u;
    };
    ConvexPolygon merged;
    for (const Edge& edge : edges) {
        const u32 a = root(edge.a), b = root(edge.b);
        if (a == b || out[a].size() + out[b].size() - 2 > maxCorners) continue;
        const u32 inA = find(out[a], edge.from, edge.to), inB = find(out[b], edge.to, edge.from);
        if (inA == ~0u || inB == ~0u) continue;
        merged.clear();
        for (u32 i = 1; i < out[a].size(); ++i) merged.push(out[a][(inA + i) % out[a].size()]);
        for (u32 i = 1; i < out[b].size(); ++i) merged.push(out[b][(inB + i) % out[b].size()]);
        bool convex = true;
        for (u32 i = 0; i < merged.size() && convex; ++i) convex = turn(merged[i], merged[(i + 1) % merged.size()], merged[(i + 2) % merged.size()]) >= 0;
        if (!convex) continue;
        out[a] = merged;
        out[b].clear();
        parent[b] = a;
    }
    u32 count = 0;
    for (u32 i = 0; i < out.size(); ++i) {
        if (out[i].empty()) continue;
        if (count != i) out[count] = move(out[i]);
        ++count;
    }
    out.resize(count);
    return true;
}

} // namespace nt::navigation
