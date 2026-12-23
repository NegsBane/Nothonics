#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/ConvexHull.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

// --- ConvexHull ---------------------------------------------------------------------------------------------

Mesh toFlatMesh(const ConvexHull& hull) {
    Mesh mesh;
    for (const u32 index : hull.indices) {
        mesh.indices.push(mesh.positions.size());
        mesh.positions.push(hull.vertices[index]);
    }
    generateFlatNormals(mesh);
    return mesh;
}

f32 ConvexHull::volume() const {
    f64 v = 0.0;
    for (u32 i = 0; i + 2 < indices.size(); i += 3) {
        v += static_cast<f64>(dot(vertices[indices[i]], cross(vertices[indices[i + 1]], vertices[indices[i + 2]])));
    }
    return static_cast<f32>(v / 6.0);
}

Vec3 ConvexHull::centroid() const {
    Vec3 c{};
    f64 total = 0.0;
    for (u32 i = 0; i + 2 < indices.size(); i += 3) {
        const Vec3 a = vertices[indices[i]], b = vertices[indices[i + 1]], d = vertices[indices[i + 2]];
        const f32 v = dot(a, cross(b, d));
        c += (a + b + d) * v;
        total += v;
    }
    return total != 0.0 ? c / static_cast<f32>(total * 4.0) : Vec3{};
}

bool ConvexHull::contains(Vec3 p, f32 tolerance) const {
    for (u32 i = 0; i + 2 < indices.size(); i += 3) {
        const Vec3 a = vertices[indices[i]];
        const Vec3 n = detail::safeNormalize(cross(vertices[indices[i + 1]] - a, vertices[indices[i + 2]] - a), Vec3{});
        if (dot(n, p - a) > tolerance) return false;
    }
    return !indices.empty();
}

// --- Quickhull ------------------------------------------------------------------------------------------------

namespace {

struct HullFace {
    u32 v[3];
    Vec3 normal;
    f32 offset; // dot(normal, p) - offset = signed distance
    Array<u32> outside;
    bool alive = true;
    f32 distance(Vec3 p) const { return dot(normal, p) - offset; }
};

} // namespace

bool computeConvexHull(Span<const Vec3> points, ConvexHull& out, f32 epsilon) {
    out.vertices.clear();
    out.indices.clear();
    const u32 n = points.size();
    if (n < 4) return false;
    Vec3 lo = points[0], hi = points[0];
    for (const Vec3& p : points) {
        lo = min(lo, p);
        hi = max(hi, p);
    }
    const f32 scale = max(length(hi - lo), 1e-20f);
    const f32 eps = epsilon > 0.0f ? epsilon : scale * 1e-6f;
    // Initial tetrahedron: farthest pair among the axis extremes, then farthest from the line,
    // then farthest from the plane.
    u32 extremes[6] = {0, 0, 0, 0, 0, 0};
    for (u32 i = 0; i < n; ++i) {
        const Vec3 p = points[i];
        if (p.x < points[extremes[0]].x) extremes[0] = i;
        if (p.x > points[extremes[1]].x) extremes[1] = i;
        if (p.y < points[extremes[2]].y) extremes[2] = i;
        if (p.y > points[extremes[3]].y) extremes[3] = i;
        if (p.z < points[extremes[4]].z) extremes[4] = i;
        if (p.z > points[extremes[5]].z) extremes[5] = i;
    }
    u32 i0 = 0, i1 = 0;
    f32 best = -1.0f;
    for (u32 a = 0; a < 6; ++a) {
        for (u32 b = a + 1; b < 6; ++b) {
            const f32 d = distanceSquared(points[extremes[a]], points[extremes[b]]);
            if (d > best) {
                best = d;
                i0 = extremes[a];
                i1 = extremes[b];
            }
        }
    }
    if (best <= eps * eps) return false;
    const Vec3 lineDir = normalize(points[i1] - points[i0]);
    u32 i2 = kNone;
    best = eps;
    for (u32 i = 0; i < n; ++i) {
        const Vec3 d = points[i] - points[i0];
        const f32 dist = length(d - lineDir * dot(d, lineDir));
        if (dist > best) {
            best = dist;
            i2 = i;
        }
    }
    if (i2 == kNone) return false;
    const Vec3 planeN = normalize(cross(points[i1] - points[i0], points[i2] - points[i0]));
    u32 i3 = kNone;
    best = eps;
    for (u32 i = 0; i < n; ++i) {
        const f32 dist = abs(dot(points[i] - points[i0], planeN));
        if (dist > best) {
            best = dist;
            i3 = i;
        }
    }
    if (i3 == kNone) return false;

    Array<HullFace> faces;
    HashMap<u64, u32> edgeFace; // directed edge -> face
    auto addFace = [&](u32 a, u32 b, u32 c) {
        HullFace f;
        f.v[0] = a;
        f.v[1] = b;
        f.v[2] = c;
        f.normal = detail::safeNormalize(cross(points[b] - points[a], points[c] - points[a]), Vec3{0, 0, 1});
        f.offset = dot(f.normal, points[a]);
        const u32 index = faces.size();
        faces.push(static_cast<HullFace&&>(f));
        edgeFace.set(detail::directedKey(a, b), index);
        edgeFace.set(detail::directedKey(b, c), index);
        edgeFace.set(detail::directedKey(c, a), index);
        return index;
    };
    // Orient the tetrahedron outward.
    if (dot(planeN, points[i3] - points[i0]) > 0.0f) {
        const u32 t = i1;
        i1 = i2;
        i2 = t;
    }
    addFace(i0, i1, i2);
    addFace(i0, i3, i1);
    addFace(i1, i3, i2);
    addFace(i2, i3, i0);
    // Outside sets.
    for (u32 i = 0; i < n; ++i) {
        if (i == i0 || i == i1 || i == i2 || i == i3) continue;
        f32 bestDist = eps;
        u32 bestFace = kNone;
        for (u32 f = 0; f < 4; ++f) {
            const f32 d = faces[f].distance(points[i]);
            if (d > bestDist) {
                bestDist = d;
                bestFace = f;
            }
        }
        if (bestFace != kNone) faces[bestFace].outside.push(i);
    }
    Array<u32> visible, stack, horizon, orphans, newFaces;
    Array<u8> isVisible;
    for (u32 iteration = 0; iteration < n * 4 + 16; ++iteration) {
        // A face with outside points; its farthest point is next.
        u32 face = kNone;
        for (u32 f = 0; f < faces.size(); ++f) {
            if (faces[f].alive && !faces[f].outside.empty()) {
                face = f;
                break;
            }
        }
        if (face == kNone) break;
        u32 eye = faces[face].outside[0];
        f32 far = faces[face].distance(points[eye]);
        for (u32 p : faces[face].outside) {
            const f32 d = faces[face].distance(points[p]);
            if (d > far) {
                far = d;
                eye = p;
            }
        }
        const Vec3 e = points[eye];
        // Visible region: flood from the face across edges.
        isVisible.resize(faces.size());
        for (u8& v : isVisible) v = 0;
        visible.clear();
        stack.clear();
        stack.push(face);
        isVisible[face] = 1;
        while (!stack.empty()) {
            const u32 f = stack.back();
            stack.pop();
            visible.push(f);
            for (u32 k = 0; k < 3; ++k) {
                const u32* g = edgeFace.find(detail::directedKey(faces[f].v[(k + 1) % 3], faces[f].v[k]));
                if (!g || isVisible[*g] || !faces[*g].alive) continue;
                if (faces[*g].distance(e) > eps) {
                    isVisible[*g] = 1;
                    stack.push(*g);
                }
            }
        }
        // Horizon: visible faces' edges whose neighbor is not visible.
        horizon.clear();
        for (u32 f : visible) {
            for (u32 k = 0; k < 3; ++k) {
                const u32 a = faces[f].v[k], b = faces[f].v[(k + 1) % 3];
                const u32* g = edgeFace.find(detail::directedKey(b, a));
                if (g && !isVisible[*g]) horizon.pushAll(a, b);
            }
        }
        // Remove the visible faces, keeping their points.
        orphans.clear();
        for (u32 f : visible) {
            HullFace& hf = faces[f];
            hf.alive = false;
            for (u32 p : hf.outside) {
                if (p != eye) orphans.push(p);
            }
            hf.outside.clear();
            for (u32 k = 0; k < 3; ++k) {
                const u64 key = detail::directedKey(hf.v[k], hf.v[(k + 1) % 3]);
                const u32* owner = edgeFace.find(key);
                if (owner && *owner == f) edgeFace.remove(key);
            }
        }
        newFaces.clear();
        for (u32 i = 0; i + 1 < horizon.size(); i += 2) newFaces.push(addFace(horizon[i], horizon[i + 1], eye));
        for (u32 p : orphans) {
            f32 bestDist = eps;
            u32 bestFace = kNone;
            for (u32 f : newFaces) {
                const f32 d = faces[f].distance(points[p]);
                if (d > bestDist) {
                    bestDist = d;
                    bestFace = f;
                }
            }
            if (bestFace != kNone) faces[bestFace].outside.push(p);
        }
    }
    // Compact.
    HashMap<u32, u32> remap;
    for (const HullFace& f : faces) {
        if (!f.alive) continue;
        for (u32 k = 0; k < 3; ++k) {
            u32* r = remap.find(f.v[k]);
            if (!r) {
                r = &remap.set(f.v[k], out.vertices.size());
                out.vertices.push(points[f.v[k]]);
            }
            out.indices.push(*r);
        }
    }
    return !out.indices.empty();
}

// --- Convex decomposition --------------------------------------------------------------------------------------

namespace {

struct VoxelGrid {
    Vec3 origin;
    f32 cell = 1.0f;
    u32 nx = 0, ny = 0, nz = 0;
    u32 index(u32 x, u32 y, u32 z) const { return (z * ny + y) * nx + x; }
    Vec3 corner(u32 x, u32 y, u32 z) const { return origin + Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * cell; }
};

struct Part {
    Array<u32> voxels; // packed x | y << 10 | z << 20
    f32 concavity = 0.0f;
    ConvexHull hull;
};

u32 pack(u32 x, u32 y, u32 z) { return x | (y << 10) | (z << 20); }
void unpack(u32 v, u32& x, u32& y, u32& z) {
    x = v & 1023;
    y = (v >> 10) & 1023;
    z = (v >> 20) & 1023;
}

// Hull of the part's surface voxels' corners.
void partHull(const VoxelGrid& grid, const Array<u32>& voxels, const Array<u8>& occupied, ConvexHull& hull) {
    Array<Vec3> points;
    HashMap<u32, u8> cornerSeen;
    for (u32 packed : voxels) {
        u32 x, y, z;
        unpack(packed, x, y, z);
        // Interior voxels add nothing to the hull.
        const bool interior = x > 0 && y > 0 && z > 0 && x + 1 < grid.nx && y + 1 < grid.ny && z + 1 < grid.nz &&
                              occupied[grid.index(x - 1, y, z)] && occupied[grid.index(x + 1, y, z)] && occupied[grid.index(x, y - 1, z)] &&
                              occupied[grid.index(x, y + 1, z)] && occupied[grid.index(x, y, z - 1)] && occupied[grid.index(x, y, z + 1)];
        if (interior) continue;
        for (u32 c = 0; c < 8; ++c) {
            const u32 cx = x + (c & 1), cy = y + ((c >> 1) & 1), cz = z + ((c >> 2) & 1);
            const u32 key = pack(cx, cy, cz);
            if (cornerSeen.contains(key)) continue;
            cornerSeen.set(key, 1);
            points.push(grid.corner(cx, cy, cz));
        }
    }
    computeConvexHull(points.span(), hull);
}

f32 concavityOf(const VoxelGrid& grid, const Array<u32>& voxels, const Array<u8>& occupied, ConvexHull& hull, f32 totalVolume) {
    partHull(grid, voxels, occupied, hull);
    const f32 solid = static_cast<f32>(voxels.size()) * grid.cell * grid.cell * grid.cell;
    return max(hull.volume() - solid, 0.0f) / max(totalVolume, 1e-30f);
}

// Keeps at most `maxVertices` hull vertices: farthest-point sampling, then the hull of those.
void reduceHull(ConvexHull& hull, u32 maxVertices) {
    if (maxVertices < 4 || hull.vertices.size() <= maxVertices) return;
    Array<Vec3> chosen;
    Array<f32> nearest;
    nearest.resize(hull.vertices.size());
    for (f32& d : nearest) d = 3.4e38f;
    u32 next = 0;
    for (u32 i = 0; i < maxVertices; ++i) {
        chosen.push(hull.vertices[next]);
        u32 far = 0;
        for (u32 v = 0; v < hull.vertices.size(); ++v) {
            nearest[v] = min(nearest[v], distanceSquared(hull.vertices[v], hull.vertices[next]));
            if (nearest[v] > nearest[far]) far = v;
        }
        next = far;
    }
    ConvexHull reduced;
    if (computeConvexHull(chosen.span(), reduced)) hull = static_cast<ConvexHull&&>(reduced);
}

} // namespace

void decomposeConvex(Span<const Vec3> positions, Span<const u32> indices, const ConvexDecompositionSettings& settings, Array<ConvexHull>& hulls) {
    hulls.clear();
    if (positions.empty() || indices.size() < 12) return;
    Vec3 lo = positions[0], hi = positions[0];
    for (const Vec3& p : positions) {
        lo = min(lo, p);
        hi = max(hi, p);
    }
    const Vec3 size = hi - lo;
    const f32 longest = max(size.x, max(size.y, size.z));
    if (longest <= 0.0f) return;
    VoxelGrid grid;
    const u32 res = clamp(settings.resolution, 4u, 1000u);
    grid.cell = longest / static_cast<f32>(res);
    grid.nx = max(static_cast<u32>(ceil(size.x / grid.cell)), 1u) + 1;
    grid.ny = max(static_cast<u32>(ceil(size.y / grid.cell)), 1u) + 1;
    grid.nz = max(static_cast<u32>(ceil(size.z / grid.cell)), 1u) + 1;
    grid.origin = lo - Vec3{grid.cell, grid.cell, grid.cell} * 0.5f;
    // Solid voxelization: rays along +x through each (y, z) cell center, filled by parity.
    Array<u8> occupied;
    occupied.resize(grid.nx * grid.ny * grid.nz);
    for (u8& o : occupied) o = 0;
    Array<f32> hits;
    for (u32 z = 0; z < grid.nz; ++z) {
        for (u32 y = 0; y < grid.ny; ++y) {
            const f32 py = grid.origin.y + (static_cast<f32>(y) + 0.5f) * grid.cell;
            const f32 pz = grid.origin.z + (static_cast<f32>(z) + 0.5f) * grid.cell;
            hits.clear();
            for (u32 t = 0; t + 2 < indices.size(); t += 3) {
                const Vec3 a = positions[indices[t]], b = positions[indices[t + 1]], c = positions[indices[t + 2]];
                // Barycentric test in the YZ plane.
                const f32 d = (b.y - a.y) * (c.z - a.z) - (c.y - a.y) * (b.z - a.z);
                if (abs(d) < 1e-20f) continue;
                const f32 u = ((py - a.y) * (c.z - a.z) - (c.y - a.y) * (pz - a.z)) / d;
                const f32 v = ((b.y - a.y) * (pz - a.z) - (py - a.y) * (b.z - a.z)) / d;
                if (u < 0.0f || v < 0.0f || u + v > 1.0f) continue;
                hits.push(a.x + (b.x - a.x) * u + (c.x - a.x) * v);
            }
            if (hits.size() < 2) continue;
            sort(hits.span());
            for (u32 h = 0; h + 1 < hits.size(); h += 2) {
                for (u32 x = 0; x < grid.nx; ++x) {
                    const f32 px = grid.origin.x + (static_cast<f32>(x) + 0.5f) * grid.cell;
                    if (px >= hits[h] && px <= hits[h + 1]) occupied[grid.index(x, y, z)] = 1;
                }
            }
        }
    }
    Part whole;
    for (u32 z = 0; z < grid.nz; ++z) {
        for (u32 y = 0; y < grid.ny; ++y) {
            for (u32 x = 0; x < grid.nx; ++x) {
                if (occupied[grid.index(x, y, z)]) whole.voxels.push(pack(x, y, z));
            }
        }
    }
    if (whole.voxels.empty()) return;
    const f32 totalVolume = static_cast<f32>(whole.voxels.size()) * grid.cell * grid.cell * grid.cell;
    whole.concavity = concavityOf(grid, whole.voxels, occupied, whole.hull, totalVolume);
    Array<Part> parts;
    parts.push(static_cast<Part&&>(whole));
    // Split the most concave part until good enough or out of hulls.
    while (parts.size() < max(settings.maxHulls, 1u)) {
        u32 worst = 0;
        for (u32 i = 1; i < parts.size(); ++i) {
            if (parts[i].concavity > parts[worst].concavity) worst = i;
        }
        if (parts[worst].concavity <= settings.maxConcavity || parts[worst].voxels.size() < 2) break;
        const Part& part = parts[worst];
        u32 plo[3] = {1023, 1023, 1023}, phi[3] = {0, 0, 0};
        for (u32 packed : part.voxels) {
            u32 c[3];
            unpack(packed, c[0], c[1], c[2]);
            for (u32 k = 0; k < 3; ++k) {
                plo[k] = min(plo[k], c[k]);
                phi[k] = max(phi[k], c[k]);
            }
        }
        f32 bestScore = 3.4e38f;
        Part bestA, bestB;
        for (u32 axis = 0; axis < 3; ++axis) {
            const u32 span = phi[axis] - plo[axis];
            if (span < 1) continue;
            const u32 candidates = min(span, 8u);
            for (u32 k = 1; k <= candidates; ++k) {
                const u32 cut = plo[axis] + max(1u, (span * k + (candidates + 1) / 2) / (candidates + 1));
                if (cut <= plo[axis] || cut > phi[axis]) continue;
                Part a, b;
                for (u32 packed : part.voxels) {
                    u32 c[3];
                    unpack(packed, c[0], c[1], c[2]);
                    (c[axis] < cut ? a : b).voxels.push(packed);
                }
                if (a.voxels.empty() || b.voxels.empty()) continue;
                a.concavity = concavityOf(grid, a.voxels, occupied, a.hull, totalVolume);
                b.concavity = concavityOf(grid, b.voxels, occupied, b.hull, totalVolume);
                const f32 score = a.concavity + b.concavity;
                if (score < bestScore) {
                    bestScore = score;
                    bestA = static_cast<Part&&>(a);
                    bestB = static_cast<Part&&>(b);
                }
            }
        }
        if (bestA.voxels.empty()) break;
        parts[worst] = static_cast<Part&&>(bestA);
        parts.push(static_cast<Part&&>(bestB));
    }
    for (Part& part : parts) {
        reduceHull(part.hull, settings.maxVerticesPerHull);
        if (!part.hull.indices.empty()) hulls.push(static_cast<ConvexHull&&>(part.hull));
    }
}

} // namespace nt::geometry
