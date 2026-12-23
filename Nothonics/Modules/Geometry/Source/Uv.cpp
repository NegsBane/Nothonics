#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

namespace {

u32 findRoot(Array<u32>& parent, u32 x) {
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

// --- LSCM ------------------------------------------------------------------------------------------------

// Sparse least-squares rows: up to 6 unknowns each, plus a constant (from pinned vertices).
struct LscmSystem {
    struct Row {
        u32 index[6];
        f32 value[6];
        u32 count = 0;
        f32 rhs = 0.0f;
    };
    Array<Row> rows;
    u32 unknowns = 0;

    void multiply(const Array<f32>& x, Array<f32>& out) const { // out = A x
        out.resize(rows.size());
        for (u32 r = 0; r < rows.size(); ++r) {
            f32 s = 0.0f;
            for (u32 k = 0; k < rows[r].count; ++k) s += rows[r].value[k] * x[rows[r].index[k]];
            out[r] = s;
        }
    }
    void multiplyTransposed(const Array<f32>& y, Array<f32>& out) const { // out = A^T y
        out.resize(unknowns);
        for (f32& o : out) o = 0.0f;
        for (u32 r = 0; r < rows.size(); ++r) {
            for (u32 k = 0; k < rows[r].count; ++k) out[rows[r].index[k]] += rows[r].value[k] * y[r];
        }
    }
};

f32 dotArrays(const Array<f32>& a, const Array<f32>& b) {
    f64 s = 0.0;
    for (u32 i = 0; i < a.size(); ++i) s += static_cast<f64>(a[i]) * b[i];
    return static_cast<f32>(s);
}

// Flattens one chart: writes a UV per chart vertex (chart-local indexing). False if degenerate.
bool lscm(const EditableMesh& mesh, Span<const u32> faces, const Array<u32>& vertices, const HashMap<u32, u32>& localOf, u32 iterations,
          Array<Vec2>& uv) {
    const u32 n = vertices.size();
    // Chart plane: area-weighted normal.
    Vec3 normal{};
    for (u32 f : faces) normal += mesh.faceNormal(f) * mesh.faceArea(f);
    normal = detail::safeNormalize(normal, Vec3{0, 0, 1});
    const Vec3 ax = detail::safeNormalize(abs(normal.x) < 0.9f ? cross(normal, Vec3{1, 0, 0}) : cross(normal, Vec3{0, 1, 0}), Vec3{1, 0, 0});
    const Vec3 ay = cross(normal, ax);
    uv.resize(n);
    for (u32 i = 0; i < n; ++i) uv[i] = Vec2{dot(mesh.position(vertices[i]), ax), dot(mesh.position(vertices[i]), ay)};
    if (n < 3) return true;
    // Pins: the extremes along the chart's longer planar axis, kept at their projections.
    Vec2 lo = uv[0], hi = uv[0];
    for (const Vec2& p : uv) {
        lo = min(lo, p);
        hi = max(hi, p);
    }
    const bool alongX = hi.x - lo.x >= hi.y - lo.y;
    u32 pinA = 0, pinB = 0;
    for (u32 i = 0; i < n; ++i) {
        const f32 c = alongX ? uv[i].x : uv[i].y;
        if (c < (alongX ? uv[pinA].x : uv[pinA].y)) pinA = i;
        if (c > (alongX ? uv[pinB].x : uv[pinB].y)) pinB = i;
    }
    if (pinA == pinB) return false;
    // Unknown numbering: 2 per free vertex.
    Array<u32> unknownOf;
    unknownOf.resize(n);
    u32 unknowns = 0;
    for (u32 i = 0; i < n; ++i) {
        unknownOf[i] = (i == pinA || i == pinB) ? kNone : unknowns;
        if (unknownOf[i] != kNone) unknowns += 2;
    }
    LscmSystem system;
    system.unknowns = unknowns;
    Array<u32> poly;
    for (u32 f : faces) {
        mesh.faceVertices(f, poly);
        for (u32 t = 1; t + 1 < poly.size(); ++t) {
            const u32 tri[3] = {*localOf.find(poly[0]), *localOf.find(poly[t]), *localOf.find(poly[t + 1])};
            const Vec3 p0 = mesh.position(vertices[tri[0]]), p1 = mesh.position(vertices[tri[1]]), p2 = mesh.position(vertices[tri[2]]);
            const Vec3 tn = cross(p1 - p0, p2 - p0);
            const f32 area = length(tn) * 0.5f;
            if (area < 1e-14f) continue;
            const Vec3 ex = detail::safeNormalize(p1 - p0, Vec3{1, 0, 0});
            const Vec3 ey = cross(detail::safeNormalize(tn, normal), ex);
            const Vec2 q[3] = {{0, 0}, {length(p1 - p0), 0}, {dot(p2 - p0, ex), dot(p2 - p0, ey)}};
            const f32 s = 1.0f / sqrt(area);
            LscmSystem::Row re, im;
            for (u32 j = 0; j < 3; ++j) {
                const Vec2 w = (q[(j + 2) % 3] - q[(j + 1) % 3]) * s; // W_j = (x_{j+2} - x_{j+1}) + i (y_{j+2} - y_{j+1})
                const u32 vtx = tri[j];
                // Real part: Wr u - Wi v. Imaginary part: Wi u + Wr v.
                if (unknownOf[vtx] == kNone) {
                    re.rhs -= w.x * uv[vtx].x - w.y * uv[vtx].y;
                    im.rhs -= w.y * uv[vtx].x + w.x * uv[vtx].y;
                } else {
                    const u32 k = unknownOf[vtx];
                    re.index[re.count] = k;
                    re.value[re.count++] = w.x;
                    re.index[re.count] = k + 1;
                    re.value[re.count++] = -w.y;
                    im.index[im.count] = k;
                    im.value[im.count++] = w.y;
                    im.index[im.count] = k + 1;
                    im.value[im.count++] = w.x;
                }
            }
            system.rows.push(re);
            system.rows.push(im);
        }
    }
    if (system.rows.empty() || unknowns == 0) return true;
    // CGLS from the planar projection.
    Array<f32> x;
    x.resize(unknowns);
    for (u32 i = 0; i < n; ++i) {
        if (unknownOf[i] == kNone) continue;
        x[unknownOf[i]] = uv[i].x;
        x[unknownOf[i] + 1] = uv[i].y;
    }
    Array<f32> r, ax2, s2, p, q2;
    system.multiply(x, ax2);
    r.resize(system.rows.size());
    for (u32 i = 0; i < r.size(); ++i) r[i] = system.rows[i].rhs - ax2[i];
    system.multiplyTransposed(r, s2);
    p = s2;
    f32 gamma = dotArrays(s2, s2);
    const f32 tolerance = gamma * 1e-12f;
    for (u32 it = 0; it < iterations && gamma > tolerance && gamma > 1e-30f; ++it) {
        system.multiply(p, q2);
        const f32 qq = dotArrays(q2, q2);
        if (qq <= 1e-30f) break;
        const f32 alpha = gamma / qq;
        for (u32 i = 0; i < unknowns; ++i) x[i] += alpha * p[i];
        for (u32 i = 0; i < r.size(); ++i) r[i] -= alpha * q2[i];
        system.multiplyTransposed(r, s2);
        const f32 next = dotArrays(s2, s2);
        const f32 beta = next / gamma;
        gamma = next;
        for (u32 i = 0; i < unknowns; ++i) p[i] = s2[i] + beta * p[i];
    }
    for (u32 i = 0; i < n; ++i) {
        if (unknownOf[i] == kNone) continue;
        const Vec2 value{x[unknownOf[i]], x[unknownOf[i] + 1]};
        if (!(value.x == value.x) || !(value.y == value.y)) return false; // NaN
        uv[i] = value;
    }
    return true;
}

// --- Packing ---------------------------------------------------------------------------------------------

struct Skyline {
    struct Segment {
        f32 x, y, width;
    };
    Array<Segment> segments;
    f32 width;
    explicit Skyline(f32 w) : width(w) { segments.push(Segment{0, 0, w}); }
    // Bottom-left placement: returns the position.
    Vec2 place(f32 w, f32 h) {
        u32 bestIndex = 0;
        f32 bestY = 3.4e38f, bestX = 0.0f;
        for (u32 i = 0; i < segments.size(); ++i) {
            const f32 x = segments[i].x;
            if (x + w > width + 1e-6f && i > 0) break;
            // The height needed over [x, x + w).
            f32 y = 0.0f, covered = 0.0f;
            for (u32 j = i; j < segments.size() && covered < w; ++j) {
                y = max(y, segments[j].y);
                covered += segments[j].width;
            }
            if (y < bestY) {
                bestY = y;
                bestX = x;
                bestIndex = i;
            }
        }
        // Raise the skyline over the new rectangle.
        Array<Segment> next;
        for (u32 i = 0; i < bestIndex; ++i) next.push(segments[i]);
        next.push(Segment{bestX, bestY + h, w});
        const f32 end = bestX + w;
        for (u32 i = bestIndex; i < segments.size(); ++i) {
            const Segment& s = segments[i];
            if (s.x + s.width <= end) continue;
            if (s.x < end) next.push(Segment{end, s.y, s.x + s.width - end});
            else next.push(s);
        }
        segments = static_cast<Array<Segment>&&>(next);
        return Vec2{bestX, bestY};
    }
};

} // namespace

u32 findUvCharts(const EditableMesh& mesh, Array<u32>& chartOfFace) {
    const u32 faces = mesh.faceCount();
    Array<u32> parent;
    parent.resize(faces);
    for (u32 f = 0; f < faces; ++f) parent[f] = f;
    auto same = [](Vec2 a, Vec2 b) { return abs(a.x - b.x) < 1e-6f && abs(a.y - b.y) < 1e-6f; };
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
        const u32 t = mesh.twin(h);
        if (t == kNone || t < h) continue;
        // Connected in UV space when both ends' UVs agree across the edge.
        if (same(mesh.uv(h), mesh.uv(mesh.next(t))) && same(mesh.uv(mesh.next(h)), mesh.uv(t))) {
            const u32 a = findRoot(parent, mesh.face(h)), b = findRoot(parent, mesh.face(t));
            if (a != b) parent[a] = b;
        }
    }
    chartOfFace.resize(faces);
    HashMap<u32, u32> number;
    for (u32 f = 0; f < faces; ++f) {
        const u32 root = findRoot(parent, f);
        u32* existing = number.find(root);
        if (!existing) existing = &number.set(root, number.size());
        chartOfFace[f] = *existing;
    }
    return number.size();
}

f32 packUvs(EditableMesh& mesh, const PackSettings& settings) {
    Array<u32> chartOf;
    const u32 charts = findUvCharts(mesh, chartOf);
    if (charts == 0) return 0.0f;
    detail::Buckets facesOf;
    facesOf.build(charts, mesh.faceCount(), [&](u32 f) { return chartOf[f]; });
    // Turn each chart so that its box is smallest, and measure it.
    struct Chart {
        f32 cosA = 1.0f, sinA = 0.0f; // rotation
        Vec2 lo, size;
        bool turned = false; // rotated 90 degrees to lie wide
        Vec2 position;
    };
    Array<Chart> info;
    info.resize(charts);
    f32 uvArea = 0.0f;
    for (u32 c = 0; c < charts; ++c) {
        Chart& chart = info[c];
        if (settings.rotate) {
            const auto boxArea = [&](f32 angle) {
                const f32 k = cos(angle), s = sin(angle);
                Vec2 lo{3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f};
                for (u32 f : facesOf.items(c)) {
                    for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                        const Vec2 u = mesh.uv(mesh.faceHalfEdge(f) + i), r{u.x * k - u.y * s, u.x * s + u.y * k};
                        lo = min(lo, r);
                        hi = max(hi, r);
                    }
                }
                return (hi.x - lo.x) * (hi.y - lo.y);
            };
            constexpr u32 kAngles = 24; // over a quarter turn; then nearer and nearer to the best
            f32 step = kHalfPi / static_cast<f32>(kAngles), angle = 0.0f, smallest = boxArea(0.0f);
            for (u32 i = 1; i < kAngles; ++i) {
                const f32 a = boxArea(static_cast<f32>(i) * step);
                if (a >= smallest) continue;
                smallest = a;
                angle = static_cast<f32>(i) * step;
            }
            for (u32 i = 0; i < 9; ++i) {
                step *= 0.5f;
                const f32 below = boxArea(angle - step), above = boxArea(angle + step);
                if (min(below, above) >= smallest) continue;
                smallest = min(below, above);
                angle += below < above ? -step : step;
            }
            chart.cosA = cos(angle);
            chart.sinA = sin(angle);
        }
        Vec2 lo{3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f};
        for (u32 f : facesOf.items(c)) {
            for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                const Vec2 u = mesh.uv(mesh.faceHalfEdge(f) + i);
                const Vec2 r{u.x * chart.cosA - u.y * chart.sinA, u.x * chart.sinA + u.y * chart.cosA};
                lo = min(lo, r);
                hi = max(hi, r);
            }
            // Signed UV area of the face (shoelace).
            const u32 first = mesh.faceHalfEdge(f), n = mesh.faceSize(f);
            f32 a = 0.0f;
            for (u32 i = 0; i < n; ++i) {
                const Vec2 p = mesh.uv(first + i), q = mesh.uv(first + (i + 1) % n);
                a += p.x * q.y - q.x * p.y;
            }
            uvArea += abs(a) * 0.5f;
        }
        chart.lo = lo;
        chart.size = hi - lo;
        chart.turned = settings.rotate && chart.size.y > chart.size.x;
    }
    // Pack at a guessed scale; padding depends on the final scale, so iterate.
    Array<u32> order;
    for (u32 c = 0; c < charts; ++c) order.push(c);
    f32 scale = 1.0f;
    f32 boxArea = 0.0f;
    for (const Chart& c : info) boxArea += c.size.x * c.size.y;
    scale = 1.0f / max(sqrt(boxArea / 0.7f), 1e-12f);
    for (u32 pass = 0; pass < 4; ++pass) {
        const f32 pad = settings.padding / (static_cast<f32>(settings.resolution) * scale);
        auto dims = [&](u32 c) {
            const Vec2 s = info[c].turned ? Vec2{info[c].size.y, info[c].size.x} : info[c].size;
            return s + Vec2{pad, pad};
        };
        sort(order.span(), [&](u32 a, u32 b) { return dims(a).y > dims(b).y; });
        f32 total = 0.0f, widest = 0.0f;
        for (u32 c : order) {
            total += dims(c).x * dims(c).y;
            widest = max(widest, dims(c).x);
        }
        // The width that ends in the smallest square.
        f32 extent = 3.4e38f, best = 0.0f;
        for (u32 attempt = 0; attempt <= 16; ++attempt) {
            const bool last = attempt == 16;
            const f32 width = last ? best : max(sqrt(total) * (1.0f + 0.04f * static_cast<f32>(attempt)), widest);
            Skyline sky(width);
            f32 used = sky.width;
            for (u32 c : order) {
                const Vec2 d = dims(c), at = sky.place(d.x, d.y);
                used = max(used, at.y + d.y);
                if (last) info[c].position = at + Vec2{pad * 0.5f, pad * 0.5f};
            }
            if (used >= extent) continue;
            extent = used;
            best = width;
        }
        scale = 1.0f / max(extent, 1e-12f);
    }
    // Apply: rotate, turn, move, scale.
    for (u32 c = 0; c < charts; ++c) {
        const Chart& chart = info[c];
        for (u32 f : facesOf.items(c)) {
            for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                const u32 h = mesh.faceHalfEdge(f) + i;
                const Vec2 u = mesh.uv(h);
                Vec2 r = Vec2{u.x * chart.cosA - u.y * chart.sinA, u.x * chart.sinA + u.y * chart.cosA} - chart.lo;
                if (chart.turned) r = Vec2{chart.size.y - r.y, r.x};
                mesh.setUv(h, (r + chart.position) * scale);
            }
        }
    }
    return uvArea * scale * scale;
}

u32 unwrapUvs(EditableMesh& mesh, const UnwrapSettings& unwrap, const PackSettings& pack) {
    const u32 faces = mesh.faceCount();
    if (faces == 0) return 0;
    Array<Vec3> normals;
    Array<f32> areas;
    normals.resize(faces);
    areas.resize(faces);
    Array<u32> byArea;
    for (u32 f = 0; f < faces; ++f) {
        normals[f] = mesh.faceNormal(f);
        areas[f] = mesh.faceArea(f);
        byArea.push(f);
    }
    sort(byArea.span(), [&](u32 a, u32 b) { return areas[a] > areas[b]; });
    // Charts: grow from the largest unassigned face while faces stay within the angle of the
    // chart's mean normal.
    Array<u32> chartOf;
    chartOf.resize(faces);
    for (u32& c : chartOf) c = kNone;
    const f32 cosLimit = cos(unwrap.maxChartAngle);
    u32 charts = 0;
    Array<u32> queue;
    for (u32 seed : byArea) {
        if (chartOf[seed] != kNone) continue;
        const u32 chart = charts++;
        Vec3 sum = normals[seed] * areas[seed];
        chartOf[seed] = chart;
        queue.clear();
        queue.push(seed);
        for (u32 head = 0; head < queue.size(); ++head) {
            const u32 f = queue[head];
            const u32 first = mesh.faceHalfEdge(f);
            for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                const u32 t = mesh.twin(first + i);
                if (t == kNone) continue;
                const u32 g = mesh.face(t);
                if (chartOf[g] != kNone) continue;
                const Vec3 mean = detail::safeNormalize(sum, normals[seed]);
                if (dot(normals[g], mean) < cosLimit) continue;
                chartOf[g] = chart;
                sum += normals[g] * areas[g];
                queue.push(g);
            }
        }
    }
    // Flatten each chart and write its UVs to the corners.
    detail::Buckets facesOf;
    facesOf.build(charts, faces, [&](u32 f) { return chartOf[f]; });
    Array<u32> vertices;
    Array<Vec2> uv;
    for (u32 c = 0; c < charts; ++c) {
        HashMap<u32, u32> localOf;
        vertices.clear();
        for (u32 f : facesOf.items(c)) {
            for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                const u32 v = mesh.faceVertex(f, i);
                if (!localOf.contains(v)) {
                    localOf.set(v, vertices.size());
                    vertices.push(v);
                }
            }
        }
        if (!lscm(mesh, facesOf.items(c), vertices, localOf, unwrap.solverIterations, uv)) {
            // Degenerate: keep the planar projection lscm left in `uv` (or rebuild it).
            if (uv.size() != vertices.size()) uv.resize(vertices.size());
        }
        // Scale the chart to match its surface area (uniform texel density across charts).
        f32 area3 = 0.0f, area2 = 0.0f;
        for (u32 f : facesOf.items(c)) {
            area3 += mesh.faceArea(f);
            const u32 n = mesh.faceSize(f);
            f32 a = 0.0f;
            for (u32 i = 0; i < n; ++i) {
                const Vec2 p = uv[*localOf.find(mesh.faceVertex(f, i))], q = uv[*localOf.find(mesh.faceVertex(f, (i + 1) % n))];
                a += p.x * q.y - q.x * p.y;
            }
            area2 += a * 0.5f;
        }
        const f32 k = abs(area2) > 1e-20f ? sqrt(area3 / abs(area2)) : 1.0f;
        const bool mirrored = area2 < 0.0f;
        for (u32 f : facesOf.items(c)) {
            for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                Vec2 value = uv[*localOf.find(mesh.faceVertex(f, i))] * k;
                if (mirrored) value.x = -value.x; // keep charts front-facing in UV space
                mesh.setUv(mesh.faceHalfEdge(f) + i, value);
            }
        }
    }
    packUvs(mesh, pack);
    return charts;
}

bool generateLightmapUvs(Mesh& mesh, u32 resolution, const UnwrapSettings& unwrap) {
    EditableMesh surface;
    Array<u32> place; // welded: seams of the texture or of normals need none in the lightmap
    const u32 places = detail::groupByPosition(mesh.positions.span(), place);
    Array<Vec3> positions;
    positions.resize(places);
    for (u32 v = 0; v < mesh.positions.size(); ++v) positions[place[v]] = mesh.positions[v];
    for (const Vec3 p : positions) surface.addVertex(p);
    Array<u32> triangleOf; // face
    for (u32 t = 0; t < mesh.triangleCount(); ++t) {
        const u32 corners[3] = {place[mesh.indices[t * 3]], place[mesh.indices[t * 3 + 1]], place[mesh.indices[t * 3 + 2]]};
        if (surface.addFace(corners) != kNone) triangleOf.push(t);
    }
    if (triangleOf.empty()) return false;
    PackSettings pack;
    pack.resolution = resolution;
    pack.padding = 3.0f;
    unwrapUvs(surface, unwrap, pack);

    // A vertex for each different pair of an old vertex and a new coordinate.
    const u32 before = mesh.vertexCount();
    mesh.uvs2.clear();
    mesh.uvs2.resize(before);
    Array<u8> used;
    used.resize(before);
    for (u8& u : used) u = 0;
    Array<u32> next; // more vertices made of the same old one
    next.resize(before);
    for (u32& n : next) n = kNone;
    for (u32 f = 0; f < triangleOf.size(); ++f) {
        for (u32 k = 0; k < 3; ++k) {
            u32& index = mesh.indices[triangleOf[f] * 3 + k];
            const Vec2 uv = surface.uv(surface.faceHalfEdge(f) + k);
            u32 v = index;
            if (used[v]) {
                while (!(mesh.uvs2[v] == uv) && next[v] != kNone) v = next[v];
                if (!(mesh.uvs2[v] == uv)) {
                    const u32 added = mesh.vertexCount();
                    const auto extend = [&](auto& stream) {
                        if (!stream.empty()) {
                            const auto value = stream[index];
                            stream.push(value);
                        }
                    };
                    extend(mesh.positions);
                    extend(mesh.normals);
                    extend(mesh.tangents);
                    extend(mesh.uvs);
                    extend(mesh.uvs2);
                    extend(mesh.colors);
                    extend(mesh.joints);
                    extend(mesh.weights);
                    used.push(1);
                    next.push(kNone);
                    next[v] = added;
                    v = added;
                }
            }
            used[v] = 1;
            mesh.uvs2[v] = uv;
            index = v;
        }
    }
    return true;
}

void projectUvs(EditableMesh& mesh, f32 repeats, Vec3 up) {
    up = normalize(up);
    for (u32 f = 0; f < mesh.faceCount(); ++f) {
        const Vec3 n = mesh.faceNormal(f);
        Vec3 rise = up - n * dot(up, n);
        if (lengthSquared(rise) < 0.02f) { // looks along it: any other axis
            const Vec3 other = abs(n.z) < 0.7f ? Vec3{0, 0, -1} : Vec3{1, 0, 0};
            rise = other - n * dot(other, n);
        }
        rise = normalize(rise);
        const Vec3 right = cross(rise, n);
        const u32 first = mesh.faceHalfEdge(f);
        for (u32 k = 0; k < mesh.faceSize(f); ++k) {
            const Vec3 p = mesh.position(mesh.faceVertex(f, k));
            mesh.setUv(first + k, Vec2{dot(p, right), dot(p, rise)} * repeats);
        }
    }
}

} // namespace nt::geometry
