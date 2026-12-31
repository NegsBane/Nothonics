#include <Nothonics/Core/Random.h>
#include <Nothonics/Packs/Places/Cover.h>
#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Packs/Places/Place.h>
#include <Nothonics/Test/Test.h>

#include "Seams.h"
#include "Walls.h"

using namespace nt;
using namespace nt::packs::places;

namespace {
constexpr u32 kWide = 14;
// What lies on each cell, as Place tells it: grounds, walls up to the ceiling, water, and walls of houses with a ground on each side
struct Ground4 {
    u8 cells[kWide * kWide][4];
    bool thin[kWide * kWide] = {};
    Relief relief;
    bool has(i32 x, i32 y) const { return x >= 0 && y >= 0 && x < static_cast<i32>(kWide) && y < static_cast<i32>(kWide); }
    u32 at(i32 x, i32 y) const { return static_cast<u32>(y) * kWide + static_cast<u32>(x); }
    void pieces(i32 x, i32 y, Array<SeamPiece>& out) const {
        const auto of = [&](i32 cx, i32 cy, u32 q) { return has(cx, cy) ? cells[at(cx, cy)][q] : static_cast<u8>(SeamGround::kBeyond | static_cast<u32>(Ground::Grass)); };
        const auto foot = [&](i32 cx, i32 cy, u32 q) { return of(cx, cy, q) < SeamGround::kBeyond ? static_cast<u8>(Ground::Dirt) : SeamGround::kNone; };
        const auto thinAt = [&](i32 cx, i32 cy) { return has(cx, cy) && thin[at(cx, cy)]; };
        const auto slants = [](i32, i32, u32) { return false; };
        const SeamGround ground{of, foot, thinAt, slants};
        out.clear(), seamCell(x, y, relief, thinAt(x, y) ? 5u : 16u, ground, out);
    }
};
f32 areaOf(const SeamPiece& p) {
    const auto side = [&](u32 a, u32 b, u32 c) { return abs((p.at[b].x - p.at[a].x) * (p.at[c].z - p.at[a].z) - (p.at[c].x - p.at[a].x) * (p.at[b].z - p.at[a].z)) * 0.5f; };
    return side(0, 1, 2) + side(0, 2, 3);
}
struct OnEdge {
    Vec3 at;
    f32 much[16];
};
// The corners of a cell's pieces that lie on one of its sides, each once, in order
void onSide(const Array<SeamPiece>& pieces, bool alongX, f32 line, Array<OnEdge>& out) {
    out.clear();
    for (const SeamPiece& p : pieces) {
        for (u32 k = 0; k < 4; ++k) {
            if (abs((alongX ? p.at[k].z : p.at[k].x) - line) > 0.001f) continue;
            OnEdge one{p.at[k], {}};
            for (u32 g = 0; g < 3; ++g) {
                if (p.ground[g] < 16) one.much[p.ground[g]] += p.much[k][g];
            }
            bool known = false;
            for (const OnEdge& o : out) known = known || distance(o.at, one.at) < 0.001f;
            if (!known) out.push(one);
        }
    }
    for (u32 i = 1; i < out.size(); ++i) {
        for (u32 k = i; k > 0 && out[k].at.x + out[k].at.z < out[k - 1].at.x + out[k - 1].at.z; --k) swap(out[k], out[k - 1]);
    }
}
} // namespace

// However the grounds lie, and on hills too: the pieces of a cell cover all of it once and lie on the ground that people walk on, and
// two cells have the same points along the side between them, with as much of each ground there. So there is no hole, no crack and no jump
NT_TEST(Edges, SeamsFitTogether) {
    Pcg32 random(7);
    for (u32 round = 0; round < 60; ++round) {
        Ground4 all;
        Array<i8> levels;
        Array<u8> kinds;
        const bool hilly = round % 2 != 0;
        for (u32 i = 0; i < kWide * kWide; ++i) {
            const u8 kLies[] = {static_cast<u8>(Ground::Grass), static_cast<u8>(Ground::Paving), static_cast<u8>(round % 5 ? Ground::Snow : Ground::Planks), static_cast<u8>(Ground::Grass), SeamGround::kWall, SeamGround::kNone};
            const u8 lies = kLies[random.nextU32() % (round % 3 ? 6 : 4)];
            for (u8& q : all.cells[i]) q = lies;
            all.thin[i] = lies < 16 && random.nextU32() % 9 == 0;
            levels.push(static_cast<i8>(hilly ? random.nextU32() % 2 + random.nextU32() % 8 / 7 * 2 : 0)), kinds.push(all.thin[i] ? Relief::Level | Relief::Shut : lies == SeamGround::kWall ? Relief::Block | Relief::Shut : u8{Relief::Loose});
        }
        all.relief.make(kWide, kWide, hilly ? levels.span() : Span<const i8>(), kinds);
        Array<SeamPiece> mine, other;
        Array<OnEdge> a, b;
        for (i32 y = 0; y < static_cast<i32>(kWide); ++y) {
            for (i32 x = 0; x < static_cast<i32>(kWide); ++x) {
                all.pieces(x, y, mine);
                const bool ground = all.cells[all.at(x, y)][0] < 16;
                f32 area = 0.0f;
                for (const SeamPiece& p : mine) {
                    area += areaOf(p);
                    for (u32 k = 0; k < 4; ++k) {
                        NT_EXPECT(abs(p.much[k][0] + p.much[k][1] + p.much[k][2] - 1.0f) < 0.001f);
                        // (a hair inside of the cell: at its edge a higher one may begin)
                        const Vec3 in = lerp(p.at[k], Vec3{(static_cast<f32>(x) + 0.5f) * kCell, 0, (static_cast<f32>(y) + 0.5f) * kCell}, 0.0005f);
                        NT_EXPECT(abs(all.relief.at(in.x, in.z) - p.at[k].y) < 0.01f);
                    }
                }
                NT_EXPECT(abs(area - (ground ? kCell * kCell : 0.0f)) < 0.01f);
                for (u32 k = 0; k < 2 && ground; ++k) { // the cells to the east and to the south
                    const i32 nx = x + (k == 0), ny = y + (k == 1);
                    if (!all.has(nx, ny) || all.cells[all.at(nx, ny)][0] >= 16 || all.thin[all.at(x, y)] || all.thin[all.at(nx, ny)]) continue;
                    const u32 mineAt[2] = {k == 0 ? 1u : 3u, 2u}, itsAt[2] = {0u, k == 0 ? 3u : 1u};
                    bool level = true;
                    for (u32 e = 0; e < 2; ++e) level = level && abs(all.relief.corner(x, y, mineAt[e]) - all.relief.corner(nx, ny, itsAt[e])) < 0.001f;
                    if (!level) continue;
                    all.pieces(nx, ny, other);
                    const f32 line = static_cast<f32>(k == 0 ? nx : ny) * kCell;
                    onSide(mine, k == 1, line, a), onSide(other, k == 1, line, b);
                    NT_REQUIRE(a.size() == b.size() && a.size() >= 2);
                    for (u32 i = 0; i < a.size(); ++i) {
                        NT_EXPECT(distance(a[i].at, b[i].at) < 0.001f);
                        for (u32 g = 0; g < 16; ++g) NT_EXPECT(abs(a[i].much[g] - b[i].much[g]) < 0.041f); // (at a joint each has a little more of its own)
                    }
                }
            }
        }
    }
}

// Ground that meets no other one stays one square: a meadow costs what it did
NT_TEST(Edges, WhatMeetsNothingIsOneSquare) {
    Ground4 all;
    for (auto& cell : all.cells) {
        for (u8& q : cell) q = static_cast<u8>(Ground::Grass);
    }
    for (u8& q : all.cells[all.at(9, 9)]) q = static_cast<u8>(Ground::Paving);
    Array<SeamPiece> pieces;
    for (i32 y = 0; y < static_cast<i32>(kWide); ++y) {
        for (i32 x = 0; x < static_cast<i32>(kWide); ++x) {
            all.pieces(x, y, pieces);
            NT_EXPECT((pieces.size() == 1 && !pieces[0].seam()) == (max(abs(x - 9), abs(y - 9)) > 1));
        }
    }
}

// Both faces of a corner have the same edge in the middle of its round, and close with the floor and the ceiling. Stone stands no
// more than two fingers before the plane that bodies bump into, and rock nowhere where a torch hangs or a lever
NT_TEST(Edges, CornersOfWallsAreClosed) {
    WallSkin one, other;
    for (u32 i = 0; i < 400; ++i) {
        const Vec3 corner{static_cast<f32>(i % 20) * kCell, i % 3 ? 0.0f : -0.8f, static_cast<f32>(i / 20) * kCell};
        const bool rock = i % 2 != 0;
        const WallMake make = wallMake(placeCell(rock ? "rock" : i % 4 ? "wall" : "masonry"), i);
        NT_REQUIRE(make.kind == (rock ? WallMake::Kind::Rock : WallMake::Kind::Stone));
        WallFace north{corner, corner + Vec3{kCell, 0, 0}, {0, 0, -1}, 4.0f, 0.0f}, west{corner + Vec3{0, 0, kCell}, corner, {-1, 0, 0}, 4.0f, 0.0f};
        north.ends[0] = west.ends[1] = WallFace::End::Outer, north.ends[1] = west.ends[0] = WallFace::End::Stops;
        one.clear(), other.clear(), wallFace(north, make, 5, one), wallFace(west, make, 5, other);
        // The points on the diagonal
        const auto diagonal = [&](const WallSkin& skin, Array<Vec3>& out) {
            for (const WallSkin::Vertex& v : skin.vertices) {
                if (abs((v.at.x - corner.x) - (v.at.z - corner.z)) < 0.0005f && v.at.x - corner.x < 0.5f) out.push(v.at);
            }
        };
        Array<Vec3> a, b;
        diagonal(one, a), diagonal(other, b);
        NT_REQUIRE(a.size() == b.size() && a.size() > 4);
        for (const Vec3& p : a) {
            f32 near = 9.0f;
            for (const Vec3& q : b) near = min(near, distance(p, q));
            NT_EXPECT(near < 0.001f);
            if (p.y < 0.001f || p.y > 3.999f) NT_EXPECT(length(Vec2{p.x - corner.x, p.z - corner.z}) < 0.001f); // nobody sees under it
        }
        for (const WallSkin::Vertex& v : one.vertices) {
            const f32 before = corner.z - v.at.z, x = v.at.x - corner.x;
            NT_EXPECT(before < (rock ? kWallProud : 0.02f) + 0.001f && abs(length(v.normal) - 1.0f) < 0.001f && v.dirt >= 0.0f && v.dirt <= 1.0f);
            if (rock && abs(x - 0.5f * kCell) < 0.4f && v.at.y > 0.9f && v.at.y < 2.3f) NT_EXPECT(before < 0.001f);
            if (x > kCell - 0.001f) NT_EXPECT(abs(before) < 0.001f); // what stands beside it begins in the same plane
        }
        // No triangle looks into the wall
        for (u32 t = 0; t + 2 < one.indices.size(); t += 3) {
            const Vec3 side = cross(one.vertices[one.indices[t + 1]].at - one.vertices[one.indices[t]].at, one.vertices[one.indices[t + 2]].at - one.vertices[one.indices[t]].at);
            NT_EXPECT(dot(side, one.vertices[one.indices[t]].normal + one.vertices[one.indices[t + 1]].normal + one.vertices[one.indices[t + 2]].normal) > 0.0f);
        }
    }
}

// Tufts of grass come up along a path, but not along the floor of a house or a terrace of boards
NT_TEST(Edges, PathsAreOvergrown) {
    runtime::Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    PlacePlan plan;
    plan.resize(12, 8, false);
    for (u32 i = 0; i < 96; ++i) plan.set(i % 12, i / 12, placeCell(i % 12 == 3 ? "path" : i % 12 == 8 ? "planks" : "grass"));
    place.build(engine, kit, things, plan);
    NT_EXPECT(place.toPath(10.0f, 4.0f) == 0.0f && abs(place.toPath(12.4f, 4.0f) - 0.4f) < 0.001f && place.toPath(27.5f, 4.0f) > 90.0f);
    const auto site = [&](f32 x, f32 z, Site& s) {
        s = {};
        s.biome = Biome::Grass, s.free = true, s.road = 3.0f, s.floor = place.toFloor(x, z), s.verge = place.toPath(x, z);
        return true;
    };
    Array<Cover::Plant> plants;
    for (i32 x = 0; x < 3; ++x) Cover::grow(x, 0, true, false, 1.0f, site, plants);
    u32 path = 0, boards = 0;
    for (const Cover::Plant& p : plants) {
        const bool close = place.toFloor(p.at.x, p.at.z) < 0.3f;
        path += close && place.toPath(p.at.x, p.at.z) < 0.3f, boards += close && place.toPath(p.at.x, p.at.z) > 1.0f;
        NT_EXPECT(place.toFloor(p.at.x, p.at.z) > 0.0f);
    }
    NT_EXPECT(path > 10u && boards == 0u);
    place.clear();
    engine.shutdown();
}
