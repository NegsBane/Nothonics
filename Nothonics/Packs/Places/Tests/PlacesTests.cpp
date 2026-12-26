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

NT_TEST(Places, WhoeverArrivesOnAStairStandsOnItsSteps) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    PlacePlan plan;
    plan.resize(5, 4, true);
    for (u32 i = 0; i < 20; ++i) plan.set(i % 5, i / 5, placeCell(i / 5 == 0 ? "wall" : i == 7 ? "stairs_up" : "floor"));
    Place place;
    place.build(engine, kit, things, plan);
    const Vec3 stair = place.at(2, 1); // the wall is behind it, towards -z
    NT_EXPECT(place.floorAt(place.at(1, 1)) == 0.0f && place.floorAt(place.at(2, 2)) == 0.0f);
    f32 before = 2.0f;
    for (f32 z = -1.0f; z < 1.45f; z += 0.1f) { // down into the room
        const f32 high = place.floorAt(stair + Vec3{0, 0, z});
        NT_EXPECT(high <= before + 0.001f && high > 0.2f && high < 1.21f);
        before = high;
    }
    place.clear();
    engine.shutdown();
}

NT_TEST(Places, RainFallsInStreaksAndSnowInFlakes) {
    NT_EXPECT(weatherOf(Falling::Rain).stretch > 0.0f && weatherOf(Falling::Snow).stretch == 0.0f);
    NT_EXPECT(!weatherOf(Falling::Nothing).enabled && weatherOf(Falling::Rain, 2.0f).rate > weatherOf(Falling::Rain).rate);
}

NT_TEST(Land, TownsByTheSeaHaveAPierToWalkOn) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    LandTile tiles[kLandChunk * kLandChunk];
    const auto travel = [&](Vec3 at, u32 frames) {
        for (u32 i = 0; i < frames; ++i) {
            land.update(at, 1.0f / 60.0f);
            for (i32 x, y; land.asks(x, y);) {
                for (LandTile& t : tiles) t = {}, t.biome = x < 0 ? Biome::Ocean : Biome::Coast, t.height = x < 0 ? u8(100) : u8(134);
                if (x == 0 && y == 0) tiles[8 * kLandChunk + 2].cell = static_cast<u8>(placeCell("site_city"));
                land.give(x, y, tiles);
            }
            engine.update(1.0 / 60.0);
        }
    };
    travel({40, 0, 130}, 60);
    NT_REQUIRE(land.piers().size() == 1);
    const Land::Pier pier = land.piers()[0];
    NT_EXPECT(pier.x == 0 && pier.way == 6 && pier.end.x < -9.0f);
    // From the beach to the end of it, and no farther
    Character body;
    const f32 middle = body.desc.halfHeight + body.desc.radius;
    const Vec3 out = normalize(pier.end - pier.foot);
    const Vec3 start = pier.foot - out * 3.0f;
    const ecs::Entity walker = engine.world().create(LocalTransform{Transform::fromTranslation(land.on(start.x, start.z) + Vec3{0, middle + 0.1f, 0})}, body);
    const auto feet = [&] { return engine.world().get<LocalTransform>(walker)->value.translation - Vec3{0, middle, 0}; };
    for (u32 i = 0; i < 60 * 14; ++i) engine.world().getMut<Character>(walker)->velocity = out * 2.5f, engine.update(1.0 / 60.0);
    NT_EXPECT(abs(feet().x - pier.end.x) < 0.6f && abs(feet().y - pier.end.y) < 0.1f);
    for (u32 i = 0; i < 60 * 3; ++i) engine.world().getMut<Character>(walker)->velocity = Vec3{0, 0, 2.5f}, engine.update(1.0 / 60.0);
    NT_EXPECT(abs(feet().y - pier.end.y) < 0.1f);
    // It goes with its land
    travel({3000, 0, 130}, 80);
    NT_EXPECT(land.piers().size() == 0);
    land.clear();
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
    NT_EXPECT_EQ(given, 49u);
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

#if !NT_PLATFORM_WEB // there are no files
NT_TEST(Places, HousesOfCellsHaveARoofOverTheirRooms) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    constexpr const char* kTown[] = {",,,,,,,,,", ",HHHHH,,,", ",H...H,h,", ",H...H,h,", ",HHDHH,,,", ",,,,,,,,,"};
    PlacePlan plan;
    plan.resize(9, 6, false);
    for (u32 y = 0; y < 6; ++y) {
        for (u32 x = 0; x < 9; ++x) plan.set(x, y, placeCell(kTown[y][x] == 'H' ? "timber_wall" : kTown[y][x] == 'D' ? "door" : kTown[y][x] == 'h' ? "hedge" : kTown[y][x] == '.' ? "floor" : "grass"));
    }
    Place place;
    place.build(engine, kit, things, plan);
    NT_EXPECT(place.roofed(place.at(2, 2)) && place.roofed(place.at(4, 3)));
    NT_EXPECT(!place.roofed(place.at(0, 0)) && !place.roofed(place.at(6, 2)) && !place.roofed(place.at(3, 5)));
    // Hedges are in the way, and what is beside them is not
    NT_EXPECT(!place.open(7, 2) && !place.open(7, 3) && place.open(6, 2) && place.open(8, 3));
    place.clear();
    engine.shutdown();
}

NT_TEST(Land, WhoeverLeavesACampStandsBeforeIt) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    LandTile tiles[kLandChunk * kLandChunk];
    for (u32 i = 0; i < 12; ++i) {
        land.update({100, 0, 100}, 0.1f);
        for (i32 x, y; land.asks(x, y);) {
            for (LandTile& t : tiles) t = {}, t.biome = Biome::Grass, t.height = u8(140);
            if (x == 0 && y == 0) tiles[6 * kLandChunk + 6].cell = static_cast<u8>(placeCell("site_base"));
            land.give(x, y, tiles);
        }
    }
    const Vec3 camp = land.middle(6, 6);
    Vec3 at{};
    f32 yaw = 9.0f;
    NT_REQUIRE(land.before(camp, at, yaw));
    // In front of it, with room for a party, and still on its tile
    NT_EXPECT(yaw == 0.0f && at.z - camp.z > 3.0f && at.z - camp.z < 0.5f * kTile && abs(at.x - camp.x) < 0.01f);
    Vec3 again{};
    NT_EXPECT(land.before(at, again, yaw) && distance(again, at) < 0.01f); // the same place when asked from there
    NT_EXPECT(!land.before(land.middle(9, 9), again, yaw)); // nothing stands there
    engine.shutdown();
}

NT_TEST(Places, WholeHousesStandInTowns) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(engine.initialize(nullptr) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    PlacePlan plan;
    plan.resize(16, 14, false);
    for (u8& c : plan.cells) c = static_cast<u8>(placeCell("grass"));
    const u32 house = packs::models::findKind("Buildings/House"), tavern = packs::models::findKind("Buildings/Tavern");
    plan.homes.push({.kind = house, .x = 2, .y = 2, .w = 3, .h = 3, .door = 0, .luck = 5});
    plan.homes.push({.kind = house, .x = 8, .y = 6, .w = 3, .h = 4, .door = 1, .luck = 9});
    plan.homes.push({.kind = tavern, .x = 12, .y = 1, .w = 3, .h = 3, .door = 0, .luck = 1}); // does not fit
    Place place;
    place.build(engine, kit, things, plan);
    NT_REQUIRE(place.homes().count() == 2);
    const Vec3 street = place.at(6, 12);
    const auto settle = [&](Vec3 seen) {
        for (u32 i = 0; i < 6; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&seen, 1), seen), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
    };
    settle(street);
    NT_EXPECT(!place.open(3, 3) && !place.open(9, 8) && place.open(6, 3) && place.open(13, 2));
    for (u32 home = 0; home < 2; ++home) {
        NT_REQUIRE(place.homes().ready(home));
        // In front of its door it is free, and one gets in from there, and out again
        const Vec3 gate = place.homes().gate(home), room = place.at(home ? 9 : 3, home ? 7 : 3);
        NT_EXPECT(place.open(static_cast<i32>(floor(gate.x / kCell)), static_cast<i32>(floor(gate.z / kCell))));
        const f32 floor = place.floorAt(room + Vec3{0, 0.2f, 0});
        for (u32 turn = 0; turn < 2; ++turn) {
            const bool in = turn == 0;
            Vec3 at = in ? street : Vec3{room.x, floor, room.z};
            const Vec3 to = in ? Vec3{room.x, floor, room.z} : street;
            f32 far = 0.0f;
            for (u32 i = 0; i < 3000 && length(Vec3{to.x - at.x, 0, to.z - at.z}) > 0.5f; ++i) {
                const Vec3 next = place.way(1, at, to) - at, way{next.x, 0, next.z};
                if (length(way) < 1e-3f) break;
                at = at + way * (min(0.05f, length(way)) / length(way)), far += 0.05f;
                at.y = place.floorAt(at);
            }
            NT_EXPECT(length(Vec3{to.x - at.x, 0, to.z - at.z}) <= 0.5f && far > distance(street, room) - 1.0f);
        }
        NT_EXPECT(!place.sees(street + Vec3{0, 1.6f, 0}, room + Vec3{0, 1.6f, 0}) || home == 1);
    }
    // Who builds where one stands takes it away
    place.change(3, 3, placeCell("wall"));
    NT_EXPECT(place.open(2, 2) && !place.open(3, 3));
    settle(street);
    place.clear();
    kit.library.clear();
    engine.shutdown();
}

NT_TEST(Places, PlansAreShownWithoutABodyAndWhatIsTakenAwayGoesByItself) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(engine.initialize(nullptr) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    PlacePlan plan;
    plan.resize(8, 6, false);
    for (u8& c : plan.cells) c = static_cast<u8>(placeCell("grass"));
    plan.set(2, 2, placeCell("tree")), plan.set(4, 2, placeCell("workbench"));
    Place place;
    place.build(engine, kit, things, plan);
    const Vec3 seen = place.at(1, 4);
    const auto settle = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&seen, 1), seen), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
    };
    const auto bodies = [&] {
        u32 count = 0;
        engine.world().query(ecs::QueryDesc().read<Collider>()).each<const Collider>([&](Entity, const Collider&) { ++count; });
        return count;
    };
    settle(6);
    // Plans of a bench, a wall and a floor, a bar over the tree that is being felled, and a frame alone
    const u32 before = bodies(), entities = engine.world().entityCount();
    const Place::Mark marks[] = {{5, 4, 0x7DFF8A, placeCell("workbench")}, {6, 4, 0x7AB8FF, placeCell("timber_wall")}, {6, 3, 0x7AB8FF, placeCell("cobbles")}, {2, 2, 0xFFD27A, 0, 0.4f}, {1, 1, 0xFF4A3D}};
    place.mark(marks);
    settle(2);
    NT_EXPECT_EQ(place.shown(), 4u);
    NT_EXPECT_EQ(bodies(), before);
    NT_EXPECT(engine.world().entityCount() > entities);
    NT_EXPECT(place.open(5, 4) && place.open(6, 4) && place.plan().at(5, 4) == placeCell("grass"));
    NT_EXPECT(place.sees(place.at(5, 5) + Vec3{0, 1, 0}, place.at(5, 3) + Vec3{0, 1, 0}));
    // The same marks again keep what they show, and fewer take the rest away
    place.mark(marks);
    NT_EXPECT_EQ(place.shown(), 4u);
    const Place::Mark fewer[] = {{2, 2, 0xFFD27A, 0, 0.9f}};
    place.mark(fewer);
    NT_EXPECT_EQ(place.shown(), 1u);
    place.mark({});
    settle(1);
    NT_EXPECT_EQ(place.shown(), 0u);
    NT_EXPECT_EQ(engine.world().entityCount(), entities);
    // The tree is felled: its cell is free at once, and the tree itself is gone a moment later
    place.change(2, 2, placeCell("grass"));
    NT_EXPECT(place.open(2, 2));
    NT_EXPECT_EQ(place.leaving(), 1u);
    settle(30);
    NT_EXPECT_EQ(place.leaving(), 1u);
    settle(80);
    NT_EXPECT_EQ(place.leaving(), 0u);
    // A bench that is taken down sinks, and does not take as long
    place.change(4, 2, placeCell("grass"));
    NT_EXPECT(place.leaving() >= 1u && place.open(4, 2));
    settle(45);
    NT_EXPECT_EQ(place.leaving(), 0u);
    place.clear();
    kit.library.clear();
    engine.shutdown();
}
#endif
