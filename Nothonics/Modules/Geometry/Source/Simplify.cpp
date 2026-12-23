#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Simplify.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

namespace {

// Symmetric 4x4 quadric (10 coefficients), in double precision.
struct Quadric {
    f64 a2 = 0, ab = 0, ac = 0, ad = 0, b2 = 0, bc = 0, bd = 0, c2 = 0, cd = 0, d2 = 0;
    f64 total = 0; // of the weights
    static Quadric plane(Vec3 n, f32 d, f64 weight) {
        Quadric q;
        const f64 a = n.x, b = n.y, c = n.z, e = d;
        q.a2 = a * a * weight;
        q.ab = a * b * weight;
        q.ac = a * c * weight;
        q.ad = a * e * weight;
        q.b2 = b * b * weight;
        q.bc = b * c * weight;
        q.bd = b * e * weight;
        q.c2 = c * c * weight;
        q.cd = c * e * weight;
        q.d2 = e * e * weight;
        q.total = weight;
        return q;
    }
    void add(const Quadric& o) {
        a2 += o.a2;
        ab += o.ab;
        ac += o.ac;
        ad += o.ad;
        b2 += o.b2;
        bc += o.bc;
        bd += o.bd;
        c2 += o.c2;
        cd += o.cd;
        d2 += o.d2;
        total += o.total;
    }
    f64 error(Vec3 p) const {
        const f64 x = p.x, y = p.y, z = p.z;
        return a2 * x * x + 2 * ab * x * y + 2 * ac * x * z + 2 * ad * x + b2 * y * y + 2 * bc * y * z + 2 * bd * y + c2 * z * z + 2 * cd * z + d2;
    }
};

enum class Kind : u8 { Manifold, Border, Locked };

struct Collapse {
    f64 cost;     // how much surface moves how far: what costs least goes first
    f64 distance; // squared, how far on average
    u32 from, to;
    u32 fromVersion, toVersion;
};

class MinHeap {
public:
    void push(const Collapse& c) {
        m_items.push(c);
        u32 i = m_items.size() - 1;
        while (i > 0) {
            const u32 parent = (i - 1) / 2;
            if (m_items[parent].cost <= m_items[i].cost) break;
            swap(i, parent);
            i = parent;
        }
    }
    bool empty() const { return m_items.empty(); }
    Collapse pop() {
        const Collapse top = m_items[0];
        m_items[0] = m_items.back();
        m_items.pop();
        u32 i = 0;
        for (;;) {
            const u32 l = i * 2 + 1, r = l + 1;
            u32 smallest = i;
            if (l < m_items.size() && m_items[l].cost < m_items[smallest].cost) smallest = l;
            if (r < m_items.size() && m_items[r].cost < m_items[smallest].cost) smallest = r;
            if (smallest == i) break;
            swap(i, smallest);
            i = smallest;
        }
        return top;
    }

private:
    void swap(u32 a, u32 b) {
        const Collapse t = m_items[a];
        m_items[a] = m_items[b];
        m_items[b] = t;
    }
    Array<Collapse> m_items;
};

} // namespace

SimplifyResult simplify(Mesh& mesh, const SimplifySettings& settings) {
    SimplifyResult result;
    const u32 vertexCount = mesh.positions.size();
    const u32 triangleCount = mesh.triangleCount();
    result.triangles = triangleCount;
    if (triangleCount == 0 || triangleCount <= settings.targetTriangles) return result;
    const Aabb box = mesh.bounds();
    const f32 extent = max(length(box.max - box.min), 1e-12f);
    const f64 maxDistance = static_cast<f64>(settings.maxError * extent) * (settings.maxError * extent);

    // Triangles with their submesh.
    Array<u32> tris = mesh.indices;
    Array<u32> triSubmesh;
    triSubmesh.resize(triangleCount);
    const Array<Submesh> submeshes = mesh.resolvedSubmeshes();
    for (u32 s = 0; s < submeshes.size(); ++s) {
        for (u32 t = submeshes[s].firstIndex / 3; t < (submeshes[s].firstIndex + submeshes[s].indexCount) / 3; ++t) triSubmesh[t] = s;
    }
    Array<u8> dead;
    dead.resize(triangleCount);
    for (u8& d : dead) d = 0;

    // Vertex kinds: seams (positions shared by several vertices) and non-manifold vertices lock.
    Array<u32> posOf;
    const u32 positions = detail::groupByPosition(mesh.positions.span(), posOf);
    Array<u32> verticesAtPos;
    verticesAtPos.resize(positions);
    for (u32& c : verticesAtPos) c = 0;
    for (u32 v = 0; v < vertexCount; ++v) ++verticesAtPos[posOf[v]];
    HashMap<u64, u32> edgeUse;
    for (u32 t = 0; t < triangleCount; ++t) {
        for (u32 k = 0; k < 3; ++k) {
            const u64 key = detail::edgeKey(posOf[tris[t * 3 + k]], posOf[tris[t * 3 + (k + 1) % 3]]);
            u32* c = edgeUse.find(key);
            if (c) ++*c;
            else edgeUse.set(key, 1);
        }
    }
    Array<Kind> kind;
    kind.resize(vertexCount);
    for (u32 v = 0; v < vertexCount; ++v) kind[v] = verticesAtPos[posOf[v]] > 1 ? Kind::Locked : Kind::Manifold;
    auto isBorderEdge = [&](u32 a, u32 b) {
        const u32* c = edgeUse.find(detail::edgeKey(posOf[a], posOf[b]));
        return c && *c == 1;
    };
    for (u32 t = 0; t < triangleCount; ++t) {
        for (u32 k = 0; k < 3; ++k) {
            const u32 a = tris[t * 3 + k], b = tris[t * 3 + (k + 1) % 3];
            const u32 uses = *edgeUse.find(detail::edgeKey(posOf[a], posOf[b]));
            if (uses > 2) {
                kind[a] = kind[b] = Kind::Locked;
            } else if (uses == 1) {
                const u32 ends[2] = {a, b};
                for (u32 v : ends) {
                    if (kind[v] != Kind::Locked) kind[v] = settings.lockBorders ? Kind::Locked : Kind::Border;
                }
            }
        }
    }

    // Quadrics: triangle planes (area weighted) plus planes along borders that keep them in place.
    Array<Quadric> quadric;
    quadric.resize(vertexCount);
    for (u32 t = 0; t < triangleCount; ++t) {
        const Vec3 p0 = mesh.positions[tris[t * 3]], p1 = mesh.positions[tris[t * 3 + 1]], p2 = mesh.positions[tris[t * 3 + 2]];
        const Vec3 c = cross(p1 - p0, p2 - p0);
        const f32 area = length(c) * 0.5f;
        if (area <= 0.0f) continue;
        const Vec3 n = c * (0.5f / area);
        const Quadric q = Quadric::plane(n, -dot(n, p0), area);
        for (u32 k = 0; k < 3; ++k) quadric[tris[t * 3 + k]].add(q);
        for (u32 k = 0; k < 3; ++k) {
            const u32 a = tris[t * 3 + k], b = tris[t * 3 + (k + 1) % 3];
            if (!isBorderEdge(a, b)) continue;
            const Vec3 pa = mesh.positions[a], pb = mesh.positions[b];
            const Vec3 bn = detail::safeNormalize(cross(pb - pa, n), Vec3{});
            const f32 len2 = lengthSquared(pb - pa);
            const Quadric border = Quadric::plane(bn, -dot(bn, pa), len2 * 10.0f);
            quadric[a].add(border);
            quadric[b].add(border);
        }
    }

    // Vertex -> triangles.
    Array<Array<u32>> trianglesOf;
    trianglesOf.resize(vertexCount);
    for (u32 t = 0; t < triangleCount; ++t) {
        for (u32 k = 0; k < 3; ++k) trianglesOf[tris[t * 3 + k]].push(t);
    }
    Array<u32> version;
    version.resize(vertexCount);
    for (u32& v : version) v = 0;
    Array<u8> removed;
    removed.resize(vertexCount);
    for (u8& r : removed) r = 0;

    auto allowed = [&](u32 from, u32 to) {
        // Nothing moves onto a seam either: a triangle could end up using both copies of its position.
        if (removed[from] || removed[to] || kind[from] == Kind::Locked || kind[to] == Kind::Locked) return false;
        if (kind[from] == Kind::Border) return kind[to] != Kind::Manifold && isBorderEdge(from, to);
        return true;
    };
    auto collapse = [&](u32 from, u32 to) {
        Quadric q = quadric[from];
        q.add(quadric[to]);
        const f64 cost = max(q.error(mesh.positions[to]), 0.0);
        return Collapse{cost, q.total > 0.0 ? cost / q.total : 0.0, from, to, version[from], version[to]};
    };
    MinHeap heap;
    auto pushEdges = [&](u32 v) {
        for (u32 t : trianglesOf[v]) {
            if (dead[t]) continue;
            for (u32 k = 0; k < 3; ++k) {
                const u32 w = tris[t * 3 + k];
                if (w == v) continue;
                if (allowed(v, w)) heap.push(collapse(v, w));
                if (allowed(w, v)) heap.push(collapse(w, v));
            }
        }
    };
    for (u32 t = 0; t < triangleCount; ++t) {
        for (u32 k = 0; k < 3; ++k) {
            const u32 a = tris[t * 3 + k], b = tris[t * 3 + (k + 1) % 3];
            if (allowed(a, b)) heap.push(collapse(a, b));
            if (allowed(b, a)) heap.push(collapse(b, a));
        }
    }

    Array<u32> scratch;
    u32 live = triangleCount;
    f64 worst = 0.0;
    while (live > settings.targetTriangles && !heap.empty()) {
        const Collapse c = heap.pop();
        if (!allowed(c.from, c.to)) continue;
        if (c.fromVersion != version[c.from] || c.toVersion != version[c.to]) {
            heap.push(collapse(c.from, c.to));
            continue;
        }
        if (c.distance > maxDistance) continue; // others may still be small enough
        // Still neighbors, and no triangle may flip or collapse to a sliver.
        bool adjacent = false, flips = false;
        const Vec3 target = mesh.positions[c.to];
        for (u32 t : trianglesOf[c.from]) {
            if (dead[t]) continue;
            const u32 a = tris[t * 3], b = tris[t * 3 + 1], d = tris[t * 3 + 2];
            if (a == c.to || b == c.to || d == c.to) {
                adjacent = true;
                continue;
            }
            Vec3 p[3] = {mesh.positions[a], mesh.positions[b], mesh.positions[d]};
            const Vec3 before = cross(p[1] - p[0], p[2] - p[0]);
            for (u32 k = 0; k < 3; ++k) {
                if (tris[t * 3 + k] == c.from) p[k] = target;
            }
            const Vec3 after = cross(p[1] - p[0], p[2] - p[0]);
            if (dot(before, after) <= 0.0f || lengthSquared(after) < lengthSquared(before) * 1e-6f) {
                flips = true;
                break;
            }
        }
        if (!adjacent || flips) continue;
        // Link condition: the endpoints may share only the far vertices of the edge's triangles
        // (otherwise the collapse pinches the surface into a non-manifold edge).
        {
            Array<u32>& shared = scratch;
            shared.clear();
            u32 edgeTriangles = 0;
            for (u32 t : trianglesOf[c.from]) {
                if (dead[t]) continue;
                bool hasTo = false;
                for (u32 k = 0; k < 3; ++k) hasTo = hasTo || tris[t * 3 + k] == c.to;
                if (hasTo) ++edgeTriangles;
                for (u32 k = 0; k < 3; ++k) {
                    const u32 w = tris[t * 3 + k];
                    if (w == c.from || w == c.to) continue;
                    bool seen = false;
                    for (u32 x : shared) seen = seen || x == posOf[w];
                    if (!seen) shared.push(posOf[w]); // positions: seam copies count as one neighbor
                }
            }
            u32 common = 0;
            for (u32 w : shared) {
                bool nearTo = false;
                for (u32 t : trianglesOf[c.to]) {
                    if (dead[t]) continue;
                    for (u32 k = 0; k < 3; ++k) nearTo = nearTo || posOf[tris[t * 3 + k]] == w;
                    if (nearTo) break;
                }
                if (nearTo) ++common;
            }
            if (common > edgeTriangles) continue;
        }
        // Collapse: triangles on the edge die, the others move to the target vertex.
        for (u32 t : trianglesOf[c.from]) {
            if (dead[t]) continue;
            bool onEdge = false;
            for (u32 k = 0; k < 3; ++k) onEdge = onEdge || tris[t * 3 + k] == c.to;
            if (onEdge) {
                dead[t] = 1;
                --live;
                continue;
            }
            for (u32 k = 0; k < 3; ++k) {
                if (tris[t * 3 + k] == c.from) tris[t * 3 + k] = c.to;
            }
            trianglesOf[c.to].push(t);
        }
        removed[c.from] = 1;
        quadric[c.to].add(quadric[c.from]);
        ++version[c.to];
        worst = max(worst, c.distance);
        pushEdges(c.to);
    }

    // Write the surviving triangles back, grouped by submesh.
    mesh.indices.clear();
    Array<Submesh> rebuilt;
    for (u32 s = 0; s < submeshes.size(); ++s) {
        const u32 first = mesh.indices.size();
        for (u32 t = 0; t < triangleCount; ++t) {
            if (dead[t] || triSubmesh[t] != s) continue;
            mesh.indices.pushAll(tris[t * 3], tris[t * 3 + 1], tris[t * 3 + 2]);
        }
        rebuilt.push(Submesh{first, mesh.indices.size() - first, submeshes[s].material});
    }
    if (!mesh.submeshes.empty()) mesh.submeshes = static_cast<Array<Submesh>&&>(rebuilt);
    result.triangles = mesh.triangleCount();
    result.error = static_cast<f32>(sqrt(worst)) / extent;
    return result;
}

void generateLods(const Mesh& mesh, u32 levels, f32 ratio, f32 maxError, Array<Mesh>& out) {
    out.clear();
    if (levels == 0) return;
    out.push(mesh);
    for (u32 level = 1; level < levels; ++level) {
        Mesh next = out.back();
        const u32 before = next.triangleCount();
        SimplifySettings s;
        s.targetTriangles = static_cast<u32>(static_cast<f32>(before) * clamp(ratio, 0.01f, 0.99f));
        s.maxError = maxError;
        simplify(next, s);
        removeUnusedVertices(next);
        if (next.triangleCount() >= before) break; // no further progress within the error bound
        out.push(static_cast<Mesh&&>(next));
    }
}

void generateLods(const Mesh& mesh, u32 levels, f32 ratio, f32 maxError, Array<MeshLod>& out) {
    out.clear();
    const Aabb box = mesh.bounds();
    const f32 extent = length(box.max - box.min);
    u32 before = mesh.triangleCount();
    f32 target = static_cast<f32>(before);
    for (u32 level = 0; level < levels; ++level) {
        // Always from the original, so that the error is measured against it.
        Mesh coarse = mesh;
        coarse.submeshes = mesh.resolvedSubmeshes();
        target *= clamp(ratio, 0.01f, 0.99f);
        SimplifySettings s;
        s.targetTriangles = static_cast<u32>(target);
        s.maxError = maxError;
        const SimplifyResult result = simplify(coarse, s);
        if (result.triangles == 0 || result.triangles * 10 > before * 9) break; // hardly any progress
        before = result.triangles;
        MeshLod lod;
        lod.indices = static_cast<Array<u32>&&>(coarse.indices);
        lod.submeshes = static_cast<Array<Submesh>&&>(coarse.submeshes);
        lod.error = result.error * extent;
        out.push(static_cast<MeshLod&&>(lod));
    }
}

} // namespace nt::geometry
