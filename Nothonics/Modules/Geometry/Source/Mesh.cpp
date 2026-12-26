#include <Nothonics/Core/Hash.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

namespace {

const Vec3 kDefaultNormal{0, 0, 1};
const Vec4 kDefaultTangent{1, 0, 0, 1};
const Vec4 kDefaultColor{1, 1, 1, 1};
const Vec4 kDefaultWeights{1, 0, 0, 0};

template <typename T>
bool streamOk(const Array<T>& stream, u32 vertices) {
    return stream.empty() || stream.size() == vertices;
}

template <typename T>
void appendStream(Array<T>& out, const Array<T>& in, u32 outVertices, u32 inVertices, const T& fallback, bool keep) {
    // `keep`: the result has this stream (either side had it).
    if (!keep) return;
    if (out.empty() && outVertices > 0) {
        out.resize(outVertices);
        for (T& v : out) v = fallback;
    }
    for (u32 i = 0; i < inVertices; ++i) out.push(in.empty() ? fallback : in[i]);
}

i8 snorm8(f32 v) { return static_cast<i8>(clamp(v, -1.0f, 1.0f) * 127.0f + (v >= 0.0f ? 0.5f : -0.5f)); }
u8 unorm8(f32 v) { return static_cast<u8>(clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }
u16 unorm16(f32 v) { return static_cast<u16>(clamp(v, 0.0f, 1.0f) * 65535.0f + 0.5f); }
i16 snorm16(f32 v) { return static_cast<i16>(clamp(v, -1.0f, 1.0f) * 32767.0f + (v >= 0.0f ? 0.5f : -0.5f)); }

} // namespace

// --- Mesh ---------------------------------------------------------------------------------------------

bool Mesh::validate(String* error) const {
    auto fail = [&](const char* message) {
        if (error) *error = String(message);
        return false;
    };
    const u32 n = positions.size();
    if (!streamOk(normals, n)) return fail("normals: wrong count");
    if (!streamOk(tangents, n)) return fail("tangents: wrong count");
    if (!streamOk(uvs, n)) return fail("uvs: wrong count");
    if (!streamOk(uvs2, n)) return fail("uvs2: wrong count");
    if (!streamOk(colors, n)) return fail("colors: wrong count");
    if (!streamOk(joints, n)) return fail("joints: wrong count");
    if (!streamOk(weights, n)) return fail("weights: wrong count");
    if (indices.size() % 3 != 0) return fail("indices: not a triangle list");
    for (u32 i : indices) {
        if (i >= n) return fail("indices: out of range");
    }
    for (const Submesh& s : submeshes) {
        if (s.firstIndex % 3 != 0 || s.indexCount % 3 != 0) return fail("submesh: not whole triangles");
        if (static_cast<u64>(s.firstIndex) + s.indexCount > indices.size()) return fail("submesh: out of range");
    }
    return true;
}

Aabb Mesh::bounds() const {
    Aabb box = Aabb::empty();
    for (const Vec3& p : positions) {
        box.min = min(box.min, p);
        box.max = max(box.max, p);
    }
    return box;
}

Sphere Mesh::boundingSphere() const {
    if (positions.empty()) return {};
    // Ritter: start from the most distant pair along a pass, then grow to cover every point.
    Vec3 a = positions[0];
    Vec3 b = a;
    for (const Vec3& p : positions) {
        if (distanceSquared(p, a) > distanceSquared(b, a)) b = p;
    }
    Vec3 c = b;
    for (const Vec3& p : positions) {
        if (distanceSquared(p, b) > distanceSquared(c, b)) c = p;
    }
    Sphere s{(b + c) * 0.5f, distance(b, c) * 0.5f};
    for (const Vec3& p : positions) {
        const f32 d = distance(p, s.center);
        if (d > s.radius) {
            const f32 r = (s.radius + d) * 0.5f;
            s.center = s.center + (p - s.center) * ((r - s.radius) / d);
            s.radius = r;
        }
    }
    return s;
}

f32 Mesh::surfaceArea() const {
    f32 area = 0.0f;
    for (u32 t = 0; t + 2 < indices.size(); t += 3) {
        area += length(cross(positions[indices[t + 1]] - positions[indices[t]], positions[indices[t + 2]] - positions[indices[t]])) * 0.5f;
    }
    return area;
}

f32 Mesh::volume() const {
    f64 v = 0.0;
    for (u32 t = 0; t + 2 < indices.size(); t += 3) {
        v += static_cast<f64>(dot(positions[indices[t]], cross(positions[indices[t + 1]], positions[indices[t + 2]])));
    }
    return static_cast<f32>(v / 6.0);
}

void Mesh::clear() {
    positions.clear();
    normals.clear();
    tangents.clear();
    uvs.clear();
    uvs2.clear();
    colors.clear();
    joints.clear();
    weights.clear();
    indices.clear();
    submeshes.clear();
}

void Mesh::transform(const Mat4& matrix) {
    const Mat4 normalMatrix = transpose(inverse(matrix));
    const bool mirrored = determinant(matrix) < 0.0f;
    for (Vec3& p : positions) p = (matrix * Vec4{p, 1.0f}).xyz();
    for (Vec3& n : normals) n = normalize((normalMatrix * Vec4{n, 0.0f}).xyz());
    for (Vec4& t : tangents) {
        const Vec3 d = normalize((matrix * Vec4{t.xyz(), 0.0f}).xyz());
        t = Vec4{d, mirrored ? -t.w : t.w}; // cross(normal, tangent) turns around under mirroring
    }
    if (mirrored) {
        // A mirroring transform flips the winding: restore outward-facing triangles.
        for (u32 i = 0; i + 2 < indices.size(); i += 3) {
            const u32 tmp = indices[i + 1];
            indices[i + 1] = indices[i + 2];
            indices[i + 2] = tmp;
        }
    }
}

void Mesh::append(const Mesh& other, const Mat4& matrix) {
    Mesh copy = other;
    copy.transform(matrix);
    const u32 base = positions.size();
    const u32 n = copy.positions.size();
    const Array<Submesh> mine = resolvedSubmeshes();
    const Array<Submesh> theirs = copy.resolvedSubmeshes();
    appendStream(normals, copy.normals, base, n, kDefaultNormal, !normals.empty() || !copy.normals.empty());
    appendStream(tangents, copy.tangents, base, n, kDefaultTangent, !tangents.empty() || !copy.tangents.empty());
    appendStream(uvs, copy.uvs, base, n, Vec2{}, !uvs.empty() || !copy.uvs.empty());
    appendStream(uvs2, copy.uvs2, base, n, Vec2{}, !uvs2.empty() || !copy.uvs2.empty());
    appendStream(colors, copy.colors, base, n, kDefaultColor, !colors.empty() || !copy.colors.empty());
    appendStream(joints, copy.joints, base, n, JointIndices{}, !joints.empty() || !copy.joints.empty());
    appendStream(weights, copy.weights, base, n, kDefaultWeights, !weights.empty() || !copy.weights.empty());
    for (const Vec3& p : copy.positions) positions.push(p);
    const u32 indexBase = indices.size();
    for (u32 i : copy.indices) indices.push(i + base);
    submeshes = mine;
    for (Submesh s : theirs) {
        s.firstIndex += indexBase;
        submeshes.push(s);
    }
}

u32 Mesh::copyVertex(const Mesh& source, u32 vertex) {
    const u32 index = positions.size();
    positions.push(source.positions[vertex]);
    if (!normals.empty() || (index == 0 && !source.normals.empty())) normals.push(source.normals.empty() ? kDefaultNormal : source.normals[vertex]);
    if (!tangents.empty() || (index == 0 && !source.tangents.empty())) tangents.push(source.tangents.empty() ? kDefaultTangent : source.tangents[vertex]);
    if (!uvs.empty() || (index == 0 && !source.uvs.empty())) uvs.push(source.uvs.empty() ? Vec2{} : source.uvs[vertex]);
    if (!uvs2.empty() || (index == 0 && !source.uvs2.empty())) uvs2.push(source.uvs2.empty() ? Vec2{} : source.uvs2[vertex]);
    if (!colors.empty() || (index == 0 && !source.colors.empty())) colors.push(source.colors.empty() ? kDefaultColor : source.colors[vertex]);
    if (!joints.empty() || (index == 0 && !source.joints.empty())) joints.push(source.joints.empty() ? JointIndices{} : source.joints[vertex]);
    if (!weights.empty() || (index == 0 && !source.weights.empty())) weights.push(source.weights.empty() ? kDefaultWeights : source.weights[vertex]);
    return index;
}

Array<Submesh> Mesh::resolvedSubmeshes() const {
    Array<Submesh> out;
    if (submeshes.empty()) {
        if (!indices.empty()) out.push(Submesh{0, indices.size(), 0});
    } else {
        out = submeshes;
    }
    return out;
}

// --- Vertex processing --------------------------------------------------------------------------------

namespace {

// A mesh with the same streams as `like`, empty.
Mesh emptyLike(const Mesh& like) {
    Mesh m;
    m.submeshes = like.submeshes;
    return m;
}

void copyStreamsFrom(Mesh& out, const Mesh& source, u32 vertex) {
    out.positions.push(source.positions[vertex]);
    if (!source.normals.empty()) out.normals.push(source.normals[vertex]);
    if (!source.tangents.empty()) out.tangents.push(source.tangents[vertex]);
    if (!source.uvs.empty()) out.uvs.push(source.uvs[vertex]);
    if (!source.uvs2.empty()) out.uvs2.push(source.uvs2[vertex]);
    if (!source.colors.empty()) out.colors.push(source.colors[vertex]);
    if (!source.joints.empty()) out.joints.push(source.joints[vertex]);
    if (!source.weights.empty()) out.weights.push(source.weights[vertex]);
}

// Hashes and compares whole vertices (all streams), for deduplication.
struct VertexKey {
    const Mesh* mesh;
    u64 hash(u32 v) const {
        u64 h = hash64(&mesh->positions[v], sizeof(Vec3));
        auto mix = [&](const void* data, usize size) { h = hash64(data, size, h); };
        if (!mesh->normals.empty()) mix(&mesh->normals[v], sizeof(Vec3));
        if (!mesh->tangents.empty()) mix(&mesh->tangents[v], sizeof(Vec4));
        if (!mesh->uvs.empty()) mix(&mesh->uvs[v], sizeof(Vec2));
        if (!mesh->uvs2.empty()) mix(&mesh->uvs2[v], sizeof(Vec2));
        if (!mesh->colors.empty()) mix(&mesh->colors[v], sizeof(Vec4));
        if (!mesh->joints.empty()) mix(&mesh->joints[v], sizeof(JointIndices));
        if (!mesh->weights.empty()) mix(&mesh->weights[v], sizeof(Vec4));
        return h;
    }
    bool equal(u32 a, u32 b) const {
        auto same = [](const void* x, const void* y, usize size) { return __builtin_memcmp(x, y, size) == 0; };
        if (!same(&mesh->positions[a], &mesh->positions[b], sizeof(Vec3))) return false;
        if (!mesh->normals.empty() && !same(&mesh->normals[a], &mesh->normals[b], sizeof(Vec3))) return false;
        if (!mesh->tangents.empty() && !same(&mesh->tangents[a], &mesh->tangents[b], sizeof(Vec4))) return false;
        if (!mesh->uvs.empty() && !same(&mesh->uvs[a], &mesh->uvs[b], sizeof(Vec2))) return false;
        if (!mesh->uvs2.empty() && !same(&mesh->uvs2[a], &mesh->uvs2[b], sizeof(Vec2))) return false;
        if (!mesh->colors.empty() && !same(&mesh->colors[a], &mesh->colors[b], sizeof(Vec4))) return false;
        if (!mesh->joints.empty() && !same(&mesh->joints[a], &mesh->joints[b], sizeof(JointIndices))) return false;
        if (!mesh->weights.empty() && !same(&mesh->weights[a], &mesh->weights[b], sizeof(Vec4))) return false;
        return true;
    }
};

} // namespace

u32 deduplicateVertices(Mesh& mesh) {
    const u32 n = mesh.positions.size();
    VertexKey key{&mesh};
    detail::DedupTable table(n);
    Array<u32> remap;
    remap.resize(n);
    Mesh out = emptyLike(mesh);
    Array<u32> representative; // out vertex -> source vertex
    for (u32 v = 0; v < n; ++v) {
        const u32 found = table.findOrInsert(key.hash(v), representative.size(), [&](u32 candidate) { return key.equal(representative[candidate], v); });
        if (found == representative.size()) {
            representative.push(v);
            copyStreamsFrom(out, mesh, v);
        }
        remap[v] = found;
    }
    out.indices = mesh.indices;
    for (u32& i : out.indices) i = remap[i];
    mesh = static_cast<Mesh&&>(out);
    return mesh.positions.size();
}

void unweld(Mesh& mesh) {
    Mesh out = emptyLike(mesh);
    out.indices.resize(mesh.indices.size());
    for (u32 i = 0; i < mesh.indices.size(); ++i) {
        copyStreamsFrom(out, mesh, mesh.indices[i]);
        out.indices[i] = i;
    }
    mesh = static_cast<Mesh&&>(out);
}

void mergeSubmeshes(Mesh& mesh) {
    if (mesh.submeshes.size() < 2) return;
    Array<Submesh> merged;
    Array<u32> indices;
    for (u32 i = 0; i < mesh.submeshes.size(); ++i) {
        bool first = true;
        for (u32 k = 0; k < i && first; ++k) first = mesh.submeshes[k].material != mesh.submeshes[i].material;
        if (!first) continue;
        Submesh all{indices.size(), 0, mesh.submeshes[i].material};
        for (u32 k = i; k < mesh.submeshes.size(); ++k) {
            const Submesh& s = mesh.submeshes[k];
            if (s.material != all.material) continue;
            for (u32 n = 0; n < s.indexCount; ++n) indices.push(mesh.indices[s.firstIndex + n]);
        }
        all.indexCount = indices.size() - all.firstIndex;
        merged.push(all);
    }
    mesh.indices = static_cast<Array<u32>&&>(indices);
    mesh.submeshes = static_cast<Array<Submesh>&&>(merged);
}

u32 removeUnusedVertices(Mesh& mesh) {
    Array<u32> remap;
    remap.resize(mesh.positions.size());
    for (u32& r : remap) r = kNone;
    Mesh out = emptyLike(mesh);
    Array<u8> used;
    used.resize(mesh.positions.size());
    for (u8& u : used) u = 0;
    for (u32 i : mesh.indices) used[i] = 1;
    for (u32 v = 0; v < mesh.positions.size(); ++v) {
        if (!used[v]) continue;
        remap[v] = out.positions.size();
        copyStreamsFrom(out, mesh, v);
    }
    out.indices = mesh.indices;
    for (u32& i : out.indices) i = remap[i];
    mesh = static_cast<Mesh&&>(out);
    return mesh.positions.size();
}

void generateFlatNormals(Mesh& mesh) {
    unweld(mesh);
    mesh.normals.resize(mesh.positions.size());
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const Vec3 a = mesh.positions[mesh.indices[t]];
        const Vec3 n = detail::safeNormalize(cross(mesh.positions[mesh.indices[t + 1]] - a, mesh.positions[mesh.indices[t + 2]] - a), kDefaultNormal);
        for (u32 k = 0; k < 3; ++k) mesh.normals[mesh.indices[t + k]] = n;
    }
}

void generateNormals(Mesh& mesh, f32 creaseAngle) {
    const u32 triangles = mesh.triangleCount();
    const u32 n = mesh.positions.size();
    if (triangles == 0) {
        mesh.normals.resize(n);
        for (Vec3& v : mesh.normals) v = kDefaultNormal;
        return;
    }
    // Face normals (unit) and corner angles.
    Array<Vec3> faceNormals;
    faceNormals.resize(triangles);
    Array<f32> angles;
    angles.resize(triangles * 3);
    for (u32 t = 0; t < triangles; ++t) {
        const Vec3 p[3] = {mesh.positions[mesh.indices[t * 3]], mesh.positions[mesh.indices[t * 3 + 1]], mesh.positions[mesh.indices[t * 3 + 2]]};
        faceNormals[t] = detail::safeNormalize(cross(p[1] - p[0], p[2] - p[0]), Vec3{});
        for (u32 k = 0; k < 3; ++k) {
            const Vec3 e0 = detail::safeNormalize(p[(k + 1) % 3] - p[k], Vec3{});
            const Vec3 e1 = detail::safeNormalize(p[(k + 2) % 3] - p[k], Vec3{});
            angles[t * 3 + k] = acos(clamp(dot(e0, e1), -1.0f, 1.0f));
        }
    }
    // Corners grouped by position (vertices at the same place share smoothing).
    Array<u32> positionGroup;
    const u32 groups = detail::groupByPosition(mesh.positions, positionGroup);
    detail::Buckets cornersOfGroup;
    cornersOfGroup.build(groups, mesh.indices.size(), [&](u32 corner) { return positionGroup[mesh.indices[corner]]; });

    const f32 cosCrease = cos(min(creaseAngle, 3.2f));
    Array<Vec3> cornerNormals;
    cornerNormals.resize(mesh.indices.size());
    for (u32 c = 0; c < mesh.indices.size(); ++c) {
        const Vec3 own = faceNormals[c / 3];
        Vec3 sum{};
        for (u32 other : cornersOfGroup.items(positionGroup[mesh.indices[c]])) {
            const Vec3 n2 = faceNormals[other / 3];
            if (creaseAngle >= 3.14159f || dot(own, n2) >= cosCrease) sum += n2 * angles[other];
        }
        cornerNormals[c] = detail::safeNormalize(sum, own);
    }
    // One output vertex per distinct (vertex, normal).
    Mesh out = emptyLike(mesh);
    out.indices.resize(mesh.indices.size());
    detail::DedupTable table(mesh.indices.size());
    Array<u32> firstCorner; // out vertex -> corner that created it
    for (u32 c = 0; c < mesh.indices.size(); ++c) {
        const u32 v = mesh.indices[c];
        struct {
            u32 vertex;
            Vec3 normal;
        } k{v, cornerNormals[c]};
        const u64 h = hash64(&k, sizeof(k));
        const u32 found = table.findOrInsert(h, firstCorner.size(), [&](u32 candidate) {
            const u32 fc = firstCorner[candidate];
            return mesh.indices[fc] == v && __builtin_memcmp(&cornerNormals[fc], &cornerNormals[c], sizeof(Vec3)) == 0;
        });
        if (found == firstCorner.size()) {
            firstCorner.push(c);
            copyStreamsFrom(out, mesh, v);
            if (out.normals.size() < out.positions.size()) out.normals.push(cornerNormals[c]);
            else out.normals.back() = cornerNormals[c];
        }
        out.indices[c] = found;
    }
    (void)n;
    mesh = static_cast<Mesh&&>(out);
}

bool generateTangents(Mesh& mesh) {
    const u32 n = mesh.positions.size();
    if (mesh.normals.size() != n || mesh.uvs.size() != n) return false;
    Array<Vec3> tan, bitan;
    tan.resize(n);
    bitan.resize(n);
    for (u32 i = 0; i < n; ++i) tan[i] = bitan[i] = Vec3{};
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const u32 i0 = mesh.indices[t], i1 = mesh.indices[t + 1], i2 = mesh.indices[t + 2];
        const Vec3 e1 = mesh.positions[i1] - mesh.positions[i0];
        const Vec3 e2 = mesh.positions[i2] - mesh.positions[i0];
        const Vec2 d1 = mesh.uvs[i1] - mesh.uvs[i0];
        const Vec2 d2 = mesh.uvs[i2] - mesh.uvs[i0];
        const f32 det = d1.x * d2.y - d2.x * d1.y;
        if (abs(det) < 1e-20f) continue;
        const f32 r = 1.0f / det;
        // Area-weighted (unnormalized) directions.
        const Vec3 sdir = (e1 * d2.y - e2 * d1.y) * r;
        const Vec3 tdir = (e2 * d1.x - e1 * d2.x) * r;
        const f32 w = length(cross(e1, e2));
        const Vec3 s = detail::safeNormalize(sdir, Vec3{}) * w;
        const Vec3 tt = detail::safeNormalize(tdir, Vec3{}) * w;
        tan[i0] += s;
        tan[i1] += s;
        tan[i2] += s;
        bitan[i0] += tt;
        bitan[i1] += tt;
        bitan[i2] += tt;
    }
    mesh.tangents.resize(n);
    for (u32 v = 0; v < n; ++v) {
        const Vec3 nn = mesh.normals[v];
        Vec3 t = tan[v] - nn * dot(nn, tan[v]);
        // No UV gradient: any direction perpendicular to the normal.
        const Vec3 fallback = abs(nn.x) < 0.9f ? normalize(cross(nn, Vec3{1, 0, 0})) : normalize(cross(nn, Vec3{0, 1, 0}));
        t = detail::safeNormalize(t, fallback);
        const f32 w = dot(cross(nn, t), bitan[v]) < 0.0f ? -1.0f : 1.0f;
        mesh.tangents[v] = Vec4{t, w};
    }
    return true;
}

// --- Interleaving -------------------------------------------------------------------------------------

u32 vertexFormatSize(VertexFormat format) {
    switch (format) {
    case VertexFormat::Float32x2: return 8;
    case VertexFormat::Float32x3: return 12;
    case VertexFormat::Float32x4: return 16;
    case VertexFormat::Float16x2: return 4;
    case VertexFormat::Float16x4: return 8;
    case VertexFormat::Unorm8x4:
    case VertexFormat::Snorm8x4:
    case VertexFormat::Uint8x4: return 4;
    case VertexFormat::Uint16x4: return 8;
    case VertexFormat::Unorm16x2: return 4;
    case VertexFormat::Unorm16x4:
    case VertexFormat::Snorm16x4: return 8;
    }
    return 0;
}

VertexLayout& VertexLayout::add(VertexAttribute attribute, VertexFormat format) {
    if (count < kMaxElements) {
        elements[count++] = VertexElement{attribute, format, stride};
        stride += (vertexFormatSize(format) + 3) & ~3u;
    }
    return *this;
}

VertexLayout VertexLayout::compact() {
    VertexLayout l;
    l.add(VertexAttribute::Position, VertexFormat::Float32x3)
        .add(VertexAttribute::Normal, VertexFormat::Snorm8x4)
        .add(VertexAttribute::Tangent, VertexFormat::Snorm8x4)
        .add(VertexAttribute::Uv, VertexFormat::Float32x2);
    return l;
}

namespace {
Vec4 attributeValue(const Mesh& mesh, VertexAttribute attribute, u32 v) {
    switch (attribute) {
    case VertexAttribute::Position: return Vec4{mesh.positions[v], 1.0f};
    case VertexAttribute::Normal: return mesh.normals.empty() ? Vec4{} : Vec4{mesh.normals[v], 0.0f};
    case VertexAttribute::Tangent: return mesh.tangents.empty() ? Vec4{} : mesh.tangents[v];
    case VertexAttribute::Uv: return mesh.uvs.empty() ? Vec4{} : Vec4{mesh.uvs[v].x, mesh.uvs[v].y, 0, 0};
    case VertexAttribute::Uv2: return mesh.uvs2.empty() ? Vec4{} : Vec4{mesh.uvs2[v].x, mesh.uvs2[v].y, 0, 0};
    case VertexAttribute::Color: return mesh.colors.empty() ? Vec4{} : mesh.colors[v];
    case VertexAttribute::Joints: {
        if (mesh.joints.empty()) return Vec4{};
        const JointIndices& j = mesh.joints[v];
        return Vec4{static_cast<f32>(j.index[0]), static_cast<f32>(j.index[1]), static_cast<f32>(j.index[2]), static_cast<f32>(j.index[3])};
    }
    case VertexAttribute::Weights: return mesh.weights.empty() ? Vec4{} : mesh.weights[v];
    }
    return Vec4{};
}
} // namespace

void interleave(const Mesh& mesh, const VertexLayout& layout, Array<u8>& out) {
    const u32 n = mesh.positions.size();
    out.resize(n * layout.stride);
    for (u8& b : out) b = 0;
    for (u32 v = 0; v < n; ++v) {
        u8* vertex = out.data() + static_cast<usize>(v) * layout.stride;
        for (u32 e = 0; e < layout.count; ++e) {
            const VertexElement& el = layout.elements[e];
            const Vec4 x = attributeValue(mesh, el.attribute, v);
            const f32 c[4] = {x.x, x.y, x.z, x.w};
            u8* dst = vertex + el.offset;
            switch (el.format) {
            case VertexFormat::Float32x2: __builtin_memcpy(dst, c, 8); break;
            case VertexFormat::Float32x3: __builtin_memcpy(dst, c, 12); break;
            case VertexFormat::Float32x4: __builtin_memcpy(dst, c, 16); break;
            case VertexFormat::Float16x2:
            case VertexFormat::Float16x4: {
                const u32 count = el.format == VertexFormat::Float16x2 ? 2 : 4;
                for (u32 i = 0; i < count; ++i) {
                    const u16 h = floatToHalf(c[i]);
                    __builtin_memcpy(dst + i * 2, &h, 2);
                }
                break;
            }
            case VertexFormat::Unorm8x4:
                for (u32 i = 0; i < 4; ++i) dst[i] = unorm8(c[i]);
                break;
            case VertexFormat::Snorm8x4:
                for (u32 i = 0; i < 4; ++i) dst[i] = static_cast<u8>(snorm8(c[i]));
                break;
            case VertexFormat::Uint8x4:
                for (u32 i = 0; i < 4; ++i) dst[i] = static_cast<u8>(clamp(c[i], 0.0f, 255.0f));
                break;
            case VertexFormat::Uint16x4:
                for (u32 i = 0; i < 4; ++i) {
                    const u16 value = static_cast<u16>(clamp(c[i], 0.0f, 65535.0f));
                    __builtin_memcpy(dst + i * 2, &value, 2);
                }
                break;
            case VertexFormat::Unorm16x2:
            case VertexFormat::Unorm16x4: {
                const u32 count = el.format == VertexFormat::Unorm16x2 ? 2 : 4;
                for (u32 i = 0; i < count; ++i) {
                    const u16 value = unorm16(c[i]);
                    __builtin_memcpy(dst + i * 2, &value, 2);
                }
                break;
            }
            case VertexFormat::Snorm16x4:
                for (u32 i = 0; i < 4; ++i) {
                    const i16 value = snorm16(c[i]);
                    __builtin_memcpy(dst + i * 2, &value, 2);
                }
                break;
            }
        }
    }
}

} // namespace nt::geometry
