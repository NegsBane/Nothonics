#include <Nothonics/Packs/Places/Cover.h>
#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Packs/Places/Pond.h>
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
    NT_EXPECT(sameThing(placeCell("chest"), placeCell("open_chest")) && sameThing(placeCell("lever"), placeCell("pulled_lever")) && !sameThing(placeCell("floor"), placeCell("chest")));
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

// Its part of the place was made anew while it was locked, as when a chest beside it is opened: what stood in the way must go with the lock
NT_TEST(Places, ADoorThatIsForcedLetsPeopleThrough) {
    Halls halls(kRooms, true);
    NT_REQUIRE(halls.ready);
    Place& place = halls.place;
    const Vec3 walker = place.at(3, 2) + Vec3{1.2f, 0, 0}, chest = place.at(3, 2) + Vec3{0, 1.0f, 0};
    const auto through = [&] {
        for (u32 i = 0; i < 60; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&walker, 1), walker), halls.engine.update(1.0 / 60.0);
        physics::RayHit hit;
        return !halls.engine.physics().raycast(chest, {1, 0, 0}, 2.0f * kCell, hit);
    };
    place.lock(4, 2, true);
    NT_EXPECT(!through());
    place.change(3, 3, placeCell("table"));
    place.update(0.1f, {}, {});
    place.change(3, 3, placeCell("floor"));
    NT_EXPECT(!through());
    place.lock(4, 2, false);
    NT_EXPECT(through());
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
    NT_EXPECT(weatherOf(Falling::Snow).nearFade > 1.0f); // no flake right before the eye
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

// It stands on a bank in the open sea: a ship lies off that bank, and whoever sails is put ashore at its gate
NT_TEST(Land, ATownInTheSeaIsLeftAndReachedByShip) {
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
            for (LandTile& t : tiles) t = {}, t.biome = Biome::Ocean, t.height = u8(100);
            if (x == 0 && y == 0) tiles[6 * kLandChunk + 6].cell = static_cast<u8>(placeCell("site_city"));
            land.give(x, y, tiles);
        }
    }
    const Vec3 town = land.middle(6, 6);
    Vec3 at, gate;
    f32 yaw;
    NT_REQUIRE(land.harbor(town, at, yaw));
    NT_EXPECT(max(abs(at.x - town.x), abs(at.z - town.z)) > 1.5f * kTile && !land.tile(static_cast<i32>(at.x / kTile), static_cast<i32>(at.z / kTile))->cell);
    // The bow points away from the bank
    NT_EXPECT(dot(Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -1}), at - town) > -1.0f);
    NT_REQUIRE(land.landing(at, gate));
    NT_EXPECT(land.before(town, at, yaw) && distance(gate, at) < 0.01f);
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
    NT_EXPECT(chestAt(1) == chest && things.opened(chestAt(1)) && things.opened(chestAt(3)));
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
            plan.set(x, y, placeCell(c == '#' ? "wall" : c == 'H' ? "timber_wall" : c == 'W' ? "wall_torch" : c == 'D' ? "door" : c == 'I' ? "iron_door" : c == ',' ? "grass" : c == 'l' ? "lever" : c == 'q' ? "pulled_lever" : c == 'E' ? "exit" : c == 'T' ? "tree" : c == 'P' ? "planks" : c == 'd' ? "dirt" : c == '*' ? "snow" : c == 'm' ? "mist" : c == 'M' ? "masonry" : c == ' ' ? "void" : "floor"));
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

// A house that somebody broke into stays the house it was: its roof, its windows and their colors, whether it happens before
// one's eyes or one comes back later. The wall goes on above the hole. So it is with a doorway that has no door
NT_TEST(Places, AHouseWithAHoleInItsWallKeepsItsRoofAndItsWindows) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    struct Hole {
        u32 x, y;
        i32 roomX, roomY;
    };
    // In the twin house, in its corner room, in the one of timber, in the vault, and in the small one
    constexpr Hole kHoles[] = {{3, 1, 3, 3}, {1, 3, 2, 3}, {18, 1, 17, 3}, {25, 3, 30, 3}, {42, 3, 40, 3}};
    constexpr const char* kLeft[] = {"rubble", "grass", "floor"};
    const auto same = [](const Array<Place::Opening>& before, const Array<Place::Opening>& after, u32 x, u32 y) { // all but one on that cell
        u32 kept = 0, were = 0;
        for (const Place::Opening& a : before) {
            if (a.x == static_cast<i32>(x) && a.y == static_cast<i32>(y)) continue;
            ++were;
            for (const Place::Opening& b : after) kept += a.x == b.x && a.y == b.y && a.kind == b.kind && a.version == b.version && a.luck == b.luck && a.door == b.door;
        }
        return kept == were && after.size() == were;
    };
    const auto settle = [&] {
        for (u32 i = 0; i < 30; ++i) place.update(0.1f, {}, place.at(5, 6));
    };
    for (u32 seed = 1; seed <= 4; ++seed) {
        for (const Hole& hole : kHoles) {
            PlacePlan plan = planOf(kStreet, false, seed);
            place.build(engine, kit, things, plan);
            settle();
            const Array<Place::Opening> made = place.openings();
            const f32 edge = place.roofEdge(place.at(hole.roomX, hole.roomY));
            NT_REQUIRE(edge > 0.0f && whatIs(plan.at(static_cast<i32>(hole.x), static_cast<i32>(hole.y))) == What::Wall);
            place.change(hole.x, hole.y, placeCell("rubble"));
            settle();
            NT_EXPECT(same(made, place.openings(), hole.x, hole.y));
            NT_EXPECT(place.roofed(place.at(hole.roomX, hole.roomY)) && place.roofEdge(place.at(hole.roomX, hole.roomY)) == edge);
            NT_EXPECT(place.open(static_cast<i32>(hole.x), static_cast<i32>(hole.y)) && place.houseAt(5, 6) == 0);
            // Whoever comes back finds it like that, also where the wall was taken down and the ground is bare
            for (const char* const left : kLeft) {
                plan.set(hole.x, hole.y, placeCell(left));
                place.build(engine, kit, things, plan);
                settle();
                NT_EXPECT(same(made, place.openings(), hole.x, hole.y) && place.roofEdge(place.at(hole.roomX, hole.roomY)) == edge);
            }
            // The wall is mended
            place.change(hole.x, hole.y, planOf(kStreet, false, seed).at(static_cast<i32>(hole.x), static_cast<i32>(hole.y)));
            settle();
            NT_EXPECT(place.openings().size() == made.size() && place.roofEdge(place.at(hole.roomX, hole.roomY)) == edge);
        }
        // Where half of the walls are gone nothing carries a roof
        PlacePlan plan = planOf(kStreet, false, seed);
        for (u32 x = 38; x <= 42; ++x) plan.set(x, 1, placeCell("rubble"));
        for (u32 y = 2; y <= 4; ++y) plan.set(38, y, placeCell("rubble"));
        place.build(engine, kit, things, plan);
        NT_EXPECT(!place.roofed(place.at(40, 3)) && place.houseAt(40, 3) == 0 && place.houseAt(17, 3) != 0);
    }
    // An alley between two houses is no room, and neither is a yard with ruins
    constexpr const char* kAlley[] = {".............", ".#####.#####.", ".#...#.#...#.", ".#...#.#...#.", ".##D##.##D##.", "............."};
    place.build(engine, kit, things, planOf(kAlley, false, 3));
    NT_EXPECT(place.houseAt(3, 2) != 0 && place.houseAt(9, 2) != 0 && place.houseAt(3, 2) != place.houseAt(9, 2));
    for (i32 y = 0; y < 6; ++y) NT_EXPECT(place.houseAt(6, y) == 0 && !place.roofed(place.at(6, y)));
    // Neither is a square with a wall around it: its way out is no hole, and where trees stand is the open sky
    constexpr const char* kSquare[] = {"######E######", "#...........#", "#...........#", "#...........#", "#...........#", "#...........#", "#############"};
    constexpr const char* kYard[] = {",,,,,,,,,,,,,,,", ",#####.#######,", ",#...........#,", ",#.T.......T.#,", ",#...........#,", ",#...........#,", ",#############,", ",,,,,,,,,,,,,,,"};
    place.build(engine, kit, things, planOf(kSquare, false, 3));
    NT_EXPECT(place.houseAt(6, 3) == 0 && !place.roofed(place.at(6, 3)));
    place.build(engine, kit, things, planOf(kYard, false, 3));
    NT_EXPECT(place.houseAt(6, 4) == 0 && !place.roofed(place.at(6, 4)));
    place.clear();
    engine.shutdown();
}

// Whoever builds a house has a roof over it as soon as its last wall stands, and none once a wall too many is gone. A house
// next to it keeps the roof it has: only what changed is made anew. A floor of bare earth is a floor
NT_TEST(Places, AHouseThatIsBuiltGetsItsRoofAtOnce) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    // The left one lacks its door, the right one is finished
    constexpr const char* kYards[] = {",,,,,,,,,,,,,,,,", ",HHHHH,,,#####,,", ",HdddH,,,#...#,,", ",HdddH,,,#...#,,", ",HHdHH,,,##D##,,", ",,,,,,,,,,,,,,,,", ",,,,,,,,,,,,,,,,"};
    PlacePlan plan = planOf(kYards, false, 5);
    for (i32 x = 2; x <= 4; ++x) plan.set(static_cast<u32>(x), 4, placeCell("dirt"));
    place.build(engine, kit, things, plan);
    const auto bodies = [&] {
        u32 count = 0;
        engine.world().query(ecs::QueryDesc().read<Collider>()).each<const Collider>([&](Entity, const Collider&) { ++count; });
        return count;
    };
    NT_EXPECT(!place.roofed(place.at(3, 2)) && place.houseAt(3, 2) == 0);
    NT_REQUIRE(place.roofed(place.at(11, 2)));
    const f32 other = place.roofEdge(place.at(11, 2));
    place.change(2, 4, placeCell("timber_wall")), place.change(4, 4, placeCell("timber_wall"));
    place.change(3, 4, placeCell("door"));
    NT_EXPECT(place.roofed(place.at(3, 2)) && place.houseAt(3, 2) != 0); // on bare earth, and before the next frame
    NT_EXPECT(place.roofed(place.at(11, 2)) && place.roofEdge(place.at(11, 2)) == other);
    place.update(0.1f, {}, place.at(3, 5));
    const u32 whole = bodies();
    // The ceiling came with it, and goes with it: nothing of an old roof stays in the air
    for (u32 y = 1; y <= 3; ++y) place.change(1, y, placeCell("grass"));
    place.change(2, 1, placeCell("grass"));
    NT_EXPECT(!place.roofed(place.at(3, 2)) && place.houseAt(3, 2) == 0 && place.roofed(place.at(11, 2)));
    for (u32 y = 1; y <= 3; ++y) place.change(1, y, placeCell("timber_wall"));
    place.change(2, 1, placeCell("timber_wall"));
    place.update(0.1f, {}, place.at(3, 5));
    NT_EXPECT(place.roofed(place.at(3, 2)));
    NT_EXPECT_EQ(bodies(), whole);
    // Streets of earth between walls are no house
    constexpr const char* kLane[] = {"#######", "#,,d,,#", "#,,d,,#", "#,,d,,#", "###D###"};
    place.build(engine, kit, things, planOf(kLane, false, 5));
    NT_EXPECT(!place.roofed(place.at(3, 2)));
    place.clear();
    engine.shutdown();
}

// The ground below a thing is the floor that was said to lie there; else, in a room, the floor of that room, and in the open
// what lies around it: snow under mushrooms and boulders, too
NT_TEST(Places, ThingsStandOnTheFloorThatLiesUnderThem) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kCamp[] = {"***********", "*HHHHH*****", "*HPPPH*****", "*H*PPH*****", "*HPPPH*****", "*HHDHH*****", "***********", "***********"};
    PlacePlan plan = planOf(kCamp, false, 5);
    plan.around = Ground::Snow;
    plan.set(2, 2, placeCell("table")), plan.set(7, 2, placeCell("fungus")), plan.set(8, 2, placeCell("tree")), plan.set(8, 3, placeCell("rock")), plan.set(8, 4, placeCell("table"));
    plan.lay(8, 4, placeCell("cobbles"));
    plan.set(8, 6, placeCell("timber_steps")), plan.set(9, 7, placeCell("rock"));
    place.build(engine, kit, things, plan);
    NT_EXPECT(place.groundOn(2, 2) == Ground::Planks); // though a bare cell is as near as the planks
    NT_EXPECT(place.groundOn(2, 3) == Ground::Snow);   // where no floor was laid there is none
    NT_EXPECT(place.groundOn(7, 2) == Ground::Snow && place.groundOn(8, 2) == Ground::Snow && place.groundOn(8, 3) == Ground::Snow);
    NT_EXPECT(place.groundOn(8, 4) == Ground::Cobbles);
    NT_EXPECT(place.groundOn(9, 7) == Ground::Snow); // not on the boards of the stairs beside it
    // A floor reaches straight under the wall beside it: not under that of the cell across from it. (5, 3) is the wall east of (4, 3)
    place.change(4, 3, placeCell("mosaic"));
    NT_EXPECT(place.groundUnder(5, 3, 0) == Ground::Mosaic && place.groundUnder(5, 3, 2) == Ground::Mosaic); // both quarters on its side
    NT_EXPECT(place.groundUnder(5, 2, 2) == Ground::Planks && place.groundUnder(5, 4, 0) == Ground::Planks); // and none beyond it
    NT_EXPECT(place.groundUnder(5, 3, 1) == Ground::Snow); // outside it stays as it is
    NT_EXPECT(place.groundUnder(5, 1, 2) == Ground::Planks); // the corner of the room
    place.change(4, 3, placeCell("planks"));
    place.change(2, 4, placeCell("mosaic")), place.change(3, 4, placeCell("cobbles"));
    NT_EXPECT(place.groundUnder(2, 5, 1) == Ground::Mosaic); // beside a door too: not what lies before the door
    place.change(2, 4, placeCell("planks")), place.change(3, 4, placeCell("planks"));
    // A thing that is set down keeps the floor that was told with it, and leaves none behind
    place.change(3, 3, placeCell("table"), placeCell("mosaic"));
    NT_EXPECT(place.plan().underAt(3, 3) == placeCell("mosaic") && place.groundOn(3, 3) == Ground::Mosaic && place.roofed(place.at(3, 3)));
    place.change(3, 3, placeCell("planks"));
    NT_EXPECT(place.plan().underAt(3, 3) == 0 && place.groundOn(3, 3) == Ground::Planks);
    // The same thing on another floor
    place.change(8, 4, placeCell("table"), placeCell("planks"));
    NT_EXPECT(place.groundOn(8, 4) == Ground::Planks && place.leaving() == 0);
    place.change(8, 4, placeCell("table"));
    NT_EXPECT(place.groundOn(8, 4) == Ground::Planks); // nothing new was said
    // Mushrooms in a cave stand on the ground of the cave
    constexpr const char* kCave[] = {"#####", "#...#", "#...#", "#####"};
    PlacePlan cave = planOf(kCave, true, 5);
    cave.set(2, 1, placeCell("fungus"));
    place.build(engine, kit, things, cave);
    NT_EXPECT(place.groundOn(2, 1) == Ground::Cave);
    place.clear();
    engine.shutdown();
}

// An arch stands across the way through it, wherever it is: also at the corner of a plan, where the open country begins right
// behind it. And whoever stands in it has room
NT_TEST(Places, ArchesStandAcrossTheWay) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kWest[] = {"  ,,,,,,", "  ,,,,,,", "###,,,,,", "E,,,,,,,", "########"}; // out of the lower left corner
    place.build(engine, kit, things, planOf(kWest, false, 5));
    NT_EXPECT(place.wayAlongX(0, 3));
    constexpr const char* kSouth[] = {"  #,,,,,", "  #,,,,,", "###,,,,,", "#,,,,,,,", "#E######"}; // and down out of the same corner
    place.build(engine, kit, things, planOf(kSouth, false, 5));
    NT_EXPECT(!place.wayAlongX(1, 4));
    constexpr const char* kWide[] = {",,,,,,", ",,,,,,", "##EE##", "      "}; // two cells wide
    place.build(engine, kit, things, planOf(kWide, false, 5));
    NT_EXPECT(!place.wayAlongX(2, 2) && !place.wayAlongX(3, 2));
    constexpr const char* kEast[] = {"#####", ",,,,#", ",,,,E", ",,,##"};
    place.build(engine, kit, things, planOf(kEast, false, 5));
    NT_EXPECT(place.wayAlongX(4, 2));
    constexpr const char* kHall[] = {"####", "#..#", "#..E", "####"}; // under the earth
    place.build(engine, kit, things, planOf(kHall, true, 5));
    NT_EXPECT(place.wayAlongX(3, 2));
    place.clear();
    engine.shutdown();
}

// Where a round wall goes on slantwise its pieces meet: nobody sees, shoots or squeezes through between two of them
NT_TEST(Places, WallsThatMeetAtACornerAreClosed) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kRound[] = {"       ", " ##,,,,", ",,,#,,,", ",,,,#,,", ",,,,#,,", ",,,,,,,"};
    constexpr const char* kBlocks[] = {"       ", " MM,,,,", ",,,M,,,", ",,,,M,,", ",,,,M,,", ",,,,,,,"};
    for (u32 thick = 0; thick < 2; ++thick) {
        PlacePlan plan = thick ? planOf(kBlocks, false, 5) : planOf(kRound, false, 5);
        place.build(engine, kit, things, plan);
        NT_EXPECT(place.joinsAtCorner(2, 1, 1, 1) && place.joinsAtCorner(3, 2, -1, -1) && place.joinsAtCorner(3, 2, 1, 1) && !place.joinsAtCorner(4, 3, 1, 1) && !place.joinsAtCorner(4, 3, 0, 1));
        for (u32 i = 0; i < 3; ++i) engine.update(1.0 / 60.0);
        for (i32 at = 2; at <= 3; ++at) { // across the corner between this cell and the next, and a little beside it
            const Vec3 corner{static_cast<f32>(at + 1) * kCell, 1.2f, static_cast<f32>(at) * kCell}, across = normalize(Vec3{1, 0, -1}), along = normalize(Vec3{1, 0, 1});
            for (f32 off = -1.2f; off < 1.3f; off += 0.3f) {
                const Vec3 from = corner + along * off - across * 2.5f, to = corner + along * off + across * 2.5f;
                physics::QueryFilter walls;
                physics::RayHit hit;
                NT_EXPECT(engine.physics().raycast(from, across, 5.0f, hit, walls));
                NT_EXPECT(!place.sees(from, to));
            }
        }
    }
    // Boulders lie as they lie
    PlacePlan plan = planOf(kRound, false, 5);
    for (u8& cell : plan.cells) cell = cell == placeCell("wall") ? static_cast<u8>(placeCell("rock")) : cell;
    place.build(engine, kit, things, plan);
    NT_EXPECT(!place.joinsAtCorner(2, 1, 1, 1));
    place.clear();
    engine.shutdown();
}

// Water in open ground is a pond: its bank begins at the height of the ground beside it, cells of it are one water without a step
// between them, and its corners are round. Beside a street it has a wall, and nobody walks into it anywhere
NT_TEST(Places, WaterInOpenGroundIsAPondWithSoftBanks) {
    constexpr const char* kPond[] = {",,,,,,,", ",~~,,~,", ",~~~,,,", ",,~~___", ",,,,___"};
    PlacePlan plan;
    plan.resize(7, 5, false);
    for (u32 y = 0; y < 5; ++y) {
        for (u32 x = 0; x < 7; ++x) plan.set(x, y, placeCell(kPond[y][x] == '~' ? "water" : kPond[y][x] == '_' ? "path" : "grass"));
    }
    NT_EXPECT(shoreAt(plan, 0, 0) == Shore::Soft && shoreAt(plan, 1, 1) == Shore::Water && shoreAt(plan, 4, 3) == Shore::Hard && shoreAt(plan, -1, 2) == Shore::Soft);
    u32 wet = 0;
    for (i32 y = 0; y < 5; ++y) {
        for (i32 x = 0; x < 7; ++x) {
            if (shoreAt(plan, x, y) != Shore::Water) continue;
            ++wet;
            for (f32 off = 0.0f; off <= kCell + 0.01f; off += 0.25f) {
                const Vec2 north{static_cast<f32>(x) * kCell + off, static_cast<f32>(y) * kCell}, west{static_cast<f32>(x) * kCell, static_cast<f32>(y) * kCell + off};
                const Shore above = shoreAt(plan, x, y - 1), left = shoreAt(plan, x - 1, y);
                if (above == Shore::Soft) NT_EXPECT(pondDepth(plan, x, y, north) == 0.0f);
                if (left == Shore::Soft) NT_EXPECT(pondDepth(plan, x, y, west) == 0.0f);
                if (above == Shore::Water) NT_EXPECT(abs(pondDepth(plan, x, y, north) - pondDepth(plan, x, y - 1, north)) < 0.001f);
                if (left == Shore::Water) NT_EXPECT(abs(pondDepth(plan, x, y, west) - pondDepth(plan, x - 1, y, west)) < 0.001f);
            }
        }
    }
    NT_EXPECT_EQ(wet, 8u);
    // A single cell of it is water in the middle and land in its corners
    PondBank bank;
    pondBank(plan, 5, 1, bank);
    NT_REQUIRE(!bank.at.empty() && !bank.indices.empty());
    for (const Vec3& p : bank.at) {
        const f32 off = length(Vec2{p.x - 5.5f * kCell, p.z - 1.5f * kCell});
        NT_EXPECT(p.y <= 0.0f && (off > 0.5f || p.y < kPondLevel) && (off < 1.7f || p.y > kPondLevel));
    }
    for (const Vec3& n : bank.normals) NT_EXPECT(n.y > 0.3f);
    // Its surface knows how far the shore is, the same on both sides of where two cells meet, and has nothing beyond the bank
    geometry::Mesh surface;
    pondSurface(plan, 2, 2, kPondLevel, 0.28f, surface), pondSurface(plan, 2, 1, kPondLevel, 0.28f, surface);
    NT_EXPECT(surface.validate() && surface.uvs2.size() == surface.positions.size());
    for (u32 i = 0; i < 49; ++i) {
        for (u32 k = 49; k < 98; ++k) {
            if (distance(surface.positions[i], surface.positions[k]) < 0.01f) NT_EXPECT(abs(surface.uvs2[i].x - surface.uvs2[k].x) < 0.001f);
        }
    }
    NT_EXPECT(shoreFar(plan, 5, 1, {5.5f * kCell, 1.5f * kCell}, 0.28f) > 0.5f && shoreFar(plan, 5, 1, {5.0f * kCell, 1.5f * kCell}, 0.28f) < 0.0f);
    NT_EXPECT(abs(shoreFar(plan, 3, 3, {3.9f * kCell, 3.5f * kCell}, 0.28f) - (0.3f - 0.28f)) < 0.01f); // at the stones of the street
    // Up to the street it is deep, and the street has a wall there
    NT_EXPECT(pondDepth(plan, 3, 3, {4.0f * kCell, 3.6f * kCell}) > 0.4f);
}

// Wild ground that has to be cleared stands in the way: nobody walks through it, and people see and shoot over it. What grows on
// sand stands on sand, wherever it is in the plan, and the mist has the trees of its country
NT_TEST(Places, WildGroundIsInTheWayAndStandsOnTheGroundOfItsCountry) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kFlat[] = {".........", ".........", ".........", ".........", ".........", "........."};
    constexpr const char* kWild[] = {"shrubs", "cactus", "reeds", "drift", "tar_pool"};
    const Ground grounds[] = {Ground::Sand, Ground::Snow, Ground::Grass};
    for (const Ground around : grounds) {
        PlacePlan plan = planOf(kFlat, false, 5);
        const char* const floor = around == Ground::Sand ? "sand" : around == Ground::Snow ? "snow" : "grass";
        for (u8& cell : plan.cells) cell = static_cast<u8>(placeCell("meadow")); // away from every cleared cell
        for (u32 x = 0; x < 3; ++x) plan.set(x, 5, placeCell(floor));
        for (u32 i = 0; i < 5; ++i) plan.set(2 + i, 2, placeCell(kWild[i]));
        plan.set(6, 4, placeCell("roots"));
        plan.around = around;
        place.build(engine, kit, things, plan);
        for (u32 i = 0; i < 3; ++i) place.update(1.0f / 60.0f, {}, place.at(4, 4)), engine.update(1.0 / 60.0);
        NT_EXPECT(place.groundOn(8, 0) == around && place.groundOn(6, 4) == around && place.groundOn(1, 1) == around);
        for (i32 i = 0; i < 5; ++i) {
            NT_EXPECT(!place.open(2 + i, 2) && place.sees(place.at(2 + i, 0) + Vec3{0, 1, 0}, place.at(2 + i, 4) + Vec3{0, 1, 0}));
            NT_EXPECT(place.groundOn(2 + i, 2) == (i == 4 ? Ground::Water : around));
            physics::QueryFilter all, bodies;
            bodies.layers = ~Place::kBarrierLayer;
            physics::RayHit hit;
            NT_EXPECT(engine.physics().raycast(place.at(2 + i, 4) + Vec3{0, 1, 0}, {0, 0, -1}, 5.5f, hit, all));
            NT_EXPECT(!engine.physics().raycast(place.at(2 + i, 4) + Vec3{0, 1, 0}, {0, 0, -1}, 5.5f, hit, bodies));
        }
        place.change(5, 2, placeCell(floor));
        place.update(1.0f / 60.0f, {}, place.at(4, 4));
        NT_EXPECT(place.open(5, 2));
    }
    // A drift rises out of the ground, and two beside each other are one
    PlacePlan plan = planOf(kFlat, false, 5);
    plan.set(3, 3, placeCell("drift")), plan.set(4, 3, placeCell("drift"));
    PondBank bank;
    driftBank(plan, 3, 3, bank);
    f32 top = 0.0f;
    for (const Vec3& p : bank.at) {
        top = max(top, p.y);
        if (p.x < 9.01f || p.z < 9.01f || p.z > 11.99f) NT_EXPECT(p.y == 0.0f);
    }
    NT_EXPECT(top > 0.8f && top < 1.7f);
    for (f32 z = 9.0f; z <= 12.0f; z += 0.3f) NT_EXPECT(abs(driftHeight(plan, 3, 3, {12.0f, z}) - driftHeight(plan, 4, 3, {12.0f, z})) < 0.001f);
    NT_EXPECT(driftHeight(plan, 3, 3, {12.0f, 10.5f}) > 0.8f);
    NT_EXPECT(woodOf(Biome::Tundra) == placeCell("pine") && woodOf(Biome::Mountains) == placeCell("pine") && woodOf(Biome::Forest) == placeCell("tree") && woodOf(Biome::Desert) == placeCell("cactus"));
    place.clear();
    kit.library.clear();
    engine.shutdown();
}

// No tuft of grass reaches over a floor that somebody laid, and none grows there after a floor was laid where it stood
NT_TEST(Places, PlantsKeepOffFloors) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kYard[] = {",,,,,,,,,,,,", ",,,PPP,,,,,,", ",,,P,P,,,,,,", ",,,PPP,,,,,,", ",,,,,,,,,,,,", ",,,,,,,,,,,,", ",,,,,,,,,,,,", ",,,,,,,,,,,,"};
    PlacePlan plan = planOf(kYard, false, 5);
    plan.set(4, 2, placeCell("table")), plan.lay(4, 2, placeCell("planks"));
    place.build(engine, kit, things, plan);
    NT_EXPECT(place.toFloor(13.5f, 7.5f) == 0.0f && abs(place.toFloor(8.5f, 7.5f) - 0.5f) < 0.001f && place.toFloor(30.0f, 20.0f) > 90.0f);
    const auto site = [&](f32 x, f32 z, Site& s) {
        s = {};
        s.biome = Biome::Grass, s.free = true, s.road = 3.0f, s.floor = place.toFloor(x, z);
        return true;
    };
    const auto reaches = [&](u32& all) { // how many of them reach over a floor
        u32 over = 0;
        Array<Cover::Plant> plants;
        for (i32 z = 0; z < 2; ++z) {
            for (i32 x = 0; x < 3; ++x) Cover::grow(x, z, true, true, 1.0f, site, plants);
        }
        all = plants.size();
        for (const Cover::Plant& p : plants) {
            const Aabb box = packs::models::boundsOf(packs::models::findKind(Cover::kindName(p.kind)), p.version);
            over += place.toFloor(p.at.x, p.at.z) < max(max(box.max.x, -box.min.x), max(box.max.z, -box.min.z)) * p.scale;
        }
        return over;
    };
    u32 before = 0, after = 0;
    NT_EXPECT_EQ(reaches(before), 0u);
    for (u32 x = 7; x < 10; ++x) place.change(x, 5, placeCell("planks"));
    NT_EXPECT_EQ(reaches(after), 0u);
    NT_EXPECT(before > 100u && after < before);
    place.clear();
    engine.shutdown();
}

// Whatever can be pushed stands still for good until somebody does: beside walls, in corners, in the open, on every ground, on
// terraces and slopes, and while a wall beside it is taken out or a floor is laid. It is not put back when its neighbors change
NT_TEST(Places, WhatNobodyPushesStandsStill) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kThings[] = {"table", "stool", "crate", "barrel", "box", "vase", "urn", "chest", "shelf", "bookshelf", "brazier"};
    constexpr const char* kFloors[] = {"planks", "floor", "dirt", "snow"};
    constexpr const char* kWalls[] = {"timber_wall", "masonry"};
    struct Stand {
        Entity entity;
        Vec3 at;
    };
    const auto standing = [&] {
        Array<Stand> all;
        engine.world().query(ecs::QueryDesc().read<LocalTransform>()).each<const LocalTransform>([&](Entity e, const LocalTransform& t) {
            if (const packs::medieval::Kind kind = things.kindOf(e); kind != packs::medieval::Kind::Count && kind != packs::medieval::Kind::Torch) all.push({e, t.value.translation});
        });
        return all;
    };
    const auto step = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) {
            place.update(1.0f / 60.0f, {}, place.at(5, 5));
            if (i < 4) engine.assets().finishLoading();
            engine.update(1.0 / 60.0);
        }
    };
    const auto moved = [&](const Array<Stand>& before) { // the farthest that any went, m
        f32 most = 0.0f;
        for (const Stand& s : before) {
            const LocalTransform* const now = engine.world().alive(s.entity) ? engine.world().get<LocalTransform>(s.entity) : nullptr;
            most = max(most, now ? distance(now->value.translation, s.at) : 99.0f);
        }
        return most;
    };
    const auto resting = [&](const Array<Stand>& all) {
        u32 rest = 0;
        for (const Stand& s : all) {
            const physics::Destructible* const body = engine.destructibleOf(s.entity);
            rest += body && body->groupCount() == 1 && !engine.physics().awake(body->body(0));
        }
        return rest;
    };
    for (u32 seed = 1; seed <= 8; ++seed) {
        for (u32 turn = 0; turn < 2; ++turn) {
            const bool hills = turn != 0;
            // Rooms of 3 by 3 cells side by side, a thing in each corner and one in the middle; then all of them in the open
            PlacePlan plan;
            plan.resize(24, 14, false), plan.seed = seed, plan.around = Ground::Snow;
            for (u8& cell : plan.cells) cell = static_cast<u8>(placeCell("snow"));
            u32 next = seed;
            for (u32 room = 0; room < 5; ++room) {
                for (u32 y = 0; y < 5; ++y) {
                    for (u32 x = 0; x < 5; ++x) {
                        const bool wall = x == 0 || y == 0 || x == 4 || y == 4, corner = (x == 1 || x == 3) && (y == 1 || y == 3), middle = x == 2 && y == 2;
                        const u32 cell = placeCell(wall ? (x == 2 && y == 4 ? "door" : kWalls[(room + seed) % 2]) : corner || middle ? kThings[next % 11] : kFloors[(room + seed) % 4]);
                        plan.set(room * 4 + 1 + x, 2 + y, cell);
                        if (!wall && (corner || middle)) ++next, plan.lay(room * 4 + 1 + x, 2 + y, placeCell(kFloors[(room + seed) % 4]));
                    }
                }
            }
            for (u32 i = 0; i < 11; ++i) plan.set(1 + 2 * i, 10, placeCell(kThings[i]));
            if (hills) {
                for (u32 y = 8; y < 14; ++y) {
                    for (u32 x = 0; x < 24; ++x) plan.raise(x, y, static_cast<i32>(x / 3 % 3));
                }
            }
            place.build(engine, kit, things, plan);
            const Array<Stand> placed = standing();
            step(180);
            NT_EXPECT(moved(placed) < 0.03f); // nothing was set down inside something else, and pushed out
            const Array<Stand> before = standing();
            NT_EXPECT(before.size() == placed.size() && before.size() >= 36);
            NT_EXPECT_EQ(resting(before), before.size());
            step(1800);
            NT_EXPECT(moved(before) < 1e-4f);
            // A wall is taken out, another mended, floors are laid beside them
            place.change(3, 2, placeCell("snow")), place.change(1, 4, placeCell("rubble")), place.change(7, 3, placeCell("planks")), place.change(10, 11, placeCell("cobbles")), place.change(11, 6, placeCell("snow"));
            step(3);
            NT_EXPECT(moved(before) < 0.005f);
            step(120), place.change(3, 2, placeCell("timber_wall")), step(120);
            NT_EXPECT(moved(before) < 0.005f);
            const Array<Stand> after = standing();
            step(3600);
            NT_EXPECT(moved(after) < 1e-4f && after.size() == before.size());
            NT_EXPECT_EQ(resting(after), after.size());
        }
    }
    // On a slope that one can walk up
    PlacePlan plan;
    plan.resize(16, 8, false), plan.around = Ground::Grass;
    for (u8& cell : plan.cells) cell = static_cast<u8>(placeCell("grass"));
    for (u32 y = 0; y < 8; ++y) {
        for (u32 x = 0; x < 16; ++x) plan.raise(x, y, static_cast<i32>(min(x / 2, 7u)));
    }
    place.build(engine, kit, things, plan);
    step(3);
    Array<Entity> own;
    constexpr packs::medieval::Kind kKinds[] = {packs::medieval::Kind::Table, packs::medieval::Kind::Stool, packs::medieval::Kind::Crate, packs::medieval::Kind::Box, packs::medieval::Kind::Chest, packs::medieval::Kind::Shelf};
    for (u32 i = 0; i < 6; ++i) {
        const f32 x = 6.0f + 6.0f * static_cast<f32>(i), z = 6.0f + 2.0f * static_cast<f32>(i % 4);
        own.push(things.place(kKinds[i], {x, place.floorAt({x, 0, z}, 1.2f) + 0.02f, z}, 0.4f * static_cast<f32>(i), Aabb::empty(), i + 1));
    }
    step(600);
    const Array<Stand> before = standing();
    NT_EXPECT(before.size() == 6);
    step(3600);
    NT_EXPECT(moved(before) < 0.001f);
    for (const Entity e : own) engine.world().destroyRecursive(e);
    place.clear();
    kit.library.clear();
    engine.shutdown();
}

// A watchtower stands on its legs or on its piers: whoever keeps it stands on its cell, and people walk through below it from any
// side. The one of stone is another model, and else the same
NT_TEST(Places, PeopleWalkThroughBelowWatchtowers) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kYard[] = {"*****", "*****", "*****", "*****", "*****"};
    NT_EXPECT(kit.kindFor(placeCell("watchtower"), 1) == packs::models::findKind("Works/Watchtower") && kit.kindFor(placeCell("stone_watchtower"), 1) == packs::models::findKind("Works/StoneWatchtower"));
    NT_REQUIRE(packs::models::versionsOf(packs::models::findKind("Works/StoneWatchtower")) == 3);
    constexpr const char* kTowers[] = {"watchtower", "stone_watchtower"};
    constexpr f32 kSides[] = {-0.3f, 0.0f, 0.3f}, kHeights[] = {0.4f, 1.9f};
    for (const char* const name : kTowers) {
        for (u32 seed = 1; seed <= 8; ++seed) { // of every version
            PlacePlan plan = planOf(kYard, false, seed);
            plan.around = Ground::Snow;
            plan.set(2, 2, placeCell(name));
            place.build(engine, kit, things, plan);
            for (u32 i = 0; i < 4; ++i) place.update(1.0f / 60.0f, {}, place.at(2, 3)), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
            NT_EXPECT(place.open(2, 2) && place.groundOn(2, 2) == Ground::Snow && !place.roofed(place.at(2, 2)));
            physics::QueryFilter all;
            physics::RayHit hit;
            for (const f32 side : kSides) { // the width of somebody, at the knee and at the head. (Before one side of the timber one stands its ladder)
                for (const f32 high : kHeights) NT_EXPECT(!engine.physics().raycast(place.at(2, 2) + Vec3{-2.4f, high, side}, {1, 0, 0}, 4.8f, hit, all));
            }
            NT_EXPECT(engine.physics().raycast(place.at(2, 2) + Vec3{0, 1.0f, 0}, {0, 1, 0}, 3.0f, hit, all)); // under its floor
        }
    }
    place.clear();
    kit.library.clear();
    engine.shutdown();
}

// What nobody has explored: nobody goes in or looks through, it makes no room and no way, and it opens cell by cell
NT_TEST(Places, HiddenCountryIsShutUntilItOpens) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    Place place;
    constexpr const char* kBase[] = {"mmmmmmmmmm", "mmmmmmmmmm", "mm*****mmm", "mm*****mmm", "mm*****mmm", "mmmmmmmmmm", "mmmmmmmmmm", "mmmmmmmmmm", "mmmmmmmmmm"};
    PlacePlan plan = planOf(kBase, false, 5);
    plan.around = Ground::Snow;
    place.build(engine, kit, things, plan);
    NT_EXPECT(!place.open(1, 3) && !place.sees(place.at(3, 3) + Vec3{0, 1, 0}, place.at(0, 3) + Vec3{0, 1, 0}) && place.sees(place.at(2, 3) + Vec3{0, 1, 0}, place.at(6, 3) + Vec3{0, 1, 0}));
    NT_EXPECT(place.groundOn(1, 3) == Ground::Snow && !place.roofed(place.at(3, 3)));
    // Somebody who walks against it is stopped at its edge
    for (u32 i = 0; i < 3; ++i) engine.update(1.0 / 60.0);
    physics::QueryFilter all;
    physics::RayHit hit;
    NT_EXPECT(engine.physics().raycast(place.at(3, 3) + Vec3{0, 1, 0}, {-1, 0, 0}, 9.0f, hit, all) && abs(hit.position.x - 2.0f * kCell) < 0.05f);
    // Fog stands over its first two rows where somebody is, and only there
    place.update(0.1f, {}, place.at(4, 3));
    const u32 fogs = place.fogs();
    NT_EXPECT(fogs > 30 && fogs < 60);
    place.change(1, 3, placeCell("meadow"));
    place.update(0.1f, {}, place.at(4, 3));
    NT_EXPECT(place.open(1, 3) && place.sees(place.at(3, 3) + Vec3{0, 1, 0}, place.at(1, 3) + Vec3{0, 1, 0}) && place.groundOn(1, 3) == Ground::Snow);
    NT_EXPECT(place.leaving() == 0); // its trees do not fall
    place.update(0.5f, {}, place.at(4, 3) + Vec3{500, 0, 0});
    NT_EXPECT_EQ(place.fogs(), 0u);
    place.clear();
    engine.shutdown();
}

// A trap that goes off has its spikes out at once, and halfway in again after a while; one that went off long ago as well
NT_TEST(Places, SpikesShootOutOfASprungTrap) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    constexpr const char* kHall[] = {"########", "#......#", "#......#", "########"};
    PlacePlan plan = planOf(kHall, true, 5);
    plan.cells[1 * plan.width + 5] = placeCell("sprung_trap");
    Place place;
    place.build(engine, kit, things, plan);
    const auto run = [&](f32 seconds) { for (u32 i = 0; i < static_cast<u32>(seconds * 60.0f); ++i) place.update(1.0f / 60.0f, {}, place.at(2, 1)), engine.update(1.0 / 60.0); };
    run(0.1f);
    NT_EXPECT_NEAR(place.spikes(5, 1), 0.42f, 0.01f);
    NT_EXPECT(place.spikes(2, 1) < 0.0f && walkable(placeCell("trap")) && walkable(placeCell("sprung_trap")));
    place.change(2, 1, placeCell("trap"));
    run(0.3f);
    NT_EXPECT(place.spikes(2, 1) < 0.0f); // seen, and still set
    place.change(2, 1, placeCell("sprung_trap"));
    f32 most = 0.0f;
    for (u32 i = 0; i < 20; ++i) run(1.0f / 60.0f), most = max(most, place.spikes(2, 1));
    NT_EXPECT(most > 0.98f);
    run(2.2f);
    NT_EXPECT_NEAR(place.spikes(2, 1), 0.42f, 0.01f);
    place.clear();
    kit.library.clear();
    engine.shutdown();
}

// A web hangs from something: from wall to wall of a passage, in a corner, on a wall, and else it lies on the ground
NT_TEST(Places, WebsHangFromWalls) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    constexpr const char* kHalls[] = {"############", "#..........#", "####.#######", "####.#######", "###..#######", "#..........#", "#..........#", "#..........#", "#..........#", "############"};
    PlacePlan plan = planOf(kHalls, true, 5);
    const auto spin = [&](i32 x, i32 y) { plan.cells[static_cast<u32>(y) * plan.width + static_cast<u32>(x)] = placeCell("webbing"); };
    spin(4, 2), spin(4, 4), spin(1, 8), spin(6, 8), spin(6, 6);
    Place place;
    place.build(engine, kit, things, plan);
    using On = Place::Web::On;
    struct Expected {
        i32 x, y;
        On on;
        f32 left, right; // of the middle of the cell: where its sides are
    };
    constexpr Expected kWebs[] = {{4, 2, On::Walls, -1.5f, 1.5f}, {4, 4, On::Walls, -4.5f, 1.5f}, {1, 8, On::Corner, 0, 0}, {6, 8, On::Wall, 0, 0}, {6, 6, On::Ground, 0, 0}};
    for (const Expected& e : kWebs) {
        const Place::Web hung = place.webOn(e.x, e.y);
        NT_EXPECT(hung.on == e.on);
        const Aabb box = packs::models::boundsOf(packs::models::findKind("Plants/Web"), hung.version);
        const Vec3 middle = place.at(e.x, e.y), a = hung.at.transformPoint({box.min.x, box.min.y, 0}) - middle, b = hung.at.transformPoint({box.max.x, box.max.y, 0}) - middle;
        if (e.on == On::Walls) NT_EXPECT(abs(min(a.x, b.x) - e.left) < 0.12f && abs(max(a.x, b.x) - e.right) < 0.12f && abs(a.z) < 0.05f && min(a.y, b.y) < 0.2f);
        if (e.on == On::Wall) NT_EXPECT(abs(a.z - 1.41f) < 0.02f && abs(b.z - 1.41f) < 0.02f);
        if (e.on == On::Ground) NT_EXPECT(abs(a.y) < 0.1f && abs(b.y) < 0.1f);
    }
    place.clear();
    kit.library.clear();
    engine.shutdown();
}

// Both leaves of a shut door lie in its frame, each from its own post to the middle, also of a door that is made anew long after
// the place was: they stood across the opening, in its middle, until somebody came near
NT_TEST(Places, DoorsHangInTheirFrames) {
    Engine engine;
    packs::medieval::MedievalKit things;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)) && things.make(engine));
    PlaceKit kit;
    kit.create(engine);
    constexpr const char* kTwoDoors[] = {"###########", "#....#....#", "#....D....#", "#....#....#", "###D###D###", "#....#....#", "#....#....#", "###########"};
    Place place;
    place.build(engine, kit, things, planOf(kTwoDoors, true, 5));
    const Vec3 far{200.0f, 0, 200.0f};
    const auto shut = [&] {
        constexpr i32 kDoors[][3] = {{5, 2, 1}, {3, 4, 0}, {7, 4, 0}}; // and whether people go through along x
        for (const auto& at : kDoors) {
            const Vec3 middle = place.at(at[0], at[1]);
            for (u32 side = 0; side < 2; ++side) {
                const Transform leaf = place.leafOf(at[0], at[1], side);
                const Vec3 post = leaf.translation - middle, end = leaf.transformPoint({1.0f, 0, 0}) - middle;
                const f32 along = at[2] ? post.z : post.x, off = at[2] ? post.x : post.z;
                NT_EXPECT(abs(along - (side ? 1.0f : -1.0f)) < 0.01f && abs(off) < 0.01f); // at its own post
                NT_EXPECT(length(Vec3{end.x, 0, end.z}) < 0.02f);                          // and its free edge in the middle
            }
        }
    };
    for (u32 i = 0; i < 90; ++i) place.update(1.0f / 60.0f, {}, far), engine.update(1.0 / 60.0);
    shut();
    place.change(4, 2, placeCell("table")), place.change(3, 5, placeCell("barrel"));
    shut();
    // Whoever comes has them turn on their hinges, both the same way and away from him
    const Vec3 comes = place.at(4, 1);
    const Vec3 walker = place.at(5, 2) - Vec3{1.5f, 0, 0};
    for (u32 i = 0; i < 90; ++i) place.update(1.0f / 60.0f, Span<const Vec3>(&walker, 1), comes), engine.update(1.0 / 60.0);
    for (u32 side = 0; side < 2; ++side) {
        const Transform leaf = place.leafOf(5, 2, side);
        const Vec3 end = leaf.transformPoint({1.0f, 0, 0}) - place.at(5, 2);
        NT_EXPECT(end.x > 0.9f && abs(end.z - (side ? 1.0f : -1.0f)) < 0.2f);
    }
    place.clear();
    kit.library.clear();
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
