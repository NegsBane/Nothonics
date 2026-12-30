#include "Collision.h"

#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::physics::collision {

namespace {

// --- Topology of the simple polytopes ---------------------------------------------------------------------

// Box corner i has +x for bit 0, +y for bit 1, +z for bit 2.
constexpr u8 kBoxIndices[24] = {1, 3, 7, 5, 0, 4, 6, 2, 2, 6, 7, 3, 0, 1, 5, 4, 4, 5, 7, 6, 0, 2, 3, 1};
constexpr HullFace kBoxFaces[6] = {{{1, 0, 0}, 0, 0, 4}, {{-1, 0, 0}, 0, 4, 4}, {{0, 1, 0}, 0, 8, 4},
                                   {{0, -1, 0}, 0, 12, 4}, {{0, 0, 1}, 0, 16, 4}, {{0, 0, -1}, 0, 20, 4}};
constexpr HullEdge kBoxEdges[12] = {{0, 1, 3, 5}, {2, 3, 2, 5}, {4, 5, 3, 4}, {6, 7, 2, 4}, {0, 2, 1, 5}, {1, 3, 0, 5},
                                    {4, 6, 1, 4}, {5, 7, 0, 4}, {0, 4, 1, 3}, {1, 5, 0, 3}, {2, 6, 1, 2}, {3, 7, 0, 2}};

// A triangle is a prism of no height: front, back, and one side per edge (edge k runs from corner k
// to k + 1). Each edge appears twice, between front and side and between side and back.
constexpr u8 kTriangleIndices[12] = {0, 1, 2, 0, 2, 1, 0, 1, 1, 2, 2, 0};
constexpr HullFace kTriangleFaces[5] = {{{}, 0, 0, 3}, {{}, 0, 3, 3}, {{}, 0, 6, 2}, {{}, 0, 8, 2}, {{}, 0, 10, 2}};
constexpr HullEdge kTriangleEdges[6] = {{0, 1, 0, 2}, {1, 2, 0, 3}, {2, 0, 0, 4}, {0, 1, 2, 1}, {1, 2, 3, 1}, {2, 0, 4, 1}};

// Face contacts are preferred over edge contacts, and the first shape's faces over the second's,
// unless the alternative is better by this much (meters): keeps manifolds from flickering.
constexpr f32 kPreference = 1e-3f;

// A convex polygon being clipped.
struct Polygon {
    static constexpr u32 kCapacity = 2 * ConvexHullData::kMaxVertices;
    union {
        Vec3 v[kCapacity];
    };
    u32 count = 0;
    Polygon() {}

    // Keeps the part with dot(n, p) <= offset.
    void clip(Vec3 n, f32 offset) {
        Polygon out;
        for (u32 i = 0; i < count; ++i) {
            const Vec3 p = v[i], q = v[i + 1 < count ? i + 1 : 0];
            const f32 dp = dot(n, p) - offset, dq = dot(n, q) - offset;
            if (dp <= 0.0f && out.count < kCapacity) out.v[out.count++] = p;
            if ((dp < 0.0f && dq > 0.0f) || (dp > 0.0f && dq < 0.0f)) {
                if (out.count < kCapacity) out.v[out.count++] = p + (q - p) * (dp / (dp - dq));
            }
        }
        count = out.count;
        for (u32 i = 0; i < count; ++i) v[i] = out.v[i];
    }
};

// Keeps up to four points that support the contact best: the deepest, the one farthest from it, and
// the ones farthest to both sides of the line between those two.
void reduce(const ManifoldPoint* points, u32 count, Vec3 normal, Manifold& out) {
    out.normal = normal;
    if (count <= kMaxPoints) {
        out.count = count;
        for (u32 i = 0; i < count; ++i) out.points[i] = points[i];
        return;
    }
    u32 first = 0;
    for (u32 i = 1; i < count; ++i) {
        if (points[i].separation < points[first].separation - 1e-5f) first = i;
    }
    // The others lie far out, so that the four carry all that the whole contact would. But a point that is a little farther out
    // and hangs in the air carries nothing, while the one beside it that touches is left out: a table whose feet are not quite
    // even would tip from one to the other for ever, and wander. So a gap of two millimeters halves what a point is worth.
    constexpr f32 kGap = 2e-3f;
    const auto worth = [&](u32 i) { return kGap / (kGap + max(points[i].separation - points[first].separation, 0.0f)); };
    u32 second = first;
    f32 best = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        const f32 d = distance(points[i].position, points[first].position) * worth(i);
        if (d > best) {
            best = d;
            second = i;
        }
    }
    const Vec3 side = cross(normal, points[second].position - points[first].position);
    u32 left = first, right = first;
    f32 low = -1e-6f, high = 1e-6f;
    for (u32 i = 0; i < count; ++i) {
        const f32 d = dot(side, points[i].position - points[first].position) * worth(i);
        if (d < low) {
            low = d;
            left = i;
        }
        if (d > high) {
            high = d;
            right = i;
        }
    }
    out.count = 0;
    out.points[out.count++] = points[first];
    if (second != first) out.points[out.count++] = points[second];
    if (left != first) out.points[out.count++] = points[left];
    if (right != first) out.points[out.count++] = points[right];
}

// --- Separating axis test ---------------------------------------------------------------------------------

struct FaceQuery {
    f32 separation = -kMaxF32;
    u32 face = 0;
};

f32 faceOffset(const Convex& c, u32 face) { return dot(c.normals[face], c.points[c.indices[c.faces[face].firstIndex]]); }

// The face of a that separates b best (or is penetrated least). False if some plane of a is more than
// margin away from b.
bool queryFaces(const Convex& a, const Convex& b, f32 margin, FaceQuery& out) {
    for (u32 f = 0; f < a.planeCount; ++f) {
        const Vec3 n = a.normals[f];
        const f32 separation = dot(n, b.points[b.support(-n)]) - faceOffset(a, f);
        if (separation > margin) return false;
        if (f < a.faceCount && separation > out.separation) {
            out.separation = separation;
            out.face = f;
        }
    }
    return true;
}

struct EdgeQuery {
    f32 separation = -kMaxF32;
    u32 edgeA = 0, edgeB = 0;
    Vec3 normal{};
};

// Edge pairs whose arcs cross on the Gauss map are the only ones that build a face of the Minkowski
// difference (Gregorius, "Robust Contact Creation for Physics Simulations").
bool queryEdges(const Convex& a, const Convex& b, f32 margin, EdgeQuery& out) {
    for (u32 i = 0; i < a.edgeCount; ++i) {
        const HullEdge& ea = a.edges[i];
        const Vec3 na = a.normals[ea.face0], nb = a.normals[ea.face1];
        const Vec3 ba = cross(nb, na);
        const Vec3 pa = a.points[ea.v0], da = a.points[ea.v1] - pa;
        for (u32 j = 0; j < b.edgeCount; ++j) {
            const HullEdge& eb = b.edges[j];
            const Vec3 nc = -b.normals[eb.face0], nd = -b.normals[eb.face1];
            const f32 cba = dot(nc, ba), dba = dot(nd, ba);
            if (cba * dba >= 0.0f) continue;
            const Vec3 dc = cross(nd, nc);
            const f32 adc = dot(na, dc), bdc = dot(nb, dc);
            if (adc * bdc >= 0.0f || cba * bdc <= 0.0f) continue;
            const Vec3 pb = b.points[eb.v0], db = b.points[eb.v1] - pb;
            Vec3 n = cross(da, db);
            const f32 l = lengthSquared(n);
            if (l < 1e-6f * lengthSquared(da) * lengthSquared(db)) continue; // parallel: covered by the faces
            n = n / sqrt(l);
            if (dot(n, na + nb) < 0.0f) n = -n; // out of a
            const f32 separation = dot(n, pb - pa);
            if (separation > margin) return false;
            if (separation > out.separation) {
                out.separation = separation;
                out.edgeA = i;
                out.edgeB = j;
                out.normal = n;
            }
        }
    }
    return true;
}

// Clips the face of `incident` that faces the reference face against its sides. `flip`: the
// reference shape is the second one.
bool clipFaces(const Convex& reference, u32 face, const Convex& incident, f32 margin, bool flip, Manifold& out) {
    const Vec3 n = reference.normals[face];
    const f32 offset = faceOffset(reference, face);
    u32 other = 0;
    f32 best = kMaxF32;
    const u32 candidates = incident.kind == Convex::Kind::Triangle ? 1 : incident.planeCount;
    for (u32 f = 0; f < candidates; ++f) {
        const f32 d = dot(incident.normals[f], n);
        if (d < best) {
            best = d;
            other = f;
        }
    }
    Polygon polygon;
    const HullFace& incidentFace = incident.faces[other];
    polygon.count = incidentFace.count;
    for (u32 i = 0; i < polygon.count; ++i) polygon.v[i] = incident.points[incident.indices[incidentFace.firstIndex + i]];
    const HullFace& referenceFace = reference.faces[face];
    for (u32 i = 0; i < referenceFace.count && polygon.count > 0; ++i) {
        const Vec3 p = reference.points[reference.indices[referenceFace.firstIndex + i]];
        const Vec3 q = reference.points[reference.indices[referenceFace.firstIndex + (i + 1) % referenceFace.count]];
        const Vec3 side = cross(q - p, n);
        polygon.clip(side, dot(side, p));
    }
    ManifoldPoint points[Polygon::kCapacity];
    u32 count = 0;
    for (u32 i = 0; i < polygon.count; ++i) {
        const f32 separation = dot(n, polygon.v[i]) - offset;
        if (separation > margin) continue;
        points[count++] = ManifoldPoint{polygon.v[i] - n * (0.5f * separation), separation};
    }
    if (count == 0) {
        if (reference.kind == Convex::Kind::Triangle) return false; // the neighbor's contact
        // The deepest vertex is not on the incident face, or that face lies beside the reference face.
        const Vec3 p = incident.points[incident.support(-n)];
        const f32 separation = dot(n, p) - offset;
        if (separation > 0.0f) return false;
        points[count++] = ManifoldPoint{p - n * (0.5f * separation), separation};
    }
    reduce(points, count, flip ? -n : n, out);
    return true;
}

void edgeContact(const Convex& a, const Convex& b, const EdgeQuery& edge, Manifold& out) {
    const HullEdge& ea = a.edges[edge.edgeA];
    const HullEdge& eb = b.edges[edge.edgeB];
    f32 s, t;
    Vec3 p, q;
    closestPoints(Segment{a.points[ea.v0], a.points[ea.v1]}, Segment{b.points[eb.v0], b.points[eb.v1]}, s, t, p, q);
    out.normal = edge.normal;
    out.count = 1;
    out.points[0] = ManifoldPoint{(p + q) * 0.5f, edge.separation};
}

bool collidePolytopes(const Convex& a, const Convex& b, f32 margin, Manifold& out) {
    FaceQuery fa, fb;
    EdgeQuery edge;
    if (!queryFaces(a, b, margin, fa) || !queryFaces(b, a, margin, fb) || !queryEdges(a, b, margin, edge)) return false;
    const bool useB = fb.separation > fa.separation + kPreference;
    if (edge.separation > max(fa.separation, fb.separation) + kPreference) {
        edgeContact(a, b, edge, out);
        return true;
    }
    return useB ? clipFaces(b, fb.face, a, margin, true, out) : clipFaces(a, fa.face, b, margin, false, out);
}

// --- Round shapes -----------------------------------------------------------------------------------------

bool pointContact(Vec3 pa, f32 ra, Vec3 pb, f32 rb, Vec3 fallbackNormal, f32 margin, Manifold& out) {
    const Vec3 d = pb - pa;
    const f32 distance = length(d);
    const f32 separation = distance - ra - rb;
    if (separation > margin) return false;
    out.normal = distance > 1e-6f ? d / distance : fallbackNormal;
    out.count = 1;
    out.points[0] = ManifoldPoint{pa + out.normal * (ra + 0.5f * separation), separation};
    return true;
}

Segment coreSegment(const Convex& c) { return {c.points[0], c.points[c.count - 1]}; }

bool roundVsRound(const Convex& a, const Convex& b, f32 margin, Manifold& out) {
    if (a.count == 1 && b.count == 1) return pointContact(a.center, a.radius, b.center, b.radius, Vec3{0, 1, 0}, margin, out);
    const Segment sa = coreSegment(a), sb = coreSegment(b);
    f32 s = 0.0f, t = 0.0f;
    Vec3 p, q;
    closestPoints(sa, sb, s, t, p, q);
    const Vec3 da = sa.b - sa.a, db = sb.b - sb.a;
    Vec3 fallback = cross(da, db);
    if (lengthSquared(fallback) < 1e-12f) {
        Vec3 unused;
        orthonormalBasis(normalize(a.count > 1 ? da : db), fallback, unused);
    }
    fallback = normalize(fallback);
    if (!pointContact(p, a.radius, q, b.radius, fallback, margin, out)) return false;
    // Nearly parallel capsules touch along a line: two points, at the ends of the overlap.
    const f32 la = lengthSquared(da), lb = lengthSquared(db);
    if (la > 0.0f && lb > 0.0f && lengthSquared(cross(da, db)) < 2.5e-3f * la * lb) {
        const f32 t0 = clamp(dot(sb.a - sa.a, da) / la, 0.0f, 1.0f), t1 = clamp(dot(sb.b - sa.a, da) / la, 0.0f, 1.0f);
        if (abs(t1 - t0) > 0.05f) {
            Manifold line;
            line.normal = out.normal;
            const f32 ends[2] = {t0, t1};
            for (const f32 end : ends) {
                const Vec3 pa = sa.at(end), pb = closestPoint(sb, pa);
                const f32 separation = dot(pb - pa, out.normal) - a.radius - b.radius;
                if (separation <= margin) line.points[line.count++] = ManifoldPoint{pa + out.normal * (a.radius + 0.5f * separation), separation};
            }
            if (line.count == 2) out = line;
        }
    }
    return true;
}

// Both ends of a capsule against a face it lies on. `n`: the face's outward normal.
bool capsuleOnFace(const Convex& capsule, const Convex& polytope, u32 face, f32 margin, Manifold& out) {
    const Vec3 n = polytope.normals[face];
    Vec3 p = capsule.points[0], q = capsule.points[1];
    const HullFace& f = polytope.faces[face];
    for (u32 i = 0; i < f.count; ++i) {
        const Vec3 a = polytope.points[polytope.indices[f.firstIndex + i]], b = polytope.points[polytope.indices[f.firstIndex + (i + 1) % f.count]];
        const Vec3 side = cross(b - a, n);
        const f32 dp = dot(side, p - a), dq = dot(side, q - a);
        if (dp > 0.0f && dq > 0.0f) return false;
        if (dp > 0.0f) p = p + (q - p) * (dp / (dp - dq));
        else if (dq > 0.0f) q = q + (p - q) * (dq / (dq - dp));
    }
    const f32 offset = faceOffset(polytope, face);
    out.normal = n; // from the polytope
    out.count = 0;
    const Vec3 ends[2] = {p, q};
    for (const Vec3& end : ends) {
        const f32 separation = dot(n, end) - offset - capsule.radius;
        if (separation <= margin) out.points[out.count++] = ManifoldPoint{end - n * (capsule.radius + 0.5f * separation), separation};
    }
    if (out.count == 2 && distanceSquared(out.points[0].position, out.points[1].position) < 1e-6f) out.count = 1;
    return out.count > 0;
}

// The normal points from the polytope to the round shape.
bool polytopeVsRound(const Convex& polytope, const Convex& round, f32 margin, Manifold& out) {
    GjkResult g;
    gjk(polytope, round, {}, round.radius + margin, g);
    if (g.distance == kMaxF32) return false;
    Vec3 normal, onPolytope;
    f32 separation;
    if (!g.overlap && g.distance > 1e-5f) {
        if (g.distance > round.radius + margin) return false;
        normal = (g.b - g.a) / g.distance;
        onPolytope = g.a;
        separation = g.distance - round.radius;
    } else {
        EpaResult e;
        if (epa(polytope, round, {}, g, e)) {
            normal = e.normal;
            onPolytope = e.a;
            separation = -e.depth - round.radius;
        } else { // flat (a triangle): push out of its front
            normal = polytope.normals[0];
            onPolytope = g.a;
            separation = -round.radius;
        }
    }
    if (round.kind == Convex::Kind::Capsule) {
        for (u32 f = 0; f < polytope.faceCount; ++f) {
            if (dot(polytope.normals[f], normal) > 0.9998f && capsuleOnFace(round, polytope, f, margin, out)) return true;
        }
    }
    out.normal = normal;
    out.count = 1;
    out.points[0] = ManifoldPoint{onPolytope + normal * (0.5f * separation), separation};
    return true;
}

bool sphereVsBox(Vec3 center, f32 radius, const Convex& box, f32 margin, Manifold& out) {
    const Mat3 axes = Mat3::fromColumns(box.normals[0], box.normals[2], box.normals[4]);
    const Vec3 half{dot(axes.columns[0], box.points[7] - box.center), dot(axes.columns[1], box.points[7] - box.center),
                    dot(axes.columns[2], box.points[7] - box.center)};
    const Vec3 d = center - box.center;
    const Vec3 local{dot(axes.columns[0], d), dot(axes.columns[1], d), dot(axes.columns[2], d)};
    const Vec3 closest = clamp(local, -half, half);
    const Vec3 delta = local - closest;
    const f32 distanceSq = lengthSquared(delta);
    if (distanceSq > square(radius + margin)) return false;
    Vec3 n; // out of the box, in its space
    Vec3 surface = closest;
    f32 separation;
    if (distanceSq > 1e-12f) {
        const f32 distance = sqrt(distanceSq);
        n = delta / distance;
        separation = distance - radius;
    } else {
        // The center is inside: push out along the axis of least penetration.
        const Vec3 inside = half - abs(local);
        const u32 axis = inside.x <= inside.y && inside.x <= inside.z ? 0 : (inside.y <= inside.z ? 1 : 2);
        n = {};
        n[axis] = sign(local[axis]);
        surface[axis] = n[axis] * half[axis];
        separation = -inside[axis] - radius;
    }
    const Vec3 normal = axes * n;
    out.normal = -normal; // sphere -> box
    out.count = 1;
    out.points[0] = ManifoldPoint{box.center + axes * surface + normal * (0.5f * separation), separation};
    return true;
}

// The contact of a convex shape with the plane through `point` (it must be on or below its front).
bool planeContact(Vec3 point, Vec3 n, const Convex& b, f32 margin, Manifold& out) {
    ManifoldPoint points[Polygon::kCapacity];
    u32 count = 0;
    auto add = [&](Vec3 p) {
        const f32 separation = dot(n, p - point) - b.radius;
        if (separation <= margin) points[count++] = ManifoldPoint{p - n * (b.radius + 0.5f * separation), separation};
    };
    if (b.kind == Convex::Kind::Polytope) {
        u32 face = 0;
        for (u32 f = 1; f < b.faceCount; ++f) {
            if (dot(b.normals[f], n) < dot(b.normals[face], n)) face = f;
        }
        for (u32 i = 0; i < b.faces[face].count; ++i) add(b.points[b.indices[b.faces[face].firstIndex + i]]);
    } else {
        for (u32 i = 0; i < b.count; ++i) add(b.points[i]);
    }
    if (count == 0) return false;
    reduce(points, count, n, out);
    return true;
}

// Whether the part of the triangle that is extreme in direction n is one that shapes can catch on.
bool activeFeature(const Convex& triangle, u8 activeEdges, Vec3 n) {
    f32 h[3];
    f32 top = -kMaxF32;
    for (u32 k = 0; k < 3; ++k) {
        h[k] = dot(triangle.points[k] - triangle.points[0], n);
        top = max(top, h[k]);
    }
    const f32 tolerance = 1e-3f * sqrt(max(lengthSquared(triangle.points[1] - triangle.points[0]), lengthSquared(triangle.points[2] - triangle.points[0])));
    u32 mask = 0, corners = 0;
    for (u32 k = 0; k < 3; ++k) {
        if (h[k] >= top - tolerance) {
            mask |= 1u << k;
            ++corners;
        }
    }
    if (corners == 3) return true; // the face itself
    for (u32 k = 0; k < 3; ++k) {
        const u32 ends = (1u << k) | (1u << ((k + 1) % 3));
        const bool touches = corners == 2 ? mask == ends : (mask & ends) != 0;
        if (touches && (activeEdges & (1u << k))) return true;
    }
    return false;
}

// Contacts of round shapes with the inner edges of a smooth surface: almost over the triangle they
// take its normal, farther out the neighbor takes care of them.
bool keepOrSnap(const Convex& triangle, u8 activeEdges, Manifold& m) {
    const Vec3 n = triangle.normals[0];
    if (activeFeature(triangle, activeEdges, m.normal)) return true;
    if (dot(m.normal, n) < 0.9998f) return false;
    m.normal = n;
    return true;
}

} // namespace

// --- Convex -----------------------------------------------------------------------------------------------

Convex::Convex(const Shape& shape, const Pose& pose) : faceCount(0), planeCount(0), edgeCount(0), radius(0.0f), center(pose.position), faces(nullptr), indices(nullptr), edges(nullptr) {
    switch (shape.type) {
    case Shape::Type::Sphere:
        kind = Kind::Sphere;
        count = 1;
        radius = shape.sphere.radius;
        points[0] = center;
        return;
    case Shape::Type::Capsule: {
        kind = Kind::Capsule;
        count = 2;
        radius = shape.capsule.radius;
        const Vec3 axis = pose.rotation.rotate(Vec3{0, shape.capsule.halfHeight, 0});
        points[0] = center - axis;
        points[1] = center + axis;
        return;
    }
    case Shape::Type::Box: {
        kind = Kind::Polytope;
        const Mat3 r = pose.rotation.toMat3();
        const Vec3 x = r.columns[0] * shape.box.halfExtents.x, y = r.columns[1] * shape.box.halfExtents.y, z = r.columns[2] * shape.box.halfExtents.z;
        count = 8;
        for (u32 i = 0; i < 8; ++i) points[i] = center + ((i & 1) ? x : -x) + ((i & 2) ? y : -y) + ((i & 4) ? z : -z);
        for (u32 axis = 0; axis < 3; ++axis) {
            normals[axis * 2] = r.columns[axis];
            normals[axis * 2 + 1] = -r.columns[axis];
        }
        faceCount = planeCount = 6;
        edgeCount = 12;
        faces = kBoxFaces;
        indices = kBoxIndices;
        edges = kBoxEdges;
        return;
    }
    case Shape::Type::ConvexHull: {
        kind = Kind::Polytope;
        const ConvexHullData& hull = *shape.hull;
        const Mat3 r = pose.rotation.toMat3();
        count = static_cast<u32>(hull.vertices().size());
        for (u32 i = 0; i < count; ++i) points[i] = pose.position + r * hull.vertices()[i];
        faceCount = planeCount = static_cast<u8>(hull.faces().size());
        for (u32 i = 0; i < planeCount; ++i) normals[i] = r * hull.faces()[i].normal;
        edgeCount = static_cast<u8>(hull.edges().size());
        faces = hull.faces().data();
        indices = hull.indices().data();
        edges = hull.edges().data();
        center = pose.toWorld(hull.unitMass().center);
        return;
    }
    default:
        NT_PANIC("Not a convex shape");
    }
}

Convex::Convex(Vec3 a, Vec3 b, Vec3 c)
    : kind(Kind::Triangle), faceCount(1), planeCount(5), edgeCount(6), count(3), radius(0.0f), center((a + b + c) / 3.0f), faces(kTriangleFaces),
      indices(kTriangleIndices), edges(kTriangleEdges) {
    points[0] = a;
    points[1] = b;
    points[2] = c;
    const Vec3 n = normalize(cross(b - a, c - a));
    normals[0] = n;
    normals[1] = -n;
    normals[2] = normalize(cross(b - a, n));
    normals[3] = normalize(cross(c - b, n));
    normals[4] = normalize(cross(a - c, n));
}

// --- Pairs of convex shapes -------------------------------------------------------------------------------

bool collideConvex(const Convex& a, const Convex& b, f32 margin, Manifold& out) {
    const bool roundA = a.count <= 2, roundB = b.count <= 2;
    if (roundA && roundB) return roundVsRound(a, b, margin, out);
    if (!roundA && !roundB) return collidePolytopes(a, b, margin, out);
    const Convex& round = roundA ? a : b;
    const Convex& polytope = roundA ? b : a;
    if (round.kind == Convex::Kind::Sphere && polytope.faces == kBoxFaces) {
        if (!sphereVsBox(round.center, round.radius, polytope, margin, out)) return false;
        if (roundB) out.normal = -out.normal;
        return true;
    }
    if (!polytopeVsRound(polytope, round, margin, out)) return false;
    if (roundA) out.normal = -out.normal;
    return true;
}

bool collideTriangle(const Convex& triangle, u8 activeEdges, const Convex& b, f32 margin, Manifold& out) {
    const Vec3 n = triangle.normals[0];
    if (dot(n, b.center - triangle.points[0]) < 0.0f) return false; // behind it
    if (b.kind == Convex::Kind::Sphere) {
        const Vec3 closest = closestPoint(Triangle{triangle.points[0], triangle.points[1], triangle.points[2]}, b.center);
        if (!pointContact(closest, 0.0f, b.center, b.radius, n, margin, out)) return false;
        return keepOrSnap(triangle, activeEdges, out);
    }
    if (b.kind == Convex::Kind::Capsule) {
        // An end below the surface: the segment crosses the triangle, so push out of its front.
        const f32 low = min(dot(n, b.points[0] - triangle.points[0]), dot(n, b.points[1] - triangle.points[0]));
        if (low < 0.0f) {
            GjkResult g;
            gjk(triangle, b, {}, b.radius, g);
            if (g.distance > 1e-5f) return polytopeVsRound(triangle, b, margin, out) && activeFeature(triangle, activeEdges, out.normal);
            const Vec3 end = b.points[dot(n, b.points[0]) < dot(n, b.points[1]) ? 0 : 1];
            out.normal = n;
            out.count = 1;
            const f32 separation = low - b.radius;
            out.points[0] = ManifoldPoint{end - n * (b.radius + 0.5f * separation), separation};
            return true;
        }
        return polytopeVsRound(triangle, b, margin, out) && keepOrSnap(triangle, activeEdges, out);
    }
    FaceQuery ft, fb;
    EdgeQuery edge;
    if (!queryFaces(triangle, b, margin, ft) || !queryFaces(b, triangle, margin, fb) || !queryEdges(triangle, b, margin, edge)) return false;
    // Faces and edges of the other shape may only push along directions the mesh surface has there.
    const Vec3 bestB = -b.normals[fb.face];
    const bool useEdge = edge.separation > max(ft.separation, fb.separation) + kPreference;
    const bool useB = !useEdge && fb.separation > ft.separation + kPreference;
    if (useEdge && dot(edge.normal, n) > 0.0f && activeFeature(triangle, activeEdges, edge.normal)) {
        edgeContact(triangle, b, edge, out);
        return true;
    }
    if (useB && dot(bestB, n) > 0.0f && activeFeature(triangle, activeEdges, bestB) && clipFaces(b, fb.face, triangle, margin, true, out)) return true;
    return clipFaces(triangle, 0, b, margin, false, out);
}

// --- Heightfields -----------------------------------------------------------------------------------------

namespace {

bool cellSolid(const HeightfieldShape& f, i32 x, i32 z) {
    if (x < 0 || z < 0 || x >= static_cast<i32>(f.columns) - 1 || z >= static_cast<i32>(f.rows) - 1) return false;
    return !f.holes || f.holes[static_cast<u32>(z) * (f.columns - 1) + static_cast<u32>(x)] == 0;
}

} // namespace

bool heightfieldSurface(const HeightfieldShape& f, f32 x, f32 z, f32& height, Vec3& normal) {
    if (f.columns < 2 || f.rows < 2) return false;
    const f32 gx = x / f.spacing, gz = z / f.spacing;
    if (!(gx >= 0.0f && gz >= 0.0f && gx <= static_cast<f32>(f.columns - 1) && gz <= static_cast<f32>(f.rows - 1))) return false;
    const u32 cx = min(static_cast<u32>(gx), f.columns - 2), cz = min(static_cast<u32>(gz), f.rows - 2);
    if (!cellSolid(f, static_cast<i32>(cx), static_cast<i32>(cz))) return false;
    const f32 fx = gx - static_cast<f32>(cx), fz = gz - static_cast<f32>(cz);
    const f32* row = f.heights + cz * f.columns + cx;
    const f32 h00 = row[0], h10 = row[1], h01 = row[f.columns], h11 = row[f.columns + 1];
    const f32 dx = fx >= fz ? h10 - h00 : h11 - h01;
    const f32 dz = fx >= fz ? h11 - h10 : h01 - h00;
    height = h00 + fx * dx + fz * dz;
    normal = normalize(Vec3{-dx, f.spacing, -dz});
    return true;
}

void heightfieldTriangles(const HeightfieldShape& f, const Aabb& box, FunctionRef<void(const Vec3 (&corners)[3], u8 activeEdges)> visit) {
    if (f.columns < 2 || f.rows < 2 || box.min.y > f.maxHeight || box.max.y < f.minHeight) return;
    const f32 inverse = 1.0f / f.spacing;
    const f32 lastX = static_cast<f32>(f.columns - 2), lastZ = static_cast<f32>(f.rows - 2);
    if (box.max.x < 0.0f || box.max.z < 0.0f || box.min.x * inverse > lastX + 1.0f || box.min.z * inverse > lastZ + 1.0f) return;
    const i32 x0 = static_cast<i32>(clamp(floor(box.min.x * inverse), 0.0f, lastX)), x1 = static_cast<i32>(clamp(floor(box.max.x * inverse), 0.0f, lastX));
    const i32 z0 = static_cast<i32>(clamp(floor(box.min.z * inverse), 0.0f, lastZ)), z1 = static_cast<i32>(clamp(floor(box.max.z * inverse), 0.0f, lastZ));
    auto at = [&](i32 x, i32 z) {
        return Vec3{static_cast<f32>(x) * f.spacing, f.heights[static_cast<u32>(z) * f.columns + static_cast<u32>(x)], static_cast<f32>(z) * f.spacing};
    };
    // Convex by more than about 2 degrees: the neighbor's far corner is below this triangle's plane.
    auto convex = [&](Vec3 n, Vec3 onEdge, Vec3 opposite) { return dot(n, opposite - onEdge) < -0.04f * f.spacing; };
    for (i32 z = z0; z <= z1; ++z) {
        for (i32 x = x0; x <= x1; ++x) {
            if (!cellSolid(f, x, z)) continue;
            const Vec3 p00 = at(x, z), p10 = at(x + 1, z), p01 = at(x, z + 1), p11 = at(x + 1, z + 1);
            if (min(min(p00.y, p10.y), min(p01.y, p11.y)) > box.max.y || max(max(p00.y, p10.y), max(p01.y, p11.y)) < box.min.y) continue;
            const Vec3 first[3] = {p00, p11, p10};
            const Vec3 n0 = normalize(cross(p11 - p00, p10 - p00));
            u32 active = convex(n0, p00, p01) ? 1u : 0u;
            if (!cellSolid(f, x + 1, z) || convex(n0, p11, at(x + 2, z + 1))) active |= 2u;
            if (!cellSolid(f, x, z - 1) || convex(n0, p00, at(x, z - 1))) active |= 4u;
            visit(first, static_cast<u8>(active));
            const Vec3 second[3] = {p00, p01, p11};
            const Vec3 n1 = normalize(cross(p01 - p00, p11 - p00));
            active = convex(n1, p00, p10) ? 4u : 0u;
            if (!cellSolid(f, x - 1, z) || convex(n1, p00, at(x - 1, z))) active |= 1u;
            if (!cellSolid(f, x, z + 1) || convex(n1, p01, at(x + 1, z + 2))) active |= 2u;
            visit(second, static_cast<u8>(active));
        }
    }
}

// --- Any pair ---------------------------------------------------------------------------------------------

void ManifoldSet::add(const Manifold& manifold) {
    for (u32 i = 0; i < count; ++i) {
        Manifold& existing = items[i];
        if (dot(existing.normal, manifold.normal) < 0.995f) continue;
        ManifoldPoint points[2 * kMaxPoints];
        u32 total = existing.count;
        for (u32 k = 0; k < existing.count; ++k) points[k] = existing.points[k];
        for (u32 k = 0; k < manifold.count; ++k) {
            bool duplicate = false;
            for (u32 j = 0; j < existing.count && !duplicate; ++j) {
                if (distanceSquared(existing.points[j].position, manifold.points[k].position) < 1e-6f) {
                    duplicate = true;
                    points[j].separation = min(points[j].separation, manifold.points[k].separation);
                }
            }
            if (!duplicate) points[total++] = manifold.points[k];
        }
        const Vec3 normal = manifold.depth() > existing.depth() + 1e-4f ? manifold.normal : existing.normal;
        reduce(points, total, normal, existing);
        return;
    }
    if (count < kMaxManifolds) {
        items[count++] = manifold;
        return;
    }
    u32 shallowest = 0;
    for (u32 i = 1; i < count; ++i) {
        if (items[i].depth() < items[shallowest].depth()) shallowest = i;
    }
    if (manifold.depth() > items[shallowest].depth()) items[shallowest] = manifold;
}

namespace {

// Everything is computed relative to `origin`, near the shapes, for precision far from the world's origin.
void collideRelative(const Shape& a, const Pose& poseA, const Shape& b, const Pose& poseB, f32 margin, bool flip, ManifoldSet& out);

void addTriangle(const Vec3 (&local)[3], const Pose& pose, u8 activeEdges, const Convex& other, f32 margin, bool flip, ManifoldSet& out) {
    const Convex triangle(pose.toWorld(local[0]), pose.toWorld(local[1]), pose.toWorld(local[2]));
    Manifold m;
    if (!collideTriangle(triangle, activeEdges, other, margin, m)) return;
    if (flip) m.normal = -m.normal;
    out.add(m);
}

// `a` is a mesh, heightfield or compound.
void collideConcave(const Shape& a, const Pose& poseA, const Shape& b, const Pose& poseB, f32 margin, bool flip, ManifoldSet& out) {
    const Aabb box = b.bounds(inverse(poseA) * poseB).inflated(margin);
    if (a.type == Shape::Type::Compound) {
        const Span<const CompoundData::Child> children = a.compound->children();
        auto visit = [&](u32 child) { collideRelative(children[child].shape, poseA * children[child].pose, b, poseB, margin, flip, out); };
        a.compound->bvh().query(box, visit);
        return;
    }
    if (!b.convex()) return;
    const Convex other(b, poseB);
    if (a.type == Shape::Type::TriangleMesh) {
        auto visit = [&](u32 t) {
            Vec3 corners[3];
            a.mesh->triangle(t, corners);
            addTriangle(corners, poseA, a.mesh->activeEdges(t), other, margin, flip, out);
        };
        a.mesh->bvh().query(box, visit);
        return;
    }
    // Below the ground: push straight out along the surface normal.
    const Vec3 center = poseA.toLocal(other.center);
    f32 height;
    Vec3 normal;
    if (heightfieldSurface(a.heightfield, center.x, center.z, height, normal) && center.y < height) {
        Manifold m;
        if (planeContact(poseA.toWorld(Vec3{center.x, height, center.z}), poseA.rotation.rotate(normal), other, margin, m)) {
            if (flip) m.normal = -m.normal;
            out.add(m);
        }
        return;
    }
    auto visit = [&](const Vec3(&corners)[3], u8 active) { addTriangle(corners, poseA, active, other, margin, flip, out); };
    heightfieldTriangles(a.heightfield, box, visit);
}

void collideRelative(const Shape& a, const Pose& poseA, const Shape& b, const Pose& poseB, f32 margin, bool flip, ManifoldSet& out) {
    if (a.convex() && b.convex()) {
        Manifold m;
        if (!collideConvex(Convex(a, poseA), Convex(b, poseB), margin, m)) return;
        if (flip) m.normal = -m.normal;
        out.add(m);
        return;
    }
    // The compound first, so that its children meet a mesh one by one.
    if (a.convex() || (b.type == Shape::Type::Compound && a.type != Shape::Type::Compound)) {
        collideConcave(b, poseB, a, poseA, margin, !flip, out);
    } else {
        collideConcave(a, poseA, b, poseB, margin, flip, out);
    }
}

} // namespace

void collide(const Shape& a, const Pose& poseA, const Shape& b, const Pose& poseB, f32 margin, ManifoldSet& out) {
    // The center of the smaller (movable) shape is a good local origin.
    const Vec3 origin = b.type == Shape::Type::Heightfield || b.type == Shape::Type::TriangleMesh ? poseA.position : poseB.position;
    const u32 first = out.count;
    collideRelative(a, Pose{poseA.position - origin, poseA.rotation}, b, Pose{poseB.position - origin, poseB.rotation}, margin, false, out);
    for (u32 i = first; i < out.count; ++i) {
        for (u32 k = 0; k < out.items[i].count; ++k) out.items[i].points[k].position += origin;
    }
}

} // namespace nt::physics::collision
