#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Physics2D.h>

namespace nt::physics {

namespace {

constexpr f32 kSlop = 0.005f;

f32 cross2(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
Vec2 rightOf(Vec2 d) { return {d.y, -d.x}; }

void setNormals(Shape2D& s) {
    for (u32 i = 0; i < s.count && s.count > 1; ++i) s.normals[i] = normalize(rightOf(s.points[(i + 1) % s.count] - s.points[i]));
}

// The shape's core in another frame.
struct Core {
    u32 count;
    f32 radius;
    Vec2 points[Shape2D::kMaxPoints];
    Vec2 normals[Shape2D::kMaxPoints];

    Core(const Shape2D& s, const Pose2D& pose, Vec2 origin) : count(s.count), radius(s.radius) {
        for (u32 i = 0; i < count; ++i) points[i] = pose.position - origin + pose.rotate(s.points[i]);
        for (u32 i = 0; i < count && count > 1; ++i) normals[i] = pose.rotate(s.normals[i]);
    }
    Vec2 after(u32 i) const { return points[i + 1 < count ? i + 1 : 0]; }
};

// The edge of a that keeps b farthest away.
f32 maxSeparation(const Core& a, const Core& b, u32& edge) {
    f32 best = -kMaxF32;
    for (u32 i = 0; i < a.count; ++i) {
        f32 nearest = kMaxF32;
        for (u32 j = 0; j < b.count; ++j) nearest = min(nearest, dot(a.normals[i], b.points[j] - a.points[i]));
        if (nearest > best) {
            best = nearest;
            edge = i;
        }
    }
    return best;
}

Vec2 closestOnSegment(Vec2 p, Vec2 a, Vec2 b, f32& t) {
    const Vec2 d = b - a;
    const f32 l2 = lengthSquared(d);
    t = l2 > 0.0f ? clamp(dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
    return a + d * t;
}

// Closest points of cores that do not overlap.
f32 closestPoints(const Core& a, const Core& b, Vec2& onA, Vec2& onB) {
    f32 best = kMaxF32;
    auto check = [&](const Core& points, const Core& edges, bool swapped) {
        const u32 edgeCount = edges.count == 2 ? 1 : edges.count;
        for (u32 i = 0; i < points.count; ++i) {
            for (u32 j = 0; j < edgeCount; ++j) {
                f32 t;
                const Vec2 q = closestOnSegment(points.points[i], edges.points[j], edges.after(j), t);
                const f32 d = distanceSquared(points.points[i], q);
                if (d >= best) continue;
                best = d;
                onA = swapped ? q : points.points[i];
                onB = swapped ? points.points[i] : q;
            }
        }
    };
    check(a, b, false);
    check(b, a, true);
    return sqrt(best);
}

bool segmentsCross(const Core& a, const Core& b) {
    const Vec2 d = a.points[1] - a.points[0], e = b.points[1] - b.points[0];
    return cross2(d, b.points[0] - a.points[0]) * cross2(d, b.points[1] - a.points[0]) < 0.0f &&
           cross2(e, a.points[0] - b.points[0]) * cross2(e, a.points[1] - b.points[0]) < 0.0f;
}

bool coresOverlap(const Core& a, const Core& b) {
    u32 edge;
    if (a.count == 1 || b.count == 1) {
        const Core& polygon = a.count == 1 ? b : a;
        return polygon.count > 2 && maxSeparation(polygon, a.count == 1 ? a : b, edge) <= 0.0f;
    }
    if (a.count == 2 && b.count == 2) return segmentsCross(a, b);
    return maxSeparation(a, b, edge) <= 0.0f && maxSeparation(b, a, edge) <= 0.0f;
}

void addPoint(Manifold2D& m, Vec2 position, f32 separation, u32 id) { m.points[m.count++] = {position, separation, id}; }

// Core points against a polygon or segment.
void collidePoint(const Core& polygon, Vec2 c, f32 radius, bool flipped, f32 margin, Manifold2D& m) {
    Vec2 n, onPolygon;
    f32 separation;
    u32 edge = 0;
    Core point = polygon;
    point.count = 1;
    point.points[0] = c;
    const f32 s = maxSeparation(polygon, point, edge);
    if (polygon.count > 2 && s < 1e-6f) {
        n = polygon.normals[edge];
        separation = s;
        onPolygon = c - n * s;
    } else {
        f32 t;
        onPolygon = closestOnSegment(c, polygon.points[edge], polygon.after(edge), t);
        const f32 l = length(c - onPolygon);
        n = l > 1e-6f ? (c - onPolygon) / l : polygon.normals[edge];
        separation = l;
    }
    if (separation - polygon.radius - radius > margin) return;
    m.normal = flipped ? -n : n;
    addPoint(m, (onPolygon + n * polygon.radius + c - n * radius) * 0.5f, separation - polygon.radius - radius, 0);
}

// The part of the incident edge in front of the reference edge.
void clipEdges(const Core& reference, u32 r, const Core& incident, u32 forced, bool flipped, f32 margin, Manifold2D& m) {
    const Vec2 n = reference.normals[r], r1 = reference.points[r], r2 = reference.after(r);
    u32 i = 0;
    f32 most = kMaxF32;
    for (u32 k = 0; k < incident.count; ++k) {
        const f32 d = dot(incident.normals[k], n);
        if (d < most) {
            most = d;
            i = k;
        }
    }
    Vec2 low = incident.after(i), high = incident.points[i]; // runs against the reference edge
    const Vec2 t = normalize(r2 - r1);
    const f32 width = dot(r2 - r1, t);
    const f32 lowT = dot(low - r1, t), highT = dot(high - r1, t);
    const u32 lowId = (i + 1) % incident.count, highId = i;
    const f32 radius = reference.radius + incident.radius;
    const u32 base = (r << 8) | (flipped ? 0x10000u : 0u);
    m.normal = flipped ? -n : n;
    f32 nearest = kMaxF32;
    if (highT >= 0.0f && lowT <= width) {
        const Vec2 lowPoint = lowT < 0.0f && highT - lowT > 1e-6f ? lerp(low, high, -lowT / (highT - lowT)) : low;
        const Vec2 highPoint = highT > width && highT - lowT > 1e-6f ? lerp(high, low, (highT - width) / (highT - lowT)) : high;
        auto add = [&](Vec2 p, u32 id) {
            const f32 s = dot(n, p - r1);
            nearest = min(nearest, s);
            if (s - radius <= margin) addPoint(m, p + n * (0.5f * (reference.radius - s - incident.radius)), s - radius, base | id);
        };
        add(lowPoint, lowId);
        if (distanceSquared(lowPoint, highPoint) > square(0.1f * kSlop)) add(highPoint, highId | 0x80u);
    }
    if (forced != kMaxU32) return;
    // Corners outside the common stretch may be closer, or deeper.
    if (!coresOverlap(reference, incident)) {
        Vec2 p, q;
        const f32 l = closestPoints(reference, incident, p, q);
        if (l > nearest - 0.1f * kSlop || l < 1e-6f) return;
        m.count = 0;
        if (l - radius > margin) return;
        const Vec2 normal = (q - p) / l;
        m.normal = flipped ? -normal : normal;
        addPoint(m, (p + normal * reference.radius + q - normal * incident.radius) * 0.5f, l - radius, base | highId | 0x40u);
        return;
    }
    u32 deepest = 0;
    f32 depth = kMaxF32;
    for (u32 k = 0; k < incident.count; ++k) {
        const f32 s = dot(n, incident.points[k] - r1);
        if (s >= depth) continue;
        depth = s;
        deepest = k;
    }
    if (depth > nearest - 0.1f * kSlop) return;
    m.count = 0;
    addPoint(m, incident.points[deepest] + n * (0.5f * (reference.radius - depth - incident.radius)), depth - radius, base | deepest | 0x20u);
}

} // namespace

// --- Shapes -----------------------------------------------------------------------------------------------

Pose2D Pose2D::fromAngle(Vec2 position, f32 angle) {
    Pose2D p;
    p.position = position;
    sinCos(angle, p.rotation.y, p.rotation.x);
    return p;
}

Shape2D Shape2D::makeCircle(f32 radius, Vec2 center) {
    Shape2D s;
    s.radius = radius;
    s.points[0] = center;
    return s;
}
Shape2D Shape2D::makeSegment(Vec2 a, Vec2 b) {
    Shape2D s;
    s.type = Type::Segment;
    s.count = 2;
    s.points[0] = a;
    s.points[1] = b;
    setNormals(s);
    return s;
}
Shape2D Shape2D::makeCapsule(Vec2 a, Vec2 b, f32 radius) {
    if (distanceSquared(a, b) < 1e-10f) return makeCircle(radius, a);
    Shape2D s = makeSegment(a, b);
    s.type = Type::Capsule;
    s.radius = radius;
    return s;
}
Shape2D Shape2D::makeBox(Vec2 halfExtents, Vec2 center, f32 angle, f32 radius) {
    const Pose2D pose = Pose2D::fromAngle(center, angle);
    Shape2D s;
    s.type = Type::Polygon;
    s.count = 4;
    s.radius = radius;
    s.points[0] = pose.toWorld(Vec2{-halfExtents.x, -halfExtents.y});
    s.points[1] = pose.toWorld(Vec2{halfExtents.x, -halfExtents.y});
    s.points[2] = pose.toWorld(halfExtents);
    s.points[3] = pose.toWorld(Vec2{-halfExtents.x, halfExtents.y});
    setNormals(s);
    return s;
}
Shape2D Shape2D::makePolygon(Span<const Vec2> points, f32 radius) {
    Array<Vec2> sorted;
    for (const Vec2 p : points) sorted.push(p);
    sort(sorted.span(), [](Vec2 a, Vec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    // Monotone chain, leaving out points on the edges.
    Array<Vec2> hull;
    for (u32 pass = 0; pass < 2; ++pass) {
        const u32 start = hull.size();
        for (u32 k = 0; k < sorted.size(); ++k) {
            const Vec2 p = sorted[pass == 0 ? k : sorted.size() - 1 - k];
            while (hull.size() >= start + 2) {
                const Vec2 a = hull[hull.size() - 2], b = hull.back();
                if (cross2(b - a, p - a) > 1e-4f * length(b - a) * length(p - a) + 1e-9f) break;
                hull.pop();
            }
            hull.push(p);
        }
        hull.pop(); // the start of the other half
    }
    // Too many corners: leave out those that matter least.
    while (hull.size() > kMaxPoints) {
        u32 least = 0;
        f32 area = kMaxF32;
        for (u32 i = 0; i < hull.size(); ++i) {
            const Vec2 a = hull[(i + hull.size() - 1) % hull.size()], c = hull[(i + 1) % hull.size()];
            const f32 lost = cross2(hull[i] - a, c - a);
            if (lost < area) {
                area = lost;
                least = i;
            }
        }
        hull.removeAt(least);
    }
    if (hull.size() == 0) return makeCircle(radius, points.empty() ? Vec2{} : points[0]);
    if (hull.size() == 2) return makeCapsule(hull[0], hull[1], radius);
    Shape2D s;
    s.type = Type::Polygon;
    s.count = hull.size();
    s.radius = radius;
    for (u32 i = 0; i < s.count; ++i) s.points[i] = hull[i];
    setNormals(s);
    return s;
}

Aabb Shape2D::bounds(const Pose2D& pose) const {
    Vec2 low = pose.toWorld(points[0]), high = low;
    for (u32 i = 1; i < count; ++i) {
        const Vec2 p = pose.toWorld(points[i]);
        low = min(low, p);
        high = max(high, p);
    }
    return Aabb{Vec3{low - Vec2{radius}, 0.0f}, Vec3{high + Vec2{radius}, 0.0f}};
}

bool Shape2D::contains(Vec2 p) const { return physics::distance(*this, Pose2D{}, makeCircle(0.0f, p), Pose2D{}) <= 0.0f; }

MassProperties2D computeMassProperties(const Shape2D& s, f32 density) {
    // The core, a strip along each edge and a sector around each corner.
    f32 area = 0.0f, inertia = 0.0f; // about the first point
    Vec2 moment{};
    const Vec2 origin = s.points[0];
    auto add = [&](f32 a, Vec2 center, f32 own) {
        area += a;
        moment += center * a;
        inertia += own + a * lengthSquared(center);
    };
    for (u32 i = 1; i + 1 < s.count; ++i) {
        const Vec2 b = s.points[i] - origin, c = s.points[i + 1] - origin;
        const f32 a = 0.5f * cross2(b, c);
        const Vec2 center = (b + c) / 3.0f;
        // About the origin, less what add() puts back.
        add(a, center, a * ((dot(b, b) + dot(b, c) + dot(c, c)) / 6.0f - lengthSquared(center)));
    }
    if (s.count == 1) {
        const f32 a = kPi * s.radius * s.radius;
        add(a, Vec2{}, 0.5f * a * s.radius * s.radius);
    } else if (s.radius > 0.0f) {
        for (u32 i = 0; i < s.count; ++i) {
            const u32 j = (i + 1) % s.count, h = (i + s.count - 1) % s.count;
            const Vec2 a = s.points[i] - origin, b = s.points[j] - origin;
            const f32 l = length(b - a);
            add(l * s.radius, (a + b) * 0.5f + s.normals[i] * (0.5f * s.radius), l * s.radius * (l * l + s.radius * s.radius) / 12.0f);
            const f32 turn = acos(clamp(dot(s.normals[h], s.normals[i]), -1.0f, 1.0f));
            if (turn < 1e-4f) continue;
            Vec2 middle = s.normals[h] + s.normals[i];
            middle = lengthSquared(middle) > 1e-6f ? normalize(middle) : normalize(a - b);
            const f32 sector = 0.5f * s.radius * s.radius * turn, out = 4.0f * s.radius * sin(turn * 0.5f) / (3.0f * turn);
            add(sector, a + middle * out, sector * (0.5f * s.radius * s.radius - out * out));
        }
    }
    MassProperties2D m;
    if (area <= 0.0f) return m;
    const Vec2 center = moment / area;
    m.mass = area * density;
    m.center = origin + center;
    m.inertia = (inertia - area * lengthSquared(center)) * density;
    return m;
}

// --- Contacts ---------------------------------------------------------------------------------------------

Manifold2D collide(const Shape2D& shapeA, const Pose2D& poseA, const Shape2D& shapeB, const Pose2D& poseB, f32 margin) {
    if (shapeB.oneSided && !shapeA.oneSided) {
        Manifold2D m = collide(shapeB, poseB, shapeA, poseA, margin);
        m.normal = -m.normal;
        return m;
    }
    const Vec2 origin = poseA.position; // near it numbers are small
    const Core a(shapeA, poseA, origin), b(shapeB, poseB, origin);
    Manifold2D m;
    auto fromFace = [&](u32 forced) {
        u32 edgeA = 0, edgeB = 0;
        const f32 separationA = maxSeparation(a, b, edgeA);
        if (forced != kMaxU32) {
            clipEdges(a, forced, b, forced, false, margin, m);
            return;
        }
        const f32 separationB = maxSeparation(b, a, edgeB);
        if (max(separationA, separationB) > a.radius + b.radius + margin) return;
        if (separationB > separationA + 0.1f * kSlop) clipEdges(b, edgeB, a, kMaxU32, true, margin, m);
        else clipEdges(a, edgeA, b, kMaxU32, false, margin, m);
    };
    if (a.count == 1 && b.count == 1) {
        const Vec2 d = b.points[0] - a.points[0];
        const f32 l = length(d);
        if (l - a.radius - b.radius <= margin) {
            m.normal = l > 1e-6f ? d / l : Vec2{0, 1};
            addPoint(m, (a.points[0] + m.normal * a.radius + b.points[0] - m.normal * b.radius) * 0.5f, l - a.radius - b.radius, 0);
        }
    } else if (b.count == 1) {
        collidePoint(a, b.points[0], b.radius, false, margin, m);
    } else if (a.count == 1) {
        collidePoint(b, a.points[0], a.radius, true, margin, m);
    } else {
        fromFace(kMaxU32);
    }
    if (shapeA.oneSided && m.count > 0) {
        // Only from the left, and at a joint between two segments only in directions that the corner allows.
        const Vec2 start = a.points[0], end = a.points[1], along = normalize(end - start), n = a.normals[1];
        Vec2 middle{};
        for (u32 i = 0; i < b.count; ++i) middle += b.points[i] / static_cast<f32>(b.count);
        if (dot(middle - start, n) < 0.0f) return Manifold2D{};
        bool allowed = dot(m.normal, n) > 0.9999f;
        if (!allowed) {
            const bool atEnd = dot(m.normal, along) > 0.0f;
            if (!(atEnd ? shapeA.hasNext : shapeA.hasPrevious)) {
                allowed = dot(m.normal, n) >= -1e-3f;
            } else {
                const Vec2 other = poseA.toWorld(atEnd ? shapeA.next : shapeA.previous) - origin;
                const Vec2 direction = normalize(atEnd ? other - end : start - other);
                const Vec2 neighbor = -rightOf(direction);
                // Outer corner: from this normal to the neighbor's.
                allowed = atEnd ? cross2(along, direction) < 0.0f && cross2(m.normal, neighbor) <= 1e-3f && cross2(n, m.normal) <= 1e-3f
                                : cross2(direction, along) < 0.0f && cross2(neighbor, m.normal) <= 1e-3f && cross2(m.normal, n) <= 1e-3f;
            }
        }
        if (!allowed) {
            m = Manifold2D{};
            if (b.count > 1) {
                fromFace(1);
            } else {
                const f32 t = dot(b.points[0] - start, along), s = dot(b.points[0] - start, n);
                if (t >= 0.0f && t <= length(end - start) && s - b.radius - a.radius <= margin) {
                    m.normal = n;
                    addPoint(m, b.points[0] - n * (0.5f * (s + b.radius - a.radius)), s - b.radius - a.radius, 0);
                }
            }
        }
    }
    for (u32 i = 0; i < m.count; ++i) m.points[i].position += origin;
    return m;
}

f32 distance(const Shape2D& shapeA, const Pose2D& poseA, const Shape2D& shapeB, const Pose2D& poseB, Vec2* onA, Vec2* onB) {
    const Vec2 origin = poseA.position;
    const Core a(shapeA, poseA, origin), b(shapeB, poseB, origin);
    Vec2 p{}, q{};
    f32 d = 0.0f;
    if (!coresOverlap(a, b)) d = max(closestPoints(a, b, p, q) - a.radius - b.radius, 0.0f);
    if (onA) *onA = origin + p;
    if (onB) *onB = origin + q;
    return d;
}

} // namespace nt::physics
