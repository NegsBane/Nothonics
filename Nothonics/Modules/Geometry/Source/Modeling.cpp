#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Modeling.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"
#include "PolygonSoup.h"

namespace nt::geometry {

using detail::Polygon;
using detail::PolygonSoup;

// --- Extrude --------------------------------------------------------------------------------------------

Array<u32> extrudeFaces(EditableMesh& mesh, Span<const u32> faces, f32 distance) {
    PolygonSoup soup = PolygonSoup::from(mesh);
    Array<u8> selected;
    selected.resize(mesh.faceCount());
    for (u8& s : selected) s = 0;
    for (u32 f : faces) selected[f] = 1;
    // Moved copies of the region's vertices, along the summed normals of the selected faces.
    Array<Vec3> normalSum;
    normalSum.resize(mesh.vertexCount());
    for (Vec3& n : normalSum) n = Vec3{};
    for (u32 f : faces) {
        const Vec3 n = mesh.faceNormal(f);
        for (u32 i = 0; i < mesh.faceSize(f); ++i) normalSum[mesh.faceVertex(f, i)] += n;
    }
    Array<u32> moved;
    moved.resize(mesh.vertexCount());
    for (u32& m : moved) m = kNone;
    for (u32 f : faces) {
        for (u32 i = 0; i < mesh.faceSize(f); ++i) {
            const u32 v = mesh.faceVertex(f, i);
            if (moved[v] != kNone) continue;
            const Vec3 dir = detail::safeNormalize(normalSum[v], mesh.faceNormal(f));
            moved[v] = soup.addVertex(mesh.position(v) + dir * distance);
        }
    }
    // Side quads along the region's boundary.
    for (u32 f : faces) {
        const u32 first = mesh.faceHalfEdge(f);
        for (u32 i = 0; i < mesh.faceSize(f); ++i) {
            const u32 h = first + i;
            const u32 t = mesh.twin(h);
            if (t != kNone && selected[mesh.face(t)]) continue;
            const u32 a = mesh.origin(h), b = mesh.target(h);
            const Vec2 ua = mesh.uv(h), ub = mesh.uv(mesh.next(h));
            Polygon side;
            side.vertices.pushAll(a, b, moved[b], moved[a]);
            side.uvs.pushAll(ua, ub, ub + Vec2{0, 0.25f}, ua + Vec2{0, 0.25f});
            side.material = mesh.faceMaterial(f);
            side.smooth = false;
            soup.polygons.push(static_cast<Polygon&&>(side));
        }
    }
    for (u32 f : faces) {
        for (u32& v : soup.polygons[f].vertices) v = moved[v];
    }
    soup.write(mesh);
    Array<u32> result;
    for (u32 f : faces) result.push(f);
    return result;
}

// --- Inset ------------------------------------------------------------------------------------------------

Array<u32> insetFaces(EditableMesh& mesh, Span<const u32> faces, f32 thickness, f32 depth) {
    PolygonSoup soup = PolygonSoup::from(mesh);
    for (u32 f : faces) {
        const Polygon original = soup.polygons[f];
        const u32 n = original.vertices.size();
        const Vec3 normal = mesh.faceNormal(f);
        Vec2 uvCenter{};
        Vec3 center{};
        for (u32 i = 0; i < n; ++i) {
            uvCenter += original.uvs[i];
            center += mesh.position(original.vertices[i]);
        }
        uvCenter = uvCenter / static_cast<f32>(n);
        center = center / static_cast<f32>(n);
        Array<u32> inner;
        Array<Vec2> innerUv;
        for (u32 i = 0; i < n; ++i) {
            const Vec3 p = mesh.position(original.vertices[i]);
            const Vec3 prevP = mesh.position(original.vertices[(i + n - 1) % n]);
            const Vec3 nextP = mesh.position(original.vertices[(i + 1) % n]);
            const Vec3 inPrev = detail::safeNormalize(cross(normal, p - prevP), Vec3{});
            const Vec3 inNext = detail::safeNormalize(cross(normal, nextP - p), Vec3{});
            const Vec3 bisector = detail::safeNormalize(inPrev + inNext, inNext);
            const f32 scale = thickness / max(dot(bisector, inNext), 0.2f);
            inner.push(soup.addVertex(p + bisector * scale + normal * depth));
            const f32 toCenter = max(distance(p, center), 1e-6f);
            innerUv.push(lerp(original.uvs[i], uvCenter, clamp(scale / toCenter, 0.0f, 1.0f)));
        }
        for (u32 i = 0; i < n; ++i) {
            const u32 j = (i + 1) % n;
            Polygon ring;
            ring.vertices.pushAll(original.vertices[i], original.vertices[j], inner[j], inner[i]);
            ring.uvs.pushAll(original.uvs[i], original.uvs[j], innerUv[j], innerUv[i]);
            ring.material = original.material;
            ring.smooth = original.smooth;
            soup.polygons.push(static_cast<Polygon&&>(ring));
        }
        soup.polygons[f].vertices = static_cast<Array<u32>&&>(inner);
        soup.polygons[f].uvs = static_cast<Array<Vec2>&&>(innerUv);
    }
    soup.write(mesh);
    Array<u32> result;
    for (u32 f : faces) result.push(f);
    return result;
}

// --- Bevel ------------------------------------------------------------------------------------------------

void bevelEdges(EditableMesh& mesh, Span<const u32> halfEdges, f32 width) {
    // Interior edges with interior endpoints only.
    HashMap<u64, u32> selected; // edge key -> one half-edge
    for (u32 h : halfEdges) {
        const u32 t = mesh.twin(h);
        if (t == kNone || mesh.isBoundaryVertex(mesh.origin(h)) || mesh.isBoundaryVertex(mesh.target(h))) continue;
        selected.set(detail::edgeKey(mesh.origin(h), mesh.target(h)), h);
    }
    if (selected.empty()) return;
    auto isSelected = [&](u32 h) { return selected.contains(detail::edgeKey(mesh.origin(h), mesh.target(h))); };

    PolygonSoup soup = PolygonSoup::from(mesh);
    // What replaces each vertex in each face: key (face, vertex).
    HashMap<u64, Array<u32>> replacement;
    auto key = [](u32 face, u32 vertex) { return detail::directedKey(face, vertex); };
    auto copyIn = [&](u32 face, u32 vertex) -> u32 {
        const Array<u32>* r = replacement.find(key(face, vertex));
        return r ? (*r)[0] : vertex;
    };
    Array<u32> fan;
    Array<Polygon> extra;
    for (u32 v = 0; v < mesh.vertexCount(); ++v) {
        mesh.outgoing(v, fan);
        const u32 k = fan.size();
        if (k < 3) continue;
        Array<u32> sel;
        for (u32 i = 0; i < k; ++i) {
            if (isSelected(fan[i])) sel.push(i);
        }
        if (sel.empty()) continue;
        const Vec3 p = mesh.position(v);
        auto dir = [&](u32 i) { return detail::safeNormalize(mesh.position(mesh.target(fan[i % k])) - p, Vec3{}); };
        if (sel.size() == 1) {
            // A beveled edge ends here: its two faces' corners slide along their other edges.
            const u32 s = sel[0];
            const u32 f0 = mesh.face(fan[s]);               // between e_s and e_{s+1}
            const u32 fLast = mesh.face(fan[(s + k - 1) % k]); // between e_{s-1} and e_s
            const u32 cR = soup.addVertex(p + dir(s + 1) * width);
            const u32 cL = soup.addVertex(p + dir(s + k - 1) * width);
            replacement.set(key(f0, v), Array<u32>()).push(cR);
            replacement.set(key(fLast, v), Array<u32>()).push(cL);
            const u32 f1 = mesh.face(fan[(s + 1) % k]);
            const u32 fBefore = mesh.face(fan[(s + k - 2) % k]);
            if (k == 3) {
                Array<u32>& r = replacement.set(key(f1, v), Array<u32>());
                r.pushAll(cL, cR);
            } else {
                Array<u32>& r1 = replacement.set(key(f1, v), Array<u32>());
                r1.pushAll(v, cR);
                Array<u32>& r2 = replacement.set(key(fBefore, v), Array<u32>());
                r2.pushAll(cL, v);
                Polygon fill;
                fill.vertices.pushAll(cR, v, cL);
                fill.uvs.resize(3);
                fill.smooth = false;
                extra.push(static_cast<Polygon&&>(fill));
            }
            continue;
        }
        // Sectors between consecutive beveled edges each get a copy of the vertex.
        Array<u32> copies;
        for (u32 j = 0; j < sel.size(); ++j) {
            const u32 begin = sel[j];
            const u32 end = j + 1 < sel.size() ? sel[j + 1] : sel[0] + k;
            Vec3 slide{};
            for (u32 i = begin + 1; i < end; ++i) slide += dir(i);
            const Vec3 position = end - begin > 1 ? p + detail::safeNormalize(slide, Vec3{}) * width : p + (dir(begin) + dir(end)) * width;
            const u32 c = soup.addVertex(position);
            copies.push(c);
            for (u32 i = begin; i < end; ++i) replacement.set(key(mesh.face(fan[i % k]), v), Array<u32>()).push(c);
        }
        if (copies.size() >= 3) {
            Polygon cap;
            cap.vertices = copies;
            cap.uvs.resize(copies.size());
            cap.smooth = false;
            extra.push(static_cast<Polygon&&>(cap));
        }
    }
    // A quad along each beveled edge.
    for (const auto& entry : selected) {
        const u32 h = entry.value;
        const u32 t = mesh.twin(h);
        const u32 u = mesh.origin(h), w = mesh.target(h);
        const u32 f = mesh.face(h), g = mesh.face(t);
        Polygon quad;
        quad.vertices.pushAll(copyIn(f, u), copyIn(g, u), copyIn(g, w), copyIn(f, w));
        quad.uvs.resize(4);
        quad.material = mesh.faceMaterial(f);
        quad.smooth = false;
        extra.push(static_cast<Polygon&&>(quad));
    }
    // Substitute in the faces.
    for (u32 f = 0; f < soup.polygons.size(); ++f) {
        Polygon& poly = soup.polygons[f];
        Polygon rebuilt;
        rebuilt.material = poly.material;
        rebuilt.smooth = poly.smooth;
        for (u32 i = 0; i < poly.vertices.size(); ++i) {
            const Array<u32>* r = replacement.find(key(f, poly.vertices[i]));
            if (!r) {
                rebuilt.vertices.push(poly.vertices[i]);
                rebuilt.uvs.push(poly.uvs[i]);
                continue;
            }
            for (u32 c : *r) {
                rebuilt.vertices.push(c);
                rebuilt.uvs.push(poly.uvs[i]);
            }
        }
        poly = static_cast<Polygon&&>(rebuilt);
    }
    for (Polygon& e : extra) soup.polygons.push(static_cast<Polygon&&>(e));
    soup.write(mesh);
    mesh.removeUnusedVertices();
}

// --- Loop cut ---------------------------------------------------------------------------------------------

u32 loopCut(EditableMesh& mesh, u32 halfEdge, f32 t) {
    PolygonSoup soup = PolygonSoup::from(mesh);
    HashMap<u64, u32> edgeVertex; // edge key -> new vertex
    HashMap<u64, Vec2> edgeUvT;   // (face, edge) -> uv of the new vertex in that face
    Array<u32> cutFaces;           // faces split (quads), with their entering half-edge
    Array<u32> cutEntry;
    Array<u8> visited;
    visited.resize(mesh.faceCount());
    for (u8& v : visited) v = 0;

    auto vertexOn = [&](u32 h, f32 fraction) {
        // The point at `fraction` from origin(h) toward target(h).
        const u64 k = detail::edgeKey(mesh.origin(h), mesh.target(h));
        if (const u32* found = edgeVertex.find(k)) return *found;
        const u32 v = soup.addVertex(lerp(mesh.position(mesh.origin(h)), mesh.position(mesh.target(h)), fraction));
        edgeVertex.set(k, v);
        return v;
    };
    auto walk = [&](u32 start, f32 fraction) {
        u32 h = start;
        for (u32 guard = 0; guard < mesh.faceCount() + 1; ++guard) {
            vertexOn(h, fraction);
            const u32 f = mesh.face(h);
            if (visited[f] || mesh.faceSize(f) != 4) return;
            visited[f] = 1;
            cutFaces.push(f);
            cutEntry.push(h);
            const u32 o = mesh.next(mesh.next(h));
            vertexOn(o, 1.0f - fraction); // measured from the same side as origin(h)
            const u32 tw = mesh.twin(o);
            if (tw == kNone) return;
            h = tw;
        }
    };
    walk(halfEdge, t);
    if (mesh.twin(halfEdge) != kNone) walk(mesh.twin(halfEdge), 1.0f - t);

    // Split the quads; other faces on cut edges get the new vertex inserted.
    Array<u8> isCut;
    isCut.resize(mesh.faceCount());
    for (u8& c : isCut) c = 0;
    for (u32 f : cutFaces) isCut[f] = 1;
    for (u32 i = 0; i < cutFaces.size(); ++i) {
        const u32 f = cutFaces[i];
        const u32 h = cutEntry[i];
        const u32 hb = mesh.next(h), hc = mesh.next(hb), hd = mesh.next(hc);
        const u32 a = mesh.origin(h), b = mesh.origin(hb), c = mesh.origin(hc), d = mesh.origin(hd);
        const u32 p = *edgeVertex.find(detail::edgeKey(a, b));
        const u32 q = *edgeVertex.find(detail::edgeKey(c, d));
        const f32 fp = length(soup.positions[p] - mesh.position(a)) / max(distance(mesh.position(a), mesh.position(b)), 1e-12f);
        const f32 fq = length(soup.positions[q] - mesh.position(d)) / max(distance(mesh.position(d), mesh.position(c)), 1e-12f);
        const Vec2 up = lerp(mesh.uv(h), mesh.uv(hb), fp), uq = lerp(mesh.uv(hd), mesh.uv(hc), fq);
        Polygon first, second;
        first.vertices.pushAll(a, p, q, d);
        first.uvs.pushAll(mesh.uv(h), up, uq, mesh.uv(hd));
        second.vertices.pushAll(p, b, c, q);
        second.uvs.pushAll(up, mesh.uv(hb), mesh.uv(hc), uq);
        first.material = second.material = mesh.faceMaterial(f);
        first.smooth = second.smooth = mesh.faceSmooth(f);
        soup.polygons[f] = static_cast<Polygon&&>(first);
        soup.polygons.push(static_cast<Polygon&&>(second));
    }
    for (u32 f = 0; f < mesh.faceCount(); ++f) {
        if (isCut[f]) continue;
        Polygon& poly = soup.polygons[f];
        Polygon rebuilt;
        rebuilt.material = poly.material;
        rebuilt.smooth = poly.smooth;
        bool changed = false;
        const u32 n = poly.vertices.size();
        for (u32 i = 0; i < n; ++i) {
            const u32 a = poly.vertices[i], b = poly.vertices[(i + 1) % n];
            rebuilt.vertices.push(a);
            rebuilt.uvs.push(poly.uvs[i]);
            if (const u32* v = edgeVertex.find(detail::edgeKey(a, b))) {
                const f32 frac = length(soup.positions[*v] - mesh.position(a)) / max(distance(mesh.position(a), mesh.position(b)), 1e-12f);
                rebuilt.vertices.push(*v);
                rebuilt.uvs.push(lerp(poly.uvs[i], poly.uvs[(i + 1) % n], frac));
                changed = true;
            }
        }
        if (changed) poly = static_cast<Polygon&&>(rebuilt);
    }
    (void)edgeUvT;
    soup.write(mesh);
    return cutFaces.size();
}

// --- Bridge -------------------------------------------------------------------------------------------------

void boundaryLoops(const EditableMesh& mesh, Array<Array<u32>>& loops) {
    loops.clear();
    Array<u8> used;
    used.resize(mesh.halfEdgeCount());
    for (u8& u : used) u = 0;
    // Boundary half-edge leaving each vertex (the last found if a vertex has several).
    Array<u32> boundaryFrom;
    boundaryFrom.resize(mesh.vertexCount());
    for (u32& b : boundaryFrom) b = kNone;
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
        if (mesh.twin(h) == kNone) boundaryFrom[mesh.origin(h)] = h;
    }
    for (u32 start = 0; start < mesh.halfEdgeCount(); ++start) {
        if (mesh.twin(start) != kNone || used[start]) continue;
        Array<u32> loop;
        u32 h = start;
        for (u32 guard = 0; guard <= mesh.halfEdgeCount() && h != kNone && !used[h]; ++guard) {
            used[h] = 1;
            loop.push(mesh.origin(h));
            h = boundaryFrom[mesh.target(h)];
        }
        if (loop.size() >= 3) loops.push(static_cast<Array<u32>&&>(loop));
    }
}

bool bridgeLoops(EditableMesh& mesh, Span<const u32> loopA, Span<const u32> loopB) {
    const u32 n = loopA.size();
    if (n < 3 || loopB.size() != n) return false;
    // Quad i: (a[i+1], a[i], b[m+1], b[m]) with m = offset - i, keeping the loops' edges consistent.
    u32 bestOffset = 0;
    f32 best = 3.4e38f;
    for (u32 offset = 0; offset < n; ++offset) {
        f32 total = 0.0f;
        for (u32 i = 0; i < n; ++i) total += distance(mesh.position(loopA[i]), mesh.position(loopB[(offset + 2 * n - i + 1) % n]));
        if (total < best) {
            best = total;
            bestOffset = offset;
        }
    }
    PolygonSoup soup = PolygonSoup::from(mesh);
    for (u32 i = 0; i < n; ++i) {
        const u32 m = (bestOffset + 2 * n - i) % n;
        Polygon quad;
        quad.vertices.pushAll(loopA[(i + 1) % n], loopA[i], loopB[(m + 1) % n], loopB[m]);
        const f32 u0 = static_cast<f32>(i) / static_cast<f32>(n), u1 = static_cast<f32>(i + 1) / static_cast<f32>(n);
        quad.uvs.pushAll(Vec2{u1, 0}, Vec2{u0, 0}, Vec2{u0, 1}, Vec2{u1, 1});
        quad.smooth = true;
        soup.polygons.push(static_cast<Polygon&&>(quad));
    }
    soup.write(mesh);
    return true;
}

bool bridgeFaces(EditableMesh& mesh, u32 faceA, u32 faceB) {
    if (faceA == faceB || mesh.faceSize(faceA) != mesh.faceSize(faceB)) return false;
    // Once a face is removed, the hole's boundary runs against the face's winding.
    Array<u32> a, b;
    mesh.faceVertices(faceA, a);
    mesh.faceVertices(faceB, b);
    Array<u32> loopA, loopB;
    for (u32 i = a.size(); i > 0; --i) loopA.push(a[i - 1]);
    for (u32 i = b.size(); i > 0; --i) loopB.push(b[i - 1]);
    const u32 remove[2] = {faceA, faceB};
    mesh.removeFaces(Span<const u32>(remove, 2));
    return bridgeLoops(mesh, loopA.span(), loopB.span());
}

// --- Welding and mirroring --------------------------------------------------------------------------------

u32 weldVertices(EditableMesh& mesh, f32 distance) {
    const u32 n = mesh.vertexCount();
    if (n == 0) return 0;
    // Union-find over a grid of `distance`-sized cells (neighbors within the 27 cells around).
    Array<u32> parent;
    parent.resize(n);
    for (u32 i = 0; i < n; ++i) parent[i] = i;
    auto find = [&](u32 x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    };
    const f32 cell = max(distance, 1e-9f);
    HashMap<u64, Array<u32>> grid;
    auto cellKey = [](i32 x, i32 y, i32 z) {
        return (static_cast<u64>(static_cast<u32>(x) & 0x1FFFFF) << 42) | (static_cast<u64>(static_cast<u32>(y) & 0x1FFFFF) << 21) |
               (static_cast<u64>(static_cast<u32>(z) & 0x1FFFFF));
    };
    for (u32 v = 0; v < n; ++v) {
        const Vec3 p = mesh.position(v);
        const i32 cx = static_cast<i32>(floor(p.x / cell)), cy = static_cast<i32>(floor(p.y / cell)), cz = static_cast<i32>(floor(p.z / cell));
        for (i32 dz = -1; dz <= 1; ++dz) {
            for (i32 dy = -1; dy <= 1; ++dy) {
                for (i32 dx = -1; dx <= 1; ++dx) {
                    const Array<u32>* bucket = grid.find(cellKey(cx + dx, cy + dy, cz + dz));
                    if (!bucket) continue;
                    for (u32 other : *bucket) {
                        if (distanceSquared(mesh.position(other), p) <= distance * distance) {
                            const u32 ra = find(v), rb = find(other);
                            if (ra != rb) parent[ra < rb ? rb : ra] = ra < rb ? ra : rb;
                        }
                    }
                }
            }
        }
        Array<u32>* bucket = grid.find(cellKey(cx, cy, cz));
        if (!bucket) bucket = &grid.set(cellKey(cx, cy, cz), Array<u32>());
        bucket->push(v);
    }
    PolygonSoup soup = PolygonSoup::from(mesh);
    u32 merged = 0;
    for (u32 v = 0; v < n; ++v) {
        if (find(v) != v) ++merged;
    }
    for (Polygon& poly : soup.polygons) {
        for (u32& v : poly.vertices) v = find(v);
    }
    soup.write(mesh); // degenerate polygons are dropped by addFace
    mesh.removeUnusedVertices();
    return merged;
}

void mergeVertices(EditableMesh& mesh, Span<const u32> vertices) {
    if (vertices.size() < 2) return;
    Vec3 center{};
    for (u32 v : vertices) center += mesh.position(v);
    center = center / static_cast<f32>(vertices.size());
    const u32 target = vertices[0];
    mesh.setPosition(target, center);
    Array<u8> merge;
    merge.resize(mesh.vertexCount());
    for (u8& m : merge) m = 0;
    for (u32 v : vertices) merge[v] = 1;
    PolygonSoup soup = PolygonSoup::from(mesh);
    for (Polygon& poly : soup.polygons) {
        for (u32& v : poly.vertices) {
            if (merge[v]) v = target;
        }
    }
    soup.write(mesh);
    mesh.removeUnusedVertices();
}

void mirror(EditableMesh& mesh, Vec3 normal, f32 distance, bool weld, f32 weldDistance) {
    const Vec3 n = detail::safeNormalize(normal, Vec3{1, 0, 0});
    EditableMesh copy = mesh;
    for (u32 v = 0; v < copy.vertexCount(); ++v) {
        const Vec3 p = copy.position(v);
        copy.setPosition(v, p - n * (2.0f * (dot(n, p) - distance)));
    }
    copy.flipFaces();
    mesh.append(copy);
    if (weld) weldVertices(mesh, weldDistance);
}

} // namespace nt::geometry
