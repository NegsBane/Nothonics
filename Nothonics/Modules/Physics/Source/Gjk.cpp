#include "Collision.h"

namespace nt::physics::collision {

namespace {

// Reduces the simplex to the feature closest to the origin and returns that closest point, with its
// barycentric coordinates. A tetrahedron around the origin stays whole (count 4).
Vec3 closestOnSegment(SimplexVertex* s, u32& count, f32* bary) {
    const Vec3 a = s[0].w, ab = s[1].w - a;
    const f32 denominator = dot(ab, ab);
    const f32 t = denominator > 0.0f ? -dot(a, ab) / denominator : 0.0f;
    if (t <= 0.0f) {
        count = 1;
        bary[0] = 1.0f;
        return a;
    }
    if (t >= 1.0f) {
        s[0] = s[1];
        count = 1;
        bary[0] = 1.0f;
        return s[0].w;
    }
    bary[0] = 1.0f - t;
    bary[1] = t;
    return a + ab * t;
}

Vec3 closestOnTriangle(SimplexVertex* s, u32& count, f32* bary) {
    const Vec3 a = s[0].w, b = s[1].w, c = s[2].w;
    const Vec3 ab = b - a, ac = c - a;
    auto edge = [&](u32 i, u32 j) {
        const SimplexVertex p = s[i], q = s[j];
        s[0] = p;
        s[1] = q;
        count = 2;
        return closestOnSegment(s, count, bary);
    };
    const f32 d1 = -dot(ab, a), d2 = -dot(ac, a);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        count = 1;
        bary[0] = 1.0f;
        return a;
    }
    const f32 d3 = -dot(ab, b), d4 = -dot(ac, b);
    if (d3 >= 0.0f && d4 <= d3) {
        s[0] = s[1];
        count = 1;
        bary[0] = 1.0f;
        return b;
    }
    const f32 vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) return edge(0, 1);
    const f32 d5 = -dot(ab, c), d6 = -dot(ac, c);
    if (d6 >= 0.0f && d5 <= d6) {
        s[0] = s[2];
        count = 1;
        bary[0] = 1.0f;
        return c;
    }
    const f32 vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) return edge(0, 2);
    const f32 va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) return edge(1, 2);
    // Inside: projecting on the normal is more accurate than summing the weighted corners.
    const f32 inverse = 1.0f / (va + vb + vc);
    bary[1] = vb * inverse;
    bary[2] = vc * inverse;
    bary[0] = 1.0f - bary[1] - bary[2];
    const Vec3 n = cross(ab, ac);
    return n * (dot(n, a) / dot(n, n));
}

Vec3 closestOnSimplex(SimplexVertex* s, u32& count, f32* bary) {
    if (count == 1) {
        bary[0] = 1.0f;
        return s[0].w;
    }
    if (count == 2) return closestOnSegment(s, count, bary);
    if (count == 3) return closestOnTriangle(s, count, bary);
    constexpr u8 kFaces[4][4] = {{0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 3, 1}, {1, 2, 3, 0}}; // the corners, and the vertex opposite
    f32 best = kMaxF32, extent = 0.0f;
    for (u32 i = 1; i < 4; ++i) extent = max(extent, distanceSquared(s[i].w, s[0].w));
    Vec3 closest{};
    SimplexVertex kept[3];
    f32 keptBary[3] = {};
    u32 keptCount = 0;
    for (const u8(&f)[4] : kFaces) {
        const Vec3 a = s[f[0]].w;
        const Vec3 n = cross(s[f[1]].w - a, s[f[2]].w - a);
        const f32 opposite = dot(n, s[f[3]].w - a), origin = -dot(n, a);
        // Skip the face when the origin is on the inner side. The sides of a nearly flat tetrahedron are
        // not reliable: check all its faces.
        const bool flat = opposite * opposite < 1e-8f * dot(n, n) * extent;
        if (!flat && origin * opposite > 0.0f) continue;
        SimplexVertex face[3] = {s[f[0]], s[f[1]], s[f[2]]};
        f32 b[3];
        u32 n3 = 3;
        const Vec3 p = closestOnTriangle(face, n3, b);
        const f32 d = dot(p, p);
        if (d >= best) continue;
        best = d;
        closest = p;
        keptCount = n3;
        for (u32 i = 0; i < n3; ++i) {
            kept[i] = face[i];
            keptBary[i] = b[i];
        }
    }
    if (keptCount == 0) return {}; // the origin is inside
    for (u32 i = 0; i < keptCount; ++i) {
        s[i] = kept[i];
        bary[i] = keptBary[i];
    }
    count = keptCount;
    return closest;
}

SimplexVertex supportVertex(const Convex& a, const Convex& b, Vec3 offsetB, Vec3 direction) {
    SimplexVertex v;
    v.a = a.points[a.support(direction)];
    v.b = b.points[b.support(-direction)] + offsetB;
    v.w = v.a - v.b;
    return v;
}

} // namespace

void gjk(const Convex& a, const Convex& b, Vec3 offsetB, f32 maxDistance, GjkResult& out) {
    SimplexVertex* s = out.simplex;
    f32 bary[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    out.count = 1;
    out.overlap = false;
    const Vec3 initial = b.center + offsetB - a.center;
    s[0] = supportVertex(a, b, offsetB, dot(initial, initial) > 0.0f ? initial : Vec3{1, 0, 0});
    Vec3 v = s[0].w;
    f32 scale = dot(v, v);
    for (u32 iteration = 0; iteration < 48; ++iteration) {
        const f32 vv = dot(v, v);
        if (vv <= 1e-12f * scale || vv < 1e-16f) {
            out.overlap = true;
            break;
        }
        const SimplexVertex w = supportVertex(a, b, offsetB, -v);
        const f32 vw = dot(v, w.w);
        if (vw > 0.0f && vw * vw > vv * maxDistance * maxDistance) {
            out.distance = kMaxF32;
            return;
        }
        if (vv - vw <= 1e-6f * vv) break; // no closer support point
        bool repeated = false;
        for (u32 i = 0; i < out.count; ++i) repeated |= s[i].w == w.w;
        if (repeated) break;
        scale = max(scale, dot(w.w, w.w));
        const u32 previousCount = out.count;
        SimplexVertex previous[4];
        f32 previousBary[4];
        for (u32 i = 0; i < previousCount; ++i) {
            previous[i] = s[i];
            previousBary[i] = bary[i];
        }
        s[out.count++] = w;
        const Vec3 next = closestOnSimplex(s, out.count, bary);
        if (out.count == 4) {
            out.overlap = true;
            break;
        }
        if (dot(next, next) >= vv) { // no progress (rounding): the previous answer stands
            out.count = previousCount;
            for (u32 i = 0; i < previousCount; ++i) {
                s[i] = previous[i];
                bary[i] = previousBary[i];
            }
            break;
        }
        v = next;
    }
    if (out.overlap) {
        out.distance = 0.0f;
        out.a = s[0].a;
        out.b = s[0].b;
        return;
    }
    out.distance = length(v);
    out.a = {};
    for (u32 i = 0; i < out.count; ++i) out.a += s[i].a * bary[i];
    out.b = out.a - v; // keeps b - a exactly along the separation
}

bool epa(const Convex& a, const Convex& b, Vec3 offsetB, const GjkResult& start, EpaResult& out) {
    constexpr u32 kMaxVertices = 48;
    constexpr u32 kMaxFaces = 2 * kMaxVertices;
    struct Face {
        Vec3 normal;
        f32 distance;
        u8 v[3];
    };
    SimplexVertex vertices[kMaxVertices];
    Face faces[kMaxFaces];
    u32 vertexCount = start.count, faceCount = 0;
    f32 scale = 1e-12f;
    for (u32 i = 0; i < start.count; ++i) {
        vertices[i] = start.simplex[i];
        scale = max(scale, dot(vertices[i].w, vertices[i].w));
    }
    // Grow the simplex to a tetrahedron.
    constexpr Vec3 kAxes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    if (vertexCount == 1) {
        for (const Vec3& axis : kAxes) {
            const SimplexVertex v = supportVertex(a, b, offsetB, axis);
            if (distanceSquared(v.w, vertices[0].w) > 1e-8f * max(scale, dot(v.w, v.w))) {
                vertices[vertexCount++] = v;
                scale = max(scale, dot(v.w, v.w));
                break;
            }
        }
        if (vertexCount < 2) return false;
    }
    if (vertexCount == 2) {
        const Vec3 line = normalize(vertices[1].w - vertices[0].w);
        Vec3 t, u;
        orthonormalBasis(line, t, u);
        const Vec3 directions[4] = {t, u, -t, -u};
        for (const Vec3& d : directions) {
            const SimplexVertex v = supportVertex(a, b, offsetB, d);
            const Vec3 r = v.w - vertices[0].w;
            if (lengthSquared(r - line * dot(r, line)) > 1e-8f * scale) {
                vertices[vertexCount++] = v;
                break;
            }
        }
        if (vertexCount < 3) return false;
    }
    if (vertexCount == 3) {
        const Vec3 n = normalize(cross(vertices[1].w - vertices[0].w, vertices[2].w - vertices[0].w));
        const Vec3 directions[2] = {n, -n};
        for (const Vec3& d : directions) {
            const SimplexVertex v = supportVertex(a, b, offsetB, d);
            if (abs(dot(v.w - vertices[0].w, n)) > 1e-4f * sqrt(scale)) {
                vertices[vertexCount++] = v;
                break;
            }
        }
        if (vertexCount < 4) return false;
    }
    if (dot(cross(vertices[1].w - vertices[0].w, vertices[2].w - vertices[0].w), vertices[3].w - vertices[0].w) > 0.0f) {
        const SimplexVertex t = vertices[1];
        vertices[1] = vertices[2];
        vertices[2] = t;
    }
    auto addFace = [&](u32 i, u32 j, u32 k) {
        const Vec3 p = vertices[i].w;
        const Vec3 n = cross(vertices[j].w - p, vertices[k].w - p);
        const f32 l = length(n);
        if (faceCount == kMaxFaces) return false;
        Face& f = faces[faceCount++];
        f.v[0] = static_cast<u8>(i);
        f.v[1] = static_cast<u8>(j);
        f.v[2] = static_cast<u8>(k);
        // Slivers stay for the topology but are never the closest face.
        f.normal = l > 1e-12f * scale ? n / l : Vec3{};
        f.distance = l > 1e-12f * scale ? max(dot(f.normal, p), 0.0f) : kMaxF32;
        return true;
    };
    addFace(0, 1, 2);
    addFace(0, 3, 1);
    addFace(0, 2, 3);
    addFace(1, 3, 2);

    Face closest = faces[0];
    const f32 tolerance = 1e-5f * sqrt(scale) + 1e-6f;
    for (;;) {
        u32 index = 0;
        for (u32 i = 1; i < faceCount; ++i) {
            if (faces[i].distance < faces[index].distance) index = i;
        }
        closest = faces[index];
        if (closest.distance == kMaxF32) return false;
        if (vertexCount == kMaxVertices) break;
        const SimplexVertex w = supportVertex(a, b, offsetB, closest.normal);
        if (dot(w.w, closest.normal) - closest.distance <= tolerance) break;
        const u32 added = vertexCount++;
        vertices[added] = w;
        // Remove the faces the new vertex sees; their unshared edges are the horizon.
        u8 horizon[kMaxFaces][2];
        u32 horizonCount = 0;
        bool full = false;
        for (u32 i = 0; i < faceCount;) {
            const Face& f = faces[i];
            const bool sliver = f.distance == kMaxF32;
            if (i != index && (sliver || dot(f.normal, w.w - vertices[f.v[0]].w) <= 0.0f)) {
                ++i;
                continue;
            }
            for (u32 k = 0; k < 3; ++k) {
                const u8 p = f.v[k], q = f.v[(k + 1) % 3];
                bool shared = false;
                for (u32 h = 0; h < horizonCount; ++h) {
                    if (horizon[h][0] == q && horizon[h][1] == p) {
                        horizon[h][0] = horizon[horizonCount - 1][0];
                        horizon[h][1] = horizon[horizonCount - 1][1];
                        --horizonCount;
                        shared = true;
                        break;
                    }
                }
                if (shared) continue;
                if (horizonCount == kMaxFaces) {
                    full = true;
                    break;
                }
                horizon[horizonCount][0] = p;
                horizon[horizonCount][1] = q;
                ++horizonCount;
            }
            if (index == faceCount - 1) index = i; // the last face moves here
            else if (index == i) index = kMaxU32;
            faces[i] = faces[--faceCount];
        }
        for (u32 h = 0; h < horizonCount && !full; ++h) full = !addFace(horizon[h][0], horizon[h][1], added);
        if (full || faceCount == 0) break;
    }
    out.normal = closest.normal;
    out.depth = closest.distance;
    // Witness points: the origin's projection in the face's barycentric coordinates.
    const Vec3 p0 = vertices[closest.v[0]].w, p1 = vertices[closest.v[1]].w, p2 = vertices[closest.v[2]].w;
    const Vec3 bary = Triangle{p0, p1, p2}.barycentric(closest.normal * closest.distance);
    out.a = vertices[closest.v[0]].a * bary.x + vertices[closest.v[1]].a * bary.y + vertices[closest.v[2]].a * bary.z;
    out.b = vertices[closest.v[0]].b * bary.x + vertices[closest.v[1]].b * bary.y + vertices[closest.v[2]].b * bary.z;
    return true;
}

} // namespace nt::physics::collision
