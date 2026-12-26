#include <Nothonics/Characters/Sculpt.h>

#include <Nothonics/Core/Utility.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

namespace {
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
}

void Sculptor::Layer::curve(u32 joint, Span<const Vec3> points, f32 first, f32 last, f32 blend) {
    const u32 count = static_cast<u32>(points.size());
    for (u32 i = 0; i + 1 < count; ++i) {
        const f32 from = static_cast<f32>(i) / static_cast<f32>(count - 1), to = static_cast<f32>(i + 1) / static_cast<f32>(count - 1);
        cone(joint, points[i], lerp(first, last, from), points[i + 1], lerp(first, last, to), blend);
    }
}

Sculptor::Sculptor(const animation::Skeleton& skeleton, Weigh weigh, const void* user) : m_weigh(weigh), m_user(user) {
    for (u32 i = 0; i < skeleton.jointCount(); ++i) {
        const Mat4 bind = inverse(skeleton.inverseBind[i]);
        m_bind.push(Transform{bind.transformPoint({}), Quat::fromMat3(bind.upperLeft()), Vec3{1.0f}});
        m_unbind.push(inverse(m_bind.back()));
    }
    m_layers.reserve(128); // references to them stay valid
}

Sculptor::Layer& Sculptor::layer(u32 material, f32 step, f32 thicker) {
    NT_ASSERT(m_layers.size() < 128);
    Layer& added = m_layers.emplace();
    added.material = material, added.step = step, added.thicker = thicker;
    return added;
}

f32 Sculptor::distanceTo(const Blob& blob, Vec3 p) const {
    const Vec3 q = m_unbind[blob.joint].transformPoint(p);
    if (blob.radii.x > 0.0f) {
        const Vec3 r = blob.radii, d = conjugate(blob.turned).rotate(q - blob.a);
        const f32 k0 = length(d / r), k1 = length(d / (r * r));
        return k1 < 1e-5f ? -min(r.x, min(r.y, r.z)) : k0 * (k0 - 1.0f) / k1;
    }
    const Vec3 ab = blob.b - blob.a;
    const f32 l = lengthSquared(ab), t = l > 0.0f ? saturate(dot(q - blob.a, ab) / l) : 0.0f;
    return length(q - blob.a - ab * t) - lerp(blob.ra, blob.rb, t);
}

f32 Sculptor::value(const Layer& layer, Vec3 p) const {
    f32 d = 1e3f;
    for (const Blob& blob : layer.blobs) {
        const f32 k = abs(blob.blend) + 1e-4f, e = distanceTo(blob, p);
        if (blob.blend >= 0.0f) {
            const f32 h = max(k - abs(d - e), 0.0f) / k;
            d = min(d, e) - h * h * k * 0.25f;
        } else {
            const f32 h = max(k - abs(d + e), 0.0f) / k;
            d = max(d, -e) + h * h * k * 0.25f;
        }
    }
    d -= layer.thicker;
    for (const Cut& cut : layer.cuts) d = max(d, dot(m_bind[cut.joint].rotation.rotate(cut.out), p - m_bind[cut.joint].transformPoint(cut.at)));
    return d;
}

Vec3 Sculptor::gradient(const Layer& layer, Vec3 p) const {
    constexpr f32 e = 0.002f;
    return Vec3{value(layer, p + kX * e) - value(layer, p - kX * e), value(layer, p + kY * e) - value(layer, p - kY * e), value(layer, p + kZ * e) - value(layer, p - kZ * e)};
}

void Sculptor::weigh(const Layer& layer, Vec3 p, geometry::JointIndices& joints, Vec4& weights) const {
    weights = {1, 0, 0, 0};
    if (layer.rigid >= 0) return void(joints.index[0] = static_cast<u16>(layer.rigid));
    if (m_weigh) return m_weigh(m_user, p, joints, weights);
    f32 best[4] = {};
    u16 which[4] = {};
    for (const Blob& blob : layer.blobs) {
        if (blob.blend < 0.0f) continue;
        const f32 size = max(max(blob.ra, blob.rb), max(blob.radii.x, max(blob.radii.y, blob.radii.z))), away = max(distanceTo(blob, p) + 0.25f * size, 0.02f * size) / size;
        const f32 a2 = away * away;
        f32 w = 1.0f / (a2 * a2 + 1e-6f);
        // The best blob of a joint speaks for it
        u32 k = 0;
        while (k < 4 && !(best[k] > 0.0f && which[k] == blob.joint)) ++k;
        if (k < 4) {
            if (w <= best[k]) continue;
            for (; k + 1 < 4; ++k) best[k] = best[k + 1], which[k] = which[k + 1];
            best[3] = 0.0f;
        }
        for (u32 i = 0; i < 4; ++i) {
            if (w <= best[i]) continue;
            for (u32 j = 3; j > i; --j) best[j] = best[j - 1], which[j] = which[j - 1];
            best[i] = w, which[i] = static_cast<u16>(blob.joint);
            break;
        }
    }
    const f32 sum = best[0] + best[1] + best[2] + best[3];
    for (u32 i = 0; i < 4; ++i) joints.index[i] = which[i];
    if (sum > 0.0f) weights = Vec4{best[0], best[1], best[2], best[3]} / sum;
}

// Surface nets: a vertex in each cell of a grid that the surface goes through, pulled onto the surface.
void Sculptor::growLayer(const Layer& layer, geometry::Mesh& mesh) const {
    Vec3 low{1e9f}, high{-1e9f};
    for (const Blob& blob : layer.blobs) {
        if (blob.blend < 0.0f) continue;
        const f32 r = max(max(blob.ra, blob.rb), max(blob.radii.x, max(blob.radii.y, blob.radii.z))) + layer.thicker + 2.0f * layer.step * detail;
        const Vec3 a = m_bind[blob.joint].transformPoint(blob.a), b = m_bind[blob.joint].transformPoint(blob.b);
        low = min(low, min(a, b) - Vec3{r}), high = max(high, max(a, b) + Vec3{r});
    }
    if (low.x > high.x) return; // nothing in it: a flying head has no body
    constexpr u32 kBlock = 4;
    const f32 h = layer.step * detail;
    const Vec3 size = (high - low) / h;
    const u32 nx = (static_cast<u32>(size.x) / kBlock + 1) * kBlock, ny = (static_cast<u32>(size.y) / kBlock + 1) * kBlock, nz = (static_cast<u32>(size.z) / kBlock + 1) * kBlock;
    const auto at = [&](u32 x, u32 y, u32 z) { return low + Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * h; };
    const auto index = [&](u32 x, u32 y, u32 z) { return (z * ny + y) * nx + x; };
    Array<f32> values;
    values.resize(nx * ny * nz);
    for (u32 z = 0; z < nz; z += kBlock) {
        for (u32 y = 0; y < ny; y += kBlock) {
            for (u32 x = 0; x < nx; x += kBlock) {
                const f32 middle = value(layer, at(x, y, z) + Vec3{1.5f * h});
                const bool far = abs(middle) > 7.0f * h; // ellipsoids do not give exact distances
                for (u32 i = 0; i < kBlock * kBlock * kBlock; ++i) {
                    const u32 cx = x + i % kBlock, cy = y + i / kBlock % kBlock, cz = z + i / (kBlock * kBlock);
                    values[index(cx, cy, cz)] = far ? middle : value(layer, at(cx, cy, cz));
                }
            }
        }
    }
    Array<u32> vertexOf;
    vertexOf.resize(values.size());
    for (u32& v : vertexOf) v = 0xFFFFFFFFu;
    const u32 firstIndex = mesh.indices.size();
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
                Vec3 p = at(x, y, z) + sum * (h / count);
                Vec3 slope = gradient(layer, p);
                const f32 steep = length(slope) / 0.004f;
                if (steep > 0.3f) {
                    const f32 off = clamp(value(layer, p) / steep, -0.5f * h, 0.5f * h);
                    p -= normalize(slope) * off;
                    slope = gradient(layer, p);
                }
                vertexOf[index(x, y, z)] = mesh.positions.size();
                mesh.positions.push(p);
                mesh.normals.push(lengthSquared(slope) > 1e-12f ? normalize(slope) : kY);
                geometry::JointIndices joints;
                Vec4 weights;
                weigh(layer, p, joints, weights);
                mesh.joints.push(joints);
                mesh.weights.push(weights);
            }
        }
    }
    // A square across every edge of the grid that goes through the surface
    for (u32 z = 1; z + 1 < nz; ++z) {
        for (u32 y = 1; y + 1 < ny; ++y) {
            for (u32 x = 1; x + 1 < nx; ++x) {
                const f32 here = values[index(x, y, z)];
                const u32 next[3] = {index(x + 1, y, z), index(x, y + 1, z), index(x, y, z + 1)};
                const u32 stride[3] = {1, nx, nx * ny};
                for (u32 axis = 0; axis < 3; ++axis) {
                    const f32 there = values[next[axis]];
                    if ((here < 0.0f) == (there < 0.0f)) continue;
                    const u32 u = stride[(axis + 1) % 3], v = stride[(axis + 2) % 3], c = index(x, y, z);
                    u32 q[4] = {vertexOf[c], vertexOf[c - u], vertexOf[c - u - v], vertexOf[c - v]};
                    if (q[0] == 0xFFFFFFFFu || q[1] == 0xFFFFFFFFu || q[2] == 0xFFFFFFFFu || q[3] == 0xFFFFFFFFu) continue;
                    if (here >= 0.0f) swap(q[1], q[3]);
                    mesh.indices.pushAll(q[0], q[1], q[2]);
                    mesh.indices.pushAll(q[0], q[2], q[3]);
                }
            }
        }
    }
    mesh.submeshes.push(geometry::Submesh{firstIndex, mesh.indices.size() - firstIndex, layer.material});
}

void Sculptor::grow(geometry::Mesh& mesh) {
    Array<geometry::Mesh> parts;
    parts.resize(m_layers.size());
    jobs::parallelFor(m_layers.size(), 1, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) growLayer(m_layers[i], parts[i]);
    });
    // One after the other, with the triangles of a material together
    mesh.clear();
    Array<u32> materialOf, materials;
    for (u32 i = 0; i < parts.size(); ++i) {
        const Layer& layer = m_layers[i];
        geometry::Mesh& part = parts[i];
        const u32 base = mesh.positions.size();
        for (const Vec3& p : part.positions) mesh.positions.push(p);
        for (const Vec3& n : part.normals) mesh.normals.push(n);
        for (const geometry::JointIndices& j : part.joints) mesh.joints.push(j);
        for (const Vec4& w : part.weights) mesh.weights.push(w);
        for (u32 k = 0; k + 2 < part.indices.size(); k += 3) {
            const u32 a = part.indices[k], b = part.indices[k + 1], c = part.indices[k + 2];
            const u32 material = layer.paint ? layer.paint(layer.painter, (part.positions[a] + part.positions[b] + part.positions[c]) / 3.0f, normalize(part.normals[a] + part.normals[b] + part.normals[c])) : layer.material;
            materialOf.push(material);
            bool known = false;
            for (const u32 m : materials) known |= m == material;
            if (!known) materials.push(material);
            mesh.indices.pushAll(a + base, b + base, c + base);
        }
    }
    const Array<u32> mixed = mesh.indices;
    mesh.indices.clear();
    for (const u32 material : materials) {
        const u32 first = mesh.indices.size();
        for (u32 t = 0; t < materialOf.size(); ++t) {
            if (materialOf[t] == material) mesh.indices.pushAll(mixed[t * 3], mixed[t * 3 + 1], mixed[t * 3 + 2]);
        }
        mesh.submeshes.push(geometry::Submesh{first, mesh.indices.size() - first, material});
    }
}

} // namespace nt::characters
