#include <Nothonics/Core/Utility.h>

#include <Nothonics/Geometry/Clay.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::geometry {

void Clay::cone(Vec3 a, f32 radiusA, Vec3 b, f32 radiusB, f32 blend) { m_blobs.push(Blob{a, b, radiusA, radiusB, {}, {}, blend}); }
void Clay::egg(Vec3 at, Vec3 radii, f32 blend, Quat turned) { m_blobs.push(Blob{at, at, 0, 0, radii, turned, blend}); }

void Clay::tube(Span<const Vec3> points, f32 from, f32 to, f32 blend) {
    for (u32 i = 0; i + 1 < points.size(); ++i) {
        const f32 last = static_cast<f32>(points.size() - 1);
        cone(points[i], nt::lerp(from, to, static_cast<f32>(i) / last), points[i + 1], nt::lerp(from, to, static_cast<f32>(i + 1) / last), blend);
    }
}

Aabb Clay::bounds() const {
    Aabb box = Aabb::empty();
    for (const Blob& blob : m_blobs) {
        if (blob.blend < 0.0f) continue;
        const f32 r = max(max(blob.ra, blob.rb), max(blob.radii.x, max(blob.radii.y, blob.radii.z))) + 0.25f * blob.blend;
        const Vec3 ends[] = {blob.a, blob.b};
        for (const Vec3 p : ends) {
            box.expand(p - Vec3{r}), box.expand(p + Vec3{r});
            if (mirrored) box.expand(Vec3{-p.x - r, p.y, p.z}), box.expand(Vec3{-p.x + r, p.y, p.z});
        }
    }
    return box;
}

f32 Clay::distance(Vec3 p) const {
    if (mirrored) p.x = abs(p.x);
    f32 d = 1e3f;
    for (const Blob& blob : m_blobs) {
        f32 e;
        if (blob.radii.x > 0.0f) {
            const Vec3 q = conjugate(blob.turned).rotate(p - blob.a), r = blob.radii;
            const f32 k0 = length(q / r), k1 = length(q / (r * r));
            e = k1 < 1e-5f ? -min(r.x, min(r.y, r.z)) : k0 * (k0 - 1.0f) / k1;
        } else {
            const Vec3 ab = blob.b - blob.a;
            const f32 l = lengthSquared(ab), t = l > 0.0f ? saturate(dot(p - blob.a, ab) / l) : 0.0f;
            e = length(p - blob.a - ab * t) - nt::lerp(blob.ra, blob.rb, t);
        }
        const f32 k = abs(blob.blend) + 1e-4f;
        if (blob.blend >= 0.0f) {
            const f32 h = max(k - abs(d - e), 0.0f) / k;
            d = min(d, e) - h * h * k * 0.25f;
        } else {
            const f32 h = max(k - abs(d + e), 0.0f) / k;
            d = max(d, -e) + h * h * k * 0.25f;
        }
    }
    return d;
}

Mesh Clay::toMesh(f32 step) const {
    Mesh mesh;
    const Aabb box = bounds();
    if (m_blobs.empty() || step <= 0.0f || box.min.x > box.max.x) return mesh;
    // Distances at the corners of a grid, with two cells of nothing around; only near the surface exactly.
    constexpr u32 kBlock = 4;
    const Vec3 low = box.min - Vec3{2.0f * step}, size = box.max - box.min + Vec3{4.0f * step};
    const auto cells = [&](f32 length) { return (static_cast<u32>(length / step) / kBlock + 1) * kBlock; };
    const u32 nx = cells(size.x), ny = cells(size.y), nz = cells(size.z);
    const auto index = [&](u32 x, u32 y, u32 z) { return (z * ny + y) * nx + x; };
    const auto at = [&](u32 x, u32 y, u32 z) { return low + Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * step; };
    Array<f32> values;
    values.resize(nx * ny * nz);
    for (u32 z = 0; z < nz; z += kBlock) {
        for (u32 y = 0; y < ny; y += kBlock) {
            for (u32 x = 0; x < nx; x += kBlock) {
                const f32 middle = distance(at(x, y, z) + Vec3{1.5f * step});
                const bool far = abs(middle) > 8.0f * step; // distances to eggs are not exact
                for (u32 i = 0; i < kBlock * kBlock * kBlock; ++i) {
                    const u32 cx = x + i % kBlock, cy = y + i / kBlock % kBlock, cz = z + i / (kBlock * kBlock);
                    values[index(cx, cy, cz)] = far ? middle : distance(at(cx, cy, cz));
                }
            }
        }
    }
    const auto gradient = [&](Vec3 p) {
        const f32 e = 0.2f * step;
        const Vec3 x{e, 0, 0}, y{0, e, 0}, z{0, 0, e};
        return Vec3{distance(p + x) - distance(p - x), distance(p + y) - distance(p - y), distance(p + z) - distance(p - z)} / (2.0f * e);
    };
    // One vertex in every cell that the surface goes through
    Array<u32> vertexOf;
    vertexOf.resize(values.size());
    for (u32& v : vertexOf) v = kMaxU32;
    for (u32 z = 0; z + 1 < nz; ++z) {
        for (u32 y = 0; y + 1 < ny; ++y) {
            for (u32 x = 0; x + 1 < nx; ++x) {
                f32 corner[8];
                u32 inside = 0;
                for (u32 i = 0; i < 8; ++i) {
                    corner[i] = values[index(x + (i & 1), y + (i >> 1 & 1), z + (i >> 2))];
                    inside += corner[i] < 0.0f;
                }
                if (inside == 0 || inside == 8) continue;
                Vec3 sum{};
                f32 count = 0.0f;
                for (u32 i = 0; i < 8; ++i) {
                    for (u32 axis = 0; axis < 3; ++axis) {
                        const u32 j = i | 1u << axis;
                        if (j == i || (corner[i] < 0.0f) == (corner[j] < 0.0f)) continue;
                        Vec3 p{static_cast<f32>(i & 1), static_cast<f32>(i >> 1 & 1), static_cast<f32>(i >> 2)};
                        p[axis] = corner[i] / (corner[i] - corner[j]);
                        sum += p;
                        count += 1.0f;
                    }
                }
                Vec3 p = at(x, y, z) + sum * (step / count), slope = gradient(p);
                if (const f32 steep = length(slope); steep > 0.3f) {
                    p -= slope * (clamp(distance(p) / steep, -0.5f * step, 0.5f * step) / steep);
                    slope = gradient(p);
                }
                vertexOf[index(x, y, z)] = mesh.positions.size();
                mesh.positions.push(p);
                mesh.normals.push(lengthSquared(slope) > 1e-12f ? normalize(slope) : Vec3{0, 1, 0});
            }
        }
    }
    // A square across every edge of the grid that goes through the surface
    const u32 stride[3] = {1, nx, nx * ny};
    for (u32 z = 1; z + 1 < nz; ++z) {
        for (u32 y = 1; y + 1 < ny; ++y) {
            for (u32 x = 1; x + 1 < nx; ++x) {
                const u32 c = index(x, y, z);
                for (u32 axis = 0; axis < 3; ++axis) {
                    if ((values[c] < 0.0f) == (values[c + stride[axis]] < 0.0f)) continue;
                    const u32 u = stride[(axis + 1) % 3], v = stride[(axis + 2) % 3];
                    u32 q[4] = {vertexOf[c], vertexOf[c - u], vertexOf[c - u - v], vertexOf[c - v]};
                    if (q[0] == kMaxU32 || q[1] == kMaxU32 || q[2] == kMaxU32 || q[3] == kMaxU32) continue;
                    if (values[c] >= 0.0f) swap(q[1], q[3]);
                    mesh.indices.pushAll(q[0], q[1], q[2]);
                    mesh.indices.pushAll(q[0], q[2], q[3]);
                }
            }
        }
    }
    return mesh;
}

} // namespace nt::geometry
