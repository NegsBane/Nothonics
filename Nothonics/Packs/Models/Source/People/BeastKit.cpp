#include "BeastKit.h"

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Noise.h>

namespace nt::packs::models::beast {

Tie between(const Tie& a, const Tie& b, f32 t) {
    struct {
        u16 joint;
        f32 weight;
    } all[8] = {};
    u32 count = 0;
    const auto put = [&](u16 joint, f32 weight) {
        if (weight <= 0.0f) return;
        for (u32 i = 0; i < count; ++i) {
            if (all[i].joint == joint) return void(all[i].weight += weight);
        }
        all[count].joint = joint, all[count++].weight = weight;
    };
    for (u32 i = 0; i < 4; ++i) put(a.joint[i], a.weight[i] * (1.0f - t)), put(b.joint[i], b.weight[i] * t);
    Tie out;
    f32 sum = 0.0f;
    for (u32 i = 0; i < 4; ++i) {
        u32 best = i;
        for (u32 k = i + 1; k < 8; ++k) best = all[k].weight > all[best].weight ? k : best;
        const auto kept = all[best];
        all[best] = all[i], all[i] = kept;
        out.joint[i] = kept.joint, out.weight[i] = kept.weight, sum += kept.weight;
    }
    if (sum <= 0.0f) return a;
    for (f32& w : out.weight) w /= sum;
    return out;
}

// --- Surfaces ----------------------------------------------------------------------------------------------------------------

void Surface::add(const geometry::Mesh& mesh) {
    const u32 first = m_points.size();
    for (u32 i = 0; i < mesh.positions.size(); ++i) {
        m_points.push(mesh.positions[i]);
        m_normals.push(i < mesh.normals.size() ? mesh.normals[i] : Vec3{0, 1, 0});
        m_box.min = min(m_box.min, mesh.positions[i]), m_box.max = max(m_box.max, mesh.positions[i]);
        Tie tie;
        if (i < mesh.joints.size() && i < mesh.weights.size()) {
            for (u32 k = 0; k < 4; ++k) tie.joint[k] = mesh.joints[i].index[k], tie.weight[k] = mesh.weights[i][k];
        }
        m_ties.push(tie), m_uvs.push(i < mesh.uvs.size() ? mesh.uvs[i] : Vec2{}), m_colors.push(i < mesh.colors.size() ? mesh.colors[i].xyz() : Vec3{1.0f});
    }
    for (const u32 index : mesh.indices) m_corners.push(first + index);
    m_sorted = false;
}

namespace {
u32 placeOf(f32 x, f32 low, f32 high, u32 count) { return static_cast<u32>(clamp((x - low) * static_cast<f32>(count) / max(high - low, 1e-4f), 0.0f, static_cast<f32>(count - 1))); }
} // namespace

void Surface::sort() const {
    m_sorted = true;
    for (Array<u32>& shelf : m_shelves) shelf.clear();
    for (u32 t = 0; t + 2 < m_corners.size(); t += 3) {
        const Vec3 a = m_points[m_corners[t]], b = m_points[m_corners[t + 1]], c = m_points[m_corners[t + 2]], low = min(a, min(b, c)), high = max(a, max(b, c));
        const u32 first = placeOf(low.x, m_box.min.x, m_box.max.x, kBins), last = placeOf(high.x, m_box.min.x, m_box.max.x, kBins);
        for (u32 s = placeOf(low.y, m_box.min.y, m_box.max.y, kShelves), end = placeOf(high.y, m_box.min.y, m_box.max.y, kShelves); s <= end; ++s) {
            for (u32 x = first; x <= last; ++x) m_shelves[s * kBins + x].push(t);
        }
    }
}

bool Surface::look(Vec3 from, Vec3 along, f32 far, Spot& spot, bool last) const {
    if (m_corners.empty()) return false;
    if (!m_sorted) sort();
    const f32 low = min(from.y, from.y + along.y * far), high = max(from.y, from.y + along.y * far);
    if (high < m_box.min.y || low > m_box.max.y) return false;
    f32 best = last ? -1.0f : far, u = 0.0f, v = 0.0f;
    u32 found = 0xFFFFFFFFu;
    const f32 tall = (m_box.max.y - m_box.min.y) / static_cast<f32>(kShelves);
    for (u32 s = placeOf(low, m_box.min.y, m_box.max.y, kShelves), end = placeOf(high, m_box.min.y, m_box.max.y, kShelves); s <= end; ++s) {
        // Where the line is while it is on this shelf
        f32 in = 0.0f, out = far;
        if (abs(along.y) > 1e-5f) {
            const f32 a = (m_box.min.y + tall * static_cast<f32>(s) - from.y) / along.y, b = (m_box.min.y + tall * static_cast<f32>(s + 1) - from.y) / along.y;
            in = clamp(min(a, b), 0.0f, far), out = clamp(max(a, b), 0.0f, far);
        }
        const f32 xa = from.x + along.x * in, xb = from.x + along.x * out;
        for (u32 bin = placeOf(min(xa, xb) - 1e-4f, m_box.min.x, m_box.max.x, kBins), lastBin = placeOf(max(xa, xb) + 1e-4f, m_box.min.x, m_box.max.x, kBins); bin <= lastBin; ++bin) {
            for (const u32 t : m_shelves[s * kBins + bin]) {
                const Vec3 a = m_points[m_corners[t]], e = m_points[m_corners[t + 1]] - a, f = m_points[m_corners[t + 2]] - a, p = cross(along, f);
                const f32 det = dot(e, p);
                if (abs(det) < 1e-12f) continue;
                const f32 inv = 1.0f / det;
                const Vec3 q = from - a;
                const f32 bu = dot(q, p) * inv;
                if (bu < -1e-4f || bu > 1.0001f) continue;
                const Vec3 r = cross(q, e);
                const f32 bv = dot(along, r) * inv;
                if (bv < -1e-4f || bu + bv > 1.0002f) continue;
                const f32 d = dot(f, r) * inv;
                if (d < 0.0f || d > far || (last ? d <= best : d >= best)) continue;
                best = d, u = bu, v = bv, found = t;
            }
        }
    }
    if (found == 0xFFFFFFFFu) return false;
    const u32 a = m_corners[found], b = m_corners[found + 1], c = m_corners[found + 2];
    spot.at = from + along * best, spot.far = best;
    spot.normal = normalize(m_normals[a] * (1.0f - u - v) + m_normals[b] * u + m_normals[c] * v);
    spot.tie = u + v < 1e-4f ? m_ties[a] : between(m_ties[a], between(m_ties[b], m_ties[c], v / max(u + v, 1e-6f)), saturate(u + v));
    spot.color = m_colors[a] * (1.0f - u - v) + m_colors[b] * u + m_colors[c] * v;
    return true;
}

static UniquePtr<Seen> gSeen; // of the one who is being dressed

Seen& seen() {
    if (!gSeen) gSeen = makeUnique<Seen>();
    return *gSeen;
}
void forgetSeen() { gSeen.reset(), forgetHorns(); }

// --- Shaping -------------------------------------------------------------------------------------------------------------

f32 chance(u32 seed, u32 of) { return static_cast<f32>(mixLuck(seed, of) % 65536u) / 65535.0f; }
f32 rough(Vec3 at) {
    static const Noise noise(11);
    return noise.simplex(at);
}
Vec3 turned(Vec3 v, Vec3 by) {
    const f32 angle = length(by);
    return angle < 1e-6f ? v : Quat::fromAxisAngle(by / angle, angle).rotate(v);
}

f32 Blob::operator()(Vec3 p) const {
    f32 d = 1e3f;
    for (const Cone& cone : m_cones) {
        const Vec3 along = cone.b - cone.a, q = p - cone.a;
        const f32 t = saturate(dot(q, along) / max(dot(along, along), 1e-9f));
        Vec3 off = q - along * t;
        off.y /= cone.flat;
        const f32 e = (length(off) - lerp(cone.ra, cone.rb, t)) * (cone.flat < 1.0f ? sqrt(cone.flat) : 1.0f), h = max(cone.soft - abs(d - e), 0.0f) / cone.soft;
        d = min(d, e) - h * h * cone.soft * 0.25f;
    }
    return d;
}
Vec3 Blob::slope(Vec3 p) const {
    constexpr f32 e = 0.0008f;
    const Blob& f = *this;
    const f32 a = f(p + Vec3{e, e, e}), b = f(p + Vec3{e, -e, -e}), c = f(p + Vec3{-e, e, -e}), d = f(p + Vec3{-e, -e, e});
    const Vec3 g{a + b - c - d, a - b + c - d, a - b - c + d};
    return lengthSquared(g) > 1e-16f ? normalize(g) : Vec3{0, 1, 0};
}
Vec3 Blob::skin(Vec3 from, Vec3 along, f32 far) const {
    f32 t = 0.0f;
    for (u32 i = 0; i < 14 && t < far; ++i) {
        const f32 d = -(*this)(from + along * t);
        if (d < 0.0002f) break;
        t += d;
    }
    return from + along * min(t, far);
}

void Shaper::use(render::MaterialId material) {
    close();
    u32 at = 0;
    while (at < m_grown.materials.size() && !(m_grown.materials[at] == material)) ++at;
    if (at == m_grown.materials.size()) m_grown.materials.push(material);
    m_material = at;
}
void Shaper::close() {
    geometry::Mesh& mesh = m_grown.mesh;
    if (mesh.indices.size() > m_first) mesh.submeshes.push(geometry::Submesh{m_first, mesh.indices.size() - m_first, m_material});
    m_first = mesh.indices.size();
}

u32 Shaper::vertex(const Point& p, Vec3 normal, bool given) {
    geometry::Mesh& mesh = m_grown.mesh;
    if (blob && !given) normal = blob->slope(p.at) * (dot(normal, blob->slope(p.at)) < 0.0f ? -1.0f : 1.0f);
    const Vec3 at{p.at.x * side, p.at.y, p.at.z};
    mesh.positions.push(origin + (frame ? frame->transformPoint(at) : at));
    if (faces > 0.0f) normal = normalize(lerp(normal, facing, faces));
    const Vec3 way{normal.x * side, normal.y, normal.z};
    mesh.normals.push(frame ? frame->transformVector(way) : way);
    mesh.uvs.push(p.uv);
    mesh.colors.push(Vec4{clamp(p.color, Vec3{0.0f}, Vec3{1.0f}), 1.0f});
    geometry::JointIndices joints;
    for (u32 k = 0; k < 4; ++k) {
        u16 joint = p.tie.joint[k];
        if (side < 0.0f && swaps) { // the joints of the other side
            if (joint >= characters::kShoulderL && joint <= characters::kWristR) joint = static_cast<u16>(joint >= characters::kShoulderR ? joint - 3 : joint + 3);
            else if (joint >= characters::kThighL && joint <= characters::kAnkleR) joint = static_cast<u16>(joint >= characters::kThighR ? joint - 3 : joint + 3);
        }
        joints.index[k] = joint;
    }
    mesh.joints.push(joints);
    mesh.weights.push(Vec4{p.tie.weight[0], p.tie.weight[1], p.tie.weight[2], p.tie.weight[3]});
    return mesh.positions.size() - 1;
}

void Shaper::sheet(Span<const Point> points, u32 across, bool closed, bool both) {
    const u32 columns = across + 1, rows = static_cast<u32>(points.size()) / columns;
    if (rows < 2) return;
    Array<Vec3> normals;
    normals.resize(rows * columns);
    const auto at = [&](u32 r, u32 c) { return points[r * columns + c].at; };
    for (u32 r = 0; r + 1 < rows; ++r) {
        for (u32 c = 0; c < across; ++c) {
            // Of both triangles, as large as they are
            const Vec3 a = at(r, c), b = at(r, c + 1), d = at(r + 1, c), e = at(r + 1, c + 1), n = cross(b - a, d - a) + cross(d - e, b - e);
            normals[r * columns + c] += n, normals[r * columns + c + 1] += n, normals[(r + 1) * columns + c] += n, normals[(r + 1) * columns + c + 1] += n;
        }
    }
    for (u32 r = 0; r < rows; ++r) {
        if (closed) {
            const Vec3 n = normals[r * columns] + normals[r * columns + across];
            normals[r * columns] = normals[r * columns + across] = n;
        }
        // Where all points of a row are one
        if ((r == 0 || r + 1 == rows) && distanceSquared(at(r, 0), at(r, across / 2)) + distanceSquared(at(r, 0), at(r, across / 3)) < 1e-12f) {
            Vec3 n{};
            for (u32 c = 0; c < across; ++c) n += normals[r * columns + c];
            for (u32 c = 0; c < columns; ++c) normals[r * columns + c] = n;
        }
    }
    geometry::Mesh& mesh = m_grown.mesh;
    for (u32 back = 0; back < (both ? 2u : 1u); ++back) {
        const u32 first = mesh.positions.size();
        for (u32 i = 0; i < rows * columns; ++i) {
            const f32 size = length(normals[i]);
            const bool given = i < own.size() && lengthSquared(own[i]) > 0.5f;
            vertex(points[i], (given ? own[i] : size > 1e-12f ? normals[i] / size : Vec3{0, 1, 0}) * (back ? -1.0f : 1.0f), given);
        }
        const bool turn = (side < 0.0f) != (back != 0);
        const auto face = [&](u32 a, u32 b, u32 c) {
            const Vec3 pa = mesh.positions[first + a], pb = mesh.positions[first + b], pc = mesh.positions[first + c];
            if (lengthSquared(cross(pb - pa, pc - pa)) < 1e-18f) return;
            mesh.indices.pushAll(first + a, first + (turn ? c : b), first + (turn ? b : c));
        };
        for (u32 r = 0; r + 1 < rows; ++r) {
            for (u32 c = 0; c < across; ++c) {
                const u32 a = r * columns + c, b = a + 1, d = a + columns, e = d + 1;
                face(a, b, d), face(b, e, d);
            }
        }
    }
}

void Shaper::tube(Span<const Ring> rings, u32 sides, Skin shape) {
    Array<Point> points;
    points.reserve(static_cast<u32>(rings.size()) * (sides + 1));
    f32 v = 0.0f, girth = 0.0f;
    for (const Ring& ring : rings) girth = max(girth, ring.wide + ring.high);
    // Whole pictures around, so that no seam shows
    const f32 around = turns > 0.0f ? turns : max(1.0f, floor(girth * kPi * meters / 0.25f + 0.5f)) * 0.5f;
    for (u32 r = 0; r < rings.size(); ++r) {
        const Ring& ring = rings[r];
        // The picture keeps its proportions: it becomes smaller where the tube does, but not without end
        if (r > 0) v += distance(ring.at, rings[r - 1].at) * around / (kPi * max((ring.wide + ring.high + rings[r - 1].wide + rings[r - 1].high) * 0.5f, girth * 0.4f));
        for (u32 c = 0; c <= sides; ++c) {
            const f32 share = static_cast<f32>(c) / static_cast<f32>(sides), angle = (c == sides ? 0.0f : share * kTwoPi) - kHalfPi; // the seam is below
            Point p;
            p.color = ring.color;
            const f32 out = shape(r, angle, p.color);
            p.at = ring.at + ring.side * (cos(angle) * ring.wide * out) + ring.up * (sin(angle) * ring.high * out);
            p.uv = {share * around, v};
            p.tie = ring.tie;
            points.push(p);
        }
    }
    sheet(points.span(), sides, true);
}
void Shaper::tube(Span<const Ring> rings, u32 sides) {
    tube(rings, sides, [](u32, f32, Vec3&) { return 1.0f; });
}

void Shaper::ball(Vec3 at, Vec3 size, Vec3 color, const Tie& tie, u32 sides) {
    Array<Ring> rings;
    const u32 rows = max(sides / 2, 3u);
    for (u32 i = 0; i <= rows; ++i) {
        const f32 a = kPi * static_cast<f32>(i) / static_cast<f32>(rows);
        Ring ring;
        ring.at = at + Vec3{0, -cos(a) * size.y, 0}, ring.along = {0, 1, 0}, ring.side = {0, 0, 1}, ring.up = {1, 0, 0};
        ring.wide = i == 0 || i == rows ? 0.0f : sin(a) * size.z, ring.high = i == 0 || i == rows ? 0.0f : sin(a) * size.x, ring.color = color, ring.tie = tie;
        rings.push(ring);
    }
    tube(rings.span(), sides);
}

void Shaper::torus(Vec3 at, Vec3 axis, Vec3 out, f32 wide, f32 high, f32 thick, Vec3 color, const Tie& tie, u32 around, u32 sides) {
    axis = normalize(axis);
    out = normalize(out - axis * dot(out, axis));
    const Vec3 beside = cross(axis, out);
    Array<Point> points;
    for (u32 i = 0; i <= around; ++i) {
        const f32 a = i == around ? 0.0f : kTwoPi * static_cast<f32>(i) / static_cast<f32>(around);
        const Vec3 way = out * cos(a) + beside * sin(a), middle = at + out * (cos(a) * wide) + beside * (sin(a) * high);
        for (u32 k = 0; k <= sides; ++k) {
            const f32 b = k == sides ? 0.0f : kTwoPi * static_cast<f32>(k) / static_cast<f32>(sides);
            Point p;
            p.at = middle + way * (cos(b) * thick) - axis * (sin(b) * thick);
            p.color = color, p.tie = tie, p.uv = {static_cast<f32>(k) / static_cast<f32>(sides) * 0.1f, static_cast<f32>(i) / static_cast<f32>(around) * 0.2f};
            points.push(p);
        }
    }
    sheet(points.span(), sides, true);
}

void Shaper::cone(Vec3 a, Vec3 b, f32 ra, f32 rb, Vec3 color, const Tie& tie, u32 sides) {
    Array<Ring> rings;
    Ring ring;
    ring.along = normalize(b - a), ring.color = color, ring.tie = tie;
    ring.side = normalize(cross(abs(ring.along.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, ring.along)), ring.up = cross(ring.along, ring.side);
    const auto put = [&](Vec3 at, f32 r) { ring.at = at, ring.wide = ring.high = r, rings.push(ring); };
    // Edges are a little round, and shaded as edges
    put(a, 0.0f);
    if (ra > 0.0f) put(a, ra * 0.92f), put(lerp(a, b, 0.03f), ra);
    put(lerp(a, b, 0.5f), lerp(ra, rb, 0.5f));
    if (rb > 0.0f) put(lerp(a, b, 0.97f), rb), put(b, rb * 0.92f);
    put(b, 0.0f);
    tube(rings.span(), sides);
}

void Shaper::chain(Span<const Vec3> along, f32 link, Vec3 color, const Tie& from, const Tie& to) {
    f32 whole = 0.0f;
    for (u32 i = 1; i < along.size(); ++i) whole += distance(along[i - 1], along[i]);
    const u32 count = max(2u, static_cast<u32>(whole / (link * 1.35f) + 0.5f));
    for (u32 i = 0; i < count; ++i) {
        const f32 t = (static_cast<f32>(i) + 0.5f) / static_cast<f32>(count);
        f32 left = whole * t;
        u32 k = 1;
        while (k + 1 < along.size() && left > distance(along[k - 1], along[k])) left -= distance(along[k - 1], along[k]), ++k;
        const Vec3 way = normalize(along[k] - along[k - 1]), at = along[k - 1] + way * left;
        const Vec3 a = normalize(cross(way, abs(way.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), b = cross(way, a);
        torus(at, i % 2 ? a : b, way, link, link * 0.62f, link * 0.2f, color, between(from, to, t), 9, 5);
    }
}

void Shaper::feather(const Plume& f) {
    const u32 rows = f.fine ? 7u : 3u, across = f.fine ? 4u : 2u;
    Vec3 along = normalize(f.along), above = normalize(f.above - along * dot(f.above, along)), at = f.at;
    const Vec3 beside = cross(along, above);
    Array<Point> points;
    const f32 step = f.length / static_cast<f32>(rows);
    for (u32 r = 0; r <= rows; ++r) {
        const f32 t = static_cast<f32>(r) / static_cast<f32>(rows);
        // Slender at the quill, widest in the middle, then round or pointed
        const f32 wide = f.width * 0.5f * (r == rows ? 0.0f : (0.28f + 0.72f * smoothstep(0.0f, 0.3f, t)) * sqrt(max(1.0f - pow(t, lerp(5.0f, 1.6f, f.point)), 0.0f)));
        for (u32 c = 0; c <= across; ++c) {
            const f32 s = static_cast<f32>(c) / static_cast<f32>(across) * 2.0f - 1.0f;
            Point p;
            p.at = at + beside * (s * wide) - above * (abs(s) * wide * 0.28f) + (r == 0 ? Vec3{} : along * (abs(s) * -0.1f * f.length * t));
            p.color = lerp(f.color, f.tip, smoothstep(0.45f, 0.95f, t)) * (0.62f + 0.38f * smoothstep(0.0f, 0.45f, t)) * (f.fine && c == across / 2 ? 0.8f : 1.0f);
            p.uv = {s * wide + 0.25f, t * f.length}, p.tie = between(f.tie, f.end, t);
            points.push(p);
        }
        at += along * step;
        along = turned(along, beside * (f.bend / static_cast<f32>(rows)));
        above = cross(beside, along);
    }
    sheet(points.span(), across, false, f.fine);
}

void Shaper::lock(const Plume& f, u32 rows, u32 sides) {
    Vec3 along = normalize(f.along), above = normalize(f.above - along * dot(f.above, along)), at = f.at;
    const Vec3 beside = cross(along, above);
    Array<Ring> rings;
    for (u32 r = 0; r <= rows; ++r) {
        const f32 t = static_cast<f32>(r) / static_cast<f32>(rows);
        Ring ring;
        ring.at = at, ring.along = along, ring.side = -beside, ring.up = cross(beside, along), ring.t = t, ring.tie = between(f.tie, f.end, t);
        const f32 wide = r == rows ? 0.0f : f.width * 0.5f * pow(1.0f - t, 0.8f) * (r == 0 ? 0.85f : 1.0f);
        ring.wide = wide, ring.high = wide * 0.45f, ring.color = lerp(f.color, f.tip, t) * (0.6f + 0.4f * t);
        rings.push(ring);
        at += along * (f.length / static_cast<f32>(rows)), along = turned(along, beside * (f.bend / static_cast<f32>(rows)));
    }
    turns = f.width * 2.0f;
    tube(rings.span(), sides);
    turns = 0.0f;
}

void Shaper::triangle(const Point& a, const Point& b, const Point& c, Vec3 normal) {
    const u32 first = vertex(a, normal);
    vertex(b, normal), vertex(c, normal);
    if (side < 0.0f) m_grown.mesh.indices.pushAll(first, first + 2, first + 1);
    else m_grown.mesh.indices.pushAll(first, first + 1, first + 2);
}

void Shaper::smooth(const Point (&corners)[3], Vec3 a, Vec3 b, Vec3 c) {
    const u32 first = vertex(corners[0], a);
    vertex(corners[1], b), vertex(corners[2], c);
    if (side < 0.0f) m_grown.mesh.indices.pushAll(first, first + 2, first + 1);
    else m_grown.mesh.indices.pushAll(first, first + 1, first + 2);
}

// --- Curves ----------------------------------------------------------------------------------------------------------------

void sweep(Vec3 from, Vec3 along, Vec3 above, f32 length, const Bends& bends, u32 count, Array<Ring>& rings) {
    Ring ring;
    ring.at = from, ring.along = normalize(along);
    ring.side = normalize(cross(above, ring.along)), ring.up = cross(ring.along, ring.side);
    const f32 step = 1.0f / static_cast<f32>(count - 1);
    for (u32 i = 0; i < count; ++i) {
        ring.t = static_cast<f32>(i) * step;
        rings.push(ring);
        const f32 t = ring.t + step * 0.5f;
        const Vec3 turn = (t < 0.5f ? lerp(bends.first, bends.middle, t * 2.0f) : lerp(bends.middle, bends.last, t * 2.0f - 1.0f)) * step;
        const Vec3 half = turned(ring.along, turn * 0.5f);
        ring.at += half * (length * step);
        ring.along = normalize(turned(ring.along, turn)), ring.up = turned(ring.up, turn);
        ring.side = normalize(cross(ring.up, ring.along)), ring.up = cross(ring.along, ring.side);
    }
}

void frames(Array<Ring>& rings, Vec3 above) {
    const u32 n = rings.size();
    Vec3 up = above;
    for (u32 i = 0; i < n; ++i) {
        Ring& ring = rings[i];
        ring.along = normalize(rings[min(i + 1, n - 1)].at - rings[i ? i - 1 : 0].at);
        ring.side = normalize(cross(up, ring.along)), ring.up = cross(ring.along, ring.side), up = ring.up;
        ring.t = n > 1 ? static_cast<f32>(i) / static_cast<f32>(n - 1) : 0.0f;
    }
}

Ring at(Span<const Ring> rings, f32 t) {
    const f32 place = saturate(t) * static_cast<f32>(rings.size() - 1);
    const u32 i = min(static_cast<u32>(place), static_cast<u32>(rings.size()) - 2);
    const f32 k = place - static_cast<f32>(i);
    const Ring &a = rings[i], &b = rings[i + 1];
    Ring out = a;
    out.at = lerp(a.at, b.at, k), out.along = normalize(lerp(a.along, b.along, k)), out.up = lerp(a.up, b.up, k);
    out.side = normalize(cross(out.up, out.along)), out.up = cross(out.along, out.side);
    out.wide = lerp(a.wide, b.wide, k), out.high = lerp(a.high, b.high, k), out.t = saturate(t), out.color = lerp(a.color, b.color, k), out.tie = between(a.tie, b.tie, k);
    return out;
}

f32 lengthOf(Span<const Ring> rings) {
    f32 sum = 0.0f;
    for (u32 i = 1; i < rings.size(); ++i) sum += distance(rings[i - 1].at, rings[i].at);
    return sum;
}

// --- Joints that swing --------------------------------------------------------------------------------------------------------

Vec3 bindPlace(const characters::PersonKit& kit, u32 joint) { return inverse(kit.skeleton.inverseBind[joint]).transformPoint({}); }

u32 findChain(const characters::PersonKit& kit, const char* name) { return kit.skeleton.find(Name(String::format("%s.0", name).cStr())); }

void addChain(characters::PersonKit& kit, const char* name, u32 parent, u32 count, const characters::SwayChain& how) {
    characters::SwayChain& chain = kit.chains.emplace(how);
    chain.first = kit.skeleton.jointCount(), chain.count = count;
    for (u32 i = 0; i < count; ++i) kit.skeleton.addJoint(Name(String::format("%s.%u", name, i).cStr()), static_cast<i32>(i ? kit.skeleton.jointCount() - 1 : parent), Transform::fromTranslation({0, i ? -0.1f : 0.0f, 0.05f}));
}

void placeChain(characters::PersonKit& kit, u32 first, Span<const Vec3> places) {
    animation::Skeleton& skeleton = kit.skeleton;
    for (u32 i = 0; i < places.size(); ++i) {
        const u32 joint = first + i, parent = static_cast<u32>(skeleton.parents[joint]);
        const Mat4 from = skeleton.inverseBind[parent];
        // Turned like the person, whichever way the one above it is
        const Vec3 x = from.transformVector({1, 0, 0}), y = from.transformVector({0, 1, 0}), z = from.transformVector({0, 0, 1});
        const Quat turn = i ? Quat{} : Quat::fromMat3(Mat3::fromColumns(normalize(x), normalize(y), normalize(z)));
        skeleton.rest[joint] = Transform{from.transformPoint(places[i]), turn, Vec3{1.0f}};
        skeleton.inverseBind[joint] = Mat4::translation(-places[i]);
    }
}

// --- The shape of the person ------------------------------------------------------------------------------------------------

void settle(const Making& making, Grown& grown, bool head) {
    if (!grown.mesh.positions.empty()) shape::apply(making, Part{"Beast", 1, "Beast", false, head}, grown.mesh);
    grown.shaped = true;
}

void shaped(const Making& making, const Surface& from, const Aabb& where, Surface& to) {
    geometry::Mesh part;
    Array<u32> place;
    place.resize(static_cast<u32>(from.points().size()));
    const Span<const u32> corners = from.corners();
    const auto put = [&](u32 i) {
        if (place[i]) return place[i] - 1;
        part.positions.push(from.points()[i]), part.normals.push(from.normals()[i]), part.uvs.push({}), part.colors.push(Vec4{1.0f});
        geometry::JointIndices joints;
        const Tie& tie = from.tie(i);
        for (u32 k = 0; k < 4; ++k) joints.index[k] = tie.joint[k];
        part.joints.push(joints), part.weights.push(Vec4{tie.weight[0], tie.weight[1], tie.weight[2], tie.weight[3]});
        return (place[i] = part.positions.size()) - 1;
    };
    for (u32 t = 0; t + 2 < corners.size(); t += 3) {
        const Vec3 a = from.points()[corners[t]], b = from.points()[corners[t + 1]], c = from.points()[corners[t + 2]], low = min(a, min(b, c)), high = max(a, max(b, c));
        if (low.x > where.max.x || low.y > where.max.y || low.z > where.max.z || high.x < where.min.x || high.y < where.min.y || high.z < where.min.z) continue;
        const u32 ia = put(corners[t]), ib = put(corners[t + 1]), ic = put(corners[t + 2]);
        part.indices.pushAll(ia, ib, ic);
    }
    if (part.positions.empty()) return;
    shape::apply(making, Part{"Beast", 1, "Beast", false, false}, part);
    to.add(part);
}

Spot settled(const Making& making, const Spot& spot, bool head) {
    // Three points say where it is and where it looks
    const Vec3 a = normalize(cross(abs(spot.normal.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, spot.normal)), b = cross(spot.normal, a);
    geometry::Mesh probe;
    for (const Vec3 p : few(spot.at, spot.at + a * 0.01f, spot.at + b * 0.01f)) {
        probe.positions.push(p), probe.normals.push(spot.normal), probe.uvs.push({}), probe.colors.push(Vec4{1.0f});
        geometry::JointIndices joints;
        for (u32 k = 0; k < 4; ++k) joints.index[k] = spot.tie.joint[k];
        probe.joints.push(joints), probe.weights.push(Vec4{spot.tie.weight[0], spot.tie.weight[1], spot.tie.weight[2], spot.tie.weight[3]});
    }
    probe.indices.pushAll(0u, 1u, 2u);
    shape::apply(making, Part{"Beast", 1, "Beast", false, head}, probe);
    Spot out = spot;
    out.at = probe.positions[0];
    const Vec3 n = cross(probe.positions[1] - probe.positions[0], probe.positions[2] - probe.positions[0]);
    if (lengthSquared(n) > 1e-14f) out.normal = normalize(n);
    return out;
}

// --- What things are made of -----------------------------------------------------------------------------------------------

Vec3 skinColor(const Making& making) { return colorOf(making.traits.color(making.traits.isSpecies("cinderscale") ? "skin.scaleColor" : "skin.tone")); }

bool skinPainted(const Making& making) { return skin::material(making, Part{"Tail", 1, "Tail", true, false}, making.traits.isSpecies("cinderscale") ? "Scales@skin" : "Skin@skin") != kNotMine; }

render::MaterialId skinOf(const Making& making, const char* kind, bool belly) {
    const bool scaled = making.traits.isSpecies("cinderscale");
    const render::MaterialId theirs = skin::material(making, Part{kind, 1, kind, true, false}, scaled ? belly ? "Scales@light" : "Scales@skin" : "Skin@skin");
    if (theirs != kNotMine) return theirs;
    return making.library.material(scaled ? "Scales" : "Skin", making.traits.color(scaled ? belly ? "skin.scaleBelly" : "skin.scaleColor" : "skin.tone"));
}
render::MaterialId stuffOf(const Making& making, const char* name) { return making.library.material(name); }

} // namespace nt::packs::models::beast
