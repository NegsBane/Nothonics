#include <Nothonics/Core/Function.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Test/Test.h>

// Open country: what stands on its tiles stands on the ground, its rivers are one surface between their banks, and nobody
// walks through its landmarks.
using namespace nt;
using namespace nt::packs::places;
using namespace nt::runtime;

namespace {

using TileOf = FunctionRef<LandTile(i32 x, i32 y)>;

// Stays at one place until all the country around it is there
void travel(Engine& engine, Land& land, Vec3 at, TileOf tileOf, u32 frames = 40) {
    LandTile tiles[kLandChunk * kLandChunk];
    for (u32 i = 0; i < frames; ++i) {
        land.update(at, 0.1f);
        for (i32 x, y; land.asks(x, y);) {
            for (i32 k = 0; k < kLandChunk * kLandChunk; ++k) tiles[k] = tileOf(x * kLandChunk + k % kLandChunk, y * kLandChunk + k / kLandChunk);
            land.give(x, y, tiles);
        }
        engine.update(1.0 / 60.0);
    }
}

constexpr u8 kNorth = 1, kEast = 4, kSouth = 16, kWest = 64;
constexpr f32 kSea = -0.1f;

// Steep hills and mountains with the sea in the west, a river from north to south, and something on every fourth tile:
// towns, dungeons, camps and all the rest, also on the river, beside it and at the shore
LandTile steepCountry(i32 x, i32 y) {
    LandTile t;
    t.biome = x < 2 ? Biome::Ocean : x < 4 ? Biome::Coast : x > 40 ? Biome::Mountains : y > 30 ? Biome::Hills : Biome::Grass;
    t.height = x < 2 ? u8(90) : static_cast<u8>(clamp(175.0f + 70.0f * sin(static_cast<f32>(x) * 0.5f) * cos(static_cast<f32>(y) * 0.45f), 130.0f, 255.0f));
    if (x == 20 || x == 31) t.river = kNorth | kSouth;
    if (x >= 4 && x % 4 == 0 && y % 4 == 0) {
        static constexpr const char* const kSites[] = {"site_city", "site_dungeon", "site_poi", "site_base"};
        t.cell = static_cast<u8>(placeCell(kSites[static_cast<u32>(x / 4 + y / 4 * 3) % 4]));
        if (y % 8 == 0) t.road = kEast; // some look another way
    }
    return t;
}

NT_TEST(Land, NothingThatStandsOnATileFloats) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    travel(engine, land, {24.0f * kTile, 0, 24.0f * kTile}, steepCountry);
    u32 stands = 0, floating = 0, buried = 0, founded = 0, wet = 0, lost = 0, away = 0;
    u32 versions[64]{}, kinds = 0;
    f32 steepest = 0.0f, wild = 0.0f; // wild: where nothing stands
    for (i32 y = -4; y <= 52; y += 4) {
        for (i32 x = 4; x <= 52; x += 4) {
            Land::Stand s;
            if (!land.ready(land.middle(x, y)) || !land.stand(x, y, s)) continue;
            ++stands;
            const u32 sort = (s.kind * 7 + packs::models::versionBy(s.kind, s.luck)) % 64;
            if (!versions[sort]++) ++kinds;
            const f32 wall = land.foundation(x, y);
            founded += wall > 0.0f;
            // Its corners, its sides and its middle: the ground is where its model begins, or a wall reaches down to it
            for (u32 i = 0; i < 25; ++i) {
                const Vec3 p = s.to({lerp(s.low.x, s.high.x, static_cast<f32>(i % 5) * 0.25f), lerp(s.low.y, s.high.y, static_cast<f32>(i / 5) * 0.25f)});
                const f32 under = s.at.y - land.height(p.x, p.z);
                floating += under > 0.12f && wall < under + 0.3f, buried += under < -0.5f;
                wet += land.flow(p.x, p.z).far < 4.4f; // never in a river: on its bank
            }
            // The country around it is still to walk on (mountains are steep by themselves)
            for (u32 i = 0; i < 16 && x <= 36; ++i) {
                const f32 a = static_cast<f32>(i) * kTwoPi / 16.0f;
                for (f32 far = 0.0f; far < 30.0f; far += 1.0f) {
                    const Vec3 p = s.to({sin(a) * far, cos(a) * far}), q = s.to({sin(a) * (far + 1.0f), cos(a) * (far + 1.0f)});
                    if (land.flow(p.x, p.z).far > 9.5f && land.flow(q.x, q.z).far > 9.5f) steepest = max(steepest, abs(land.height(p.x, p.z) - land.height(q.x, q.z)));
                    const Vec3 off{2.0f * kTile, 0, 2.0f * kTile};
                    if (land.flow(p.x + off.x, p.z + off.z).far > 9.5f && land.flow(q.x + off.x, q.z + off.z).far > 9.5f) wild = max(wild, abs(land.height(p.x + off.x, p.z + off.z) - land.height(q.x + off.x, q.z + off.z)));
                }
            }
            // Whoever comes out of it stands on free ground before it and looks at it; asked from there, the answer is the same
            Vec3 at{}, again{};
            f32 yaw = 9.0f, same = 9.0f;
            NT_REQUIRE(land.before(land.middle(x, y), at, yaw));
            i32 tx, ty;
            Land::tileAt(at, tx, ty);
            lost += land.deep(at) || at.y < 0.1f || land.flow(at.x, at.z).far < 4.5f || abs(at.y - land.height(at.x, at.z)) > 0.01f;
            const Vec3 middle = s.to((s.low + s.high) * 0.5f), ahead = Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -1});
            away += dot(normalize(Vec3{middle.x - at.x, 0, middle.z - at.z}), ahead) < 0.5f;
            lost += !(land.before(at, again, same) && distance(again, at) < 0.01f && same == yaw);
            // And "go in" is offered where they stand
            Vec3 door{};
            f32 reach = 0.0f;
            NT_REQUIRE(land.door(x, y, door, reach));
            lost += length(Vec3{door.x - at.x, 0, door.z - at.z}) > reach;
        }
    }
    NT_EXPECT(stands > 120 && kinds >= 20);                           // every kind of them, in its versions
    NT_EXPECT_EQ(floating, 0u);
    NT_EXPECT_EQ(buried, 0u);
    NT_EXPECT_EQ(wet, 0u);
    NT_EXPECT_EQ(lost, 0u);
    NT_EXPECT_EQ(away, 0u);
    NT_EXPECT(founded < stands / 4);                                  // walls are for the few at a bank or the shore
    NT_EXPECT(steepest < wild + 0.2f);                                // their level ground makes the country no steeper than it is
    land.clear();
    engine.shutdown();
}

// A river from the hills to the sea, with bends, another one that joins it, and a road over it
u8 riverAt(i32 x, i32 y) {
    static constexpr i32 kMain[][2] = {{10, 2}, {10, 3}, {10, 4}, {10, 5}, {10, 6}, {10, 7}, {10, 8}, {11, 8}, {12, 8}, {12, 9}, {12, 10}, {12, 11}, {12, 12}, {12, 13}, {12, 14}, {11, 14}, {10, 14}, {10, 15}, {10, 16}, {10, 17}, {10, 18}, {10, 19}, {10, 20},
                                       {10, 21}, {10, 22}, {10, 23}, {10, 24}, {10, 25}, {10, 26}, {10, 27}, {10, 28}, {10, 29}, {10, 30}, {10, 31}, {10, 32}, {10, 33}, {10, 34}, {10, 35}, {10, 36}, {10, 37}, {10, 38}, {10, 39}, {10, 40}};
    static constexpr i32 kOther[][2] = {{18, 18}, {17, 18}, {17, 19}, {17, 20}, {16, 20}, {15, 20}, {14, 20}, {13, 20}, {12, 20}, {11, 20}, {10, 20}};
    const auto bit = [](i32 dx, i32 dy) { return dx > 0 ? kEast : dx < 0 ? kWest : dy > 0 ? kSouth : kNorth; };
    u8 ways = 0;
    const auto along = [&](const i32 (*path)[2], u32 count) {
        for (u32 i = 0; i < count; ++i) {
            if (path[i][0] != x || path[i][1] != y) continue;
            if (i > 0) ways |= bit(path[i - 1][0] - x, path[i - 1][1] - y);
            if (i + 1 < count) ways |= bit(path[i + 1][0] - x, path[i + 1][1] - y);
        }
    };
    along(kMain, sizeof(kMain) / sizeof(kMain[0])), along(kOther, sizeof(kOther) / sizeof(kOther[0]));
    return y >= 40 ? u8(0) : ways; // (its last tile is the sea)
}
LandTile riverCountry(i32 x, i32 y) {
    LandTile t;
    t.biome = y >= 40 ? Biome::Ocean : y >= 38 ? Biome::Coast : x > 14 ? Biome::Forest : Biome::Grass;
    t.height = y >= 40 ? u8(90) : static_cast<u8>(clamp(215.0f - 2.2f * static_cast<f32>(y) + 4.0f * sin(static_cast<f32>(x) * 0.8f), 129.0f, 255.0f));
    t.river = riverAt(x, y);
    if (y == 26 && x > 4 && x < 16) t.road = kEast | kWest;
    return t;
}

NT_TEST(Land, ARiverIsOneSurfaceBetweenItsBanks) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    travel(engine, land, {11.0f * kTile, 0, 22.0f * kTile}, riverCountry);
    u32 tiles = 0, steps = 0, tilted = 0, dry = 0, flooded = 0, wide = 0, uphill = 0, slack = 0, falls = 0;
    f32 highest = -1e9f, lowest = 1e9f;
    for (i32 y = 0; y < 40; ++y) {
        for (i32 x = 0; x < 24; ++x) {
            if (!riverAt(x, y)) continue;
            ++tiles;
            const Vec3 m{(static_cast<f32>(x) + 0.5f) * kTile, 0, (static_cast<f32>(y) + 0.5f) * kTile};
            const Land::Flow middle = land.flow(m.x, m.z);
            NT_EXPECT(middle.far < 3.5f);
            highest = max(highest, middle.level), lowest = min(lowest, middle.level);
            // Where it bends or two meet, the water lies still: the same height all around
            for (u32 i = 0; i < 12; ++i) {
                const f32 a = static_cast<f32>(i) * kTwoPi / 12.0f;
                tilted += abs(land.flow(m.x + sin(a) * 1.5f, m.z + cos(a) * 1.5f).level - middle.level) > 0.03f;
            }
            // It runs downhill, wherever it falls, and slower beside its banks (its waves are drawn that way)
            for (f32 dz = -8.0f; dz < 8.0f; dz += 2.0f) {
                for (f32 dx = -8.0f; dx < 8.0f; dx += 2.0f) {
                    const Land::Flow f = land.flow(m.x + dx, m.z + dz);
                    const f32 fast = length(f.run);
                    if (f.far > 1.0f || f.level < kSea + 0.15f) continue;
                    slack += fast < 0.05f;
                    if (fast < 0.7f) continue; // where two meet it stands nearly still
                    const Vec2 way = f.run * (1.0f / fast);
                    const f32 drop = f.level - land.flow(m.x + dx + way.x, m.z + dz + way.y).level;
                    falls += drop > 0.05f, uphill += drop < -0.05f;
                }
            }
            // Nowhere a step in it, as between two sheets: around every such place, in rings up to its banks
            for (f32 ring = 2.0f; ring < 7.0f; ring += 1.5f) {
                f32 before = land.flow(m.x, m.z + ring).level;
                constexpr u32 kAround = 960;
                const f32 most = 0.8f * ring * kTwoPi / kAround + 0.004f; // (as steep as rapids are, and no more)
                for (u32 i = 1; i <= kAround; ++i) {
                    const f32 a = static_cast<f32>(i) * kTwoPi / kAround, now = land.flow(m.x + sin(a) * ring, m.z + cos(a) * ring).level;
                    steps += abs(now - before) > most, before = now;
                }
            }
            // Across the whole tile: under its water there is a bed, and beyond the water's edge the bank stands above it
            for (f32 dz = -8.0f; dz < 8.0f; dz += 1.0f) {
                for (f32 dx = -8.0f; dx < 8.0f; dx += 1.0f) {
                    const Land::Flow f = land.flow(m.x + dx, m.z + dz);
                    const f32 ground = land.height(m.x + dx, m.z + dz);
                    if (f.level < kSea + 0.15f) continue; // at its mouth the sea lies over it
                    dry += f.far < 1.5f && ground > f.level - 0.15f;
                    flooded += f.far > 4.7f && f.far < 7.3f && ground < f.level;
                    wide += f.far > 5.5f && f.far < 9.0f && ground < f.level - 0.05f;
                }
            }
        }
    }
    NT_EXPECT(tiles > 45 && highest - lowest > 20.0f); // it comes down a long way
    NT_EXPECT_EQ(tilted, 0u);
    NT_EXPECT_EQ(uphill, 0u);
    NT_EXPECT(falls > 40 && slack < 8);
    NT_EXPECT(length(land.flow(10.5f * kTile, 26.5f * kTile).run) > 2.0f * length(land.flow(10.5f * kTile + 4.0f, 26.5f * kTile).run)); // slow beside its bank
    NT_EXPECT_EQ(steps, 0u);
    NT_EXPECT_EQ(dry, 0u);
    NT_EXPECT_EQ(flooded, 0u);
    NT_EXPECT_EQ(wide, 0u);
    // Where two chunks meet there is no step, neither in the ground nor in the water
    for (f32 x = 150.0f; x < 190.0f; x += 1.0f) {
        NT_EXPECT(abs(land.height(x, 255.99f) - land.height(x, 256.01f)) < 0.05f && abs(land.flow(x, 255.99f).level - land.flow(x, 256.01f).level) < 0.01f);
    }
    for (f32 z = 310.0f; z < 340.0f; z += 1.0f) NT_EXPECT(abs(land.height(255.99f, z) - land.height(256.01f, z)) < 0.05f);
    // Into the sea it goes down under its surface, and its bed with it: the sea lies over its end
    const Vec3 mouth{10.5f * kTile, 0, 40.0f * kTile + 4.0f};
    NT_EXPECT(land.flow(mouth.x, mouth.z).level < kSea && land.height(mouth.x, mouth.z) < kSea - 0.5f);
    // Plants and animals hear of the same water
    Site s;
    const Vec3 bridge{10.5f * kTile, 0, 26.5f * kTile};
    NT_REQUIRE(land.site(bridge.x, bridge.z - 6.0f, s));
    NT_EXPECT(s.water <= 0.0f && s.surface > s.height && abs(s.surface - land.flow(bridge.x, bridge.z - 6.0f).level) < 1e-3f);
    NT_REQUIRE(land.site(bridge.x + 7.5f, bridge.z - 6.0f, s));
    NT_EXPECT(s.water > 0.5f && s.water < 6.0f && s.surface < s.height);
    land.clear();
    engine.shutdown();
}

#if !NT_PLATFORM_WEB // there are no files, and so no shapes to walk into
// Towns and dungeons are solid like everything else that stands there
NT_TEST(Land, NobodyWalksThroughATownOrADungeon) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    const auto tileOf = [](i32 x, i32 y) {
        LandTile t;
        t.biome = Biome::Grass, t.height = 140;
        if (x >= 0 && x < 15 && y >= 0 && y < 15 && x % 3 == 1 && y % 3 == 1) t.cell = static_cast<u8>(placeCell((x / 3 + y / 3) % 2 ? "site_city" : "site_dungeon"));
        return t;
    };
    travel(engine, land, {100, 0, 100}, tileOf);
    for (u32 i = 0; i < 120; ++i) engine.update(1.0 / 60.0); // their shapes arrive
    Character body;
    const f32 middle = body.desc.halfHeight + body.desc.radius;
    u32 versions = 0;
    for (i32 tile = 0; tile < 25; ++tile) { // enough of them for all their versions
        const i32 x = tile % 5 * 3 + 1, y = tile / 5 * 3 + 1;
        Land::Stand s;
        NT_REQUIRE(land.stand(x, y, s));
        const bool town = packs::models::kindName(s.kind) == "Landmarks/City";
        versions |= 1u << (packs::models::versionBy(s.kind, s.luck) + (town ? 8u : 0u));
        const Vec2 centre = (s.low + s.high) * 0.5f, half = (s.high - s.low) * 0.5f;
        // From all four sides straight at its middle: they are stopped outside, or slide along it and around it
        for (u32 side = 0; side < 4; ++side) {
            const Vec2 out{side == 0 ? 1.0f : side == 1 ? -1.0f : 0.0f, side == 2 ? 1.0f : side == 3 ? -1.0f : 0.0f};
            const Vec3 from = s.to(centre + Vec2{out.x * (half.x + 4.0f), out.y * (half.y + 4.0f)}), to = s.to(centre);
            const ecs::Entity walker = engine.world().create(LocalTransform{Transform::fromTranslation(land.on(from.x, from.z) + Vec3{0, middle + 0.1f, 0})}, body);
            f32 inside = 9.0f, deepest = 9.0f; // how near they came to its middle, 1: the rim of its body; and how far in at its front
            for (u32 i = 0; i < 60 * 6; ++i) {
                engine.world().getMut<Character>(walker)->velocity = normalize(Vec3{to.x - from.x, 0, to.z - from.z}) * 3.0f, engine.update(1.0 / 60.0);
                const Vec3 feet = engine.world().get<LocalTransform>(walker)->value.translation - s.at;
                const Vec2 own{feet.x * cos(s.yaw) - feet.z * sin(s.yaw), feet.x * sin(s.yaw) + feet.z * cos(s.yaw)}; // as it sees them
                inside = min(inside, length(Vec2{(own.x - centre.x) / half.x, (own.y - centre.y) / half.y}) / 0.6f), deepest = min(deepest, own.y);
            }
            if (side == 2) NT_EXPECT(deepest > (town ? -0.6f : -2.3f) && deepest < s.high.y); // into the gateway or the cave's mouth, and no farther
            else NT_EXPECT(inside > 1.0f);
            engine.world().destroy(walker);
        }
    }
    u32 seen = 0;
    for (u32 bits = versions; bits; bits &= bits - 1) ++seen;
    NT_EXPECT(seen >= 7); // of four towns and four dungeons
    land.clear();
    engine.shutdown();
}
#endif

} // namespace
