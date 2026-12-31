#include "Seams.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::places {

namespace {
constexpr u8 kNone = SeamGround::kNone, kWall = SeamGround::kWall;
constexpr f32 kSameHeight = 0.01f; // m
constexpr f32 kAtWall = 0.62f;     // so much of what gathers at walls is there beside them

// How much of each ground there is at a point
struct Mix {
    struct {
        u8 ground;
        f32 much;
    } of[6];
    u32 count = 0;
    void add(u8 ground, f32 much) {
        for (u32 i = 0; i < count; ++i) {
            if (of[i].ground == ground) return void(of[i].much += much);
        }
        if (count < 6 && much > 0.0f) of[count].ground = ground, of[count].much = much, ++count;
    }
    static Mix pure(u8 ground) {
        Mix mix;
        mix.add(ground, 1.0f);
        return mix;
    }
    bool mixed() const { return count > 1; }
    f32 share(Ground ground) const {
        f32 much = 0.0f;
        for (u32 i = 0; i < count; ++i) much += of[i].ground == static_cast<u8>(ground) ? of[i].much : 0.0f;
        return much;
    }
    // Where feet step off the paving the grass is worn, and the earth under it shows here and there
    void wear() {
        const f32 grass = share(Ground::Grass), stone = share(Ground::Flags) + share(Ground::Paving) + share(Ground::Cobbles) + share(Ground::Mosaic);
        if (grass <= 0.0f || stone <= 0.0f) return;
        const f32 bare = 0.45f * min(grass, stone);
        for (u32 i = 0; i < count; ++i) of[i].much *= 1.0f - bare;
        add(static_cast<u8>(Ground::Dirt), bare);
    }
};

struct Point {
    Vec3 at, normal;
    Mix mix;
};

// Corners of a cell as Relief counts them, around it from the north-west on, as bits of a quarter; and the cell beyond each side
constexpr u32 kQuarter[4] = {0, 1, 3, 2};
constexpr i32 kBeyond[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

void put(const Point& a, const Point& b, const Point& c, const Point& d, Array<SeamPiece>& out) {
    const Point* const p[4] = {&a, &b, &c, &d};
    Mix all;
    for (const Point* const one : p) {
        for (u32 i = 0; i < one->mix.count; ++i) all.add(one->mix.of[i].ground, one->mix.of[i].much);
    }
    while (all.count > 3) { // where more meet, the one there is least of ends straight
        u32 least = 0;
        for (u32 i = 1; i < all.count; ++i) least = all.of[i].much < all.of[least].much ? i : least;
        all.of[least] = all.of[--all.count];
    }
    for (u32 i = 1; i < all.count; ++i) {
        for (u32 k = i; k > 0 && seamRank(static_cast<Ground>(all.of[k].ground)) < seamRank(static_cast<Ground>(all.of[k - 1].ground)); --k) swap(all.of[k], all.of[k - 1]);
    }
    SeamPiece& piece = out.emplace();
    for (u32 g = 0; g < 3; ++g) piece.ground[g] = g < all.count ? all.of[g].ground : kNone;
    for (u32 k = 0; k < 4; ++k) {
        piece.at[k] = p[k]->at, piece.normal[k] = p[k]->normal;
        f32 sum = 0.0f;
        for (u32 g = 0; g < 3; ++g) {
            piece.much[k][g] = 0.0f;
            for (u32 i = 0; i < p[k]->mix.count && g < all.count; ++i) piece.much[k][g] += p[k]->mix.of[i].ground == all.of[g].ground ? p[k]->mix.of[i].much : 0.0f;
            sum += piece.much[k][g];
        }
        for (f32& much : piece.much[k]) much = sum > 0.0f ? much / sum : 1.0f / static_cast<f32>(all.count);
    }
}
} // namespace

bool seamLaid(u8 ground) {
    const Ground g = static_cast<Ground>(ground);
    return g == Ground::Flags || g == Ground::Planks || g == Ground::Mosaic || g == Ground::Cobbles || g == Ground::Paving;
}

u32 seamRank(Ground ground) {
    if (static_cast<u8>(ground) == SeamGround::kCrumbs) return 12;
    static constexpr u8 kRanks[] = {/* Flags */ 5, /* Grass */ 10, /* Sand */ 9, /* Snow */ 11, /* Paving */ 6, /* Cave */ 2, /* Mosaic */ 7, /* Dirt */ 1, /* Planks */ 8, /* Gravel */ 3, /* Cobbles */ 4, /* Soil */ 0};
    return static_cast<u32>(ground) < sizeof(kRanks) ? kRanks[static_cast<u32>(ground)] : 15u;
}

void seamCell(i32 x, i32 y, const Relief& relief, u32 arms, const SeamGround& ground, Array<SeamPiece>& out) {
    const f32 l = static_cast<f32>(x) * kCell, t = static_cast<f32>(y) * kCell;
    const bool thin = arms < 16; // (its ground is as level as a floor)
    f32 c[4];
    for (u32 k = 0; k < 4; ++k) c[k] = thin ? relief.floor(x, y) : relief.corner(x, y, k);
    const f32 half = 0.5f * (c[0] + c[1] + c[2] + c[3]) * 0.5f;
    const bool plane = abs(c[0] + c[2] - c[1] - c[3]) < kSameHeight;
    Vec3 n[4], middleNormal{};
    for (u32 k = 0; k < 4; ++k) n[k] = relief.flat() || thin ? Vec3{0, 1, 0} : relief.normal(x, y, k), middleNormal += n[k];
    middleNormal = normalize(middleNormal);
    const Vec3 corners[4] = {{l, c[0], t}, {l + kCell, c[1], t}, {l + kCell, c[2], t + kCell}, {l, c[3], t + kCell}}, middle{l + 0.5f * kCell, half, t + 0.5f * kCell};

    // The quarters around each corner: whose they are, and what they are of. Ground that is higher or lower there is not beside it
    Mix atCorner[4];
    bool mixed[4], worn[4], dirty[4]; // (a piece shows three grounds at most: where three meet already, nothing is added to them)
    const auto levelAt = [&](i32 cx, i32 cy, u32 corner) { return relief.corner(cx, cy, corner); };
    const auto quarterOf = [&](u32 k) { return ground.of(x, y, kQuarter[k]); };
    for (u32 k = 0; k < 4; ++k) {
        const i32 px = x + (k == 1 || k == 2 ? 1 : 0), py = y + (k >= 2 ? 1 : 0); // the lattice point
        u8 around[4];
        u8 foot = kNone;
        u32 grounds = 0, walls = 0;
        Mix all; // (whoever has this corner has to find the same)
        bool under = false; // a wall that goes slantwise stands on it
        u8 beyond = kNone;
        for (u32 i = 0; i < 4; ++i) { // the cells north-west, north-east, south-east and south-west of it
            const i32 cx = px - (i == 0 || i == 3 ? 1 : 0), cy = py - (i < 2 ? 1 : 0);
            const u32 its = (i + 2) % 4; // which of its corners that is
            around[i] = ground.of(cx, cy, kQuarter[its]), under = under || ground.slants(cx, cy, kQuarter[its]);
            if (around[i] == kWall) ++walls;
            else if (around[i] & SeamGround::kBeyond && around[i] != kNone) beyond = around[i] & 0x3F, all.add(beyond, 1.0f), around[i] = kNone;
            else if (around[i] != kNone && abs(levelAt(cx, cy, its) - c[k]) > kSameHeight) around[i] = kNone;
            if (around[i] < kWall) {
                ++grounds, all.add(around[i], 1.0f);
                if (foot == kNone) foot = ground.foot(cx, cy, kQuarter[its]);
            }
        }
        dirty[k] = all.count < 3, worn[k] = all.count == 2 && !walls;
        const f32 atFoot = walls && foot != kNone && dirty[k] ? kAtWall : 0.0f;
        for (const u8 g : around) {
            if (g < kWall) atCorner[k].add(g, (1.0f - atFoot) / static_cast<f32>(grounds));
        }
        if (atFoot > 0.0f) atCorner[k].add(foot, atFoot), all.add(foot, 1.0f);
        bool joint = all.mixed() && atFoot == 0.0f;
        for (u32 i = 0; i < all.count; ++i) joint = joint && seamLaid(all.of[i].ground);
        if (joint && quarterOf(k) < kWall) {
            const u8 own = quarterOf(k);
            atCorner[k] = {}, atCorner[k].add(own, kSeamOwn);
            for (u32 i = 0; i < all.count; ++i) atCorner[k].add(all.of[i].ground, all.of[i].ground == own ? 0.0f : (1.0f - kSeamOwn) / static_cast<f32>(max(all.count, 2u) - 1));
        }
        if (beyond != kNone) atCorner[k] = Mix::pure(beyond);
        if (worn[k]) atCorner[k].wear();
        mixed[k] = all.mixed() && !under;
        if (under && quarterOf(k) < kWall) atCorner[k] = Mix::pure(quarterOf(k));
    }

    // Along the side from corner k to the next one, near its beginning and near its end
    const auto beside = [&](u32 k, bool end) {
        const u32 corner = end ? (k + 1) % 4 : k;
        const u8 own = quarterOf(corner);
        const i32 cx = x + kBeyond[k][0], cy = y + kBeyond[k][1];
        const u32 across = end ? (k + 2) % 4 : (k + 3) % 4; // the corner of the other cell that is the same point
        const u8 other = ground.of(cx, cy, kQuarter[across]);
        Mix mix;
        if (other == kWall) {
            if (const u8 foot = ground.foot(x, y, kQuarter[corner]); foot != kNone && dirty[corner]) return mix.add(own, 1.0f - kAtWall), mix.add(foot, kAtWall), mix;
            return Mix::pure(own);
        }
        if (ground.slants(cx, cy, kQuarter[across])) return Mix::pure(own); // (there it goes on up to the wall)
        if (other != kNone && other & SeamGround::kBeyond) return Mix::pure(other & 0x3F);
        // Both ends of the side have to be as high in both cells: else one is above the other
        const bool level = abs(levelAt(cx, cy, (k + 3) % 4) - c[k]) < kSameHeight && abs(levelAt(cx, cy, (k + 2) % 4) - c[(k + 1) % 4]) < kSameHeight;
        if (other == kNone || !level) return Mix::pure(own);
        const f32 mine = seamLaid(own) && seamLaid(other) && own != other ? kSeamOwn : 0.5f;
        mix.add(own, mine), mix.add(other, 1.0f - mine);
        if (worn[corner]) mix.wear();
        return mix;
    };

    const f32 part = kSeam / kCell;
    if (!thin) {
        const u8 own = quarterOf(0);
        if (own >= kWall) return;
        Point corner[4], inner[4], near[4][2]; // near[k]: on the side from corner k on, by its beginning and by its end
        for (u32 k = 0; k < 4; ++k) corner[k] = {corners[k], n[k], atCorner[k]};
        for (u32 k = 0; k < 4; ++k) {
            const u32 next = (k + 1) % 4;
            inner[k] = {lerp(corners[k], middle, 2.0f * part), normalize(lerp(n[k], middleNormal, 2.0f * part)), Mix::pure(own)};
            near[k][0] = mixed[k] ? Point{lerp(corners[k], corners[next], part), normalize(lerp(n[k], n[next], part)), beside(k, false)} : corner[k];
            near[k][1] = mixed[next] ? Point{lerp(corners[next], corners[k], part), normalize(lerp(n[next], n[k], part)), beside(k, true)} : corner[next];
        }
        if (!mixed[0] && !mixed[1] && !mixed[2] && !mixed[3]) {
            if (plane) return put(corner[0], corner[1], corner[2], corner[3], out);
            const Point center{middle, middleNormal, Mix::pure(own)};
            for (u32 k = 0; k < 4; ++k) put(corner[k], corner[(k + 1) % 4], center, center, out);
            return;
        }
        for (u32 k = 0; k < 4; ++k) {
            // (cut from the corner to the middle, where the ground has its fold)
            if (mixed[k]) put(corner[k], near[k][0], inner[k], near[(k + 3) % 4][1], out);
            put(inner[k], near[k][0], near[k][1], inner[(k + 1) % 4], out);
        }
        if (plane) return put(inner[0], inner[1], inner[2], inner[3], out);
        const Point center{middle, middleNormal, Mix::pure(own)};
        for (u32 k = 0; k < 4; ++k) put(inner[k], inner[(k + 1) % 4], center, center, out);
        return;
    }

    // Under a thin wall each quarter has a ground of its own. What lies at the wall's foot reaches out from under it
    const Vec3 up{0, 1, 0};
    for (u32 k = 0; k < 4; ++k) {
        const u8 own = quarterOf(k);
        if (own >= kWall) continue;
        const u32 before = (k + 3) % 4; // the side that ends at this corner; k is the one that begins there
        const Vec3 from = corners[k], ahead = lerp(corners[k], corners[(k + 1) % 4], 0.5f), back = lerp(corners[k], corners[before], 0.5f); // half the way along both
        if (ground.slants(x, y, kQuarter[k])) { // each side of the wall as the cell beside it
            const auto as = [&](u32 side, u32 corner) {
                const u8 g = ground.of(x + kBeyond[side][0], y + kBeyond[side][1], kQuarter[corner]);
                return Mix::pure(g == kNone || g == kWall ? own : static_cast<u8>(g & ~SeamGround::kBeyond));
            };
            const Mix one = as(k, (k + 3) % 4), other = as(before, (k + 1) % 4);
            const Point oneTip{from, up, one}, oneSide{ahead, up, one}, oneEnd{middle, up, one}, otherTip{from, up, other}, otherEnd{middle, up, other}, otherSide{back, up, other};
            put(oneTip, oneSide, oneEnd, oneEnd, out), put(otherTip, otherEnd, otherSide, otherSide, out);
            continue;
        }
        const Mix pure = Mix::pure(own);
        const auto point = [&](Vec3 at, const Mix& mix) { return Point{at, up, mix}; };
        const u8 foot = ground.foot(x, y, kQuarter[k]);
        const bool armAhead = arms >> k & 1, armBack = arms >> before & 1; // the wall reaches `ahead`, or `back`
        const auto gathers = [&](u32 side) { // whether what lies at its foot goes on beyond that side
            const i32 cx = x + kBeyond[side][0], cy = y + kBeyond[side][1];
            return ground.foot(cx, cy, kQuarter[side == k ? (k + 3) % 4 : (k + 1) % 4]) == foot && ground.thin(cx, cy);
        };
        Mix deep;
        if (foot != kNone && foot != own && (armAhead || armBack)) deep.add(own, 0.1f), deep.add(foot, 0.9f);
        else deep = pure;
        const Vec3 toAhead = (ahead - from) * (1.0f / (0.5f * kCell)), toBack = (back - from) * (1.0f / (0.5f * kCell)); // unit vectors along the two sides
        const f32 far = 0.5f * kCell - kThinWall - kSeamAtWall;                                                          // from the corner to where it begins
        const bool strip = deep.mixed();
        Mix core = pure; // the middle, where all four meet
        for (u32 side = 0; side < 2 && !strip; ++side) {
            const u8 next = quarterOf(side ? before : (k + 1) % 4);
            if (!(side ? armBack : armAhead) && next < kWall && next != own) core.add(next, 1.0f);
        }
        const Point o = point(middle, deep), i = point(from + (toAhead + toBack) * (strip ? far : 0.5f * kCell), strip ? pure : core);
        // Where the wall's arm meets the cell's edge
        const auto end = [&](bool arm, u32 side, Vec3 at) {
            if (strip && arm && gathers(side)) return point(at, deep);
            // (a border that goes on along the whole side does so past its middle)
            const Mix one = beside(side, false), other = beside(side, true);
            const bool whole = one.mixed() && other.mixed() && quarterOf(side) == quarterOf((side + 1) % 4) && one.of[1].ground == other.of[1].ground;
            if (whole) return point(at, one);
            // No wall stands between this quarter and the next one, and that is of another ground
            const u8 next = quarterOf(side == k ? (k + 1) % 4 : before);
            if (arm || strip || next >= kWall || next == own) return point(at, pure);
            Mix both;
            both.add(own, 0.5f), both.add(next, 0.5f);
            return point(at, both);
        };
        const Point a = end(armAhead, k, ahead), b = end(armBack, before, back);
        const bool onAhead = strip && armAhead && gathers(k), onBack = strip && armBack && gathers(before);
        const Point aSide = onAhead ? point(from + toAhead * far, pure) : a, bSide = onBack ? point(from + toBack * far, pure) : b;
        // The part that lies free: around the corner
        if (mixed[k]) {
            const Point corner = point(from, atCorner[k]), first = point(from + toAhead * kSeam, beside(k, false)), last = point(from + toBack * kSeam, beside(before, true)), in = point(from + (toAhead + toBack) * kSeam, pure);
            put(corner, first, in, last, out), put(in, first, aSide, i, out), put(in, i, bSide, last, out);
        } else {
            put(point(from, pure), aSide, i, bSide, out);
        }
        if (!strip) continue;
        // And along both arms. It runs out where the wall ends
        if (onAhead) put(i, aSide, a, o, out);
        else put(i, a, o, o, out);
        if (onBack) put(i, o, b, bSide, out);
        else put(i, o, b, b, out);
    }
}

} // namespace nt::packs::places
