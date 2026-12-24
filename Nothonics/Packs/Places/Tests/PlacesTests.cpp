#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Packs/Places/Weather.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::places;
using namespace nt::runtime;

namespace {
struct Halls {
    Engine engine;
    PlaceKit kit;
    packs::medieval::MedievalKit things;
    Place place;
    bool ready = false;

    // '#' wall, 'D' door, '~' water, 't' table, '.' floor
    Halls(Span<const char* const> rows, bool inside) {
        ready = static_cast<bool>(engine.initialize(nullptr)) && things.make(engine);
        if (!ready) return;
        kit.create(engine);
        PlacePlan plan;
        plan.resize(static_cast<u32>(StringView(rows[0]).size()), rows.size(), inside);
        for (u32 y = 0; y < plan.height; ++y) {
            for (u32 x = 0; x < plan.width; ++x) plan.set(x, y, placeCell(rows[y][x] == '#' ? "wall" : rows[y][x] == 'D' ? "door" : rows[y][x] == '~' ? "water" : rows[y][x] == 't' ? "table" : "floor"));
        }
        place.build(engine, kit, things, plan);
    }
    ~Halls() { place.clear(), engine.shutdown(); }
    // Follows the way as a person would; how far it was, or -1
    f32 walk(Vec3 from, Vec3 to) {
        f32 far = 0.0f;
        for (u32 i = 0; i < 4000; ++i) {
            const Vec3 next = place.way(1, from, to) - from;
            const f32 off = length(next);
            if (distance(from, to) < 0.2f) return far;
            if (off < 1e-3f) return -1.0f;
            from = from + next * (min(0.1f, off) / off), far += min(0.1f, off);
            i32 x, y;
            x = static_cast<i32>(floor(from.x / kCell)), y = static_cast<i32>(floor(from.z / kCell));
            if (!place.open(x, y)) return -2.0f;
        }
        return -3.0f;
    }
};
constexpr const char* kRooms[] = {"#########", "#...#...#", "#...D...#", "#...#...#", "###.#####", "#.....~.#", "#########"};
} // namespace

NT_TEST(Places, WordsAreCells) {
    NT_EXPECT(whatIs(placeCell("void")) == What::Nothing && whatIs(placeCell("wall")) == What::Wall && whatIs(placeCell("iron_door")) == What::Door);
    NT_EXPECT(walkable(placeCell("rug")) && !walkable(placeCell("lava")) && !walkable(placeCell("table")));
    NT_EXPECT_EQ(placeCell("no such thing"), placeCell("floor"));
    for (u32 i = 0; i < placeCells(); ++i) NT_EXPECT_EQ(placeCell(placeCellName(i)), i);
}

NT_TEST(Places, WaysLeadAroundWallsAndThroughDoors) {
    Halls halls(kRooms, true);
    NT_REQUIRE(halls.ready);
    Place& place = halls.place;
    const Vec3 left = place.at(1, 1), right = place.at(7, 3), below = place.at(1, 5);
    NT_EXPECT(halls.walk(left, right) > distance(left, right) - 0.3f); // straight through the door
    NT_EXPECT(halls.walk(right, below) > distance(right, below));
    NT_EXPECT(place.sees(place.at(1, 1) + Vec3{0, 1.5f, 0}, place.at(3, 3) + Vec3{0, 1.5f, 0}));
    NT_EXPECT(!place.sees(place.at(3, 1) + Vec3{0, 1.5f, 0}, place.at(5, 1) + Vec3{0, 1.5f, 0}));
    NT_EXPECT(!place.sees(place.at(3, 2) + Vec3{0, 1.5f, 0}, place.at(5, 2) + Vec3{0, 1.5f, 0})); // the door is shut
    const Vec3 walker = place.at(3, 2) + Vec3{1.2f, 0, 0};
    for (u32 i = 0; i < 60; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&walker, 1), walker);
    NT_EXPECT(place.sees(place.at(3, 2) + Vec3{0, 1.5f, 0}, place.at(5, 2) + Vec3{0, 1.5f, 0}));
}

NT_TEST(Places, LockedDoorsAndNewWallsAreInTheWay) {
    Halls halls(kRooms, true);
    NT_REQUIRE(halls.ready);
    Place& place = halls.place;
    place.lock(4, 2, true);
    NT_EXPECT(halls.walk(place.at(1, 1), place.at(7, 3)) < 0.0f);
    place.lock(4, 2, false);
    NT_EXPECT(halls.walk(place.at(1, 1), place.at(7, 3)) > 0.0f);
    place.change(4, 1, placeCell("floor"));
    place.update(0.1f, {}, {});
    NT_EXPECT(place.sees(place.at(3, 1) + Vec3{0, 1.5f, 0}, place.at(5, 1) + Vec3{0, 1.5f, 0}));
    i32 x, y;
    place.cellAt(place.at(6, 5), x, y); // the water: beside it
    NT_EXPECT(place.open(x, y));
}

NT_TEST(Places, ThreeWalkThroughACorridorAndTwoThroughADoor) {
    Halls halls(kRooms, true);
    NT_REQUIRE(halls.ready);
    halls.engine.update(1.0 / 60.0);
    const auto free = [&](Vec3 at) {
        bool hit = false;
        halls.engine.physics().overlap(physics::Shape::makeCapsule(0.5f, 0.32f), physics::Pose{at + Vec3{0, 1.0f, 0}, {}}, [&](const physics::OverlapHit&) { hit = true; });
        return !hit;
    };
    const Vec3 corridor = halls.place.at(3, 4), door = halls.place.at(4, 2);
    for (i32 side = -1; side <= 1; ++side) NT_EXPECT(free(corridor + Vec3{static_cast<f32>(side), 0, 0}));
    NT_EXPECT(free(door + Vec3{0, 0, -0.5f}) && free(door + Vec3{0, 0, 0.5f}) && !free(door + Vec3{0, 0, 1.1f}));
}

NT_TEST(Places, BouldersStandInTheWayAndMarksDoNot) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    kit.frost(1.0f);
    PlacePlan plan;
    plan.resize(7, 5, false);
    for (u32 i = 0; i < 35; ++i) plan.set(i % 7, i / 7, placeCell(i / 7 == 2 && i % 7 != 5 ? "rock" : "snow"));
    Place place;
    place.build(engine, kit, things, plan);
    NT_EXPECT(!place.open(1, 2) && place.open(5, 2) && place.open(1, 1));
    NT_EXPECT(!place.sees(place.at(1, 1) + Vec3{0, 1, 0}, place.at(1, 3) + Vec3{0, 1, 0}));
    const Place::Mark marks[] = {{5, 2, 0x7DFF8A}, {1, 1, 0xFF4A3D}};
    place.mark(marks);
    NT_EXPECT(place.open(5, 2) && place.open(1, 1) && place.sees(place.at(5, 1) + Vec3{0, 1, 0}, place.at(5, 3) + Vec3{0, 1, 0}));
    place.mark({});
    place.clear();
    engine.shutdown();
}

NT_TEST(Places, RainFallsInStreaksAndSnowInFlakes) {
    NT_EXPECT(weatherOf(Falling::Rain).stretch > 0.0f && weatherOf(Falling::Snow).stretch == 0.0f);
    NT_EXPECT(!weatherOf(Falling::Nothing).enabled && weatherOf(Falling::Rain, 2.0f).rate > weatherOf(Falling::Rain).rate);
}

NT_TEST(Land, ChunksComeAndGoWithWhoeverTravels) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    LandTile tiles[kLandChunk * kLandChunk];
    u32 given = 0;
    const auto travel = [&](Vec3 at) {
        for (u32 i = 0; i < 12; ++i) {
            land.update(at, 0.1f);
            for (i32 x, y; land.asks(x, y); ++given) {
                for (LandTile& t : tiles) t = {}, t.biome = x < 0 ? Biome::Ocean : Biome::Grass, t.height = x < 0 ? u8(100) : u8(140);
                land.give(x, y, tiles);
            }
        }
    };
    travel({100, 0, 100});
    NT_EXPECT_EQ(given, 25u);
    NT_EXPECT(land.ready({100, 0, 100}) && !land.deep({100, 0, 100}) && land.deep({-100, 0, 100}));
    NT_EXPECT(land.height(100, 100) > 1.0f && land.height(-150, 100) < -3.0f);
    // No step where two chunks meet
    NT_EXPECT(abs(land.height(255.99f, 77.0f) - land.height(256.01f, 77.0f)) < 0.05f);
    Vec3 at;
    f32 yaw;
    NT_EXPECT(land.harbor({40, 0, 100}, at, yaw) && at.x < -16.0f);
    NT_EXPECT(land.landing(at, at) && at.x > 0.0f);
    travel({2100, 0, 100});
    NT_EXPECT(!land.ready({100, 0, 100}) && land.ready({2100, 0, 100}));
    // A mountain at the shore: nowhere too steep to walk
    Land steep;
    steep.create(engine, kit);
    for (u32 i = 0; i < 12; ++i) {
        steep.update({100, 0, 100}, 0.1f);
        for (i32 x, y; steep.asks(x, y);) {
            for (LandTile& t : tiles) t = {}, t.biome = x < 0 ? Biome::Ocean : Biome::Forest, t.height = x < 0 ? u8(100) : u8(255);
            steep.give(x, y, tiles);
        }
    }
    f32 steepest = 0.0f;
    for (f32 x = -20.0f; x < 160.0f; x += 1.0f) steepest = max(steepest, abs(steep.height(x + 1.0f, 100) - steep.height(x, 100)));
    NT_EXPECT(steepest < 1.0f && steep.height(150, 100) > 30.0f);
    steep.clear();
    land.clear();
    engine.shutdown();
}
