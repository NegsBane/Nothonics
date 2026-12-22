#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

// --- Building -------------------------------------------------------------------------------------------

void EditableMesh::clear() {
    m_positions.clear();
    m_faceFirst.clear();
    m_faceMaterial.clear();
    m_faceSmooth.clear();
    m_cornerVertex.clear();
    m_cornerUv.clear();
    m_cornerFace.clear();
    markDirty();
}

u32 EditableMesh::addVertex(Vec3 p) {
    m_positions.push(p);
    markDirty();
    return m_positions.size() - 1;
}

u32 EditableMesh::addFace(Span<const u32> vertices, Span<const Vec2> uvs, u32 material, bool smooth) {
    // Drop repeated consecutive vertices (welding can produce them).
    Array<u32> v;
    Array<Vec2> t;
    for (u32 i = 0; i < vertices.size(); ++i) {
        const u32 a = vertices[i];
        if (a >= m_positions.size()) return kNone;
        if (!v.empty() && v.back() == a) continue;
        v.push(a);
        t.push(i < uvs.size() ? uvs[i] : Vec2{});
    }
    while (v.size() > 1 && v.back() == v.front()) {
        v.pop();
        t.pop();
    }
    if (v.size() < 3) return kNone;
    if (m_faceFirst.empty()) m_faceFirst.push(0);
    const u32 f = m_faceMaterial.size();
    for (u32 i = 0; i < v.size(); ++i) {
        m_cornerVertex.push(v[i]);
        m_cornerUv.push(t[i]);
        m_cornerFace.push(f);
    }
    m_faceFirst.push(m_cornerVertex.size());
    m_faceMaterial.push(material);
    m_faceSmooth.push(smooth ? 1 : 0);
    markDirty();
    return f;
}

void EditableMesh::removeFaces(Span<const u32> faces) {
    if (faces.empty()) return;
    Array<u8> remove;
    remove.resize(faceCount());
    for (u8& r : remove) r = 0;
    for (u32 f : faces) {
        if (f < remove.size()) remove[f] = 1;
    }
    EditableMesh out;
    out.m_positions = m_positions;
    Array<u32> verts;
    Array<Vec2> uvs;
    for (u32 f = 0; f < faceCount(); ++f) {
        if (remove[f]) continue;
        verts.clear();
        uvs.clear();
        for (u32 h = m_faceFirst[f]; h < m_faceFirst[f + 1]; ++h) {
            verts.push(m_cornerVertex[h]);
            uvs.push(m_cornerUv[h]);
        }
        out.addFace(verts.span(), uvs.span(), m_faceMaterial[f], m_faceSmooth[f] != 0);
    }
    *this = static_cast<EditableMesh&&>(out);
}

u32 EditableMesh::removeUnusedVertices() {
    Array<u32> remap;
    remap.resize(m_positions.size());
    for (u32& r : remap) r = kNone;
    for (u32 v : m_cornerVertex) remap[v] = 0;
    Array<Vec3> kept;
    for (u32 v = 0; v < m_positions.size(); ++v) {
        if (remap[v] == kNone) continue;
        remap[v] = kept.size();
        kept.push(m_positions[v]);
    }
    for (u32& v : m_cornerVertex) v = remap[v];
    m_positions = static_cast<Array<Vec3>&&>(kept);
    markDirty();
    return m_positions.size();
}

void EditableMesh::transform(const Mat4& matrix) {
    for (Vec3& p : m_positions) p = (matrix * Vec4{p, 1.0f}).xyz();
    if (determinant(matrix) < 0.0f) flipFaces();
}

void EditableMesh::flipFaces() {
    for (u32 f = 0; f < faceCount(); ++f) {
        // Reverse the corner order (the first corner stays first): vertex and UV move together.
        const u32 first = m_faceFirst[f];
        const u32 n = faceSize(f);
        for (u32 i = 1; i < (n + 1) / 2; ++i) {
            const u32 a = first + i, b = first + n - i;
            const u32 tv = m_cornerVertex[a];
            m_cornerVertex[a] = m_cornerVertex[b];
            m_cornerVertex[b] = tv;
            const Vec2 tu = m_cornerUv[a];
            m_cornerUv[a] = m_cornerUv[b];
            m_cornerUv[b] = tu;
        }
    }
    markDirty();
}

void EditableMesh::append(const EditableMesh& other) {
    const u32 base = m_positions.size();
    for (const Vec3& p : other.m_positions) m_positions.push(p);
    Array<u32> verts;
    Array<Vec2> uvs;
    for (u32 f = 0; f < other.faceCount(); ++f) {
        verts.clear();
        uvs.clear();
        for (u32 h = other.m_faceFirst[f]; h < other.m_faceFirst[f + 1]; ++h) {
            verts.push(other.m_cornerVertex[h] + base);
            uvs.push(other.m_cornerUv[h]);
        }
        addFace(verts.span(), uvs.span(), other.m_faceMaterial[f], other.m_faceSmooth[f] != 0);
    }
    markDirty();
}

EditableMesh EditableMesh::fromMesh(const Mesh& mesh, bool weld) {
    EditableMesh out;
    Array<u32> group;
    if (weld) {
        const u32 groups = detail::groupByPosition(mesh.positions.span(), group);
        out.m_positions.resize(groups);
        for (u32 v = 0; v < mesh.positions.size(); ++v) out.m_positions[group[v]] = mesh.positions[v];
    } else {
        out.m_positions = mesh.positions;
        group.resize(mesh.positions.size());
        for (u32 v = 0; v < group.size(); ++v) group[v] = v;
    }
    const Array<Submesh> submeshes = mesh.resolvedSubmeshes();
    for (const Submesh& s : submeshes) {
        for (u32 i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) {
            const u32 v[3] = {group[mesh.indices[i]], group[mesh.indices[i + 1]], group[mesh.indices[i + 2]]};
            Vec2 uv[3] = {};
            if (!mesh.uvs.empty()) {
                for (u32 k = 0; k < 3; ++k) uv[k] = mesh.uvs[mesh.indices[i + k]];
            }
            out.addFace(Span<const u32>(v, 3), Span<const Vec2>(uv, 3), s.material, true);
        }
    }
    return out;
}

// --- Queries --------------------------------------------------------------------------------------------

void EditableMesh::faceVertices(u32 f, Array<u32>& out) const {
    out.clear();
    for (u32 h = m_faceFirst[f]; h < m_faceFirst[f + 1]; ++h) out.push(m_cornerVertex[h]);
}

Vec3 EditableMesh::faceNormal(u32 f) const {
    Vec3 n{};
    const u32 first = m_faceFirst[f], end = m_faceFirst[f + 1];
    for (u32 h = first; h < end; ++h) {
        const Vec3 a = m_positions[m_cornerVertex[h]];
        const Vec3 b = m_positions[m_cornerVertex[h + 1 < end ? h + 1 : first]];
        n += Vec3{(a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)};
    }
    return detail::safeNormalize(n, Vec3{0, 0, 1});
}

Vec3 EditableMesh::faceCenter(u32 f) const {
    Vec3 c{};
    for (u32 h = m_faceFirst[f]; h < m_faceFirst[f + 1]; ++h) c += m_positions[m_cornerVertex[h]];
    return c / static_cast<f32>(faceSize(f));
}

f32 EditableMesh::faceArea(u32 f) const {
    Vec3 n{};
    const u32 first = m_faceFirst[f], end = m_faceFirst[f + 1];
    const Vec3 o = m_positions[m_cornerVertex[first]];
    for (u32 h = first + 1; h + 1 < end; ++h) n += cross(m_positions[m_cornerVertex[h]] - o, m_positions[m_cornerVertex[h + 1]] - o);
    return length(n) * 0.5f;
}

u32 EditableMesh::next(u32 h) const {
    const u32 f = m_cornerFace[h];
    return h + 1 < m_faceFirst[f + 1] ? h + 1 : m_faceFirst[f];
}

u32 EditableMesh::prev(u32 h) const {
    const u32 f = m_cornerFace[h];
    return h > m_faceFirst[f] ? h - 1 : m_faceFirst[f + 1] - 1;
}

u32 EditableMesh::twin(u32 h) const {
    ensureConnectivity();
    return m_twin[h];
}

u32 EditableMesh::vertexHalfEdge(u32 vertex) const {
    ensureConnectivity();
    return m_vertexHalfEdge[vertex];
}

void EditableMesh::ensureConnectivity() const {
    if (!m_dirty) return;
    m_dirty = false;
    m_manifold = true;
    const u32 n = m_cornerVertex.size();
    m_twin.resize(n);
    for (u32& t : m_twin) t = kNone;
    m_vertexHalfEdge.resize(m_positions.size());
    for (u32& v : m_vertexHalfEdge) v = kNone;
    HashMap<u64, u32> directed;
    directed.reserve(n);
    for (u32 h = 0; h < n; ++h) {
        const u64 key = detail::directedKey(origin(h), target(h));
        if (directed.find(key)) m_manifold = false; // the same directed edge twice: inconsistent or non-manifold
        else directed.set(key, h);
    }
    HashMap<u64, u32> edgeUse;
    edgeUse.reserve(n);
    for (u32 h = 0; h < n; ++h) {
        const u64 key = detail::edgeKey(origin(h), target(h));
        u32* count = edgeUse.find(key);
        if (count) ++*count;
        else edgeUse.set(key, 1);
    }
    for (u32 h = 0; h < n; ++h) {
        const u32* count = edgeUse.find(detail::edgeKey(origin(h), target(h)));
        if (*count > 2) {
            m_manifold = false;
            continue;
        }
        if (const u32* t = directed.find(detail::directedKey(target(h), origin(h)))) {
            if (*count == 2) m_twin[h] = *t;
        }
    }
    // Vertex links: prefer an outgoing boundary half-edge so fans start at the boundary.
    for (u32 h = 0; h < n; ++h) {
        const u32 v = origin(h);
        if (m_vertexHalfEdge[v] == kNone || m_twin[h] == kNone) m_vertexHalfEdge[v] = h;
    }
}

u32 EditableMesh::findHalfEdge(u32 a, u32 b) const {
    const u32 start = vertexHalfEdge(a);
    if (start == kNone) return kNone;
    // Walk the fan; fall back to a scan for non-manifold vertices.
    Array<u32> fan;
    outgoing(a, fan);
    for (u32 h : fan) {
        if (target(h) == b) return h;
    }
    for (u32 h = 0; h < m_cornerVertex.size(); ++h) {
        if (origin(h) == a && target(h) == b) return h;
    }
    return kNone;
}

void EditableMesh::outgoing(u32 vertex, Array<u32>& out) const {
    out.clear();
    const u32 start = vertexHalfEdge(vertex);
    if (start == kNone) return;
    u32 h = start;
    for (u32 guard = 0; guard < 4096; ++guard) {
        out.push(h);
        const u32 t = m_twin[prev(h)];
        if (t == kNone || t == start) break;
        h = t;
    }
}

bool EditableMesh::isBoundaryVertex(u32 vertex) const {
    const u32 h = vertexHalfEdge(vertex);
    if (h == kNone) return false;
    if (m_twin[h] == kNone) return true;
    Array<u32> fan;
    outgoing(vertex, fan);
    return m_twin[prev(fan.back())] == kNone;
}

u32 EditableMesh::valence(u32 vertex) const {
    Array<u32> fan;
    outgoing(vertex, fan);
    return fan.size() + (isBoundaryVertex(vertex) ? 1 : 0);
}

u32 EditableMesh::edgeCount() const {
    ensureConnectivity();
    u32 edges = 0;
    for (u32 h = 0; h < m_cornerVertex.size(); ++h) {
        if (m_twin[h] == kNone || h < m_twin[h]) ++edges;
    }
    return edges;
}

bool EditableMesh::isClosed() const {
    ensureConnectivity();
    for (u32 t : m_twin) {
        if (t == kNone) return false;
    }
    return true;
}

bool EditableMesh::isManifold() const {
    ensureConnectivity();
    return m_manifold;
}

Aabb EditableMesh::bounds() const {
    Aabb box = Aabb::empty();
    for (const Vec3& p : m_positions) {
        box.min = min(box.min, p);
        box.max = max(box.max, p);
    }
    return box;
}

f32 EditableMesh::volume() const {
    f64 v = 0.0;
    for (u32 f = 0; f < faceCount(); ++f) {
        const u32 first = m_faceFirst[f];
        const Vec3 o = m_positions[m_cornerVertex[first]];
        for (u32 h = first + 1; h + 1 < m_faceFirst[f + 1]; ++h) {
            v += static_cast<f64>(dot(o, cross(m_positions[m_cornerVertex[h]], m_positions[m_cornerVertex[h + 1]])));
        }
    }
    return static_cast<f32>(v / 6.0);
}

// --- Triangulation and export -------------------------------------------------------------------------

void triangulatePolygon(Span<const Vec3> points, Array<u32>& triangles) {
    const u32 n = points.size();
    if (n < 3) return;
    if (n == 3) {
        triangles.pushAll(0u, 1u, 2u);
        return;
    }
    // Newell normal, then a 2D frame in the polygon's plane.
    Vec3 normal{};
    for (u32 i = 0; i < n; ++i) {
        const Vec3 a = points[i], b = points[(i + 1) % n];
        normal += Vec3{(a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)};
    }
    normal = detail::safeNormalize(normal, Vec3{0, 0, 1});
    const Vec3 u = detail::safeNormalize(abs(normal.x) < 0.9f ? cross(normal, Vec3{1, 0, 0}) : cross(normal, Vec3{0, 1, 0}), Vec3{1, 0, 0});
    const Vec3 v = cross(normal, u);
    Array<Vec2> p;
    p.resize(n);
    for (u32 i = 0; i < n; ++i) p[i] = Vec2{dot(points[i], u), dot(points[i], v)};
    auto cross2 = [](Vec2 a, Vec2 b, Vec2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    Array<u32> remaining;
    for (u32 i = 0; i < n; ++i) remaining.push(i);
    u32 guard = 0;
    while (remaining.size() > 3 && guard++ < n * n) {
        bool clipped = false;
        const u32 m = remaining.size();
        for (u32 i = 0; i < m; ++i) {
            const u32 ia = remaining[(i + m - 1) % m], ib = remaining[i], ic = remaining[(i + 1) % m];
            const Vec2 a = p[ia], b = p[ib], c = p[ic];
            if (cross2(a, b, c) <= 1e-12f) continue; // reflex or degenerate
            bool inside = false;
            for (u32 j = 0; j < m && !inside; ++j) {
                const u32 k = remaining[j];
                if (k == ia || k == ib || k == ic) continue;
                const Vec2 q = p[k];
                inside = cross2(a, b, q) >= 0.0f && cross2(b, c, q) >= 0.0f && cross2(c, a, q) >= 0.0f;
            }
            if (inside) continue;
            triangles.pushAll(ia, ib, ic);
            remaining.removeAt(i);
            clipped = true;
            break;
        }
        if (!clipped) break; // degenerate polygon: fall back to a fan for the rest
    }
    for (u32 i = 1; i + 1 < remaining.size(); ++i) triangles.pushAll(remaining[0], remaining[i], remaining[i + 1]);
}

Mesh EditableMesh::toMesh(f32 smoothingAngle) const {
    Mesh out;
    const u32 faces = faceCount();
    if (faces == 0) return out;
    Array<Vec3> faceNormals;
    faceNormals.resize(faces);
    for (u32 f = 0; f < faces; ++f) faceNormals[f] = faceNormal(f);
    // Corner angles weight the smooth normals.
    const u32 corners = m_cornerVertex.size();
    Array<f32> angles;
    angles.resize(corners);
    for (u32 h = 0; h < corners; ++h) {
        const Vec3 p = m_positions[origin(h)];
        const Vec3 e0 = detail::safeNormalize(m_positions[target(h)] - p, Vec3{});
        const Vec3 e1 = detail::safeNormalize(m_positions[origin(prev(h))] - p, Vec3{});
        angles[h] = acos(clamp(dot(e0, e1), -1.0f, 1.0f));
    }
    detail::Buckets cornersOf;
    cornersOf.build(m_positions.size(), corners, [&](u32 h) { return m_cornerVertex[h]; });
    const f32 cosAngle = cos(min(smoothingAngle, 3.2f));
    Array<Vec3> normals;
    normals.resize(corners);
    for (u32 h = 0; h < corners; ++h) {
        const u32 f = m_cornerFace[h];
        if (!m_faceSmooth[f]) {
            normals[h] = faceNormals[f];
            continue;
        }
        Vec3 sum{};
        for (u32 other : cornersOf.items(m_cornerVertex[h])) {
            const u32 g = m_cornerFace[other];
            if (!m_faceSmooth[g]) continue;
            if (smoothingAngle < 3.14159f && dot(faceNormals[f], faceNormals[g]) < cosAngle) continue;
            sum += faceNormals[g] * angles[other];
        }
        normals[h] = detail::safeNormalize(sum, faceNormals[f]);
    }
    // Vertices: one per distinct (position, normal, uv).
    Array<u32> cornerVertex;
    cornerVertex.resize(corners);
    detail::DedupTable table(corners);
    Array<u32> firstCorner;
    for (u32 h = 0; h < corners; ++h) {
        struct {
            u32 v;
            Vec3 n;
            Vec2 t;
        } key{m_cornerVertex[h], normals[h], m_cornerUv[h]};
        const u32 found = table.findOrInsert(hash64(&key, sizeof(key)), firstCorner.size(), [&](u32 candidate) {
            const u32 c = firstCorner[candidate];
            return m_cornerVertex[c] == m_cornerVertex[h] && __builtin_memcmp(&normals[c], &normals[h], sizeof(Vec3)) == 0 &&
                   __builtin_memcmp(&m_cornerUv[c], &m_cornerUv[h], sizeof(Vec2)) == 0;
        });
        if (found == firstCorner.size()) {
            firstCorner.push(h);
            out.positions.push(m_positions[m_cornerVertex[h]]);
            out.normals.push(normals[h]);
            out.uvs.push(m_cornerUv[h]);
        }
        cornerVertex[h] = found;
    }
    // Triangles grouped by material.
    u32 maxMaterial = 0;
    for (u32 m : m_faceMaterial) maxMaterial = max(maxMaterial, m);
    Array<Vec3> points;
    Array<u32> local;
    for (u32 material = 0; material <= maxMaterial; ++material) {
        const u32 first = out.indices.size();
        for (u32 f = 0; f < faces; ++f) {
            if (m_faceMaterial[f] != material) continue;
            const u32 begin = m_faceFirst[f], n = faceSize(f);
            points.clear();
            local.clear();
            for (u32 i = 0; i < n; ++i) points.push(m_positions[m_cornerVertex[begin + i]]);
            triangulatePolygon(points.span(), local);
            for (u32 i : local) out.indices.push(cornerVertex[begin + i]);
        }
        if (out.indices.size() > first) out.submeshes.push(Submesh{first, out.indices.size() - first, material});
    }
    generateTangents(out);
    return out;
}

} // namespace nt::geometry
