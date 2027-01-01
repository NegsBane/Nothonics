#include "SkinChart.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models::skin {

namespace {

// How thick limbs are on the average, by how far down they are: from it comes how large the tile is there
struct Thick {
    f32 at, radius;
};
constexpr Thick kTrunk[] = {{1.90f, 0.035f}, {1.80f, 0.040f}, {1.77f, 0.066f}, {1.72f, 0.082f}, {1.66f, 0.080f}, {1.60f, 0.066f}, {1.56f, 0.053f}, {1.50f, 0.057f}, {1.44f, 0.085f}, {1.38f, 0.130f},
                            {1.30f, 0.145f}, {1.20f, 0.135f}, {1.10f, 0.130f}, {1.00f, 0.150f}, {0.90f, 0.165f}, {0.70f, 0.170f}};
constexpr Thick kArmThick[] = {{-0.10f, 0.070f}, {0.0f, 0.060f}, {0.10f, 0.052f}, {0.25f, 0.045f}, {0.32f, 0.043f}, {0.42f, 0.036f}, {0.60f, 0.028f}};
constexpr Thick kLegThick[] = {{0.0f, 0.095f}, {0.12f, 0.088f}, {0.22f, 0.084f}, {0.40f, 0.060f}, {0.50f, 0.058f}, {0.60f, 0.051f}, {0.75f, 0.037f}, {0.90f, 0.036f}};

template <u32 N>
f32 radians(const Thick (&table)[N], f32 at) {
    const f32 way = table[N - 1].at > table[0].at ? 1.0f : -1.0f;
    f32 sum = 0.0f;
    for (u32 i = 0; i + 1 < N; ++i) {
        const Thick &a = table[i], &b = table[i + 1];
        const f32 whole = (b.at - a.at) * way, t = saturate((at - a.at) * way / whole), r = lerp(a.radius, b.radius, t * 0.5f);
        const f32 rise = b.radius - a.radius;
        sum += t * sqrt(whole * whole + rise * rise) / r;
        if (t < 1.0f) break;
    }
    return sum;
}
template <u32 N>
f32 radiusAt(const Thick (&table)[N], f32 at) {
    const f32 way = table[N - 1].at > table[0].at ? 1.0f : -1.0f;
    for (u32 i = 0; i + 1 < N; ++i) {
        if ((at - table[i + 1].at) * way < 0.0f) return lerp(table[i].radius, table[i + 1].radius, saturate((at - table[i].at) / (table[i + 1].at - table[i].at)));
    }
    return table[N - 1].radius;
}

// Where the charts lie in the picture of the body, in points of one of 1024
struct Rect {
    f32 x, y, wide, high;
};
constexpr Rect kTrunkRect{0, 0, 614, 517}, kArmRect[2] = {{614, 0, 205, 517}, {819, 0, 205, 517}}, kLegRect[2] = {{0, 517, 300, 507}, {300, 517, 300, 507}};
constexpr Rect kHandRect[4] = {{600, 517, 106, 190}, {706, 517, 106, 190}, {812, 517, 106, 190}, {918, 517, 106, 190}};
constexpr Rect kFootRect[4] = {{600, 707, 106, 212}, {706, 707, 106, 212}, {812, 707, 106, 212}, {918, 707, 106, 212}};
constexpr Rect kEarRect[4] = {{600, 919, 106, 105}, {706, 919, 106, 105}, {812, 919, 106, 105}, {918, 919, 106, 105}};

Vec2 inside(const Rect& r, f32 s, f32 t) { return Vec2{r.x + r.wide * clamp(s, 0.004f, 0.996f), r.y + r.high * clamp(t, 0.002f, 0.998f)} * (1.0f / 1024.0f); }

f32 near(f32 angle, f32 to) {
    while (angle - to > kPi) angle -= kTwoPi;
    while (angle - to < -kPi) angle += kTwoPi;
    return angle;
}
f32 around(Region region, Vec3 p) {
    if (region == Region::Trunk || region == Region::Head) return atan2(p.x / (region == Region::Head ? lerp(1.25f, 1.0f, smoothstep(1.50f, 1.60f, p.y)) : 1.25f), -(p.z - 0.004f)); // (a head is round, and a neck becomes as wide as the trunk)
    const bool left = p.x < 0.0f, leg = region == Region::LegL || region == Region::LegR;
    const Limb& limb = leg ? kLeg : kArm;
    const Vec3 q = p - mirrored(limb.from, left);
    return atan2(-q.z, dot(q, mirrored(limb.out, left)));
}

struct Spot {
    Vec2 chart, tile;
};
// angle: that of the middle of the triangle, so that all of its corners are on one side of the seam. side: which half of a hand
Spot spotOf(Region region, Vec3 p, f32 angle, u32 side) {
    const bool left = p.x < 0.0f;
    const u32 s = left ? 0u : 1u;
    switch (region) {
        case Region::Trunk: {
            const f32 a = near(around(region, p), angle), r = sqrt(p.x * p.x + p.z * p.z), shoulder = smoothstep(1.34f, 1.42f, p.y);
            const f32 down = 1.56f - p.y + 0.45f * max(r - 0.07f, 0.0f) * shoulder;
            const f32 w = downTrunk(p.y) + 0.8f * ln(max(r, 0.04f) / radiusAt(kTrunk, p.y)) * shoulder * (1.0f - smoothstep(1.47f, 1.52f, p.y)); // evened out later
            return {inside(kTrunkRect, 0.5f + a / (kTwoPi + 0.4f), down / 0.81f), Vec2{a, w} * 0.1f};
        }
        case Region::Head: {
            const f32 a = near(around(region, p), angle);
            // (The crown is a pole: its last bit is as wide as the picture)
            return {Vec2{0.5f + a / (kTwoPi + 0.5f), clamp((1.86f - p.y) / 0.40f, 0.002f, 0.998f)}, Vec2{a, downTrunk(p.y)} * 0.1f};
        }
        case Region::ArmL:
        case Region::ArmR: {
            const f32 a = near(around(region, p), angle), t = dot(p - mirrored(kArm.from, left), mirrored(kArm.along, left));
            return {inside(kArmRect[s], 0.5f + a / (kTwoPi + 0.8f), (t + 0.10f) / 0.66f), Vec2{a, radians(kArmThick, t)} * 0.05f};
        }
        case Region::LegL:
        case Region::LegR: {
            const f32 a = near(around(region, p), angle), t = dot(p - mirrored(kLeg.from, left), mirrored(kLeg.along, left));
            return {inside(kLegRect[s], 0.5f + a / (kTwoPi + 0.7f), (t - 0.09f) / 0.75f), Vec2{a, radians(kLegThick, t)} * 0.05f};
        }
        case Region::HandL:
        case Region::HandR: {
            const f32 t = dot(p - mirrored(kArm.from, left), mirrored(kArm.along, left)), begins = radians(kArmThick, kWrist) * 0.05f;
            return {inside(kHandRect[s * 2 + side], 0.5f + p.z / 0.125f, (t - 0.50f) / 0.24f), Vec2{p.z * 1.8f, begins + (t - kWrist) * 1.8f}};
        }
        case Region::FootL:
        case Region::FootR: {
            const Vec2 q{p.x - (left ? -0.197f : 0.197f), p.z};
            const f32 l = max(length(q), 1e-4f), wider = 1.0f + (side ? 0.0f : 0.6f * max(0.135f - p.y, 0.0f)) / l;
            return {inside(kFootRect[s * 2 + side], 0.5f + q.x * wider / 0.31f, (0.16f + q.y * wider) / -0.44f + 1.0f), Vec2{q.x * 1.5f, -q.y * 1.5f}};
        }
        case Region::EarL:
        case Region::EarR: {
            const f32 b = (abs(p.x) - 0.055f) * 0.7071f + p.z * 0.7071f;
            return {inside(kEarRect[s * 2 + side], (b + 0.02f) / 0.16f, (1.79f - p.y) / 0.18f), Vec2{b * 1.2f, -p.y * 1.2f}};
        }
        case Region::Other: break;
    }
    return {{0.002f, 0.002f}, {}};
}

u32 sideOf(Region region, Vec3 n, f32 x) {
    const bool left = x < 0.0f;
    if (region == Region::HandL || region == Region::HandR) return dot(n, mirrored(kArm.out, left)) >= 0.0f ? 0u : 1u;
    if (region == Region::FootL || region == Region::FootR) return n.y > -0.75f ? 0u : 1u;
    if (region == Region::EarL || region == Region::EarR) return (left ? -n.x : n.x) - n.z >= 0.0f ? 0u : 1u;
    return 0;
}

u32 heapOf(Region region) { return region == Region::ArmL ? 1u : region == Region::ArmR ? 2u : 0u; }
f32 turned(u32 heap) { return heap == 2 ? -1.0f : 1.0f; } // arms are mirrored, and so are their maps
bool isEvened(Region region) { return region == Region::Trunk || region == Region::ArmL || region == Region::ArmR; }

} // namespace

f32 downTrunk(f32 y) { return radians(kTrunk, y); }

Region regionOf(Vec3 p, Vec3) {
    const bool left = p.x < 0.0f;
    const Vec3 a = p - mirrored(kArm.from, left);
    const f32 t = dot(a, mirrored(kArm.along, left)), away = length(a - mirrored(kArm.along, left) * t);
    // An arm begins where the shoulder becomes round: its own map fits that better than the one of the trunk
    const bool shoulder = abs(a.x) * (p.x * a.x < 0.0f ? -0.95f : 0.95f) + a.y * 0.50f > -0.030f + 0.5f * max(abs(p.z - 0.012f) - 0.030f, 0.0f) && away < 0.085f;
    if (shoulder || (t > 0.018f && abs(p.x) > 0.15f && away < (t > kWrist ? 0.14f : 0.085f))) return t > kWrist ? left ? Region::HandL : Region::HandR : left ? Region::ArmL : Region::ArmR;
    if (p.y < 0.86f) {
        const f32 down = dot(p - mirrored(kLeg.from, left), mirrored(kLeg.along, left));
        if (down > kAnkle) return left ? Region::FootL : Region::FootR;
        if (down > 0.112f) return left ? Region::LegL : Region::LegR;
    }
    return Region::Trunk;
}

Stuff stuffOf(StringView named, bool head) {
    const usize at = named.find('@');
    const StringView base = at == StringView::kNotFound ? named : named.substr(0, at), slot = at == StringView::kNotFound ? StringView() : named.substr(at + 1);
    if (base == "Eye" && slot == "eyes") return Stuff::Eye;
    if (base == "Skin" && (slot == "skin" || slot == "tail")) return Stuff::Skin;
    if (base == "Scales" && (slot == "skin" || slot == "light" || slot == "tail")) return head ? Stuff::Tiled : Stuff::Skin;
    if (head && slot == "skin" && base.startsWith("People_") && base != "People_Hair") return Stuff::OwnChart;
    return Stuff::None;
}

void lay(const geometry::Mesh& mesh, Span<const Stuff> stuff, bool head, Layout& layout) {
    const u32 count = mesh.vertexCount();
    layout.rank = hash64(mesh.positions.data(), static_cast<usize>(count) * sizeof(Vec3));
    const bool texture = mesh.uvs.size() == count, normals = mesh.normals.size() == count;
    layout.indices.resize(mesh.indices.size());
    layout.regions.resize(mesh.indices.size() / 3);
    for (Region& region : layout.regions) region = Region::Other;
    const Array<geometry::Submesh> parts = mesh.resolvedSubmeshes();

    // How the chart of a head lies in its picture: heads share one, two by two
    Vec2 low{9.0f, 9.0f}, high{-9.0f, -9.0f};
    bool own = false;
    for (u32 i = 0; i < parts.size() && texture; ++i) {
        if (stuff[i] != Stuff::OwnChart) continue;
        own = true;
        for (u32 k = parts[i].firstIndex; k < parts[i].firstIndex + parts[i].indexCount; ++k) {
            const Vec2 uv = mesh.uvs[mesh.indices[k]];
            low = {min(low.x, uv.x), min(low.y, uv.y)}, high = {max(high.x, uv.x), max(high.y, uv.y)};
        }
    }
    f32 scale = 1.0f;
    Vec2 corner{};
    if (own) {
        const bool right = low.x > 0.49f, lower = low.y > 0.49f, small = (right || high.x < 0.51f) && (lower || high.y < 0.51f);
        layout.ownChart = small ? 2u | (right ? 8u : 0u) | (lower ? 16u : 0u) : 1u;
        if (small) scale = 2.0f, corner = {right ? 1.0f : 0.0f, lower ? 1.0f : 0.0f};
    }

    // Vertices that lie on a seam are there once for each side of it
    struct Copy {
        u32 vertex, next; // the next one of the same vertex of the model
        Region region;
        u8 side;
        f32 angle;
    };
    Array<Copy> copies;
    Array<u32> first;
    first.resize(count);
    for (u32& one : first) one = 0xFFFFFFFFu;
    const auto put = [&](u32 v, Region region, u32 side, f32 angle, Stuff kind) {
        for (u32 c = first[v]; c != 0xFFFFFFFFu; c = copies[c].next) {
            if (copies[c].region == region && copies[c].side == side && abs(copies[c].angle - angle) < kPi) return c;
        }
        const Vec3 p = mesh.positions[v];
        const f32 a = region == Region::Trunk || region == Region::Head || (region >= Region::ArmL && region <= Region::LegR) ? near(around(region, p), angle) : 0.0f;
        const Spot spot = spotOf(region, p, angle, side);
        const Vec2 uv = texture ? mesh.uvs[v] : Vec2{};
        copies.push(Copy{v, first[v], region, static_cast<u8>(side), a});
        first[v] = copies.size() - 1;
        layout.from.push(v), layout.places.push(p), layout.normals.push(normals ? mesh.normals[v] : Vec3{0, 1, 0});
        layout.tiles.push(spot.tile);
        if (kind == Stuff::OwnChart) layout.charts.push(uv * scale - corner), layout.first.push(uv), layout.second.push(spot.tile);
        else if (kind == Stuff::Tiled) layout.charts.push(spot.chart), layout.first.push(uv), layout.second.push(spot.chart);
        else if (kind == Stuff::Skin) layout.charts.push(spot.chart), layout.first.push(region == Region::Other ? uv : spot.tile), layout.second.push(spot.chart);
        else layout.charts.push(Vec2{}), layout.first.push(uv), layout.second.push(kind == Stuff::Eye ? Vec2{p.x < 0.0f ? -1.0f : 1.0f, 0.0f} : Vec2{});
        return copies.size() - 1;
    };
    for (u32 i = 0; i < parts.size(); ++i) {
        const Stuff kind = stuff[i];
        for (u32 t = parts[i].firstIndex; t + 2 < parts[i].firstIndex + parts[i].indexCount; t += 3) {
            const u32* const corners = &mesh.indices[t];
            const Vec3 middle = (mesh.positions[corners[0]] + mesh.positions[corners[1]] + mesh.positions[corners[2]]) * (1.0f / 3.0f);
            const Vec3 n = normals ? mesh.normals[corners[0]] + mesh.normals[corners[1]] + mesh.normals[corners[2]] : Vec3{0, 1, 0};
            Region region = Region::Other;
            if (kind == Stuff::OwnChart || kind == Stuff::Tiled) region = Region::Head;
            else if (kind == Stuff::Skin) region = head ? middle.x < 0.0f ? Region::EarL : Region::EarR : regionOf(middle, n);
            if (kind == Stuff::Skin && !head && (middle.z > 0.20f || middle.y > 1.60f)) region = Region::Other; // a tail, a horn: no part of what is painted
            const f32 angle = kind == Stuff::None || kind == Stuff::Eye || region == Region::Other ? 0.0f : region == Region::Trunk || region == Region::Head || region <= Region::LegR ? around(region, middle) : 0.0f;
            const u32 side = sideOf(region, n, middle.x);
            for (u32 k = 0; k < 3; ++k) layout.indices[t + k] = put(corners[k], region, side, angle, kind);
            layout.regions[t / 3] = kind == Stuff::Eye ? Region::Other : region;
            if (kind == Stuff::Skin && region <= Region::LegR) layout.bare += 0.5f * length(cross(mesh.positions[corners[1]] - mesh.positions[corners[0]], mesh.positions[corners[2]] - mesh.positions[corners[0]]));
            if (region != Region::Other && kind != Stuff::None) layout.sheet = kind == Stuff::Skin ? Sheet::Body : Sheet::Head;
        }
    }
}

u32 Evened::find(Vec3 place, u32 heap) const {
    const u64 key = hash64(&place, sizeof(place), heap);
    if (first.empty()) return kNone;
    for (u32 k = first[key & (first.size() - 1)]; k != kNone; k = next[k]) {
        if (places[k] == place && heaps[k] == heap) return k;
    }
    return kNone;
}

u32 Evened::put(Vec3 place, u32 heap) {
    if (first.empty()) {
        first.resize(2048);
        for (u32& one : first) one = kNone;
    }
    if (const u32 known = find(place, heap); known != kNone) return known;
    u32& head = first[hash64(&place, sizeof(place), heap) & (first.size() - 1)];
    next.push(head), head = places.size();
    places.push(place), heaps.push(static_cast<u8>(heap)), moved.push(Vec2{});
    return head;
}

void Evened::cover(Span<const Layout* const> parts, Span<const Vec3> cloth) {
    // How far each corner of the cloth is from where it ends: its edges that belong to one triangle only
    constexpr f32 kHem = 0.014f, kOver = 0.035f, kUnder = -0.008f;
    struct Edge {
        Vec3 a, b;
    };
    Array<Edge> ends;
    const u32 count = cloth.size() / 3;
    struct Side {
        u64 key;
        u32 corner, times;
    };
    Array<Side> sides;
    sides.resize(4096);
    for (Side& one : sides) one = {0, 0, 0};
    const auto known = [](Vec3 p) { // (to a hundredth of a millimeter)
        const i32 at[3] = {static_cast<i32>(floor(p.x * 1e5f + 0.5f)), static_cast<i32>(floor(p.y * 1e5f + 0.5f)), static_cast<i32>(floor(p.z * 1e5f + 0.5f))};
        return hash64(at, sizeof(at));
    };
    for (u32 i = 0; i < count * 3 && count * 3 < sides.size(); ++i) {
        const u64 key = known(cloth[i]) + known(cloth[i % 3 == 2 ? i - 2 : i + 1]); // the same from both sides
        u32 at = static_cast<u32>(key) & (sides.size() - 1);
        while (sides[at].times && sides[at].key != key) at = (at + 1) & (sides.size() - 1);
        sides[at] = {key, i, sides[at].times + 1};
    }
    for (const Side& one : sides) {
        if (one.times == 1) ends.push(Edge{cloth[one.corner], cloth[one.corner % 3 == 2 ? one.corner - 2 : one.corner + 1]});
    }
    const auto toEnd = [&](Vec3 p) {
        f32 best = 1.0f;
        for (const Edge& e : ends) {
            const Vec3 way = e.b - e.a;
            best = min(best, distanceSquared(p, e.a + way * saturate(dot(p - e.a, way) / max(dot(way, way), 1e-12f))));
        }
        return sqrt(best);
    };
    for (const Layout* const layout : parts) {
        Array<u32> asked;
        for (u32 t = 0; t < layout->regions.size(); ++t) {
            for (u32 k = 0; layout->regions[t] != Region::Other && k < 3; ++k) {
                const u32 i = layout->indices[t * 3 + k];
                if (layout->places[i].y > 0.60f && layout->places[i].y < 1.50f) asked.push(i);
            }
        }
        Array<bool> done;
        done.resize(layout->places.size());
        for (bool& one : done) one = false;
        for (const u32 i : asked) {
            if (done[i]) continue;
            done[i] = true;
            const Vec3 p = layout->places[i], n = layout->normals[i];
            for (u32 t = 0; t < count; ++t) {
                const Vec3 c = cloth[t * 3], a = cloth[t * 3 + 1] - c, b = cloth[t * 3 + 2] - c, to = p - c;
                if (dot(to, to) > 0.012f) continue;
                // The line through the skin, straight out of it
                const Vec3 h = cross(n, b);
                const f32 det = dot(a, h);
                if (abs(det) < 1e-10f) continue;
                const f32 u = dot(to, h) / det;
                const Vec3 q = cross(to, a);
                const f32 v = dot(n, q) / det, far = dot(b, q) / det;
                if (u < -0.001f || v < -0.001f || u + v > 1.001f || far < kUnder || far > kOver) continue;
                if (toEnd(p + n * far) > kHem) put(p, 3);
                break;
            }
        }
    }
}

void Evened::even(Span<const Layout* const> parts) {
    constexpr f32 kLowest = 1.22f, kHighest = 1.545f, kOnArm = 0.16f; // beyond that it stays as it is
    struct Face {
        u32 v[3];
        Vec2 d[3]; // how much one of it changes both, in the plane of the triangle
    };
    Array<Face> faces;
    Array<bool> fixed;
    Array<Vec2> rest;
    const auto known = [&](Vec3 p, u32 heap) {
        const u32 at = put(p, heap);
        if (at == fixed.size()) fixed.push(heap ? dot(p - mirrored(kArm.from, p.x < 0.0f), mirrored(kArm.along, p.x < 0.0f)) > kOnArm : p.y < kLowest || p.y > kHighest || (p.y > 1.485f && p.x * p.x + p.z * p.z < 0.075f * 0.075f)); // (on the neck it goes on in the head)
        return at;
    };
    for (const Layout* const layout : parts) {
        for (u32 t = 0; t < layout->regions.size(); ++t) {
            if (!isEvened(layout->regions[t])) continue;
            const u32 heap = heapOf(layout->regions[t]);
            const u32* const i = &layout->indices[t * 3];
            const Vec3 p0 = layout->places[i[0]], a = layout->places[i[1]] - p0, b = layout->places[i[2]] - p0;
            Vec3 n = cross(a, b);
            const f32 twice = length(n);
            if (twice < 1e-9f) continue;
            n = n / twice * (dot(n, layout->normals[i[0]] + layout->normals[i[1]] + layout->normals[i[2]]) < 0.0f ? -1.0f : 1.0f);
            const Vec3 x = normalize(a), y = cross(n, x);
            const Vec2 flat[3] = {{}, {dot(a, x), dot(a, y)}, {dot(b, x), dot(b, y)}};
            const f32 area = flat[1].x * flat[2].y - flat[1].y * flat[2].x, weight = sqrt(0.5f * abs(area));
            Face face;
            Vec2 around{}, down{};
            for (u32 k = 0; k < 3; ++k) {
                const Vec2 from = flat[(k + 1) % 3], to = flat[(k + 2) % 3], tile{layout->tiles[i[k]].x * turned(heap), layout->tiles[i[k]].y};
                face.v[k] = known(layout->places[i[k]], heap), face.d[k] = Vec2{from.y - to.y, to.x - from.x} * (weight / area);
                around += face.d[k] * tile.x, down += face.d[k] * tile.y;
            }
            if (fixed[face.v[0]] && fixed[face.v[1]] && fixed[face.v[2]]) continue;
            rest.push(Vec2{-(down.x + around.y), -(down.y - around.x)}); // down = n x around
            faces.push(face);
        }
    }
    const u32 count = places.size();
    Array<Vec2> back, way, step;
    back.resize(count), way.resize(count), step.resize(faces.size());
    for (u32 i = 0; i < count; ++i) moved[i] = {}, way[i] = {};
    f32 was = 0.0f, begun = 0.0f;
    for (u32 round = 0; round < 200; ++round) {
        for (Vec2& one : back) one = {};
        for (u32 f = 0; f < faces.size(); ++f) {
            const Vec2 r = rest[f];
            for (u32 k = 0; k < 3; ++k) {
                const Vec2 d = faces[f].d[k];
                back[faces[f].v[k]] += Vec2{d.y * r.x - d.x * r.y, d.x * r.x + d.y * r.y};
            }
        }
        f32 now = 0.0f;
        for (u32 i = 0; i < count; ++i) {
            if (fixed[i]) back[i] = {};
            now += dot(back[i], back[i]);
        }
        if (round == 0) begun = now;
        if (now <= begun * 1e-6f) break;
        for (u32 i = 0; i < count; ++i) way[i] = back[i] + way[i] * (round ? now / was : 0.0f);
        was = now;
        f32 steep = 0.0f;
        for (u32 f = 0; f < faces.size(); ++f) {
            Vec2 s{};
            for (u32 k = 0; k < 3; ++k) {
                const Vec2 d = faces[f].d[k], w = way[faces[f].v[k]];
                s += Vec2{d.y * w.x + d.x * w.y, d.y * w.y - d.x * w.x};
            }
            step[f] = s, steep += dot(s, s);
        }
        if (steep <= 0.0f) break;
        const f32 far = now / steep;
        for (u32 i = 0; i < count; ++i) moved[i] += way[i] * far;
        for (u32 f = 0; f < faces.size(); ++f) rest[f] -= step[f] * far;
    }
}

void Evened::apply(Layout& layout) const {
    Array<bool> done;
    done.resize(layout.places.size());
    for (bool& one : done) one = false;
    for (u32 t = 0; t < layout.regions.size(); ++t) {
        if (!isEvened(layout.regions[t])) continue;
        for (u32 k = 0; k < 3; ++k) {
            const u32 i = layout.indices[t * 3 + k];
            if (done[i]) continue;
            done[i] = true;
            const u32 at = find(layout.places[i], heapOf(layout.regions[t]));
            if (at != kNone) layout.tiles[i] += Vec2{moved[at].x * turned(heapOf(layout.regions[t])), moved[at].y}, layout.first[i] = layout.tiles[i];
        }
    }
}

void relay(const Layout& layout, geometry::Mesh& mesh) {
    const u32 count = layout.from.size();
    const auto pick = [&](auto& stream) {
        if (stream.empty()) return;
        auto old = move(stream);
        stream = {};
        stream.reserve(count);
        for (const u32 v : layout.from) stream.push(old[v]);
    };
    pick(mesh.positions), pick(mesh.normals), pick(mesh.tangents), pick(mesh.colors), pick(mesh.joints), pick(mesh.weights);
    mesh.uvs = layout.first, mesh.uvs2 = layout.second;
    mesh.indices = layout.indices;
}

Claims::Claims(Span<const Layout* const> all, u32 wide) : size(wide) {
    for (const Layout* const part : all) {
        u32 at = parts.size();
        parts.push(part);
        for (; at > 0 && parts[at - 1]->rank > part->rank; --at) parts[at] = parts[at - 1];
        parts[at] = part;
    }
    who.resize(size * size);
    for (u8& one : who) one = 0;
    // First what lies inside of a part, then the margins
    for (u32 pass = 0; pass < 2; ++pass) {
        for (u32 i = 0; i < parts.size(); ++i) {
            const Layout::Points& points = parts[i]->points(size);
            for (u32 y = 0; y < points.high; ++y) {
                const u16* const row = &points.owner[y * points.wide];
                u8* const line = &who[(points.y + y) * size + points.x];
                for (u32 x = 0; x < points.wide; ++x) {
                    if (row[x] && !line[x] && (pass || !(row[x] & Layout::Points::kMargin))) line[x] = static_cast<u8>(i + 1);
                }
            }
        }
    }
}

const Layout::Points& Layout::points(u32 size) const {
    jobs::JobMutexGuard guard(m_lock);
    for (const UniquePtr<Points>& one : m_points) {
        if (one->size == size) return *one;
    }
    UniquePtr<Points> made = makeUnique<Points>();
    made->size = size;
    find(*made);
    m_points.push(move(made));
    return *m_points.back();
}

void Layout::find(Points& to) const {
    const f32 size = static_cast<f32>(to.size);
    Vec2 low{size, size}, high{0.0f, 0.0f};
    for (u32 t = 0; t < regions.size(); ++t) {
        if (regions[t] == Region::Other) continue;
        for (u32 k = 0; k < 3; ++k) {
            const Vec2 at = charts[indices[t * 3 + k]] * size;
            low = {min(low.x, at.x), min(low.y, at.y)}, high = {max(high.x, at.x), max(high.y, at.y)};
        }
    }
    constexpr f32 kMargin = 2.2f;
    const i32 most = static_cast<i32>(to.size);
    const i32 x0 = max(static_cast<i32>(low.x - 3.0f), 0), y0 = max(static_cast<i32>(low.y - 3.0f), 0), x1 = min(static_cast<i32>(high.x + 4.0f), most), y1 = min(static_cast<i32>(high.y + 4.0f), most);
    if (x1 <= x0 || y1 <= y0) return;
    to.x = static_cast<u32>(x0), to.y = static_cast<u32>(y0), to.wide = static_cast<u32>(x1 - x0), to.high = static_cast<u32>(y1 - y0);
    to.owner.resize(to.wide * to.high);
    // First what is inside of a triangle, then a margin around each chart, for what is between two points of a picture
    for (u32 pass = 0; pass < 2; ++pass) {
        const f32 reach = pass ? kMargin : 0.0f;
        for (u32 t = 0; t < regions.size(); ++t) {
            if (regions[t] == Region::Other) continue;
            const Vec2 a = charts[indices[t * 3]] * size, b = charts[indices[t * 3 + 1]] * size, c = charts[indices[t * 3 + 2]] * size;
            const f32 area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
            if (abs(area) < 1e-6f) continue;
            const f32 turn = area < 0.0f ? -1.0f : 1.0f;
            struct Edge {
                f32 x, y, off;
            } edges[3];
            const Vec2 corners[4] = {a, b, c, a};
            for (u32 k = 0; k < 3; ++k) {
                const Vec2 e = corners[k + 1] - corners[k];
                const f32 l = max(length(e), 1e-6f);
                edges[k] = {-e.y / l * turn, e.x / l * turn, 0.0f};
                edges[k].off = -(edges[k].x * corners[k].x + edges[k].y * corners[k].y);
            }
            const i32 left = max(static_cast<i32>(min(a.x, min(b.x, c.x)) - reach - 0.5f), x0), right = min(static_cast<i32>(max(a.x, max(b.x, c.x)) + reach + 0.5f), x1 - 1);
            const i32 top = max(static_cast<i32>(min(a.y, min(b.y, c.y)) - reach - 0.5f), y0), bottom = min(static_cast<i32>(max(a.y, max(b.y, c.y)) + reach + 0.5f), y1 - 1);
            for (i32 y = top; y <= bottom; ++y) {
                u16* const row = &to.owner[static_cast<u32>(y - y0) * to.wide];
                for (i32 x = left; x <= right; ++x) {
                    u16& who = row[x - x0];
                    if (who) continue;
                    const f32 px = static_cast<f32>(x) + 0.5f, py = static_cast<f32>(y) + 0.5f;
                    bool in = true;
                    for (const Edge& e : edges) in = in && e.x * px + e.y * py + e.off >= -reach;
                    if (in) who = static_cast<u16>((t + 1) | (pass ? Points::kMargin : 0));
                }
            }
        }
    }
}

} // namespace nt::packs::models::skin
