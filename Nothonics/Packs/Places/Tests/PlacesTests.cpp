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

NT_TEST(Places, TheLandAroundATownBeginsWhereItsCellsEnd) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    // A town on sand with a tree, and a rim of nothing as maps have it beyond their gates
    constexpr const char* kTown[] = {"      ", " ssss ", " sTss ", " ssss ", "      "};
    PlacePlan plan;
    plan.resize(6, 5, false);
    for (u32 y = 0; y < 5; ++y) {
        for (u32 x = 0; x < 6; ++x) plan.set(x, y, placeCell(kTown[y][x] == 's' ? "sand" : kTown[y][x] == 'T' ? "tree" : "void"));
    }
    Place place;
    const Ground kinds[] = {Ground::Grass, Ground::Sand, Ground::Snow, Ground::Dirt, Ground::Gravel, Ground::Water};
    for (const Ground around : kinds) {
        plan.around = around;
        place.build(engine, kit, things, plan);
        for (i32 y = -2; y < 7; ++y) {
            for (i32 x = -2; x < 8; ++x) {
                const bool town = x >= 1 && x <= 4 && y >= 1 && y <= 3, tree = x == 2 && y == 2;
                // No cell is without a ground: the rim looks like the land beyond the plan, and the tree stands in the sand
                NT_EXPECT(place.groundOn(x, y) == (!town ? around : tree && around == Ground::Snow ? Ground::Snow : Ground::Sand));
            }
        }
        NT_EXPECT(!place.open(0, 0) && place.open(1, 1)); // nobody is sent there, all the same
    }
    // Around water a wall that nobody sees keeps people on the land, as it does before cells of water
    physics::QueryFilter barriers;
    barriers.layers = Place::kBarrierLayer;
    engine.update(1.0 / 60.0);
    const auto held = [&](Vec3 at) {
        bool hit = false;
        engine.physics().overlap(physics::Shape::makeSphere(0.3f), physics::Pose{at + Vec3{0, 1.0f, 0}, {}}, [&](const physics::OverlapHit&) { hit = true; }, barriers);
        return hit;
    };
    NT_EXPECT(held(place.at(0, 2)) && !held(place.at(1, 2)));
    // Under the earth nothing is nothing
    plan.inside = true;
    place.build(engine, kit, things, plan);
    NT_EXPECT(place.groundOn(0, 0) == Ground::Count && place.groundOn(1, 1) == Ground::Sand);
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
    // The ceiling is solid from wall to wall (thin walls stand in the middle of their cells): a camera stays below its beams
    engine.update(1.0 / 60.0);
    const f32 below = place.tall() - 0.2f - 0.19f;
    const Vec3 head = place.at(3, 3) + Vec3{0, 1.6f, 0}, corner = place.at(2, 2) + Vec3{-2.0f, 1.6f, -2.0f}, street = place.at(6, 3) + Vec3{0, 1.6f, 0};
    NT_EXPECT(head.y + 4.0f * engine.cameraBlocked(head, head + Vec3{0, 4.0f, 0}, 0.2f) < below);
    NT_EXPECT(corner.y + 4.0f * engine.cameraBlocked(corner, corner + Vec3{0, 4.0f, 0}, 0.2f) < below);
    NT_EXPECT_EQ(engine.cameraBlocked(street, street + Vec3{0, 4.0f, 0}, 0.2f), 1.0f); // and under the sky nothing is in its way
    // Behind somebody in the room it looks down more and more steeply: it comes nearer to them, and never jumps
    gameplay::FollowCamera camera;
    camera.distance = 3.4f, camera.pivot = {0, 1.5f, 0}, camera.angles.yaw = kHalfPi;
    const Vec3 feet = place.at(3, 3);
    camera.jump(feet);
    Vec3 before = camera.pose().position;
    f32 highest = 0.0f, step = 0.0f;
    for (u32 i = 0; i < 260; ++i) {
        camera.rotate({0, -0.005f});
        camera.update(1.0f / 60.0f, feet, [&](Vec3 from, Vec3 to, f32 radius) { return engine.cameraBlocked(from, to, radius); });
        const Vec3 at = camera.pose().position;
        step = max(step, distance(at, before)), highest = max(highest, at.y), before = at;
    }
    NT_EXPECT(camera.angles.pitch < -1.25f && highest < below && highest > 2.4f && step < 0.05f);
    NT_EXPECT(distance(before, feet + camera.pivot) < 2.0f && distance(before, feet + camera.pivot) > 0.8f);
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

NT_TEST(Places, AChestThatIsOpenedLiftsItsLidAndStaysOpen) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(engine.initialize(nullptr) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    // Three chests along a wall: one to open, one that was found open, and one that somebody smashes first
    constexpr const char* kRoom[] = {"#######", "#c.o.c#", "#.....#", "#######"};
    PlacePlan plan;
    plan.resize(7, 4, true);
    for (u32 y = 0; y < 4; ++y) {
        for (u32 x = 0; x < 7; ++x) plan.set(x, y, placeCell(kRoom[y][x] == '#' ? "wall" : kRoom[y][x] == 'c' ? "chest" : kRoom[y][x] == 'o' ? "open_chest" : "floor"));
    }
    Place place;
    place.build(engine, kit, things, plan);
    const Vec3 seen = place.at(3, 2);
    const auto settle = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&seen, 1), seen), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
    };
    // The chest that stands on a cell, if it is still one thing
    const auto chestAt = [&](i32 x) {
        Entity found;
        engine.world().query(ecs::QueryDesc().read<Breakable>().read<LocalTransform>()).each<const LocalTransform>([&](Entity entity, const LocalTransform& at) {
            if (things.kindOf(entity) == packs::medieval::Kind::Chest && abs(at.value.translation.x - place.at(x, 1).x) < 1.0f) found = entity;
        });
        return found;
    };
    settle(4);
    if (things.waiting()) NT_SKIP("the models are not here");
    NT_REQUIRE(!chestAt(1).isNull() && !chestAt(3).isNull() && !chestAt(5).isNull());
    NT_EXPECT(!things.opened(chestAt(1)) && things.opened(chestAt(3)) && !things.opened(chestAt(5)));
    NT_EXPECT(!place.open(1, 1) && !place.open(3, 1)); // open or shut, it stands in the way
    // Opened: the same chest, with its lid on the way up, and up after half a second
    const Entity chest = chestAt(1);
    const f32 shut = engine.world().get<Breakable>(chest)->model->data().bounds().max.y;
    place.change(1, 1, placeCell("open_chest"));
    NT_EXPECT(place.plan().at(1, 1) == placeCell("open_chest") && chestAt(1) == chest && things.opened(chest) && things.lifted(chest) == 0.0f);
    settle(10);
    NT_EXPECT(things.lifted(chest) > 0.1f && things.lifted(chest) < 0.9f);
    settle(30);
    NT_EXPECT(chestAt(1) == chest && things.lifted(chest) == 1.0f && engine.world().get<Breakable>(chest)->model->data().bounds().max.y > shut + 0.2f);
    NT_EXPECT(engine.destructibleOf(chest) && engine.destructibleOf(chest)->groupCount() == 1); // one thing, as it stands open
    // It is still open when its part of the place is made anew
    place.change(2, 2, placeCell("table"));
    settle(4);
    NT_EXPECT(!chestAt(1).isNull() && chestAt(1) != chest && things.opened(chestAt(1)) && things.opened(chestAt(3)));
    // One that was smashed has no lid to lift: its cell is told all the same
    engine.destructibleOf(chestAt(5))->shatter();
    settle(2);
    const Entity broken = chestAt(5);
    place.change(5, 1, placeCell("open_chest"));
    NT_EXPECT(place.plan().at(5, 1) == placeCell("open_chest") && !things.opened(broken) && engine.destructibleOf(broken)->groupCount() > 3);
    place.clear();
    kit.library.clear();
    engine.shutdown();
}
namespace {
// A town or a dungeon from letters: '#' wall, 'H' timber wall, 'W' wall with a torch, 'D' door, 'I' iron door, '.' floor, ',' grass, 'l' lever, 'q' pulled lever
PlacePlan planOf(Span<const char* const> rows, bool inside, u32 seed) {
    PlacePlan plan;
    plan.resize(static_cast<u32>(StringView(rows[0]).size()), rows.size(), inside);
    plan.seed = seed;
    for (u32 y = 0; y < plan.height; ++y) {
        for (u32 x = 0; x < plan.width; ++x) {
            const char c = rows[y][x];
            plan.set(x, y, placeCell(c == '#' ? "wall" : c == 'H' ? "timber_wall" : c == 'W' ? "wall_torch" : c == 'D' ? "door" : c == 'I' ? "iron_door" : c == ',' ? "grass" : c == 'l' ? "lever" : c == 'q' ? "pulled_lever" : "floor"));
        }
    }
    return plan;
}
// Two rooms that share a wall, a house of timber, one behind an iron door, a small one, and a wall that stands alone
constexpr const char* kStreet[] = {",,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,", ",###########,,HHHHHHHHH,,###########,,#####,,,,,,", ",#....#....#,,H.......H,,#.........#,,#...#,,,,,,", ",#....#....#,,H.......H,,#.........#,,#...#,,,,,,",
                                  ",#....#....#,,H.......H,,#.........#,,#...#,,,,,,", ",###D####D##,,HHHHDHHHH,,#####I#####,,##D##,,,,,,", ",,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,", ",,##########,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,", ",,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,"};
} // namespace

NT_TEST(Places, RoofsOfHousesAreThickAtTheirEdge) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    // Whatever a roof is covered with has a thickness, and its cut side is seen: thatch lies thicker and steeper than tiles
    f32 thickest = 0.0f, thinnest = 1.0f;
    for (u32 luck = 0; luck < 5; ++luck) {
        const PlaceKit::Roofing look = kit.roofing(luck);
        NT_EXPECT(look.edgeHigh >= 0.05f && look.thick > look.edgeHigh && look.pitch >= 0.45f && look.pitch <= 0.8f);
        thickest = max(thickest, look.thick), thinnest = min(thinnest, look.thick);
    }
    NT_EXPECT(thickest > 2.0f * thinnest);
    Place place;
    f32 least = 1.0f, most = 0.0f;
    for (u32 seed = 1; seed <= 6; ++seed) {
        place.build(engine, kit, things, planOf(kStreet, false, seed));
        // Every house has a roof with an edge to see, a hand high at the least: a board and the covering over it. The street has none
        const Vec3 rooms[] = {place.at(3, 3), place.at(8, 3), place.at(17, 3), place.at(30, 3), place.at(40, 3)};
        for (const Vec3& room : rooms) NT_EXPECT(place.roofed(room) && place.roofEdge(room) > 0.14f && place.roofEdge(room) < 0.5f), least = min(least, place.roofEdge(room)), most = max(most, place.roofEdge(room));
        NT_EXPECT(!place.roofed(place.at(5, 6)) && place.roofEdge(place.at(5, 6)) == 0.0f && place.roofEdge(place.at(5, 8)) == 0.0f);
        NT_EXPECT_EQ(place.roofEdge(place.at(3, 3)), place.roofEdge(place.at(8, 3))); // two rooms of one house: one roof, of one covering
    }
    NT_EXPECT(most > least + 0.1f); // thatch was among them, and slate or tiles
    place.clear();
    engine.shutdown();
}

NT_TEST(Places, AllWindowsAndDoorsOfAHouseAreOfOneMake) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    // The house of a window: that of the room on one side of its wall. A door: that of a room beside it
    const auto houseOf = [&](const Place::Opening& o) {
        const u32 around[] = {place.houseAt(o.x, o.y - 1), place.houseAt(o.x, o.y + 1), place.houseAt(o.x - 1, o.y), place.houseAt(o.x + 1, o.y)};
        u32 house = 0;
        for (const u32 a : around) house = max(house, a);
        return house;
    };
    u32 makes = 0, windows = 0; // which windows were seen in walls of stone, as bits
    for (u32 seed = 1; seed <= 8; ++seed) {
        place.build(engine, kit, things, planOf(kStreet, false, seed));
        // Rooms that share a wall are one house; houses that stand apart are not
        const u32 twin = place.houseAt(3, 3), timber = place.houseAt(17, 3), vault = place.houseAt(30, 3), small = place.houseAt(40, 3);
        NT_EXPECT(twin != 0 && place.houseAt(8, 3) == twin && timber != 0 && vault != 0 && small != 0);
        NT_EXPECT(twin != timber && timber != vault && vault != small && twin != vault);
        NT_EXPECT(place.houseAt(5, 6) == 0 && place.houseAt(1, 1) == 0); // the street, and a wall
        const Array<Place::Opening> made = place.openings();
        u32 doors = 0;
        for (const Place::Opening& o : made) {
            const u32 house = houseOf(o);
            NT_EXPECT(house != 0); // no window in a wall that stands alone, and none between two rooms
            NT_EXPECT(o.door || !(place.houseAt(o.x - 1, o.y) && place.houseAt(o.x + 1, o.y)));
            NT_EXPECT(o.door || o.y != 7);
            for (const Place::Opening& other : made) { // all of one house are alike
                if (houseOf(other) == house && other.door == o.door && other.kind == o.kind) NT_EXPECT(other.version == o.version && other.luck == o.luck);
            }
            doors += o.door;
            if (o.door) continue;
            ++windows;
            // They fit the wall: timber or painted in a wall of timber, and bars where the door is of iron
            if (house == timber) NT_EXPECT(o.version == 1 || o.version == 5);
            else if (house == vault) NT_EXPECT_EQ(o.version, 4u);
            else NT_EXPECT(o.version >= 1 && o.version <= 3), makes |= 1u << o.version;
        }
        NT_EXPECT_EQ(doors, 5u);
        // Another house has other colors, and the same plan gives the same again
        const auto luckOf = [&](i32 x, i32 y) {
            for (const Place::Opening& o : made) {
                if (o.door && o.x == x && o.y == y) return o.luck;
            }
            return 0u;
        };
        NT_EXPECT(luckOf(4, 5) == luckOf(9, 5) && luckOf(4, 5) != luckOf(17, 5) && luckOf(17, 5) != luckOf(40, 5) && luckOf(4, 5) != luckOf(40, 5));
        place.build(engine, kit, things, planOf(kStreet, false, seed));
        NT_REQUIRE(place.openings().size() == made.size());
        for (u32 i = 0; i < made.size(); ++i) NT_EXPECT(made[i].x == place.openings()[i].x && made[i].y == place.openings()[i].y && made[i].kind == place.openings()[i].kind && made[i].version == place.openings()[i].version && made[i].luck == place.openings()[i].luck);
    }
    NT_EXPECT(windows > 40);
    NT_EXPECT(makes == (2u | 4u | 8u)); // and over many towns houses of stone have all three kinds
    // Under the earth all doors of a place are of one make
    constexpr const char* kHalls[] = {"###########", "#...D...D.#", "#...#...#.#", "#####D#####", "#.........#", "###########"};
    place.build(engine, kit, things, planOf(kHalls, true, 5));
    NT_REQUIRE(place.openings().size() == 3);
    NT_EXPECT(place.openings()[0].version == place.openings()[2].version && place.openings()[0].luck == place.openings()[1].luck && place.openings()[1].version == place.openings()[2].version);
    place.clear();
    engine.shutdown();
}

NT_TEST(Places, LeversHangOnWallsOrStandOnTheFloorAndStayPulled) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    // One at a wall, one in the open, and one that somebody pulled before
    constexpr const char* kHall[] = {"#########", "#l......#", "#.......#", "#...l...#", "#......q#", "#.......#", "#########"};
    Place place;
    place.build(engine, kit, things, planOf(kHall, true, 3));
    const Vec3 seen = place.at(2, 2);
    const auto settle = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&seen, 1), seen), engine.update(1.0 / 60.0);
    };
    settle(2);
    NT_REQUIRE(!place.leverOn(1, 1).isNull() && !place.leverOn(4, 3).isNull() && !place.leverOn(7, 4).isNull() && place.leverOn(2, 2).isNull());
    const Transform wall = engine.world().get<LocalTransform>(place.leverOn(1, 1))->value, open = engine.world().get<LocalTransform>(place.leverOn(4, 3))->value;
    // At a wall: on its face, at the height of a hand, upright, looking into the room
    NT_EXPECT(abs(wall.translation.y - 1.15f) < 0.01f && abs(wall.translation.z - 3.0f) < 0.01f && abs(wall.translation.x - place.at(1, 1).x) < 0.01f);
    NT_EXPECT(wall.rotation.rotate({0, 1, 0}).y > 0.999f && wall.rotation.rotate({0, 0, 1}).z > 0.999f);
    // In the open: on the floor, upright on its foot. People walk past either of them
    NT_EXPECT(distance(open.translation, place.at(4, 3)) < 0.01f && open.rotation.rotate({0, 1, 0}).y > 0.999f);
    NT_EXPECT(place.open(1, 1) && place.open(4, 3));
    NT_EXPECT(place.pulled(1, 1) == 0.0f && place.pulled(4, 3) == 0.0f && place.pulled(7, 4) == 1.0f && place.pulled(2, 2) < 0.0f);
    // Pulled: the same lever, with its handle on the way over, and over for good after a third of a second
    const Entity lever = place.leverOn(4, 3);
    place.change(4, 3, placeCell("pulled_lever"));
    NT_EXPECT(place.plan().at(4, 3) == placeCell("pulled_lever") && place.leverOn(4, 3) == lever && place.pulled(4, 3) == 0.0f);
    settle(10);
    NT_EXPECT(place.pulled(4, 3) > 0.2f && place.pulled(4, 3) < 0.8f);
    settle(30);
    NT_EXPECT(place.pulled(4, 3) == 1.0f && place.leverOn(4, 3) == lever && place.pulled(1, 1) == 0.0f);
    settle(60);
    NT_EXPECT(place.pulled(4, 3) == 1.0f);
    // It is still pulled when its part of the place is made anew
    place.change(2, 2, placeCell("table"));
    settle(4);
    NT_EXPECT(!place.leverOn(4, 3).isNull() && place.pulled(4, 3) == 1.0f && place.pulled(7, 4) == 1.0f && place.pulled(1, 1) == 0.0f);
    place.clear();
    kit.library.clear();
    engine.shutdown();
}
// A hearth in a house of cells burns under its roof: a wisp of smoke in its hood, and a chimney on the roof over it where
// the smoke comes out. A fire under the earth makes no plume either, and one in the street keeps its own.
NT_TEST(Places, HearthsSmokeThroughAChimneyOnTheRoof) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    constexpr const char* kTown[] = {",,,,,,,,,", ",HHHHH,,,", ",H.e.H,f,", ",H...H,,,", ",HHDHH,,,", ",,,,,,,,,"};
    const auto build = [&](Place& place, bool inside) {
        PlacePlan plan;
        plan.resize(9, 6, inside);
        for (u32 y = 0; y < 6; ++y) {
            for (u32 x = 0; x < 9; ++x) plan.set(x, y, placeCell(kTown[y][x] == 'H' ? (inside ? "wall" : "timber_wall") : kTown[y][x] == 'D' ? "door" : kTown[y][x] == 'e' ? "hearth" : kTown[y][x] == 'f' ? "campfire" : kTown[y][x] == '.' || inside ? "floor" : "grass"));
        }
        place.build(engine, kit, things, plan);
        const Vec3 seen = place.at(3, 3);
        for (u32 i = 0; i < 6; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&seen, 1), seen), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
    };
    Place town;
    build(town, false);
    NT_EXPECT(town.roofed(town.at(3, 2)) && !town.roofed(town.at(7, 2)));
    // The chimney and the campfire in the street; the hearth's wisp; the campfire as in the open, the hearth as under a roof
    packs::models::ModelLibrary::Lit lit = kit.library.lit();
    NT_EXPECT(lit.plumes == 2 && lit.wisps == 1 && lit.open == 1 && lit.roofed == 1);
    // The chimney stands on the roof behind the hearth, with its top well over it
    u32 chimneys = 0;
    ecs::Query all = engine.world().query(ecs::QueryDesc().read<ModelAsset>().read<LocalTransform>());
    all.each<const ModelAsset, const LocalTransform>([&](Entity, const ModelAsset& model, const LocalTransform& at) {
        if (model.model.path().find("Buildings/Chimney") == StringView::kNotFound) return;
        ++chimneys;
        const Vec3 p = at.value.translation;
        NT_EXPECT(p.y > town.tall() - 0.9f && p.y < town.tall() + 2.5f && abs(p.x - town.at(3, 2).x) < 0.1f && p.z < town.at(3, 2).z - 1.0f && p.z > town.at(3, 1).z - 0.5f);
    });
    NT_EXPECT_EQ(chimneys, 1u);
    town.clear();
    // Under the earth: both under a ceiling, and nothing rises
    Place cellar;
    build(cellar, true);
    lit = kit.library.lit();
    NT_EXPECT(lit.plumes == 2 && lit.wisps == 3 && lit.open == 1 && lit.roofed == 3);
    cellar.clear();
    kit.library.clear();
    engine.shutdown();
}

NT_TEST(Places, AWallWithATorchHasOneOnItsFace) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    // The torch that hangs there, looking that way: its fire is a head high, and its light casts no shadows
    const auto torchAt = [&](Vec3 where, Vec3 looks) {
        u32 found = 0;
        engine.world().query(ecs::QueryDesc().read<LocalTransform>()).each<const LocalTransform>([&](Entity entity, const LocalTransform& at) {
            if (things.kindOf(entity) != packs::medieval::Kind::Torch || distance(at.value.translation, where) > 0.02f) return;
            const Smashable* const thing = engine.world().get<Smashable>(entity);
            const LightSource* const light = thing && !thing->light.isNull() ? engine.world().get<LightSource>(thing->light) : nullptr;
            found += dot(at.value.rotation.rotate({0, 0, 1}), looks) > 0.999f && light && !light->light.castShadows && light->light.intensity > 0.0f;
        });
        return found;
    };
    // Under the earth: on the face of the block, towards the corridor. (No other torch is near: with this seed they hang elsewhere)
    constexpr const char* kCorridor[] = {"###W###", "#.....#", "###W###"};
    place.build(engine, kit, things, planOf(kCorridor, true, 2));
    NT_EXPECT_EQ(torchAt(place.at(3, 0) + Vec3{0, 1.75f, 0.5f * kCell}, {0, 0, 1}), 1u);
    NT_EXPECT_EQ(torchAt(place.at(3, 2) + Vec3{0, 1.75f, -0.5f * kCell}, {0, 0, -1}), 1u);
    NT_EXPECT(place.torches() >= 2 && !place.open(3, 0));
    // Under the sky: in the wall of a house it hangs in the room, and on a wall that stands alone on its first free side
    constexpr const char* kTown[] = {",,,,,,,,,,,,", ",HHWHH,,,,,,", ",H...H,,#W#,", ",H...W,,,,,,", ",HHDHH,,,,,,", ",,,,,,,,,,,,"};
    place.build(engine, kit, things, planOf(kTown, false, 2));
    NT_EXPECT_EQ(place.torches(), 3u);
    NT_EXPECT_EQ(torchAt(place.at(3, 1) + Vec3{0, 1.75f, 0.25f}, {0, 0, 1}), 1u);
    NT_EXPECT_EQ(torchAt(place.at(5, 3) + Vec3{-0.25f, 1.75f, 0}, {-1, 0, 0}), 1u);
    NT_EXPECT_EQ(torchAt(place.at(9, 2) + Vec3{0, 1.75f, -0.25f}, {0, 0, -1}), 1u);
    // And a wall with a torch has no window beside it in the same cell
    for (const Place::Opening& o : place.openings()) NT_EXPECT(o.door || place.plan().at(o.x, o.y) != placeCell("wall_torch"));
    place.clear();
    kit.library.clear();
    engine.shutdown();
}
#endif
