#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/ConvexHull.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Shape.h>

namespace nt::physics {

// --- Shape ------------------------------------------------------------------------------------------------

Shape Shape::makeSphere(f32 radius) {
    Shape shape;
    shape.type = Type::Sphere;
    shape.sphere = SphereShape{radius};
    return shape;
}

Shape Shape::makeBox(Vec3 halfExtents) {
    Shape shape;
    shape.type = Type::Box;
    shape.box = BoxShape{halfExtents};
    return shape;
}

Shape Shape::makeCapsule(f32 halfHeight, f32 radius) {
    Shape shape;
    shape.type = Type::Capsule;
    shape.capsule = CapsuleShape{halfHeight, radius};
    return shape;
}

Shape Shape::makeConvexHull(const ConvexHullData& hull) {
    NT_ASSERT(!hull.vertices().empty(), "The convex hull has not been built");
    Shape shape;
    shape.type = Type::ConvexHull;
    shape.hull = &hull;
    return shape;
}

Shape Shape::makeTriangleMesh(const TriangleMeshData& mesh) {
    NT_ASSERT(mesh.triangleCount() > 0, "The triangle mesh has not been built");
    Shape shape;
    shape.type = Type::TriangleMesh;
    shape.mesh = &mesh;
    return shape;
}

Shape Shape::makeHeightfield(const f32* heights, u32 columns, u32 rows, f32 spacing, const u8* holes) {
    f32 low = kMaxF32, high = -kMaxF32;
    for (u32 i = 0; i < columns * rows; ++i) {
        low = min(low, heights[i]);
        high = max(high, heights[i]);
    }
    Shape shape;
    shape.type = Type::Heightfield;
    shape.heightfield = HeightfieldShape{heights, holes, columns, rows, spacing, low, high};
    return shape;
}

Shape Shape::makeCompound(const CompoundData& compound) {
    NT_ASSERT(!compound.children().empty(), "The compound has no children");
    Shape shape;
    shape.type = Type::Compound;
    shape.compound = &compound;
    return shape;
}

namespace {

Aabb rotatedBox(const Aabb& local, const Pose& pose) {
    const Mat3 m = pose.rotation.toMat3();
    const Vec3 c = pose.position + m * local.center();
    const Vec3 h = local.halfExtents();
    const Vec3 e = abs(m.columns[0]) * h.x + abs(m.columns[1]) * h.y + abs(m.columns[2]) * h.z;
    return {c - e, c + e};
}

} // namespace

Aabb Shape::bounds(const Pose& pose) const {
    switch (type) {
    case Type::Sphere:
        return Aabb::fromCenterExtents(pose.position, Vec3{sphere.radius});
    case Type::Box:
        return rotatedBox(Aabb::fromCenterExtents({}, box.halfExtents), pose);
    case Type::Capsule: {
        const Vec3 axis = abs(pose.rotation.rotate(Vec3{0, capsule.halfHeight, 0}));
        return Aabb::fromCenterExtents(pose.position, axis + Vec3{capsule.radius});
    }
    case Type::ConvexHull:
        return rotatedBox(hull->bounds(), pose);
    case Type::TriangleMesh:
        return rotatedBox(mesh->bounds(), pose);
    case Type::Heightfield: {
        const Aabb local{Vec3{0, heightfield.minHeight, 0},
                         Vec3{static_cast<f32>(heightfield.columns - 1) * heightfield.spacing, heightfield.maxHeight,
                              static_cast<f32>(heightfield.rows - 1) * heightfield.spacing}};
        return rotatedBox(local, pose);
    }
    case Type::Compound:
        return rotatedBox(compound->bounds(), pose);
    }
    NT_UNREACHABLE();
}

// --- Mass properties --------------------------------------------------------------------------------------

namespace {

Mat3 outer(Vec3 a, Vec3 b) { return Mat3::fromColumns(a * b.x, a * b.y, a * b.z); }
Mat3 add(const Mat3& a, const Mat3& b) {
    return Mat3::fromColumns(a.columns[0] + b.columns[0], a.columns[1] + b.columns[1], a.columns[2] + b.columns[2]);
}
// The inertia of a point mass at r.
Mat3 pointInertia(f32 mass, Vec3 r) { return add(Mat3::scale(Vec3{dot(r, r) * mass}), outer(r, r) * -mass); }

} // namespace

MassProperties computeMassProperties(const Shape& shape, f32 density) {
    MassProperties out;
    switch (shape.type) {
    case Shape::Type::Sphere: {
        const f32 r = shape.sphere.radius;
        out.mass = density * (4.0f / 3.0f) * kPi * r * r * r;
        out.inertia = Mat3::scale(Vec3{0.4f * out.mass * r * r});
        break;
    }
    case Shape::Type::Box: {
        const Vec3 h = shape.box.halfExtents;
        out.mass = density * 8.0f * h.x * h.y * h.z;
        const Vec3 s = h * h * (out.mass / 3.0f);
        out.inertia = Mat3::scale(Vec3{s.y + s.z, s.x + s.z, s.x + s.y});
        break;
    }
    case Shape::Type::Capsule: {
        const f32 r = shape.capsule.radius, h = 2.0f * shape.capsule.halfHeight;
        const f32 cylinder = density * kPi * r * r * h;
        const f32 ends = density * (4.0f / 3.0f) * kPi * r * r * r; // both half spheres
        out.mass = cylinder + ends;
        const f32 axial = r * r * (0.5f * cylinder + 0.4f * ends);
        const f32 side = cylinder * (h * h / 12.0f + r * r * 0.25f) + ends * (0.4f * r * r + 0.25f * h * h + 0.375f * h * r);
        out.inertia = Mat3::scale(Vec3{side, axial, side});
        break;
    }
    case Shape::Type::ConvexHull:
        out = shape.hull->unitMass();
        out.mass *= density;
        out.inertia = out.inertia * density;
        break;
    case Shape::Type::Compound: {
        out.inertia = Mat3::scale(Vec3{});
        for (const CompoundData::Child& child : shape.compound->children()) {
            const MassProperties m = computeMassProperties(child.shape, density * child.density);
            out.mass += m.mass;
            out.center += child.pose.toWorld(m.center) * m.mass;
        }
        if (out.mass > 0.0f) out.center = out.center / out.mass;
        for (const CompoundData::Child& child : shape.compound->children()) {
            const MassProperties m = computeMassProperties(child.shape, density * child.density);
            if (m.mass <= 0.0f) continue;
            const Mat3 r = child.pose.rotation.toMat3();
            out.inertia = add(out.inertia, r * m.inertia * transpose(r));
            out.inertia = add(out.inertia, pointInertia(m.mass, child.pose.toWorld(m.center) - out.center));
        }
        break;
    }
    case Shape::Type::TriangleMesh:
    case Shape::Type::Heightfield:
        out.inertia = Mat3::scale(Vec3{});
        break;
    }
    return out;
}

// --- Convex hulls -----------------------------------------------------------------------------------------

namespace {

// Picks at most `maxVertices` of the hull's vertices: extremes first, then whichever vertex sticks
// out farthest from the hull of those already chosen.
void simplifyHull(geometry::ConvexHull& hull, u32 maxVertices) {
    Array<Vec3> chosen;
    Array<u8> used;
    used.resize(hull.vertices.size());
    for (u32 d = 0; d < 14 && chosen.size() < maxVertices; ++d) {
        const Vec3 dir = d < 6 ? Vec3{d == 0 ? 1.0f : d == 1 ? -1.0f : 0.0f, d == 2 ? 1.0f : d == 3 ? -1.0f : 0.0f, d == 4 ? 1.0f : d == 5 ? -1.0f : 0.0f}
                               : Vec3{(d & 1) ? 1.0f : -1.0f, (d & 2) ? 1.0f : -1.0f, ((d - 6) & 4) ? 1.0f : -1.0f};
        u32 best = 0;
        for (u32 i = 1; i < hull.vertices.size(); ++i) {
            if (dot(hull.vertices[i], dir) > dot(hull.vertices[best], dir)) best = i;
        }
        if (!used[best]) {
            used[best] = 1;
            chosen.push(hull.vertices[best]);
        }
    }
    geometry::ConvexHull current;
    while (chosen.size() < maxVertices) {
        u32 best = kMaxU32;
        f32 far = 0.0f;
        const bool solid = geometry::computeConvexHull(chosen, current);
        for (u32 i = 0; i < hull.vertices.size(); ++i) {
            if (used[i]) continue;
            f32 outside = -kMaxF32;
            if (solid) {
                for (u32 t = 0; t + 2 < current.indices.size(); t += 3) {
                    const Vec3 a = current.vertices[current.indices[t]];
                    const Vec3 n = normalize(cross(current.vertices[current.indices[t + 1]] - a, current.vertices[current.indices[t + 2]] - a));
                    outside = max(outside, dot(n, hull.vertices[i] - a));
                }
            } else {
                outside = kMaxF32;
                for (const Vec3& p : chosen) outside = min(outside, distance(p, hull.vertices[i]));
            }
            if (outside > far) {
                far = outside;
                best = i;
            }
        }
        if (best == kMaxU32) break;
        used[best] = 1;
        chosen.push(hull.vertices[best]);
    }
    if (geometry::computeConvexHull(chosen, current)) hull = static_cast<geometry::ConvexHull&&>(current);
}

} // namespace

bool ConvexHullData::buildCylinder(f32 radius, f32 halfHeight, u32 sides) {
    Vec3 points[kMaxVertices];
    sides = clamp(sides, 3u, kMaxVertices / 2);
    for (u32 i = 0; i < sides; ++i) {
        const f32 angle = kTwoPi * static_cast<f32>(i) / static_cast<f32>(sides);
        const Vec3 at{cos(angle) * radius, halfHeight, sin(angle) * radius};
        points[i * 2] = at, points[i * 2 + 1] = {at.x, -halfHeight, at.z};
    }
    return build(Span<const Vec3>(points, sides * 2), kMaxVertices);
}

bool ConvexHullData::build(Span<const Vec3> points, u32 maxVertices) {
    m_vertices.clear();
    m_faces.clear();
    m_indices.clear();
    m_edges.clear();
    maxVertices = clamp(maxVertices, 8u, kMaxVertices);
    geometry::ConvexHull hull;
    if (!geometry::computeConvexHull(points, hull)) return false;
    if (hull.vertices.size() > maxVertices) simplifyHull(hull, maxVertices);
    if (hull.vertices.size() > maxVertices) return false;
    const u32 vertexCount = hull.vertices.size();
    const u32 triangleCount = hull.indices.size() / 3;

    // Merge coplanar neighbors into polygons.
    Array<u32> owner; // triangle using the directed edge a -> b
    owner.resize(vertexCount * vertexCount);
    for (u32& o : owner) o = kMaxU32;
    Array<Vec3> normals;
    Aabb box = Aabb::empty();
    for (const Vec3& v : hull.vertices) box.expand(v);
    const f32 tolerance = length(box.size()) * 1e-4f;
    for (u32 t = 0; t < triangleCount; ++t) {
        const u32* v = &hull.indices[t * 3];
        for (u32 k = 0; k < 3; ++k) owner[v[k] * vertexCount + v[(k + 1) % 3]] = t;
        normals.push(normalize(cross(hull.vertices[v[1]] - hull.vertices[v[0]], hull.vertices[v[2]] - hull.vertices[v[0]])));
    }
    Array<u32> group, stack;
    group.resize(triangleCount);
    for (u32& g : group) g = kMaxU32;
    u32 groupCount = 0;
    Array<Vec3> groupNormals;
    for (u32 seed = 0; seed < triangleCount; ++seed) {
        if (group[seed] != kMaxU32) continue;
        const Vec3 n = normals[seed];
        const f32 offset = dot(n, hull.vertices[hull.indices[seed * 3]]);
        Vec3 areaNormal{};
        group[seed] = groupCount;
        stack.push(seed);
        while (!stack.empty()) {
            const u32 t = stack.back();
            stack.pop();
            const u32* v = &hull.indices[t * 3];
            areaNormal += cross(hull.vertices[v[1]] - hull.vertices[v[0]], hull.vertices[v[2]] - hull.vertices[v[0]]);
            for (u32 k = 0; k < 3; ++k) {
                const u32 other = owner[v[(k + 1) % 3] * vertexCount + v[k]];
                if (other == kMaxU32 || group[other] != kMaxU32) continue;
                bool flat = dot(normals[other], n) > 0.999f;
                for (u32 c = 0; flat && c < 3; ++c) {
                    flat = abs(dot(n, hull.vertices[hull.indices[other * 3 + c]]) - offset) <= tolerance;
                }
                if (!flat) continue;
                group[other] = groupCount;
                stack.push(other);
            }
        }
        groupNormals.push(normalize(areaNormal));
        ++groupCount;
    }
    // The boundary loop of each group.
    Array<u32> next;
    next.resize(vertexCount);
    Array<u32> remap;
    remap.resize(vertexCount);
    for (u32& r : remap) r = kMaxU32;
    for (u32 g = 0; g < groupCount; ++g) {
        for (u32& n : next) n = kMaxU32;
        u32 start = kMaxU32;
        for (u32 t = 0; t < triangleCount; ++t) {
            if (group[t] != g) continue;
            const u32* v = &hull.indices[t * 3];
            for (u32 k = 0; k < 3; ++k) {
                const u32 a = v[k], b = v[(k + 1) % 3];
                const u32 twin = owner[b * vertexCount + a];
                if (twin != kMaxU32 && group[twin] == g) continue;
                next[a] = b;
                start = a;
            }
        }
        HullFace face{groupNormals[g], -kMaxF32, m_indices.size(), 0};
        u32 v = start;
        do {
            if (v == kMaxU32 || face.count > vertexCount) return false; // not a simple loop (degenerate input)
            if (remap[v] == kMaxU32) {
                remap[v] = m_vertices.size();
                m_vertices.push(hull.vertices[v]);
            }
            m_indices.push(static_cast<u8>(remap[v]));
            face.offset = max(face.offset, dot(face.normal, hull.vertices[v]));
            ++face.count;
            v = next[v];
        } while (v != start);
        m_faces.push(face);
    }
    // Edges: pair up the faces on both sides.
    Array<u32> edgeFace;
    const u32 kept = m_vertices.size();
    edgeFace.resize(kept * kept);
    for (u32& e : edgeFace) e = kMaxU32;
    for (u32 f = 0; f < m_faces.size(); ++f) {
        const HullFace& face = m_faces[f];
        for (u32 i = 0; i < face.count; ++i) {
            const u32 a = m_indices[face.firstIndex + i], b = m_indices[face.firstIndex + (i + 1) % face.count];
            edgeFace[a * kept + b] = f;
        }
    }
    for (u32 a = 0; a < kept; ++a) {
        for (u32 b = a + 1; b < kept; ++b) {
            const u32 f0 = edgeFace[a * kept + b], f1 = edgeFace[b * kept + a];
            if (f0 == kMaxU32 || f1 == kMaxU32) continue;
            m_edges.push(HullEdge{static_cast<u8>(a), static_cast<u8>(b), static_cast<u8>(f0), static_cast<u8>(f1)});
        }
    }
    m_bounds = Aabb::empty();
    for (const Vec3& p : m_vertices) m_bounds.expand(p);

    // Mass properties: sum over the tetrahedra from the bounds' center to each face triangle.
    const Vec3 origin = m_bounds.center();
    f32 volume = 0.0f;
    Vec3 center{};
    for (const HullFace& face : m_faces) {
        const Vec3 a = m_vertices[m_indices[face.firstIndex]] - origin;
        for (u32 i = 1; i + 1 < face.count; ++i) {
            const Vec3 b = m_vertices[m_indices[face.firstIndex + i]] - origin, c = m_vertices[m_indices[face.firstIndex + i + 1]] - origin;
            const f32 v = dot(a, cross(b, c)) / 6.0f;
            volume += v;
            center += (a + b + c) * (0.25f * v);
        }
    }
    if (volume <= 0.0f) return false;
    center = center / volume;
    Mat3 covariance = Mat3::scale(Vec3{});
    for (const HullFace& face : m_faces) {
        const Vec3 a = m_vertices[m_indices[face.firstIndex]] - origin - center;
        for (u32 i = 1; i + 1 < face.count; ++i) {
            const Vec3 b = m_vertices[m_indices[face.firstIndex + i]] - origin - center, c = m_vertices[m_indices[face.firstIndex + i + 1]] - origin - center;
            const f32 v = dot(a, cross(b, c)) / 6.0f;
            const Vec3 s = a + b + c;
            covariance = add(covariance, add(add(outer(a, a), outer(b, b)), add(outer(c, c), outer(s, s))) * (v / 20.0f));
        }
    }
    const f32 trace = covariance(0, 0) + covariance(1, 1) + covariance(2, 2);
    m_unitMass.mass = volume;
    m_unitMass.center = origin + center;
    m_unitMass.inertia = add(Mat3::scale(Vec3{trace}), covariance * -1.0f);
    return true;
}

// --- Triangle meshes --------------------------------------------------------------------------------------

bool TriangleMeshData::build(Span<const Vec3> positions, Span<const u32> indices) {
    m_positions.clear();
    m_indices.clear();
    m_activeEdges.clear();
    m_bounds = Aabb::empty();
    // Weld identical positions, so that neighbors are found across duplicated vertices.
    Array<u32> order, weld;
    const u32 count = static_cast<u32>(positions.size());
    order.resize(count);
    weld.resize(count);
    for (u32 i = 0; i < count; ++i) order[i] = i;
    sort(order.span(), [&](u32 a, u32 b) {
        const Vec3 p = positions[a], q = positions[b];
        if (p.x != q.x) return p.x < q.x;
        if (p.y != q.y) return p.y < q.y;
        if (p.z != q.z) return p.z < q.z;
        return a < b;
    });
    for (u32 i = 0; i < count; ++i) {
        if (i == 0 || positions[order[i]] != positions[order[i - 1]]) m_positions.push(positions[order[i]]);
        weld[order[i]] = m_positions.size() - 1;
    }
    for (u32 i = 0; i + 2 < indices.size(); i += 3) {
        const u32 a = weld[indices[i]], b = weld[indices[i + 1]], c = weld[indices[i + 2]];
        const Vec3 pa = m_positions[a], pb = m_positions[b], pc = m_positions[c];
        const f32 longest = max(distanceSquared(pa, pb), max(distanceSquared(pb, pc), distanceSquared(pc, pa)));
        if (length(cross(pb - pa, pc - pa)) <= longest * 1e-6f) continue;
        m_indices.pushAll(a, b, c);
        m_bounds.expand(pa);
        m_bounds.expand(pb);
        m_bounds.expand(pc);
    }
    if (m_indices.empty()) return false;

    const u32 triangles = triangleCount();
    HashMap<u64, u32> edges; // directed edge -> triangle * 3 + corner; kMaxU32: used more than once
    edges.reserve(m_indices.size());
    auto key = [](u32 a, u32 b) { return (static_cast<u64>(a) << 32) | b; };
    for (u32 t = 0; t < triangles; ++t) {
        for (u32 k = 0; k < 3; ++k) {
            const auto inserted = edges.insert(key(m_indices[t * 3 + k], m_indices[t * 3 + (k + 1) % 3]), t * 3 + k);
            if (!inserted.inserted) *inserted.value = kMaxU32;
        }
    }
    m_activeEdges.resize(triangles);
    for (u32 t = 0; t < triangles; ++t) {
        Vec3 p[3];
        triangle(t, p);
        const Vec3 n = normalize(cross(p[1] - p[0], p[2] - p[0]));
        for (u32 k = 0; k < 3; ++k) {
            const u32* twin = edges.find(key(m_indices[t * 3 + (k + 1) % 3], m_indices[t * 3 + k]));
            bool active = true;
            if (twin && *twin != kMaxU32) {
                const Vec3 a = p[k], e = normalize(p[(k + 1) % 3] - a);
                const Vec3 opposite = m_positions[m_indices[(*twin / 3) * 3 + (*twin % 3 + 2) % 3]] - a;
                const f32 height = length(opposite - e * dot(opposite, e));
                active = dot(n, opposite) < -0.04f * height; // convex by more than about 2 degrees
            }
            if (active) m_activeEdges[t] = static_cast<u8>(m_activeEdges[t] | (1u << k));
        }
    }
    geometry::buildTriangleBvh(m_bvh, m_positions, m_indices, 2);
    return true;
}

// --- Compounds --------------------------------------------------------------------------------------------

void CompoundData::add(const Shape& shape, const Pose& pose, f32 density) {
    NT_ASSERT(shape.type != Shape::Type::Compound, "Compounds cannot contain compounds");
    const Child child{shape, pose, shape.bounds(pose), density};
    m_bounds.expand(child.bounds);
    m_children.push(child);
}

void CompoundData::finish() {
    Array<Aabb> bounds;
    for (const Child& child : m_children) bounds.push(child.bounds);
    m_bvh.build(bounds, 2);
}

} // namespace nt::physics
