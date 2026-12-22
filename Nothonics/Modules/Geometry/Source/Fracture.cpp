#include <Nothonics/Geometry/Fracture.h>

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Geometry/Boolean.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::geometry {

namespace {

constexpr u32 kCrack = 0x40000000u; // material of a face towards the cell with this number added

// How often a ray upwards leaves and enters the solid.
bool insideSolid(const Mesh& mesh, Vec3 p) {
    u32 crossings = 0;
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const Vec3 a = mesh.positions[mesh.indices[t]] - p, b = mesh.positions[mesh.indices[t + 1]] - p, c = mesh.positions[mesh.indices[t + 2]] - p;
        const f32 u = b.x * c.z - b.z * c.x, v = c.x * a.z - c.z * a.x, w = a.x * b.z - a.z * b.x;
        if ((u < 0.0f || v < 0.0f || w < 0.0f) && (u > 0.0f || v > 0.0f || w > 0.0f)) continue;
        const f32 sum = u + v + w;
        if (sum != 0.0f && (a.y * u + b.y * v + c.y * w) / sum > 0.0f) ++crossings;
    }
    return (crossings & 1) != 0;
}

struct CellFace {
    Array<Vec3> points; // counter-clockwise from outside
    u32 neighbor = 0;
};

// Cuts away what lies above the plane; the new face belongs to `neighbor`.
void clipCell(Array<CellFace>& cell, Vec3 normal, f32 offset, u32 neighbor) {
    Array<Vec3> rim;
    for (u32 f = 0; f < cell.size();) {
        const Array<Vec3>& in = cell[f].points;
        Array<Vec3> kept;
        for (u32 i = 0; i < in.size(); ++i) {
            const Vec3 a = in[i], b = in[(i + 1) % in.size()];
            const f32 da = dot(normal, a) - offset, db = dot(normal, b) - offset;
            if (da <= 0.0f) kept.push(a);
            if ((da < 0.0f && db > 0.0f) || (da > 0.0f && db < 0.0f)) {
                // The same point from both sides of the edge.
                const bool swapped = da > 0.0f;
                const Vec3 p = swapped ? b + (a - b) * (db / (db - da)) : a + (b - a) * (da / (da - db));
                kept.push(p);
                rim.push(p);
            } else if (da == 0.0f) {
                rim.push(a);
            }
        }
        if (kept.size() < 3) {
            cell.removeAt(f);
        } else {
            cell[f].points = static_cast<Array<Vec3>&&>(kept);
            ++f;
        }
    }
    if (rim.size() < 3) return;
    Vec3 middle{}, x, y;
    for (const Vec3& p : rim) middle += p / static_cast<f32>(rim.size());
    orthonormalBasis(normal, x, y);
    if (dot(cross(x, y), normal) < 0.0f) swap(x, y);
    sort(rim.span(), [&](const Vec3& a, const Vec3& b) { return atan2(dot(a - middle, y), dot(a - middle, x)) < atan2(dot(b - middle, y), dot(b - middle, x)); });
    CellFace face;
    face.neighbor = neighbor;
    f32 size = 0.0f;
    for (const Vec3& p : rim) size = max(size, distance(p, middle));
    for (const Vec3& p : rim) {
        if (face.points.empty() || distance(face.points.back(), p) > 1e-5f * size) face.points.push(p);
    }
    while (face.points.size() > 3 && distance(face.points.back(), face.points[0]) <= 1e-5f * size) face.points.pop();
    if (face.points.size() >= 3) cell.push(static_cast<CellFace&&>(face));
}

struct Polygon {
    Array<Vec3> points;
    u32 neighbor;
};

// Of two convex polygons in about the same plane.
f32 commonArea(const Array<Vec3>& a, const Array<Vec3>& b, Vec3 normal, Vec3& center) {
    Array<Vec3> shape = a;
    // b winds the other way: seen from the other side.
    for (u32 i = 0; i < b.size() && shape.size() >= 3; ++i) {
        const Vec3 p = b[i], edge = b[(i + 1) % b.size()] - p;
        const Vec3 out = cross(-normal, edge) * -1.0f;
        Array<Vec3> kept;
        for (u32 k = 0; k < shape.size(); ++k) {
            const Vec3 u = shape[k], v = shape[(k + 1) % shape.size()];
            const f32 du = dot(out, u - p), dv = dot(out, v - p);
            if (du <= 0.0f) kept.push(u);
            if ((du < 0.0f && dv > 0.0f) || (du > 0.0f && dv < 0.0f)) kept.push(u + (v - u) * (du / (du - dv)));
        }
        shape = static_cast<Array<Vec3>&&>(kept);
    }
    f32 area = 0.0f;
    center = {};
    for (u32 i = 2; i < shape.size(); ++i) {
        const f32 part = 0.5f * abs(dot(normal, cross(shape[i - 1] - shape[0], shape[i] - shape[0])));
        area += part;
        center += (shape[0] + shape[i - 1] + shape[i]) * (part / 3.0f);
    }
    if (area > 0.0f) center = center / area;
    return area;
}

u32 findRoot(Array<u32>& parent, u32 i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
}

Vec3 solidCenter(const Mesh& mesh, f32& volume) {
    volume = 0.0f;
    Vec3 moment{};
    const Vec3 origin = mesh.positions.empty() ? Vec3{} : mesh.positions[0];
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const Vec3 a = mesh.positions[mesh.indices[t]] - origin, b = mesh.positions[mesh.indices[t + 1]] - origin, c = mesh.positions[mesh.indices[t + 2]] - origin;
        const f32 v = dot(a, cross(b, c)) / 6.0f;
        volume += v;
        moment += (a + b + c) * (0.25f * v);
    }
    return volume > 0.0f ? origin + moment / volume : origin;
}

} // namespace

bool fractureMesh(const Mesh& mesh, const FractureSettings& settings, Fracture& out) {
    out.pieces.clear();
    out.bonds.clear();
    const EditableMesh solid = EditableMesh::fromMesh(mesh);
    if (solid.faceCount() == 0 || !solid.isClosed()) return false;
    const Aabb bounds = mesh.bounds();
    const Vec3 size = bounds.max - bounds.min;
    const f32 extent = max(size.x, max(size.y, size.z)), whole = abs(solid.volume());
    if (whole <= 0.0f) return false;

    // Everything about cells happens in a space in which they are not stretched.
    const Vec3 stretch{max(settings.stretch.x, 0.01f), max(settings.stretch.y, 0.01f), max(settings.stretch.z, 0.01f)};
    const Vec3 shrink{1.0f / stretch.x, 1.0f / stretch.y, 1.0f / stretch.z};
    Array<Vec3> centers;
    for (const Vec3& c : settings.centers) centers.push(c * shrink);
    if (centers.empty()) {
        Random random(settings.seed);
        for (u32 attempt = 0; centers.size() < max(settings.pieces, 1u) && attempt < settings.pieces * 200 + 200; ++attempt) {
            const Vec3 p = bounds.min + size * Vec3{random.nextFloat(), random.nextFloat(), random.nextFloat()};
            if (insideSolid(mesh, p)) centers.push(p * shrink);
        }
        if (centers.empty()) centers.push(bounds.center() * shrink);
    }

    struct PieceFaces {
        Array<Polygon> cracks;
    };
    Array<PieceFaces> faces;
    const Vec3 low = (bounds.min - Vec3{0.01f * extent}) * shrink, high = (bounds.max + Vec3{0.01f * extent}) * shrink;
    for (u32 i = 0; i < centers.size(); ++i) {
        Array<CellFace> cell;
        for (u32 axis = 0; axis < 3; ++axis) {
            for (u32 side = 0; side < 2; ++side) {
                CellFace face;
                face.neighbor = kNone;
                const u32 u = (axis + 1) % 3, v = (axis + 2) % 3;
                for (u32 k = 0; k < 4; ++k) {
                    const u32 corner = side ? k : 3 - k;
                    Vec3 p;
                    p[axis] = side ? high[axis] : low[axis];
                    p[u] = corner == 1 || corner == 2 ? high[u] : low[u];
                    p[v] = corner >= 2 ? high[v] : low[v];
                    face.points.push(p);
                }
                cell.push(static_cast<CellFace&&>(face));
            }
        }
        Array<u32> order;
        for (u32 j = 0; j < centers.size(); ++j) {
            if (j != i && distanceSquared(centers[i], centers[j]) > 1e-12f) order.push(j);
        }
        sort(order.span(), [&](u32 a, u32 b) {
            const f32 da = distanceSquared(centers[i], centers[a]), db = distanceSquared(centers[i], centers[b]);
            return da < db || (da == db && a < b);
        });
        for (const u32 j : order) {
            f32 radius = 0.0f;
            for (const CellFace& face : cell) {
                for (const Vec3& p : face.points) radius = max(radius, distance(p, centers[i]));
            }
            const Vec3 to = centers[j] - centers[i];
            const f32 d = length(to);
            if (d > 2.0f * radius) break; // no further one can reach it
            const Vec3 n = to / d;
            clipCell(cell, n, dot(n, (centers[i] + centers[j]) * 0.5f), j);
        }
        if (cell.size() < 4) continue;

        EditableMesh cutter;
        for (const CellFace& face : cell) {
            Array<u32> corners;
            Array<Vec2> uvs;
            Vec3 normal{};
            for (u32 k = 0; k < face.points.size(); ++k) normal += cross(face.points[k] * stretch, face.points[(k + 1) % face.points.size()] * stretch);
            Vec3 x, y;
            orthonormalBasis(normalize(normal), x, y);
            for (const Vec3& point : face.points) {
                const Vec3 p = point * stretch;
                u32 vertex = kNone;
                for (u32 v = 0; v < cutter.vertexCount() && vertex == kNone; ++v) {
                    if (distanceSquared(cutter.position(v), p) < square(2e-6f * extent)) vertex = v;
                }
                if (vertex == kNone) vertex = cutter.addVertex(p);
                if (!corners.empty() && (corners.back() == vertex || corners[0] == vertex)) continue;
                corners.push(vertex);
                uvs.push(Vec2{dot(p, x), dot(p, y)} * settings.insideUvScale);
            }
            if (corners.size() >= 3) cutter.addFace(corners.span(), uvs.span(), face.neighbor == kNone ? kCrack - 1 : kCrack + face.neighbor, false);
        }
        const EditableMesh part = booleanOp(solid, cutter, BooleanOp::Intersect, 1e-5f * extent);
        if (part.faceCount() < 4) continue;

        // Parts of it that do not hang together become pieces of their own.
        Array<u32> parent;
        for (u32 v = 0; v < part.vertexCount(); ++v) parent.push(v);
        for (u32 f = 0; f < part.faceCount(); ++f) {
            for (u32 k = 1; k < part.faceSize(f); ++k) {
                const u32 a = findRoot(parent, part.faceVertex(f, 0)), b = findRoot(parent, part.faceVertex(f, k));
                parent[max(a, b)] = min(a, b);
            }
        }
        Array<u32> roots;
        Array<EditableMesh> parts;
        Array<PieceFaces> partFaces;
        Array<Array<u32>> renumber;
        for (u32 f = 0; f < part.faceCount(); ++f) {
            const u32 root = findRoot(parent, part.faceVertex(f, 0));
            u32 index = 0;
            while (index < roots.size() && roots[index] != root) ++index;
            if (index == roots.size()) {
                roots.push(root);
                parts.push(EditableMesh{});
                partFaces.push(PieceFaces{});
                Array<u32> none;
                none.resize(part.vertexCount());
                for (u32& n : none) n = kNone;
                renumber.push(static_cast<Array<u32>&&>(none));
            }
            Array<u32> corners;
            Array<Vec2> uvs;
            Polygon polygon;
            for (u32 k = 0; k < part.faceSize(f); ++k) {
                const u32 v = part.faceVertex(f, k);
                u32& to = renumber[index][v];
                if (to == kNone) to = parts[index].addVertex(part.position(v));
                corners.push(to);
                uvs.push(part.uv(part.faceHalfEdge(f) + k));
                polygon.points.push(part.position(v));
            }
            const u32 material = part.faceMaterial(f);
            const bool crack = material >= kCrack - 1;
            parts[index].addFace(corners.span(), uvs.span(), crack ? settings.insideMaterial : material, !crack && part.faceSmooth(f));
            if (crack && material >= kCrack) {
                polygon.neighbor = material - kCrack;
                partFaces[index].cracks.push(static_cast<Polygon&&>(polygon));
            }
        }
        // A hollow inside is a surface of its own, turned inside out: it belongs to what surrounds it.
        u32 largest = 0;
        for (u32 p = 1; p < parts.size(); ++p) {
            if (parts[p].volume() > parts[largest].volume()) largest = p;
        }
        for (u32 p = 0; p < parts.size(); ++p) {
            if (p != largest && parts[p].volume() < 0.0f) parts[largest].append(parts[p]);
        }
        for (u32 p = 0; p < parts.size(); ++p) {
            if (parts[p].volume() < 1e-7f * whole) continue;
            FracturePiece piece;
            piece.mesh = parts[p].toMesh(settings.smoothingAngle);
            piece.center = solidCenter(piece.mesh, piece.volume);
            for (Vec3& v : piece.mesh.positions) v -= piece.center;
            piece.cell = i;
            out.pieces.push(static_cast<FracturePiece&&>(piece));
            faces.push(static_cast<PieceFaces&&>(partFaces[p]));
        }
    }

    for (u32 a = 0; a < out.pieces.size(); ++a) {
        for (u32 b = a + 1; b < out.pieces.size(); ++b) {
            if (out.pieces[a].cell == out.pieces[b].cell) continue;
            const Vec3 normal = normalize((centers[out.pieces[b].cell] - centers[out.pieces[a].cell]) * shrink);
            FractureBond bond;
            bond.a = a;
            bond.b = b;
            bond.normal = normal;
            for (const Polygon& pa : faces[a].cracks) {
                if (pa.neighbor != out.pieces[b].cell) continue;
                for (const Polygon& pb : faces[b].cracks) {
                    if (pb.neighbor != out.pieces[a].cell) continue;
                    Vec3 middle;
                    const f32 area = commonArea(pa.points, pb.points, normal, middle);
                    bond.area += area;
                    bond.center += middle * area;
                }
            }
            if (bond.area <= 1e-8f * extent * extent) continue;
            bond.center = bond.center / bond.area;
            out.bonds.push(bond);
        }
    }
    return true;
}

} // namespace nt::geometry
