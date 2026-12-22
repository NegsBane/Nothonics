#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Subdivision.h>

#include "GeometryInternal.h"

namespace nt::geometry {

namespace {

EditableMesh subdivideOnce(const EditableMesh& mesh) {
    const u32 vertices = mesh.vertexCount();
    const u32 faces = mesh.faceCount();
    EditableMesh out;
    // Vertex points keep the original indices; face points follow, then edge points.
    for (u32 v = 0; v < vertices; ++v) out.addVertex(mesh.position(v));
    Array<Vec3> facePoints;
    facePoints.resize(faces);
    for (u32 f = 0; f < faces; ++f) {
        facePoints[f] = mesh.faceCenter(f);
        out.addVertex(facePoints[f]);
    }
    const u32 corners = mesh.halfEdgeCount();
    HashMap<u64, u32> edgePoint;
    edgePoint.reserve(corners);
    auto edgeVertex = [&](u32 h) { return *edgePoint.find(detail::edgeKey(mesh.origin(h), mesh.target(h))); };
    for (u32 h = 0; h < corners; ++h) {
        const u64 key = detail::edgeKey(mesh.origin(h), mesh.target(h));
        if (edgePoint.contains(key)) continue;
        const Vec3 a = mesh.position(mesh.origin(h)), b = mesh.position(mesh.target(h));
        const u32 t = mesh.twin(h);
        const Vec3 p = t == kNone ? (a + b) * 0.5f : (a + b + facePoints[mesh.face(h)] + facePoints[mesh.face(t)]) * 0.25f;
        edgePoint.set(key, out.addVertex(p));
    }
    // Vertex points from their neighborhoods.
    Array<Vec3> faceSum, midSum, boundarySum;
    Array<u32> faceCountOf, edgeCountOf, boundaryCountOf;
    faceSum.resize(vertices);
    midSum.resize(vertices);
    boundarySum.resize(vertices);
    faceCountOf.resize(vertices);
    edgeCountOf.resize(vertices);
    boundaryCountOf.resize(vertices);
    for (u32 v = 0; v < vertices; ++v) {
        faceSum[v] = midSum[v] = boundarySum[v] = Vec3{};
        faceCountOf[v] = edgeCountOf[v] = boundaryCountOf[v] = 0;
    }
    for (u32 h = 0; h < corners; ++h) {
        const u32 a = mesh.origin(h), b = mesh.target(h);
        const Vec3 mid = (mesh.position(a) + mesh.position(b)) * 0.5f;
        faceSum[a] += facePoints[mesh.face(h)];
        ++faceCountOf[a];
        midSum[a] += mid;
        ++edgeCountOf[a];
        if (mesh.twin(h) == kNone) {
            // A boundary edge: counted once by the half-edge, so its target needs it too.
            midSum[b] += mid;
            ++edgeCountOf[b];
            boundarySum[a] += mesh.position(b);
            ++boundaryCountOf[a];
            boundarySum[b] += mesh.position(a);
            ++boundaryCountOf[b];
        }
    }
    for (u32 v = 0; v < vertices; ++v) {
        if (faceCountOf[v] == 0) continue;
        const Vec3 p = mesh.position(v);
        if (boundaryCountOf[v] == 2) {
            out.setPosition(v, (boundarySum[v] + p * 6.0f) * 0.125f);
        } else if (boundaryCountOf[v] > 0) {
            out.setPosition(v, p); // non-manifold boundary: keep in place
        } else {
            const f32 n = static_cast<f32>(edgeCountOf[v]);
            const Vec3 q = faceSum[v] / static_cast<f32>(faceCountOf[v]);
            const Vec3 r = midSum[v] / n;
            out.setPosition(v, (q + r * 2.0f + p * (n - 3.0f)) / n);
        }
    }
    // A quad per face corner.
    for (u32 f = 0; f < faces; ++f) {
        const u32 first = mesh.faceHalfEdge(f);
        const u32 n = mesh.faceSize(f);
        Vec2 uvCenter{};
        for (u32 i = 0; i < n; ++i) uvCenter += mesh.uv(first + i);
        uvCenter = uvCenter / static_cast<f32>(n);
        for (u32 i = 0; i < n; ++i) {
            const u32 h = first + i;
            const u32 p = mesh.prev(h), nx = mesh.next(h);
            const u32 quad[4] = {mesh.origin(h), edgeVertex(h), vertices + f, edgeVertex(p)};
            const Vec2 uv[4] = {mesh.uv(h), (mesh.uv(h) + mesh.uv(nx)) * 0.5f, uvCenter, (mesh.uv(p) + mesh.uv(h)) * 0.5f};
            out.addFace(Span<const u32>(quad, 4), Span<const Vec2>(uv, 4), mesh.faceMaterial(f), mesh.faceSmooth(f));
        }
    }
    return out;
}

} // namespace

EditableMesh subdivideCatmullClark(const EditableMesh& mesh, u32 levels) {
    EditableMesh current = mesh;
    for (u32 i = 0; i < levels; ++i) current = subdivideOnce(current);
    return current;
}

} // namespace nt::geometry
