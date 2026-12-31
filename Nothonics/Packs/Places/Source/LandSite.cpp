#include <Nothonics/Packs/Places/Land.h>

#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Generation.h>

#include "Nature.h"

// What the country is like at one point: its rivers, what stands on its tiles and the level ground under that, and what the
// plants between the trees (Cover) and the animals (Wildlife) are told about it.
namespace nt::packs::places {

namespace {
// As Land paints its ground: borders between kinds of country are not straight
const terrain::NoiseLayer kSpots{.frequency = 1.0f / 14.0f, .amplitude = 1.0f, .octaves = 2, .seed = 5};
const terrain::NoiseLayer kGroves{.frequency = 1.0f / 70.0f, .amplitude = 1.0f, .octaves = 2, .seed = 77}, kStands{.frequency = 1.0f / 95.0f, .amplitude = 1.0f, .octaves = 1, .seed = 91};
constexpr f32 kWay = 1.6f;                 // m from the middle of a road to its side
constexpr f32 kFlat = 2.5f;                // m around what stands somewhere that are level
constexpr f32 kQuay = 5.0f;                // m from the middle of a river to what stands on its bank
i32 below(f32 v) { return static_cast<i32>(floor(v)); }
i32 floorDiv(i32 a, i32 b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
Vec2 middleOf(i32 x, i32 y) { return {(static_cast<f32>(x) + 0.5f) * kTile, (static_cast<f32>(y) + 0.5f) * kTile}; }
Vec2 wayOf(u32 k) { return {static_cast<f32>(kWays[k][0]), static_cast<f32>(kWays[k][1])}; }
bool isSite(u32 cell) { return StringView(placeCellName(cell)).startsWith("site_"); }
} // namespace

// --- Rivers -------------------------------------------------------------------------------------------------------------
// A river runs from tile to tile as their bits say: straight between the points where it turns, and around each of those
// in a curve. Its water is as high as each tile lies (less kRiverWater) around such a point, so that it lies still where
// rivers bend and meet, and falls between them. flow() gives that water for every place near a river; the ground is cut to it (Land::ground) and the
// sheet that is drawn has the same heights (Land::show), so both always fit.

// Near the middle of its tile: away from what stands beside it, in the middle under a bridge, otherwise as chance has it
Vec2 Land::bend(i32 x, i32 y) const {
    const Vec2 middle = middleOf(x, y);
    const LandTile* const t = tile(x, y);
    if (!t || t->road) return middle;
    if (const i32 k = isSite(t->cell) ? aside(x, y) : -1; k >= 0) return middle - wayOf(static_cast<u32>(k)) * 2.5f;
    Vec2 away{};
    for (u32 k = 0; k < 8; ++k) {
        const LandTile* const n = tile(x + kWays[k][0], y + kWays[k][1]);
        if (n && isSite(n->cell)) away -= normalize(wayOf(k));
    }
    if (length(away) > 0.1f) return middle + normalize(away) * 3.0f;
    const u32 luck = luckAt(x, y, 31);
    const f32 a = static_cast<f32>(luck % 1024) * (kTwoPi / 1024.0f), r = 2.6f * sqrt(static_cast<f32>((luck >> 10) % 256) / 255.0f);
    return middle + Vec2{sin(a), cos(a)} * r;
}

// What shares its tile with a river stands beside it: on the side where no river goes, and where the next tile is free
i32 Land::aside(i32 x, i32 y) const {
    const LandTile* const t = tile(x, y);
    if (!t || !t->cell || !t->river || t->biome == Biome::Ocean) return -1;
    i32 best = -1, most = -1;
    for (i32 k = 0; k < 8; k += 2) {
        if (t->river >> k & 1) continue;
        const LandTile* const n = tile(x + kWays[k][0], y + kWays[k][1]);
        const i32 good = !n ? 0 : (n->biome != Biome::Ocean ? 8 : 0) + (n->cell ? 0 : 4) + (n->river ? 0 : 2) + (n->road ? 0 : 1);
        if (good > most) most = good, best = k;
    }
    return best;
}

Land::Flow Land::flow(f32 x, f32 z) const {
    Flow out;
    const i32 tx = below(x / kTile), tz = below(z / kTile);
    const Vec2 p{x, z};
    f32 sum = 0.0f, weights = 0.0f;
    Vec2 runs{};
    constexpr f32 kStill = 0.3f; // of the way to the next tile, from each end: there the water lies still
    // Where the land is as low as the sea, the river has ended: its water goes down under the sea and on under the bed, so
    // that the sea lies in its last reach, and nothing shows where the sheet ends
    constexpr f32 kSunk = kSeaLevel - 1.7f;
    const auto water = [&](i32 x, i32 y) {
        const f32 high = level(x, y) - kRiverWater;
        return high < kSeaLevel + 0.3f ? kSunk : high;
    };
    // How high the water stands down one arm of a river, at the next tile that is not as high as this one: to where that is
    // lowest it runs, also where two tiles lie at the same height
    const auto ahead = [&](i32 x, i32 y, u32 way, f32 from) {
        f32 high = from;
        for (u32 step = 0; step < 8 && abs(high - from) < 0.01f; ++step) {
            x += kWays[way][0], y += kWays[way][1];
            const LandTile* const t = tile(x, y);
            if (!t) return high;
            if (t->biome == Biome::Ocean) return kSunk;
            high = water(x, y);
            const u32 back = (way + 4) % 8;
            u32 on = 8;
            for (u32 k = 0; k < 8; ++k) on = (t->river >> k & 1) && k != back ? k : on;
            if (on == 8) return high;
            way = on;
        }
        return high;
    };
    // One straight piece, from one part of the way between two tiles to another: its water is level across. Where two pieces
    // are near, the nearer one counts for more, without a step between them
    const auto piece = [&](Vec2 a, Vec2 b, f32 high, f32 low, f32 from, f32 to, f32 falls) {
        const Vec2 along = b - a;
        const f32 part = saturate(dot(p - a, along) / max(dot(along, along), 1e-6f)), far = length(p - a - along * part);
        if (far >= kRiverKnows) return 0.0f;
        const f32 weight = square((kRiverKnows - far) / (far + 0.5f));
        sum += weight * lerp(high, low, smoothstep(kStill, falls, lerp(from, to, part))), weights += weight;
        out.far = min(out.far, far);
        return weight;
    };
    const auto runsFrom = [&](Vec2 a, Vec2 b, f32 weight, f32 drop) { // drop: from a to b, m over the way between two tiles
        const f32 way = drop < 0.0f ? -1.0f : 1.0f;
        runs += normalize(b - a) * (way * weight * (1.0f + min(0.35f * abs(drop), 1.6f)));
    };
    for (i32 dz = -2; dz <= 2; ++dz) {
        for (i32 dx = -2; dx <= 2; ++dx) {
            const i32 ax = tx + dx, ay = tz + dz;
            const LandTile* const t = tile(ax, ay);
            if (!t || !t->river || t->biome == Biome::Ocean) continue;
            // Each tile has its half of the way to each of the next ones; into the sea, all of it
            struct Arm {
                Vec2 to;
                f32 low;
                bool mouth;
                u32 way;
            } arms[8];
            u32 count = 0;
            for (u32 k = 0; k < 8; ++k) {
                if (!(t->river >> k & 1)) continue;
                const i32 bx = ax + kWays[k][0], by = ay + kWays[k][1];
                const LandTile* const next = tile(bx, by);
                const bool mouth = next && next->biome == Biome::Ocean;
                if (!next || (!mouth && !next->river)) continue; // it ends here
                arms[count++] = {mouth ? middleOf(ax, ay) + wayOf(k) * 12.0f : bend(bx, by), mouth ? kSunk : water(bx, by), mouth, k};
            }
            const Vec2 a = bend(ax, ay);
            const f32 high = water(ax, ay);
            const bool round = count == 2; // a bend is a curve: only where rivers meet, or one begins, do straight pieces join
            for (u32 i = 0; i < count; ++i) {
                const Arm& arm = arms[i];
                const f32 from = round ? kStill : 0.0f, to = arm.mouth ? 1.0f : 0.5f;
                const f32 weight = piece(lerp(a, arm.to, from), lerp(a, arm.to, to), high, arm.low, from, to, arm.mouth ? 0.75f : 1.0f - kStill);
                if (weight <= 0.0f) continue;
                f32 drop = high - arm.low;
                if (abs(drop) < 0.01f) { // as high here as there
                    const f32 there = ahead(ax, ay, arm.way, high), here = ahead(ax + kWays[arm.way][0], ay + kWays[arm.way][1], (arm.way + 4) % 8, high);
                    drop = there < here || (there == here && arm.way < 4) ? 0.01f : -0.01f; // (the other half of it says the same)
                }
                runsFrom(a, arm.to, weight, drop);
            }
            if (!round) continue;
            constexpr u32 kChords = 4;
            const Vec2 ends[2] = {lerp(a, arms[0].to, kStill), lerp(a, arms[1].to, kStill)};
            const f32 one = ahead(ax, ay, arms[0].way, high), other = ahead(ax, ay, arms[1].way, high);
            const f32 turns = one > other || (one == other && arms[1].way < 4) ? 0.01f : -0.01f;
            Vec2 before = ends[0];
            for (u32 i = 1; i <= kChords; ++i) {
                const f32 u = static_cast<f32>(i) / kChords;
                const Vec2 now = ends[0] * square(1.0f - u) + a * (2.0f * u * (1.0f - u)) + ends[1] * square(u);
                if (const f32 weight = piece(before, now, high, high, 0.0f, 0.0f, 1.0f); weight > 0.0f) runsFrom(before, now, weight, turns);
                before = now;
            }
        }
    }
    if (weights > 0.0f) out.level = sum / weights, out.run = runs * ((1.0f - 0.8f * smoothstep(0.6f, 3.4f, out.far)) / weights);
    return out;
}

// --- What stands on a tile ----------------------------------------------------------------------------------------------

void Land::forget() const {
    for (Stood& stood : m_stood) stood.known = false;
}

bool Land::stand(i32 x, i32 y, Stand& s) const {
    const LandTile* const t = tile(x, y);
    if (!t || !t->cell) return false;
    Stood& stood = m_stood[(static_cast<u32>(x) * 31u + static_cast<u32>(y) * 17u) % 64u];
    if (stood.known && stood.x == x && stood.y == y) return s = stood.stand, stood.is;
    stood.x = x, stood.y = y, stood.known = true, stood.is = true;
    s = {};
    s.luck = luckAt(x, y, 4), s.kind = m_kit->kindFor(t->cell, s.luck);
    const Aabb box = s.kind == models::kNoKind ? Aabb{{-1.5f, 0, -1.5f}, {1.5f, 1, 1.5f}} : models::boundsOf(s.kind, models::versionBy(s.kind, s.luck));
    s.low = {box.min.x, box.min.z}, s.high = {box.max.x, box.max.z};
    for (u32 k = 0; k < 8; ++k) s.yaw = t->road >> k & 1 ? atan2(static_cast<f32>(kWays[k][0]), static_cast<f32>(kWays[k][1])) : s.yaw;
    const StringView name = placeCellName(t->cell);
    s.gate = name == "site_city" || name == "site_dungeon";
    Vec2 at = middleOf(x, y);
    if (const i32 k = aside(x, y); k >= 0) { // off the river, with its nearest corner on the bank
        const Vec2 way = wayOf(static_cast<u32>(k));
        f32 back = 0.0f;
        for (u32 i = 0; i < 4; ++i) {
            const Vec3 corner = s.to({i & 1 ? s.low.x : s.high.x, i & 2 ? s.low.y : s.high.y});
            back = max(back, -(corner.x * way.x + corner.z * way.y));
        }
        at += way * (back + kQuay);
    }
    s.at = {at.x, max(plain(at.x, at.y), 0.35f), at.y}; // never in the sea
    s.runs = clamp(1.2f * length(s.high - s.low) * 0.5f, 4.0f, 14.0f);
    if (t->river && t->biome != Biome::Ocean) { // and no lower than the bank of its river, along all of it
        for (u32 i = 0; i < 9; ++i) {
            const Vec3 edge = s.to({lerp(s.low.x, s.high.x, static_cast<f32>(i % 3) * 0.5f), lerp(s.low.y, s.high.y, static_cast<f32>(i / 3) * 0.5f)});
            if (const Flow river = flow(edge.x, edge.z); river.far < 9.5f) s.at.y = max(s.at.y, river.level + kRiverLip + 0.05f);
        }
    }
    stood.stand = s;
    return true;
}

// How much of the ground at a point belongs to what stands near: all of it under its model and kFlat around
f32 Land::pad(f32 x, f32 z, f32& level) const {
    const i32 tx = below(x / kTile), tz = below(z / kTile);
    f32 none = 1.0f, sum = 0.0f, weights = 0.0f;
    for (i32 dz = -2; dz <= 2; ++dz) {
        for (i32 dx = -2; dx <= 2; ++dx) {
            const LandTile* const t = tile(tx + dx, tz + dz);
            Stand s;
            if (!t || !t->cell || !stand(tx + dx, tz + dz, s)) continue;
            const Vec2 to{x - s.at.x, z - s.at.z}, own{to.x * cos(s.yaw) - to.y * sin(s.yaw), to.x * sin(s.yaw) + to.y * cos(s.yaw)};
            const Vec2 off{max(max(s.low.x - own.x, own.x - s.high.x), 0.0f), max(max(s.low.y - own.y, own.y - s.high.y), 0.0f)};
            const f32 weight = 1.0f - smoothstep(kFlat, kFlat + s.runs, length(off));
            none *= 1.0f - weight, sum += weight * s.at.y, weights += weight;
        }
    }
    level = weights > 0.0f ? sum / weights : 0.0f;
    return 1.0f - none;
}

f32 Land::foundation(i32 x, i32 y) const {
    if (const Chunk* const c = chunk(floorDiv(x, kLandChunk), floorDiv(y, kLandChunk))) {
        for (const Chunk::Foot& foot : c->feet) {
            if (foot.x == x && foot.y == y) return foot.deep;
        }
    }
    return 0.0f;
}

// Where the ground under it is not all its own (a river's bank, the sea), a wall goes down to below the lowest of it
void Land::found(Chunk& c, i32 x, i32 y, const Stand& s) {
    constexpr u32 kAcross = 8;
    f32 lowest = s.at.y;
    for (u32 j = 0; j <= kAcross; ++j) {
        for (u32 i = 0; i <= kAcross; ++i) {
            const Vec3 p = s.to({lerp(s.low.x, s.high.x, static_cast<f32>(i) / kAcross), lerp(s.low.y, s.high.y, static_cast<f32>(j) / kAcross)});
            lowest = min(lowest, height(p.x, p.z));
        }
    }
    if (s.at.y - lowest < 0.1f) return;
    Chunk::Foot foot{x, y, s.at.y - lowest + 0.7f, {}, render::kInvalidMesh};
    constexpr f32 kUnder = 0.04f; // its top lies just under what stands on it
    const Vec2 middle = (s.low + s.high) * 0.5f, wide = (s.high - s.low) * 0.5f + Vec2{0.2f, 0.2f};
    const Vec3 half{wide.x, (foot.deep - kUnder) * 0.5f, wide.y};
    const Transform to{s.to(middle) - Vec3{0, kUnder + half.y, 0}, Quat::fromAxisAngle({0, 1, 0}, s.yaw), Vec3{1.0f}};
    foot.entity = m_engine->world().create(runtime::LocalTransform{to}, runtime::Collider{physics::Shape::makeBox(half), {}, {}, false});
    if (!m_engine->headless()) {
        geometry::Mesh wall;
        const auto face = [&](Vec3 a, Vec3 b, Vec3 d, Vec3 e, Vec3 out, Vec3 along) { // against the clock, seen from outside
            const u32 first = wall.positions.size();
            const Vec3 corners[4] = {a, b, d, e};
            for (const Vec3& p : corners) {
                wall.positions.push(p), wall.normals.push(out), wall.tangents.push(Vec4{along.x, along.y, along.z, 1.0f});
                wall.uvs.push(Vec2{dot(p, along), out.y > 0.5f ? p.z : -p.y}); // in meters, as the library's stones are
            }
            wall.indices.pushAll(first, first + 1, first + 2), wall.indices.pushAll(first, first + 2, first + 3);
        };
        const f32 w = half.x, h = half.y, d = half.z;
        face({-w, -h, d}, {w, -h, d}, {w, h, d}, {-w, h, d}, {0, 0, 1}, {1, 0, 0});
        face({w, -h, -d}, {-w, -h, -d}, {-w, h, -d}, {w, h, -d}, {0, 0, -1}, {-1, 0, 0});
        face({w, -h, d}, {w, -h, -d}, {w, h, -d}, {w, h, d}, {1, 0, 0}, {0, 0, -1});
        face({-w, -h, -d}, {-w, -h, d}, {-w, h, d}, {-w, h, -d}, {-1, 0, 0}, {0, 0, 1});
        face({-w, h, d}, {w, h, d}, {w, h, -d}, {-w, h, -d}, {0, 1, 0}, {1, 0, 0});
        const StringView model = models::kindName(s.kind);
        const bool rock = model == "Landmarks/Dungeon" || model == "Landmarks/StoneCircle" || model == "Landmarks/Ruin";
        foot.mesh = m_engine->scene().addMesh(wall, "Foundation");
        m_engine->world().add(foot.entity, runtime::MeshRenderer(foot.mesh, m_kit->library.material(rock ? "RockCliff" : "StoneRubble")));
    }
    c.feet.push(foot);
}

bool Land::before(Vec3 place, Vec3& at, f32& yaw) const {
    i32 x, y;
    tileAt(place, x, y);
    // Free ground: not in the sea, not in a river, and not where something else stands
    const auto free = [&](Vec3 p) {
        i32 px, py;
        tileAt(p, px, py);
        const LandTile* const t = tile(px, py);
        f32 level = 0.0f;
        return t && t->biome != Biome::Ocean && height(p.x, p.z) > kSeaLevel + 0.25f && flow(p.x, p.z).far > kRiverBank + 1.4f && pad(p.x, p.z, level) < 0.999f;
    };
    const auto spot = [&](const Stand& s) {
        // Before its front, with room for a party behind its leader. Where that is no ground to stand on: beside it, or behind
        const Vec2 middle = (s.low + s.high) * 0.5f, spots[4] = {{0.0f, s.high.y + 3.0f}, {s.high.x + 3.0f, middle.y}, {s.low.x - 3.0f, middle.y}, {0.0f, s.low.y - 3.0f}};
        Vec2 best = spots[0];
        for (u32 i = 4; i-- > 0;) {
            const Vec2 out = normalize(Vec2{spots[i].x - clamp(spots[i].x, s.low.x, s.high.x), spots[i].y - clamp(spots[i].y, s.low.y, s.high.y)});
            if (free(s.to(spots[i])) && free(s.to(spots[i] + out * 2.0f))) best = spots[i];
        }
        return best;
    };
    Stand s;
    bool is = stand(x, y, s);
    for (i32 k = 0; k < 8 && !is; ++k) { // already before what stands on the next tile: asked from there, the answer is the same
        Stand next;
        if (!stand(x + kWays[k][0], y + kWays[k][1], next)) continue;
        const Vec3 there = next.to(spot(next));
        if (length(Vec2{there.x - place.x, there.z - place.z}) < 1.0f) s = next, is = true;
    }
    if (!is) return false;
    const Vec2 own = spot(s);
    const Vec3 to = s.to(own), door = s.to({clamp(own.x, s.low.x, s.high.x), clamp(own.y, s.low.y, s.high.y)});
    at = on(to.x, to.z), yaw = atan2(to.x - door.x, to.z - door.z); // looking at it
    return true;
}

bool Land::door(i32 x, i32 y, Vec3& at, f32& far) const {
    const LandTile* const t = tile(x, y);
    Stand s;
    if (!t || !isSite(t->cell) || !stand(x, y, s)) return false;
    const Vec2 middle = (s.low + s.high) * 0.5f, half = (s.high - s.low) * 0.5f;
    const Vec3 to = s.gate ? s.to({0.0f, s.high.y}) : s.to(middle);
    at = on(to.x, to.z), far = s.gate ? 6.5f : max(half.x, half.y) + 3.5f;
    return true;
}

// --- For plants and animals ---------------------------------------------------------------------------------------------

f32 groveAt(f32 x, f32 z) { return lerp(0.12f, 2.3f, smoothstep(0.3f, 0.75f, terrain::evaluateLayer(kGroves, {x, z}))); }

u32 standAt(f32 x, f32 z, u32 luck) {
    const u32 any = luck / 16 % 12;
    return luck / 3 % 10 < 7 ? static_cast<u32>(terrain::evaluateLayer(kStands, {x, z}) * 30.0f) % 12 : any;
}

bool Land::site(f32 x, f32 z, Site& out) const {
    if (!ready({x, 0, z})) return false;
    const LandTile* const here = tile(below(x / kTile), below(z / kTile));
    if (!here) return false;
    const f32 wobble = (terrain::evaluateLayer(kSpots, {x, z}) - 0.5f) * 9.0f;
    const LandTile* const painted = tile(below((x + wobble) / kTile), below((z - wobble) / kTile));
    out.biome = painted && painted->biome != Biome::Ocean ? painted->biome : here->biome;
    out.height = height(x, z);
    constexpr f32 kStep = 0.75f;
    out.slope = {(height(x + kStep, z) - height(x - kStep, z)) / (2.0f * kStep), (height(x, z + kStep) - height(x, z - kStep)) / (2.0f * kStep)};
    out.road = max(line(x, z, false) - kWay, 0.0f);
    const Flow river = flow(x, z);
    out.water = max(river.far - kRiverBank, 0.0f), out.surface = river.far < kRiverKnows ? max(river.level, kSeaLevel) : kSeaLevel;
    if (out.height < 0.15f) out.water = 0.0f;
    // The sea: the nearest tile of it, if one is next to this one
    const i32 tx = below(x / kTile), tz = below(z / kTile);
    for (i32 dz = -1; dz <= 1; ++dz) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            const LandTile* const t = tile(tx + dx, tz + dz);
            if (!t || t->biome != Biome::Ocean) continue;
            const Vec2 low{static_cast<f32>(tx + dx) * kTile, static_cast<f32>(tz + dz) * kTile}, off{max(max(low.x - x, x - low.x - kTile), 0.0f), max(max(low.y - z, z - low.y - kTile), 0.0f)};
            out.water = min(out.water, length(off));
        }
    }
    out.snow = m_snow * (out.biome == Biome::Desert ? 0.0f : out.biome == Biome::Coast ? 0.55f : 1.0f);
    const f32 shade = out.biome == Biome::Forest ? 0.45f : out.biome == Biome::Swamp ? 0.3f : out.biome == Biome::Grass || out.biome == Biome::Hills ? 0.2f : 0.1f;
    out.woods = saturate(shade * groveAt(x, z));
    f32 level = 0.0f; // nothing grows under what stands there, on whichever tile that is
    out.free = here->biome != Biome::Ocean && !here->cell && out.height >= 0.15f && m_homes.at({x, out.height, z}) == models::Houses::kNone && pad(x, z, level) < 0.999f;
    for (const Pier& p : m_piers) out.free = out.free && length(Vec2{p.foot.x - x, p.foot.z - z}) > 13.0f; // people work there
    return true;
}

} // namespace nt::packs::places
