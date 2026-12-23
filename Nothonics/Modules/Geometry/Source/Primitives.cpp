#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

namespace {

// A ring of a surface of revolution: radius 0 is a pole (one vertex).
struct ProfilePoint {
    f32 radius;
    f32 y;
    f32 v; // texture coordinate along the profile
    bool smoothBelow = true; // the band from this point to the next is smooth
};

// Revolves a profile (top to bottom) around Y. Caps close ends whose radius is not zero.
EditableMesh revolve(Span<const ProfilePoint> profile, u32 segments, bool capTop, bool capBottom) {
    EditableMesh m;
    segments = max(segments, 3u);
    Array<u32> ringStart; // first vertex of each ring (poles: one vertex)
    for (const ProfilePoint& p : profile) {
        ringStart.push(m.vertexCount());
        if (p.radius <= 0.0f) {
            m.addVertex(Vec3{0, p.y, 0});
            continue;
        }
        for (u32 i = 0; i < segments; ++i) {
            const f32 theta = kTwoPi * static_cast<f32>(i) / static_cast<f32>(segments);
            m.addVertex(Vec3{p.radius * cos(theta), p.y, -p.radius * sin(theta)});
        }
    }
    auto vertexAt = [&](u32 ring, u32 i) { return profile[ring].radius <= 0.0f ? ringStart[ring] : ringStart[ring] + i % segments; };
    for (u32 k = 0; k + 1 < profile.size(); ++k) {
        const ProfilePoint& a = profile[k];
        const ProfilePoint& b = profile[k + 1];
        for (u32 i = 0; i < segments; ++i) {
            const f32 u0 = static_cast<f32>(i) / static_cast<f32>(segments);
            const f32 u1 = static_cast<f32>(i + 1) / static_cast<f32>(segments);
            const f32 um = (u0 + u1) * 0.5f;
            if (a.radius <= 0.0f && b.radius <= 0.0f) continue;
            if (a.radius <= 0.0f) {
                const u32 v[3] = {vertexAt(k, 0), vertexAt(k + 1, i), vertexAt(k + 1, i + 1)};
                const Vec2 t[3] = {{um, a.v}, {u0, b.v}, {u1, b.v}};
                m.addFace(Span<const u32>(v, 3), Span<const Vec2>(t, 3), 0, a.smoothBelow);
            } else if (b.radius <= 0.0f) {
                const u32 v[3] = {vertexAt(k, i), vertexAt(k + 1, 0), vertexAt(k, i + 1)};
                const Vec2 t[3] = {{u0, a.v}, {um, b.v}, {u1, a.v}};
                m.addFace(Span<const u32>(v, 3), Span<const Vec2>(t, 3), 0, a.smoothBelow);
            } else {
                const u32 v[4] = {vertexAt(k, i), vertexAt(k + 1, i), vertexAt(k + 1, i + 1), vertexAt(k, i + 1)};
                const Vec2 t[4] = {{u0, a.v}, {u0, b.v}, {u1, b.v}, {u1, a.v}};
                m.addFace(Span<const u32>(v, 4), Span<const Vec2>(t, 4), 0, a.smoothBelow);
            }
        }
    }
    auto cap = [&](u32 ring, bool top) {
        Array<u32> v;
        Array<Vec2> t;
        for (u32 j = 0; j < segments; ++j) {
            const u32 i = top ? j : segments - 1 - j;
            const f32 theta = kTwoPi * static_cast<f32>(i) / static_cast<f32>(segments);
            v.push(vertexAt(ring, i));
            t.push(Vec2{0.5f + 0.5f * cos(theta), 0.5f + (top ? 0.5f : -0.5f) * sin(theta)});
        }
        m.addFace(v.span(), t.span(), 0, false);
    };
    if (capTop && profile[0].radius > 0.0f) cap(0, true);
    if (capBottom && profile[profile.size() - 1].radius > 0.0f) cap(profile.size() - 1, false);
    return m;
}

// Adds a grid of quads o + u*s + v*t (s, t in [0, 1]) facing cross(u, v), welding positions.
struct GridBuilder {
    EditableMesh& mesh;
    HashMap<u64, u32> welded;
    u32 vertex(Vec3 p) {
        u64 key = 1469598103934665603ull;
        const f32 c[3] = {p.x == 0.0f ? 0.0f : p.x, p.y == 0.0f ? 0.0f : p.y, p.z == 0.0f ? 0.0f : p.z};
        key = hash64(c, sizeof(c));
        if (const u32* found = welded.find(key)) return *found;
        const u32 v = mesh.addVertex(p);
        welded.set(key, v);
        return v;
    }
    void grid(Vec3 o, Vec3 u, Vec3 v, u32 nu, u32 nv, bool smooth) {
        // From the middle, so that grids that meet from opposite directions round the same way
        const Vec3 center = o + (u + v) * 0.5f;
        const auto at = [&](u32 i, u32 j) {
            const auto share = [](u32 k, u32 n) { return (2.0f * static_cast<f32>(k) - static_cast<f32>(n)) / (2.0f * static_cast<f32>(n)); };
            return vertex(center + u * share(i, nu) + v * share(j, nv));
        };
        for (u32 j = 0; j < nv; ++j) {
            for (u32 i = 0; i < nu; ++i) {
                const f32 s0 = static_cast<f32>(i) / static_cast<f32>(nu), s1 = static_cast<f32>(i + 1) / static_cast<f32>(nu);
                const f32 t0 = static_cast<f32>(j) / static_cast<f32>(nv), t1 = static_cast<f32>(j + 1) / static_cast<f32>(nv);
                const u32 q[4] = {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)};
                const Vec2 uv[4] = {{s0, 1.0f - t0}, {s1, 1.0f - t0}, {s1, 1.0f - t1}, {s0, 1.0f - t1}};
                mesh.addFace(Span<const u32>(q, 4), Span<const Vec2>(uv, 4), 0, smooth);
            }
        }
    }
};

} // namespace

EditableMesh makePlane(Vec2 size, u32 segmentsX, u32 segmentsZ) {
    EditableMesh m;
    GridBuilder b{m, {}};
    // u along +X, v along -Z: cross(u, v) = +Y.
    b.grid(Vec3{-size.x * 0.5f, 0, size.y * 0.5f}, Vec3{size.x, 0, 0}, Vec3{0, 0, -size.y}, max(segmentsX, 1u), max(segmentsZ, 1u), false);
    return m;
}

EditableMesh makeCube(Vec3 size, u32 segments) {
    EditableMesh m;
    GridBuilder b{m, {}};
    const Vec3 h = size * 0.5f;
    const u32 n = max(segments, 1u);
    // Each face: origin at a corner, u and v along the face with cross(u, v) outward.
    b.grid(Vec3{-h.x, -h.y, h.z}, Vec3{size.x, 0, 0}, Vec3{0, size.y, 0}, n, n, false);   // +Z
    b.grid(Vec3{h.x, -h.y, -h.z}, Vec3{-size.x, 0, 0}, Vec3{0, size.y, 0}, n, n, false);  // -Z
    b.grid(Vec3{h.x, -h.y, h.z}, Vec3{0, 0, -size.z}, Vec3{0, size.y, 0}, n, n, false);   // +X
    b.grid(Vec3{-h.x, -h.y, -h.z}, Vec3{0, 0, size.z}, Vec3{0, size.y, 0}, n, n, false);  // -X
    b.grid(Vec3{-h.x, h.y, h.z}, Vec3{size.x, 0, 0}, Vec3{0, 0, -size.z}, n, n, false);   // +Y
    b.grid(Vec3{-h.x, -h.y, -h.z}, Vec3{size.x, 0, 0}, Vec3{0, 0, size.z}, n, n, false);  // -Y
    return m;
}

EditableMesh makeUvSphere(f32 radius, u32 segments, u32 rings) {
    rings = max(rings, 2u);
    Array<ProfilePoint> profile;
    for (u32 r = 0; r <= rings; ++r) {
        const f32 phi = kPi * static_cast<f32>(r) / static_cast<f32>(rings);
        const f32 ringRadius = (r == 0 || r == rings) ? 0.0f : sin(phi) * radius;
        profile.push(ProfilePoint{ringRadius, cos(phi) * radius, 1.0f - static_cast<f32>(r) / static_cast<f32>(rings)});
    }
    return revolve(profile.span(), segments, false, false);
}

EditableMesh makeIcoSphere(f32 radius, u32 subdivisions) {
    const f32 t = (1.0f + sqrt(5.0f)) * 0.5f;
    Array<Vec3> points;
    const Vec3 base[12] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                           {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (const Vec3& p : base) points.push(normalize(p));
    Array<u32> tris;
    const u32 faces[60] = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                           3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (u32 i : faces) tris.push(i);
    for (u32 s = 0; s < subdivisions; ++s) {
        HashMap<u64, u32> midpoints;
        Array<u32> next;
        auto midpoint = [&](u32 a, u32 b) {
            const u64 key = detail::edgeKey(a, b);
            if (const u32* found = midpoints.find(key)) return *found;
            points.push(normalize((points[a] + points[b]) * 0.5f));
            midpoints.set(key, points.size() - 1);
            return points.size() - 1;
        };
        for (u32 i = 0; i + 2 < tris.size(); i += 3) {
            const u32 a = tris[i], b = tris[i + 1], c = tris[i + 2];
            const u32 ab = midpoint(a, b), bc = midpoint(b, c), ca = midpoint(c, a);
            next.pushAll(a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca);
        }
        tris = static_cast<Array<u32>&&>(next);
    }
    EditableMesh m;
    for (const Vec3& p : points) m.addVertex(p * radius);
    for (u32 i = 0; i + 2 < tris.size(); i += 3) {
        // Spherical UVs per corner, unwrapped across the seam within each face.
        Vec2 uv[3];
        for (u32 k = 0; k < 3; ++k) {
            const Vec3 p = points[tris[i + k]];
            uv[k] = Vec2{0.5f + atan2(-p.z, p.x) / kTwoPi, 0.5f + asin(clamp(p.y, -1.0f, 1.0f)) / kPi};
        }
        for (u32 k = 0; k < 3; ++k) {
            if (uv[k].x - uv[(k + 1) % 3].x > 0.5f) uv[(k + 1) % 3].x += 1.0f;
            if (uv[(k + 1) % 3].x - uv[k].x > 0.5f) uv[k].x += 1.0f;
        }
        const u32 v[3] = {tris[i], tris[i + 1], tris[i + 2]};
        m.addFace(Span<const u32>(v, 3), Span<const Vec2>(uv, 3), 0, true);
    }
    return m;
}

EditableMesh makeCylinder(f32 radius, f32 height, u32 segments, u32 heightSegments, bool caps) {
    Array<ProfilePoint> profile;
    const u32 n = max(heightSegments, 1u);
    for (u32 i = 0; i <= n; ++i) {
        const f32 s = static_cast<f32>(i) / static_cast<f32>(n);
        profile.push(ProfilePoint{radius, height * (0.5f - s), 1.0f - s});
    }
    return revolve(profile.span(), segments, caps, caps);
}

EditableMesh makeCone(f32 radius, f32 height, u32 segments, bool cap) {
    const ProfilePoint profile[2] = {{0.0f, height * 0.5f, 1.0f}, {radius, -height * 0.5f, 0.0f}};
    return revolve(Span<const ProfilePoint>(profile, 2), segments, false, cap);
}

EditableMesh makeLathe(Span<const Vec2> outline, u32 segments) {
    if (outline.size() < 2) return {};
    f32 total = 0.0f, along = 0.0f;
    for (usize i = 1; i < outline.size(); ++i) total += length(outline[i] - outline[i - 1]);
    Array<ProfilePoint> profile;
    for (usize i = 0; i < outline.size(); ++i) {
        if (i > 0) along += length(outline[i] - outline[i - 1]);
        profile.push(ProfilePoint{max(outline[i].x, 0.0f), outline[i].y, total > 0.0f ? 1.0f - along / total : 0.0f});
    }
    return revolve(profile.span(), segments, true, true);
}

EditableMesh makePrism(Span<const Vec2> outline, f32 depth) {
    EditableMesh m;
    const u32 count = static_cast<u32>(outline.size());
    if (count < 3) return m;
    for (u32 side = 0; side < 2; ++side) {
        for (const Vec2& p : outline) m.addVertex(Vec3{p.x, p.y, side ? 0.5f * depth : -0.5f * depth});
    }
    Array<u32> v;
    Array<Vec2> t;
    for (u32 side = 0; side < 2; ++side) {
        v.clear();
        t.clear();
        for (u32 k = 0; k < count; ++k) {
            const u32 i = side ? k : count - 1 - k;
            v.push(i + side * count);
            t.push(outline[i]);
        }
        m.addFace(v.span(), t.span(), 0, false);
    }
    f32 along = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        const u32 n = (i + 1) % count;
        const f32 next = along + length(outline[n] - outline[i]);
        const u32 q[4] = {i, n, n + count, i + count};
        const Vec2 uv[4] = {{along, 0}, {next, 0}, {next, depth}, {along, depth}};
        m.addFace(Span<const u32>(q, 4), Span<const Vec2>(uv, 4), 0, true);
        along = next;
    }
    return m;
}

EditableMesh makeTorus(f32 radius, f32 tube, u32 segments, u32 sides) {
    segments = max(segments, 3u);
    sides = max(sides, 3u);
    EditableMesh m;
    for (u32 i = 0; i < segments; ++i) {
        const f32 theta = kTwoPi * static_cast<f32>(i) / static_cast<f32>(segments);
        const Vec3 dir{cos(theta), 0, -sin(theta)};
        for (u32 j = 0; j < sides; ++j) {
            const f32 phi = kTwoPi * static_cast<f32>(j) / static_cast<f32>(sides);
            m.addVertex(dir * (radius + tube * cos(phi)) + Vec3{0, tube * sin(phi), 0});
        }
    }
    for (u32 i = 0; i < segments; ++i) {
        for (u32 j = 0; j < sides; ++j) {
            const u32 a = i * sides + j, b = ((i + 1) % segments) * sides + j;
            const u32 c = ((i + 1) % segments) * sides + (j + 1) % sides, d = i * sides + (j + 1) % sides;
            const f32 u0 = static_cast<f32>(i) / static_cast<f32>(segments), u1 = static_cast<f32>(i + 1) / static_cast<f32>(segments);
            const f32 v0 = static_cast<f32>(j) / static_cast<f32>(sides), v1 = static_cast<f32>(j + 1) / static_cast<f32>(sides);
            // a (theta, phi) -> b (theta+) -> c -> d: outward.
            const u32 q[4] = {a, b, c, d};
            const Vec2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            m.addFace(Span<const u32>(q, 4), Span<const Vec2>(uv, 4), 0, true);
        }
    }
    return m;
}

EditableMesh makeCapsule(f32 radius, f32 height, u32 segments, u32 hemisphereRings) {
    const u32 rings = max(hemisphereRings, 1u);
    const f32 half = max(height * 0.5f - radius, 0.0f);
    const f32 total = 2.0f * half + kPi * radius; // profile length, for v
    Array<ProfilePoint> profile;
    f32 travelled = 0.0f;
    auto push = [&](f32 r, f32 y) {
        if (!profile.empty()) travelled += sqrt((r - profile.back().radius) * (r - profile.back().radius) + (y - profile.back().y) * (y - profile.back().y));
        profile.push(ProfilePoint{r, y, 1.0f - travelled / total});
    };
    for (u32 k = 0; k <= rings; ++k) {
        const f32 phi = 0.5f * kPi * static_cast<f32>(k) / static_cast<f32>(rings);
        push(k == 0 ? 0.0f : sin(phi) * radius, half + cos(phi) * radius);
    }
    for (u32 k = 0; k <= rings; ++k) {
        const f32 phi = 0.5f * kPi + 0.5f * kPi * static_cast<f32>(k) / static_cast<f32>(rings);
        push(k == rings ? 0.0f : sin(phi) * radius, -half + cos(phi) * radius);
    }
    return revolve(profile.span(), segments, false, false);
}

Mesh makeTube(Span<const Vec3> points, FunctionRef<f32(f32 part)> radius, u32 sides, f32 uvAround) {
    const auto across = [](Vec3 along) { return normalize(abs(along.y) < 0.9f ? cross(along, Vec3{0, 1, 0}) : cross(along, Vec3{1, 0, 0})); };
    Mesh mesh;
    const u32 count = static_cast<u32>(points.size());
    if (count < 2 || sides < 3) return mesh;
    Vec3 u = across(normalize(points[1] - points[0]));
    f32 along = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        const Vec3 way = normalize(points[min(i + 1, count - 1)] - points[i ? i - 1 : 0]);
        u = normalize(u - way * dot(u, way));
        const Vec3 v = cross(way, u);
        if (i) along += length(points[i] - points[i - 1]);
        const f32 r = radius(static_cast<f32>(i) / static_cast<f32>(count - 1));
        for (u32 k = 0; k <= sides; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / static_cast<f32>(sides);
            const Vec3 out = u * cos(a) + v * sin(a);
            mesh.positions.push(points[i] + out * r), mesh.normals.push(out), mesh.uvs.push({static_cast<f32>(k) / static_cast<f32>(sides) * uvAround, along});
        }
    }
    const u32 ring = sides + 1;
    for (u32 i = 0; i + 1 < count; ++i) {
        for (u32 k = 0; k < sides; ++k) {
            const u32 a = i * ring + k;
            mesh.indices.pushAll(a, a + 1, a + ring);
            mesh.indices.pushAll(a + 1, a + ring + 1, a + ring);
        }
    }
    for (u32 end = 0; end < 2; ++end) {
        const u32 from = end ? (count - 1) * ring : 0;
        const Vec3 way = normalize(end ? points[count - 1] - points[count - 2] : points[0] - points[1]);
        const u32 middle = mesh.positions.size();
        mesh.positions.push(points[end ? count - 1 : 0]), mesh.normals.push(way), mesh.uvs.push({0, 0});
        for (u32 k = 0; k < sides; ++k) {
            if (end) mesh.indices.pushAll(middle, from + k, from + k + 1);
            else mesh.indices.pushAll(middle, from + k + 1, from + k);
        }
    }
    return mesh;
}

} // namespace nt::geometry
