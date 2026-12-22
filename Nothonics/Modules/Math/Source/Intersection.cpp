#include <Nothonics/Math/Intersection.h>

// Most algorithms follow Christer Ericson, "Real-Time Collision Detection" (2005).
namespace nt {
namespace {

constexpr f32 kParallelEpsilon = 1e-8f;

// Slab test against a box centered at the origin, for a ray already in the box's frame.
bool raycastCentered(Vec3 origin, Vec3 direction, Vec3 halfExtents, f32& t) {
    f32 tMin = 0.0f;
    f32 tMax = kMaxF32;
    for (u32 axis = 0; axis < 3; ++axis) {
        const f32 o = origin[axis];
        const f32 d = direction[axis];
        const f32 e = halfExtents[axis];
        if (abs(d) < kParallelEpsilon) {
            if (o < -e || o > e) {
                return false;
            }
            continue;
        }
        const f32 inverse = 1.0f / d;
        f32 t1 = (-e - o) * inverse;
        f32 t2 = (e - o) * inverse;
        if (t1 > t2) {
            const f32 swap = t1;
            t1 = t2;
            t2 = swap;
        }
        tMin = max(tMin, t1);
        tMax = min(tMax, t2);
        if (tMin > tMax) {
            return false;
        }
    }
    t = tMin;
    return true;
}

// Projects the triangle (relative to the box center) and the box onto `axis`; true if separated.
bool separatedOnAxis(Vec3 axis, Vec3 v0, Vec3 v1, Vec3 v2, Vec3 halfExtents) {
    const f32 p0 = dot(v0, axis);
    const f32 p1 = dot(v1, axis);
    const f32 p2 = dot(v2, axis);
    const f32 r = dot(halfExtents, abs(axis));
    return min(p0, min(p1, p2)) > r || max(p0, max(p1, p2)) < -r;
}

} // namespace

// --- Primitive members -------------------------------------------------------------------------

Aabb Aabb::transformed(const Mat3x4& m) const {
    const Vec3 c = m.transformPoint(center());
    const Vec3 e = halfExtents();
    Vec3 extents;
    for (u32 r = 0; r < 3; ++r) {
        extents[r] = dot(abs(m.rows[r].xyz()), e);
    }
    return fromCenterExtents(c, extents);
}

Aabb Obb::bounds() const {
    Vec3 extents;
    for (u32 r = 0; r < 3; ++r) {
        extents[r] = dot(abs(axes.row(r)), halfExtents);
    }
    return Aabb::fromCenterExtents(center, extents);
}

Vec3 Triangle::barycentric(Vec3 p) const {
    const Vec3 v0 = b - a;
    const Vec3 v1 = c - a;
    const Vec3 v2 = p - a;
    const f32 d00 = dot(v0, v0);
    const f32 d01 = dot(v0, v1);
    const f32 d11 = dot(v1, v1);
    const f32 d20 = dot(v2, v0);
    const f32 d21 = dot(v2, v1);
    const f32 inverseDenominator = 1.0f / (d00 * d11 - d01 * d01);
    const f32 v = (d11 * d20 - d01 * d21) * inverseDenominator;
    const f32 w = (d00 * d21 - d01 * d20) * inverseDenominator;
    return {1.0f - v - w, v, w};
}

Frustum Frustum::fromMatrix(const Mat4& m) {
    // Gribb-Hartmann: each clip-space inequality is a plane in world space. Clip space here:
    // -w <= x <= w, -w <= y <= w, 0 <= z <= w, with z = w at the near plane (reversed-Z).
    const Vec4 r0 = m.row(0);
    const Vec4 r1 = m.row(1);
    const Vec4 r2 = m.row(2);
    const Vec4 r3 = m.row(3);
    const Vec4 equations[PlaneCount] = {r3 + r0, r3 - r0, r3 + r1, r3 - r1, r3 - r2, r2};

    Frustum frustum;
    for (u32 i = 0; i < PlaneCount; ++i) {
        const Vec4 e = equations[i];
        const f32 len = length(e.xyz());
        if (len < 1e-20f) {
            frustum.planes[i] = {{0, 0, 0}, -kMaxF32}; // degenerate (infinite far): accepts everything
        } else {
            frustum.planes[i] = {e.xyz() / len, -e.w / len};
        }
    }
    return frustum;
}

// --- Raycasts ------------------------------------------------------------------------------------

bool raycast(const Ray& ray, const Plane& plane, f32& t) {
    const f32 denominator = dot(plane.normal, ray.direction);
    if (abs(denominator) < kParallelEpsilon) {
        return false;
    }
    const f32 hit = (plane.distance - dot(plane.normal, ray.origin)) / denominator;
    if (hit < 0.0f) {
        return false;
    }
    t = hit;
    return true;
}

bool raycast(const Ray& ray, const Sphere& sphere, f32& t) {
    const Vec3 m = ray.origin - sphere.center;
    const f32 b = dot(m, ray.direction);
    const f32 c = dot(m, m) - sphere.radius * sphere.radius;
    if (c > 0.0f && b > 0.0f) {
        return false; // outside and pointing away
    }
    const f32 discriminant = b * b - c;
    if (discriminant < 0.0f) {
        return false;
    }
    t = max(-b - sqrt(discriminant), 0.0f);
    return true;
}

bool raycast(const Ray& ray, const Aabb& box, f32& t) {
    const Vec3 center = box.center();
    return raycastCentered(ray.origin - center, ray.direction, box.halfExtents(), t);
}

bool raycast(const Ray& ray, const Obb& box, f32& t) {
    const Vec3 localDirection{dot(ray.direction, box.axes.columns[0]), dot(ray.direction, box.axes.columns[1]),
                              dot(ray.direction, box.axes.columns[2])};
    return raycastCentered(box.toLocal(ray.origin), localDirection, box.halfExtents, t);
}

bool raycast(const Ray& ray, const Capsule& capsule, f32& t) {
    const f32 r2 = capsule.radius * capsule.radius;
    if (distanceSquared(capsule.segment(), ray.origin) <= r2) {
        t = 0.0f;
        return true;
    }

    // The capsule is the union of a finite cylinder and two end spheres; with the origin outside
    // all of them, the first hit on the union is the nearest of the individual first hits.
    f32 best = kMaxF32;
    const Vec3 ba = capsule.b - capsule.a;
    const Vec3 oa = ray.origin - capsule.a;
    const f32 baba = dot(ba, ba);
    const f32 bard = dot(ba, ray.direction);
    const f32 baoa = dot(ba, oa);
    const f32 a = baba - bard * bard;
    if (a > kParallelEpsilon * baba) {
        const f32 b = baba * dot(ray.direction, oa) - baoa * bard;
        const f32 c = baba * dot(oa, oa) - baoa * baoa - r2 * baba;
        const f32 h = b * b - a * c;
        if (h >= 0.0f) {
            const f32 hit = (-b - sqrt(h)) / a;
            const f32 y = baoa + hit * bard; // position along the axis, scaled by |ba|
            if (hit >= 0.0f && y >= 0.0f && y <= baba) {
                best = hit;
            }
        }
    }
    f32 hit;
    if (raycast(ray, Sphere{capsule.a, capsule.radius}, hit)) {
        best = min(best, hit);
    }
    if (raycast(ray, Sphere{capsule.b, capsule.radius}, hit)) {
        best = min(best, hit);
    }
    if (best == kMaxF32) {
        return false;
    }
    t = best;
    return true;
}

bool raycast(const Ray& ray, const Triangle& triangle, f32& t, f32& u, f32& v) {
    const Vec3 e1 = triangle.b - triangle.a;
    const Vec3 e2 = triangle.c - triangle.a;
    const Vec3 p = cross(ray.direction, e2);
    const f32 determinant = dot(e1, p);
    if (abs(determinant) < kParallelEpsilon) {
        return false;
    }
    const f32 inverse = 1.0f / determinant;
    const Vec3 s = ray.origin - triangle.a;
    const f32 hitU = dot(s, p) * inverse;
    if (hitU < 0.0f || hitU > 1.0f) {
        return false;
    }
    const Vec3 q = cross(s, e1);
    const f32 hitV = dot(ray.direction, q) * inverse;
    if (hitV < 0.0f || hitU + hitV > 1.0f) {
        return false;
    }
    const f32 hitT = dot(e2, q) * inverse;
    if (hitT < 0.0f) {
        return false;
    }
    t = hitT;
    u = hitU;
    v = hitV;
    return true;
}

// --- Overlaps ------------------------------------------------------------------------------------

bool overlaps(const Sphere& a, const Sphere& b) {
    const f32 r = a.radius + b.radius;
    return distanceSquared(a.center, b.center) <= r * r;
}

bool overlaps(const Aabb& a, const Aabb& b) {
    return a.min.x <= b.max.x && a.max.x >= b.min.x && a.min.y <= b.max.y && a.max.y >= b.min.y && a.min.z <= b.max.z &&
           a.max.z >= b.min.z;
}

bool overlaps(const Sphere& sphere, const Aabb& box) { return distanceSquared(box, sphere.center) <= sphere.radius * sphere.radius; }
bool overlaps(const Sphere& sphere, const Obb& box) { return distanceSquared(box, sphere.center) <= sphere.radius * sphere.radius; }
bool overlaps(const Sphere& sphere, const Plane& plane) { return abs(plane.signedDistance(sphere.center)) <= sphere.radius; }

bool overlaps(const Sphere& sphere, const Capsule& capsule) {
    const f32 r = sphere.radius + capsule.radius;
    return distanceSquared(capsule.segment(), sphere.center) <= r * r;
}

bool overlaps(const Sphere& sphere, const Triangle& triangle) {
    return distanceSquared(triangle, sphere.center) <= sphere.radius * sphere.radius;
}

bool overlaps(const Aabb& box, const Plane& plane) {
    const f32 r = dot(box.halfExtents(), abs(plane.normal));
    return abs(plane.signedDistance(box.center())) <= r;
}

bool overlaps(const Aabb& box, const Triangle& triangle) {
    // Akenine-Moller separating axis test: 3 box axes, the triangle normal and 9 edge crosses.
    const Vec3 c = box.center();
    const Vec3 e = box.halfExtents();
    const Vec3 v0 = triangle.a - c;
    const Vec3 v1 = triangle.b - c;
    const Vec3 v2 = triangle.c - c;

    for (u32 axis = 0; axis < 3; ++axis) {
        if (min(v0[axis], min(v1[axis], v2[axis])) > e[axis] || max(v0[axis], max(v1[axis], v2[axis])) < -e[axis]) {
            return false;
        }
    }

    const Vec3 edges[3] = {v1 - v0, v2 - v1, v0 - v2};
    const Vec3 normal = cross(edges[0], edges[1]);
    if (abs(dot(normal, v0)) > dot(e, abs(normal))) {
        return false;
    }

    const Vec3 boxAxes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (const Vec3& u : boxAxes) {
        for (const Vec3& f : edges) {
            if (separatedOnAxis(cross(u, f), v0, v1, v2, e)) {
                return false;
            }
        }
    }
    return true;
}

bool overlaps(const Obb& a, const Obb& b) {
    // Separating axis test over 15 axes. The epsilon keeps near-parallel edge pairs (whose cross
    // product is nearly zero) from producing false separations.
    constexpr f32 kEpsilon = 1e-6f;
    f32 rotation[3][3];
    f32 absRotation[3][3];
    for (u32 i = 0; i < 3; ++i) {
        for (u32 j = 0; j < 3; ++j) {
            rotation[i][j] = dot(a.axes.columns[i], b.axes.columns[j]);
            absRotation[i][j] = abs(rotation[i][j]) + kEpsilon;
        }
    }
    const Vec3 offset = b.center - a.center;
    const f32 t[3] = {dot(offset, a.axes.columns[0]), dot(offset, a.axes.columns[1]), dot(offset, a.axes.columns[2])};
    const Vec3& ea = a.halfExtents;
    const Vec3& eb = b.halfExtents;

    for (u32 i = 0; i < 3; ++i) { // a's axes
        const f32 ra = ea[i];
        const f32 rb = eb[0] * absRotation[i][0] + eb[1] * absRotation[i][1] + eb[2] * absRotation[i][2];
        if (abs(t[i]) > ra + rb) {
            return false;
        }
    }
    for (u32 j = 0; j < 3; ++j) { // b's axes
        const f32 ra = ea[0] * absRotation[0][j] + ea[1] * absRotation[1][j] + ea[2] * absRotation[2][j];
        const f32 rb = eb[j];
        if (abs(t[0] * rotation[0][j] + t[1] * rotation[1][j] + t[2] * rotation[2][j]) > ra + rb) {
            return false;
        }
    }
    // Cross products a_i x b_j. With (i, i1, i2) and (j, j1, j2) cyclic:
    //   ra = ea[i1] |R[i2][j]| + ea[i2] |R[i1][j]|
    //   rb = eb[j1] |R[i][j2]| + eb[j2] |R[i][j1]|
    //   distance = |t[i2] R[i1][j] - t[i1] R[i2][j]|
    for (u32 i = 0; i < 3; ++i) {
        const u32 i1 = (i + 1) % 3;
        const u32 i2 = (i + 2) % 3;
        for (u32 j = 0; j < 3; ++j) {
            const u32 j1 = (j + 1) % 3;
            const u32 j2 = (j + 2) % 3;
            const f32 ra = ea[i1] * absRotation[i2][j] + ea[i2] * absRotation[i1][j];
            const f32 rb = eb[j1] * absRotation[i][j2] + eb[j2] * absRotation[i][j1];
            if (abs(t[i2] * rotation[i1][j] - t[i1] * rotation[i2][j]) > ra + rb) {
                return false;
            }
        }
    }
    return true;
}

bool overlaps(const Capsule& a, const Capsule& b) {
    const f32 r = a.radius + b.radius;
    return distanceSquared(a.segment(), b.segment()) <= r * r;
}

PlaneSide classify(const Plane& plane, Vec3 point) {
    const f32 d = plane.signedDistance(point);
    return d > 0.0f ? PlaneSide::Front : (d < 0.0f ? PlaneSide::Back : PlaneSide::Straddling);
}

PlaneSide classify(const Plane& plane, const Sphere& sphere) {
    const f32 d = plane.signedDistance(sphere.center);
    return d > sphere.radius ? PlaneSide::Front : (d < -sphere.radius ? PlaneSide::Back : PlaneSide::Straddling);
}

PlaneSide classify(const Plane& plane, const Aabb& box) {
    const f32 r = dot(box.halfExtents(), abs(plane.normal));
    const f32 d = plane.signedDistance(box.center());
    return d > r ? PlaneSide::Front : (d < -r ? PlaneSide::Back : PlaneSide::Straddling);
}

Containment classify(const Frustum& frustum, const Sphere& sphere) {
    Containment result = Containment::Inside;
    for (const Plane& plane : frustum.planes) {
        const f32 d = plane.signedDistance(sphere.center);
        if (d < -sphere.radius) {
            return Containment::Outside;
        }
        if (d < sphere.radius) {
            result = Containment::Intersects;
        }
    }
    return result;
}

Containment classify(const Frustum& frustum, const Aabb& box) {
    const Vec3 center = box.center();
    const Vec3 extents = box.halfExtents();
    Containment result = Containment::Inside;
    for (const Plane& plane : frustum.planes) {
        const f32 d = plane.signedDistance(center);
        const f32 r = dot(extents, abs(plane.normal));
        if (d < -r) {
            return Containment::Outside;
        }
        if (d < r) {
            result = Containment::Intersects;
        }
    }
    return result;
}


// --- Closest points and distances --------------------------------------------------------------

Vec3 closestPoint(const Plane& plane, Vec3 p) { return plane.project(p); }

f32 closestParameter(const Segment& segment, Vec3 p) {
    const Vec3 ab = segment.b - segment.a;
    const f32 lengthSq = dot(ab, ab);
    if (lengthSq <= 0.0f) {
        return 0.0f;
    }
    return clamp(dot(p - segment.a, ab) / lengthSq, 0.0f, 1.0f);
}

Vec3 closestPoint(const Segment& segment, Vec3 p) { return segment.at(closestParameter(segment, p)); }

Vec3 closestPoint(const Sphere& sphere, Vec3 p) {
    const Vec3 d = p - sphere.center;
    const f32 lengthSq = dot(d, d);
    if (lengthSq <= sphere.radius * sphere.radius) {
        return p;
    }
    return sphere.center + d * (sphere.radius / sqrt(lengthSq));
}

Vec3 closestPoint(const Aabb& box, Vec3 p) { return min(max(p, box.min), box.max); }

Vec3 closestPoint(const Obb& box, Vec3 p) {
    const Vec3 local = box.toLocal(p);
    return box.toWorld(min(max(local, -box.halfExtents), box.halfExtents));
}

Vec3 closestPoint(const Triangle& triangle, Vec3 p) {
    // Voronoi-region walk: vertex regions, then edge regions, then the face.
    const Vec3 a = triangle.a;
    const Vec3 b = triangle.b;
    const Vec3 c = triangle.c;
    const Vec3 ab = b - a;
    const Vec3 ac = c - a;
    const Vec3 ap = p - a;
    const f32 d1 = dot(ab, ap);
    const f32 d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        return a;
    }
    const Vec3 bp = p - b;
    const f32 d3 = dot(ab, bp);
    const f32 d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        return b;
    }
    const f32 vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        return a + ab * (d1 / (d1 - d3));
    }
    const Vec3 cp = p - c;
    const f32 d5 = dot(ab, cp);
    const f32 d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        return c;
    }
    const f32 vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        return a + ac * (d2 / (d2 - d6));
    }
    const f32 va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    const f32 inverse = 1.0f / (va + vb + vc);
    return a + ab * (vb * inverse) + ac * (vc * inverse);
}

f32 closestPoints(const Segment& segA, const Segment& segB, f32& s, f32& t, Vec3& c1, Vec3& c2) {
    constexpr f32 kEpsilon = 1e-12f;
    const Vec3 d1 = segA.b - segA.a;
    const Vec3 d2 = segB.b - segB.a;
    const Vec3 r = segA.a - segB.a;
    const f32 a = dot(d1, d1);
    const f32 e = dot(d2, d2);
    const f32 f = dot(d2, r);

    if (a <= kEpsilon && e <= kEpsilon) { // both degenerate to points
        s = t = 0.0f;
    } else if (a <= kEpsilon) {
        s = 0.0f;
        t = clamp(f / e, 0.0f, 1.0f);
    } else {
        const f32 c = dot(d1, r);
        if (e <= kEpsilon) {
            t = 0.0f;
            s = clamp(-c / a, 0.0f, 1.0f);
        } else {
            const f32 b = dot(d1, d2);
            const f32 denominator = a * e - b * b;
            s = denominator != 0.0f ? clamp((b * f - c * e) / denominator, 0.0f, 1.0f) : 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = clamp(-c / a, 0.0f, 1.0f);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = clamp((b - c) / a, 0.0f, 1.0f);
            }
        }
    }
    c1 = segA.a + d1 * s;
    c2 = segB.a + d2 * t;
    return distanceSquared(c1, c2);
}

f32 distanceSquared(const Segment& segment, Vec3 p) { return nt::distanceSquared(closestPoint(segment, p), p); }
f32 distanceSquared(const Aabb& box, Vec3 p) { return nt::distanceSquared(closestPoint(box, p), p); }
f32 distanceSquared(const Obb& box, Vec3 p) { return nt::distanceSquared(closestPoint(box, p), p); }
f32 distanceSquared(const Triangle& triangle, Vec3 p) { return nt::distanceSquared(closestPoint(triangle, p), p); }

f32 distanceSquared(const Segment& a, const Segment& b) {
    f32 s, t;
    Vec3 c1, c2;
    return closestPoints(a, b, s, t, c1, c2);
}

} // namespace nt
