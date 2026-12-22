#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Boolean.h>
#include <Nothonics/Geometry/Modeling.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"
#include "PolygonSoup.h"

namespace nt::geometry {

namespace {

struct CsgVertex {
    Vec3 position;
    Vec2 uv;
};

struct CsgPolygon {
    Array<CsgVertex> vertices;
    Vec3 normal;
    f32 w = 0.0f; // plane: dot(normal, p) = w
    u32 material = 0;
    bool smooth = true;

    void computePlane() {
        // Newell's normal: robust for slightly non-planar input.
        Vec3 n{};
        const u32 count = vertices.size();
        for (u32 i = 0; i < count; ++i) {
            const Vec3 a = vertices[i].position, b = vertices[(i + 1) % count].position;
            n += Vec3{(a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)};
        }
        normal = detail::safeNormalize(n, Vec3{0, 0, 1});
        w = dot(normal, vertices[0].position);
    }
    void flip() {
        for (u32 i = 0; i < vertices.size() / 2; ++i) {
            const CsgVertex t = vertices[i];
            vertices[i] = vertices[vertices.size() - 1 - i];
            vertices[vertices.size() - 1 - i] = t;
        }
        normal = -normal;
        w = -w;
    }
};

struct CsgPlane {
    Vec3 normal;
    f32 w = 0.0f;
    bool valid = false;
};

enum : u32 { kCoplanar = 0, kFront = 1, kBack = 2, kSpanning = 3 };

// Splits a polygon by a plane into the lists it belongs to (csg.js semantics).
void splitPolygon(const CsgPlane& plane, const CsgPolygon& polygon, f32 epsilon, Array<CsgPolygon>& coplanarFront,
                  Array<CsgPolygon>& coplanarBack, Array<CsgPolygon>& front, Array<CsgPolygon>& back) {
    u32 polygonType = 0;
    const u32 n = polygon.vertices.size();
    u32 typesSmall[16];
    Array<u32> typesLarge;
    u32* types = typesSmall;
    if (n > 16) {
        typesLarge.resize(n);
        types = typesLarge.data();
    }
    for (u32 i = 0; i < n; ++i) {
        const f32 t = dot(plane.normal, polygon.vertices[i].position) - plane.w;
        const u32 type = t < -epsilon ? kBack : t > epsilon ? kFront : kCoplanar;
        polygonType |= type;
        types[i] = type;
    }
    switch (polygonType) {
    case kCoplanar: (dot(plane.normal, polygon.normal) > 0.0f ? coplanarFront : coplanarBack).push(polygon); break;
    case kFront: front.push(polygon); break;
    case kBack: back.push(polygon); break;
    default: {
        CsgPolygon f, b;
        f.material = b.material = polygon.material;
        f.smooth = b.smooth = polygon.smooth;
        for (u32 i = 0; i < n; ++i) {
            const u32 j = (i + 1) % n;
            const u32 ti = types[i], tj = types[j];
            const CsgVertex& vi = polygon.vertices[i];
            const CsgVertex& vj = polygon.vertices[j];
            if (ti != kBack) f.vertices.push(vi);
            if (ti != kFront) b.vertices.push(vi);
            if ((ti | tj) == kSpanning) {
                const f32 t = (plane.w - dot(plane.normal, vi.position)) / dot(plane.normal, vj.position - vi.position);
                const CsgVertex v{lerp(vi.position, vj.position, t), lerp(vi.uv, vj.uv, t)};
                f.vertices.push(v);
                b.vertices.push(v);
            }
        }
        if (f.vertices.size() >= 3) {
            f.normal = polygon.normal;
            f.w = polygon.w;
            front.push(static_cast<CsgPolygon&&>(f));
        }
        if (b.vertices.size() >= 3) {
            b.normal = polygon.normal;
            b.w = polygon.w;
            back.push(static_cast<CsgPolygon&&>(b));
        }
        break;
    }
    }
}

// A BSP tree in a node pool (iterative algorithms: no recursion depth limits).
class Bsp {
public:
    explicit Bsp(f32 epsilon) : m_epsilon(epsilon) {}

    void build(Array<CsgPolygon> polygons) {
        if (m_nodes.empty()) m_nodes.push(Node{});
        struct Work {
            u32 node;
            Array<CsgPolygon> polygons;
        };
        Array<Work> stack;
        stack.push(Work{0, static_cast<Array<CsgPolygon>&&>(polygons)});
        while (!stack.empty()) {
            Work work = static_cast<Work&&>(stack.back());
            stack.pop();
            if (work.polygons.empty()) continue;
            if (!m_nodes[work.node].plane.valid) {
                m_nodes[work.node].plane = CsgPlane{work.polygons[0].normal, work.polygons[0].w, true};
            }
            const CsgPlane plane = m_nodes[work.node].plane;
            Array<CsgPolygon> front, back, coplanar;
            for (const CsgPolygon& p : work.polygons) splitPolygon(plane, p, m_epsilon, coplanar, coplanar, front, back);
            for (CsgPolygon& p : coplanar) m_nodes[work.node].polygons.push(static_cast<CsgPolygon&&>(p));
            if (!front.empty()) {
                if (m_nodes[work.node].front == kNone) {
                    m_nodes[work.node].front = m_nodes.size();
                    m_nodes.push(Node{});
                }
                stack.push(Work{m_nodes[work.node].front, static_cast<Array<CsgPolygon>&&>(front)});
            }
            if (!back.empty()) {
                if (m_nodes[work.node].back == kNone) {
                    m_nodes[work.node].back = m_nodes.size();
                    m_nodes.push(Node{});
                }
                stack.push(Work{m_nodes[work.node].back, static_cast<Array<CsgPolygon>&&>(back)});
            }
        }
    }

    // The parts of `polygons` outside this solid (in front of every leaf).
    Array<CsgPolygon> clipPolygons(Array<CsgPolygon> polygons) const {
        Array<CsgPolygon> out;
        if (m_nodes.empty()) return polygons;
        struct Work {
            u32 node;
            Array<CsgPolygon> polygons;
        };
        Array<Work> stack;
        stack.push(Work{0, static_cast<Array<CsgPolygon>&&>(polygons)});
        while (!stack.empty()) {
            Work work = static_cast<Work&&>(stack.back());
            stack.pop();
            const Node& node = m_nodes[work.node];
            if (!node.plane.valid) {
                for (CsgPolygon& p : work.polygons) out.push(static_cast<CsgPolygon&&>(p));
                continue;
            }
            Array<CsgPolygon> front, back;
            for (const CsgPolygon& p : work.polygons) splitPolygon(node.plane, p, m_epsilon, front, back, front, back);
            if (node.front != kNone) stack.push(Work{node.front, static_cast<Array<CsgPolygon>&&>(front)});
            else
                for (CsgPolygon& p : front) out.push(static_cast<CsgPolygon&&>(p));
            if (node.back != kNone) stack.push(Work{node.back, static_cast<Array<CsgPolygon>&&>(back)});
            // Polygons behind a leaf's back are inside the solid: dropped.
        }
        return out;
    }

    // Removes this tree's polygons inside `other`.
    void clipTo(const Bsp& other) {
        for (Node& node : m_nodes) node.polygons = other.clipPolygons(static_cast<Array<CsgPolygon>&&>(node.polygons));
    }

    void invert() {
        for (Node& node : m_nodes) {
            for (CsgPolygon& p : node.polygons) p.flip();
            node.plane.normal = -node.plane.normal;
            node.plane.w = -node.plane.w;
            const u32 t = node.front;
            node.front = node.back;
            node.back = t;
        }
    }

    Array<CsgPolygon> allPolygons() const {
        Array<CsgPolygon> out;
        for (const Node& node : m_nodes) {
            for (const CsgPolygon& p : node.polygons) out.push(p);
        }
        return out;
    }

private:
    struct Node {
        CsgPlane plane;
        Array<CsgPolygon> polygons;
        u32 front = kNone;
        u32 back = kNone;
    };
    Array<Node> m_nodes;
    f32 m_epsilon;
};

Array<CsgPolygon> toPolygons(const EditableMesh& mesh) {
    Array<CsgPolygon> out;
    for (u32 f = 0; f < mesh.faceCount(); ++f) {
        CsgPolygon p;
        const u32 first = mesh.faceHalfEdge(f);
        for (u32 i = 0; i < mesh.faceSize(f); ++i) p.vertices.push(CsgVertex{mesh.position(mesh.origin(first + i)), mesh.uv(first + i)});
        p.material = mesh.faceMaterial(f);
        p.smooth = mesh.faceSmooth(f);
        p.computePlane();
        out.push(static_cast<CsgPolygon&&>(p));
    }
    return out;
}

// Inserts vertices that lie on a boundary edge into the polygons using that edge (CSG leaves
// T-junctions where a polygon was split on one side only).
bool repairTJunctions(EditableMesh& mesh, f32 epsilon) {
    detail::PolygonSoup soup = detail::PolygonSoup::from(mesh);
    bool changed = false;
    Array<u32> onEdge;
    Array<f32> params;
    for (detail::Polygon& poly : soup.polygons) {
        detail::Polygon rebuilt;
        rebuilt.material = poly.material;
        rebuilt.smooth = poly.smooth;
        const u32 n = poly.vertices.size();
        for (u32 i = 0; i < n; ++i) {
            const u32 a = poly.vertices[i], b = poly.vertices[(i + 1) % n];
            rebuilt.vertices.push(a);
            rebuilt.uvs.push(poly.uvs[i]);
            const u32 h = mesh.findHalfEdge(a, b);
            if (h == kNone || mesh.twin(h) != kNone) continue;
            const Vec3 pa = mesh.position(a), pb = mesh.position(b);
            const Vec3 d = pb - pa;
            const f32 len2 = lengthSquared(d);
            if (len2 <= 0.0f) continue;
            onEdge.clear();
            params.clear();
            for (u32 v = 0; v < mesh.vertexCount(); ++v) {
                if (v == a || v == b) continue;
                const Vec3 p = mesh.position(v);
                const f32 t = dot(p - pa, d) / len2;
                if (t <= 1e-6f || t >= 1.0f - 1e-6f) continue;
                if (distanceSquared(pa + d * t, p) > epsilon * epsilon) continue;
                // Insertion order by parameter.
                u32 at = params.size();
                while (at > 0 && params[at - 1] > t) --at;
                params.push(0.0f);
                onEdge.push(0);
                for (u32 k = params.size() - 1; k > at; --k) {
                    params[k] = params[k - 1];
                    onEdge[k] = onEdge[k - 1];
                }
                params[at] = t;
                onEdge[at] = v;
            }
            for (u32 k = 0; k < onEdge.size(); ++k) {
                rebuilt.vertices.push(onEdge[k]);
                rebuilt.uvs.push(lerp(poly.uvs[i], poly.uvs[(i + 1) % n], params[k]));
                changed = true;
            }
        }
        poly = static_cast<detail::Polygon&&>(rebuilt);
    }
    if (changed) soup.write(mesh);
    return changed;
}

} // namespace

EditableMesh booleanOp(const EditableMesh& meshA, const EditableMesh& meshB, BooleanOp op, f32 epsilon) {
    Bsp a(epsilon), b(epsilon);
    a.build(toPolygons(meshA));
    b.build(toPolygons(meshB));
    switch (op) {
    case BooleanOp::Union:
        a.clipTo(b);
        b.clipTo(a);
        b.invert();
        b.clipTo(a);
        b.invert();
        a.build(b.allPolygons());
        break;
    case BooleanOp::Subtract:
        a.invert();
        a.clipTo(b);
        b.clipTo(a);
        b.invert();
        b.clipTo(a);
        b.invert();
        a.build(b.allPolygons());
        a.invert();
        break;
    case BooleanOp::Intersect:
        a.invert();
        b.clipTo(a);
        b.invert();
        a.clipTo(b);
        b.clipTo(a);
        a.build(b.allPolygons());
        a.invert();
        break;
    }
    // Polygons to a mesh: weld coincident corners, then close T-junctions.
    EditableMesh out;
    Array<u32> verts;
    Array<Vec2> uvs;
    for (const CsgPolygon& p : a.allPolygons()) {
        verts.clear();
        uvs.clear();
        for (const CsgVertex& v : p.vertices) {
            verts.push(out.addVertex(v.position));
            uvs.push(v.uv);
        }
        out.addFace(verts.span(), uvs.span(), p.material, p.smooth);
    }
    const f32 weld = epsilon * 10.0f;
    weldVertices(out, weld);
    for (u32 pass = 0; pass < 3 && repairTJunctions(out, weld); ++pass) {
    }
    return out;
}

} // namespace nt::geometry
