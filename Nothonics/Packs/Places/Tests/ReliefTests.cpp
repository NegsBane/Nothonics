#include <Nothonics/Core/Random.h>
#include <Nothonics/Packs/Places/Place.h>
#include <Nothonics/Physics/Character.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::places;

namespace {
// '0' to '9': ground at that level. 'a' to 'j': stairs at level 0 to 9. '#' : a wall at level 0. 'A' to 'J': a floor at 0 to 9
Relief hills(Span<const char* const> rows) {
    Array<i8> levels;
    Array<u8> kinds;
    const u32 wide = static_cast<u32>(StringView(rows[0]).size());
    for (const char* const row : rows) {
        for (u32 x = 0; x < wide; ++x) {
            const char c = row[x];
            levels.push(static_cast<i8>(c == '#' ? 0 : c >= 'a' ? c - 'a' : c >= 'A' ? c - 'A' : c - '0'));
            kinds.push(c == '#' ? u8{Relief::Shut} : c >= 'a' ? u8{Relief::Stairs} : c >= 'A' ? u8{Relief::Level} : u8{Relief::Loose});
        }
    }
    Relief relief;
    relief.make(wide, rows.size(), levels, kinds);
    return relief;
}
Vec2 middle(f32 x, f32 y) { return {(x + 0.5f) * Relief::kCell, (y + 0.5f) * Relief::kCell}; }
f32 at(const Relief& relief, f32 x, f32 y) { return relief.at(middle(x, y).x, middle(x, y).y); }
Array<Relief::Quad> all(const Relief& relief, i32 w, i32 h) {
    Array<Relief::Quad> quads;
    for (i32 y = -Relief::kMargin; y < h + Relief::kMargin; ++y) {
        for (i32 x = -Relief::kMargin; x < w + Relief::kMargin; ++x) relief.cell(x, y, quads);
    }
    return quads;
}
// Bodies bump into all that is seen of it
struct Walked {
    physics::TriangleMeshData mesh;
    physics::World world;
    explicit Walked(const Array<Relief::Quad>& quads) {
        Array<Vec3> points;
        Array<u32> indices;
        for (const Relief::Quad& q : quads) {
            const u32 first = points.size();
            for (const Vec3& p : q.at) points.push(p);
            const bool front = dot(cross(q.at[1] - q.at[0], q.at[2] - q.at[0]), q.normal[0]) > 0.0f;
            if (front) indices.pushAll(first, first + 1, first + 2), indices.pushAll(first, first + 2, first + 3);
            else indices.pushAll(first, first + 2, first + 1), indices.pushAll(first, first + 3, first + 2);
        }
        mesh.build(points, indices);
        physics::BodyDesc body;
        body.type = physics::BodyType::Static, body.shape = physics::Shape::makeTriangleMesh(mesh);
        world.createBody(body);
        world.step(1.0f / 60.0f);
    }
    // Walks there in a straight line and says how high its feet are at the end; `off`: how far from the goal it stopped
    f32 walk(Vec3 from, Vec3 to, f32 speed, f32& off, f32 radius = 0.3f) {
        physics::CharacterDesc desc;
        desc.position = from + Vec3{0, desc.halfHeight + radius + 0.05f, 0}, desc.radius = radius;
        physics::CharacterController who(world, desc);
        const f32 dt = 1.0f / 60.0f;
        for (u32 i = 0; i < 1200; ++i) {
            const Vec3 way = Vec3{to.x - who.position().x, 0, to.z - who.position().z};
            off = length(way);
            if (off < 0.1f) break;
            who.moveWithGravity(normalize(way) * min(speed, off / dt), dt), world.step(dt);
        }
        return who.position().y - desc.halfHeight - radius;
    }
};
} // namespace

NT_TEST(Relief, WithoutLevelsAllIsFlat) {
    Relief relief;
    relief.make(4, 4, {}, {});
    NT_EXPECT(relief.flat() && relief.at(5, 5) == 0.0f && relief.passes(0, 0, 1, 1) && relief.way(1, 1) < 0);
    const i8 none[16] = {};
    relief.make(4, 4, none, {});
    NT_EXPECT(relief.flat() && relief.low() == 0.0f && relief.high() == 0.0f);
}

NT_TEST(Relief, OneLevelIsASlopeAndMoreIsAWall) {
    const char* const rows[] = {"000123336", "000123336", "000123336"};
    const Relief relief = hills(rows);
    NT_EXPECT(!relief.flat() && relief.beyond());
    Relief gone = relief; // nothing of it is left for the flat place that comes after it
    gone.clear();
    NT_EXPECT(gone.flat() && !gone.beyond() && gone.high() == 0.0f);
    for (i32 x = 0; x < 7; ++x) NT_EXPECT(relief.passes(x, 1, x + 1, 1) && relief.passes(x + 1, 1, x, 1) && relief.passes(x, 0, x + 1, 1));
    NT_EXPECT(!relief.passes(7, 1, 8, 1) && !relief.passes(8, 1, 7, 1) && !relief.passes(7, 0, 8, 1));
    // Even all the way, with no step in it
    f32 before = relief.at(0.1f, 4.5f);
    for (f32 x = 0.1f; x < 23.9f; x += 0.05f) {
        const f32 here = relief.at(x, 4.5f);
        NT_EXPECT(here >= before - 1e-4f && here - before < 0.02f);
        before = here;
    }
    NT_EXPECT_NEAR(at(relief, 3, 1), 0.5f, 0.01f);
    NT_EXPECT_NEAR(relief.at(24.1f, 4.5f), 3.0f, 0.01f);
    NT_EXPECT_NEAR(relief.slope(middle(4, 1).x, middle(4, 1).y).x, 0.5f / 3.0f, 0.01f);
    u32 walls = 0;
    for (const Relief::Quad& q : all(relief, 9, 3)) walls += q.skin == Relief::Skin::Side && q.x == 8 && q.y >= 0 && q.y < 3 && q.normal[0].x < -0.5f;
    NT_EXPECT_EQ(walls, 3u);
}

NT_TEST(Relief, AFloorIsLevelAndTheGroundComesUpToIt) {
    const char* const rows[] = {"00000", "0BBB0", "0BBB0", "00000"};
    const Relief relief = hills(rows);
    for (f32 x = 3.01f; x < 12.0f; x += 0.3f) NT_EXPECT_NEAR(relief.at(x, 3.02f), 0.5f, 1e-4f);
    NT_EXPECT_NEAR(relief.at(2.99f, 4.5f), 0.5f, 0.01f);
    NT_EXPECT_NEAR(relief.at(0.01f, 4.5f), 0.0f, 0.01f);
    NT_EXPECT(!relief.beyond());
}

NT_TEST(Relief, StairsTurnToWhatThereIsToClimbAndTakeAllOfIt) {
    const char* const north[] = {"333", "0a0", "000"}, *const west[] = {"4000", "4a00", "4000"}, *const nothing[] = {"111", "0a0", "000"}, *const shut[] = {"4000", "4a#0", "4000"}, *const high[] = {"555", "0a0", "000"};
    NT_EXPECT_EQ(hills(north).way(1, 1), 0);
    NT_EXPECT_EQ(hills(west).way(1, 1), 3);
    NT_EXPECT_EQ(hills(nothing).way(1, 1), -1); // one walks up there anyway
    NT_EXPECT_EQ(hills(shut).way(1, 1), -1);    // nowhere to come from
    NT_EXPECT_EQ(hills(high).way(1, 1), -1);    // more than one flight takes: it needs a second one
    const Relief relief = hills(north);
    NT_EXPECT(relief.passes(1, 1, 1, 0) && relief.passes(1, 0, 1, 1) && relief.passes(1, 2, 1, 1) && relief.passes(1, 1, 1, 2));
    NT_EXPECT(!relief.passes(0, 1, 1, 1) && !relief.passes(1, 1, 2, 1) && !relief.passes(0, 1, 0, 0));
    NT_EXPECT(relief.passes(1, 1, 0, 0) && relief.passes(2, 2, 1, 1)); // over the top and then along it, around the foot and up
    // It begins at the ground before it and ends at the ground behind it
    f32 before = 0.0f;
    for (f32 z = 5.99f; z > 3.0f; z -= 0.02f) {
        const f32 here = relief.at(4.5f, z);
        NT_EXPECT(here >= before - 1e-4f && here - before < 0.26f);
        before = here;
    }
    NT_EXPECT_NEAR(before, 1.5f, 1e-3f);
    NT_EXPECT_NEAR(relief.at(4.5f, 6.01f), 0.0f, 0.01f);
    NT_EXPECT_NEAR(relief.at(4.5f, 2.99f), 1.5f, 0.01f);
}

NT_TEST(Relief, FlightsFollowEachOtherAndBroadOnesAreOne) {
    const char* const rows[] = {"66666", "0dd00", "0aa00", "00000"};
    const Relief relief = hills(rows);
    NT_EXPECT(relief.way(1, 1) == 0 && relief.way(1, 2) == 0 && relief.way(2, 2) == 0);
    NT_EXPECT(relief.passes(1, 3, 1, 2) && relief.passes(1, 2, 1, 1) && relief.passes(1, 1, 1, 0) && relief.passes(1, 0, 1, 1));
    NT_EXPECT(relief.passes(1, 2, 2, 2) && relief.passes(2, 1, 1, 1) && !relief.passes(0, 2, 1, 2) && !relief.passes(2, 2, 3, 2));
    for (const Relief::Quad& q : all(relief, 5, 4)) { // nothing stands between its halves
        const bool between = abs(q.at[0].x - 6.0f) < 0.3f && abs(q.at[1].x - 6.0f) < 0.3f && q.at[0].z > 3.1f && q.at[1].z < 8.9f && q.skin != Relief::Skin::Ground;
        NT_EXPECT(!between || q.skin == Relief::Skin::Tread || q.skin == Relief::Skin::Riser);
    }
}

NT_TEST(Relief, NowhereCanOneLookIntoTheGround) {
    // Any hills with any stairs and floors: where the ground of two cells differs, something stands between them
    Pcg32 random(7);
    for (u32 round = 0; round < 40; ++round) {
        constexpr i32 kW = 9, kH = 8;
        Array<i8> levels;
        Array<u8> kinds;
        for (i32 i = 0; i < kW * kH; ++i) levels.push(static_cast<i8>(static_cast<i32>(random.nextU32() % 7) - 2)), kinds.push(static_cast<u8>(random.nextU32() % 3));
        Relief relief;
        relief.make(kW, kH, levels, kinds);
        const Array<Relief::Quad> quads = all(relief, kW, kH);
        for (i32 y = 0; y < kH; ++y) {
            for (i32 x = 1; x < kW; ++x) {
                for (f32 part = 0.03f; part < 1.0f; part += 0.0783f) {
                    const f32 ex = static_cast<f32>(x) * 3.0f, z = (static_cast<f32>(y) + part) * 3.0f;
                    const f32 a = relief.at(ex - 1e-4f, z), b = relief.at(ex + 1e-4f, z);
                    if (abs(a - b) < 0.02f) continue;
                    f32 low = 1e9f, high = -1e9f;
                    for (const Relief::Quad& q : quads) {
                        if ((q.skin != Relief::Skin::Side && q.skin != Relief::Skin::Riser) || abs(q.at[0].x - ex) > 1e-3f || abs(q.at[1].x - ex) > 1e-3f || min(q.at[0].z, q.at[1].z) > z || max(q.at[0].z, q.at[1].z) < z) continue;
                        const f32 t = (z - q.at[0].z) / (q.at[1].z - q.at[0].z);
                        low = min(low, lerp(q.at[0].y, q.at[1].y, t)), high = max(high, lerp(q.at[3].y, q.at[2].y, t));
                    }
                    NT_EXPECT(low < min(a, b) + 0.02f && high > max(a, b) - 0.02f);
                }
                NT_EXPECT_EQ(relief.passes(x - 1, y, x, y), relief.passes(x, y, x - 1, y));
            }
        }
    }
}

NT_TEST(Relief, AChangeMakesTheSameAsMakingItAnew) {
    Pcg32 random(11);
    constexpr i32 kW = 14, kH = 12;
    Array<i8> levels;
    Array<u8> kinds;
    for (i32 i = 0; i < kW * kH; ++i) levels.push(static_cast<i8>(random.nextU32() % 5)), kinds.push(static_cast<u8>(random.nextU32() % 3));
    Relief changed, anew;
    changed.make(kW, kH, levels, kinds);
    for (u32 round = 0; round < 60; ++round) {
        const i32 x = 1 + static_cast<i32>(random.nextU32() % (kW - 2)), y = 1 + static_cast<i32>(random.nextU32() % (kH - 2));
        const u32 at = static_cast<u32>(y * kW + x);
        levels[at] = static_cast<i8>(random.nextU32() % 6), kinds[at] = static_cast<u8>(random.nextU32() % 7);
        NT_REQUIRE(changed.change(x, y, levels[at], kinds[at]));
        anew.make(kW, kH, levels, kinds);
        Array<Relief::Quad> a = all(changed, kW, kH), b = all(anew, kW, kH);
        NT_REQUIRE(a.size() == b.size());
        for (u32 i = 0; i < a.size(); ++i) {
            for (u32 k = 0; k < 4; ++k) NT_EXPECT(length(a[i].at[k] - b[i].at[k]) < 1e-4f && length(a[i].normal[k] - b[i].normal[k]) < 1e-3f);
        }
    }
    NT_EXPECT(!changed.change(0, 3, 9, Relief::Loose)); // what goes on beyond the edge
}

NT_TEST(Relief, PeopleWalkUpAndDownStairsAndSlopes) {
    const char* const rows[] = {"0001233333", "0000003333", "00000a3333", "0000003333", "0001233333"};
    const Relief relief = hills(rows);
    NT_REQUIRE(relief.way(5, 2) == 1);
    Walked ground(all(relief, 10, 5));
    constexpr f32 kSpeeds[] = {1.5f, 4.0f, 7.5f}, kRows[] = {6.8f, 7.5f, 8.2f};
    for (const f32 speed : kSpeeds) {
        for (const f32 z : kRows) {
            f32 off = 0.0f;
            const f32 up = ground.walk({3, 0, z}, {25, 0, z}, speed, off);
            NT_EXPECT(off < 0.15f && abs(up - 1.5f) < 0.06f);
            const f32 down = ground.walk({25, 1.5f, z}, {3, 0, z}, speed, off);
            NT_EXPECT(off < 0.15f && abs(down) < 0.06f);
        }
        f32 off = 0.0f;
        const f32 slope = ground.walk({3, 0, 1.5f}, {25, 0, 1.5f}, speed, off);
        NT_EXPECT(off < 0.15f && abs(slope - 1.5f) < 0.06f);
        ground.walk({3, 0, 4.5f}, {25, 0, 4.5f}, speed, off); // the wall stops them
        NT_EXPECT(off > 6.0f);
    }
}

NT_TEST(Relief, BeyondTheEdgeTheGroundComesBackDown) {
    const char* const rows[] = {"333", "333"};
    const Relief relief = hills(rows);
    NT_EXPECT(relief.beyond());
    NT_EXPECT_NEAR(relief.at(4.5f, 0.1f), 1.5f, 0.05f);
    f32 before = 1.5f;
    for (f32 z = 0.0f; z > -static_cast<f32>(Relief::kMargin) * 3.0f + 0.1f; z -= 0.5f) {
        const f32 here = relief.at(4.5f, z);
        NT_EXPECT(here <= before + 1e-3f && before - here < 0.3f);
        before = here;
    }
    NT_EXPECT_NEAR(before, 0.0f, 0.05f);
}

// --- In a place ---------------------------------------------------------------------------------------------------------------------

namespace {
// '0' to '9': grass at that level. 'a' to 'j': stairs. '#': the wall of a house, '.': its floor and 'D' its door, all at level 2.
// 'T': a tree at level 0, '~': water at level 1, 'R': the town's wall at level 1
struct Town {
    runtime::Engine engine;
    PlaceKit kit;
    packs::medieval::MedievalKit things;
    Place place;
    bool ready = false;
    // levels: below the earth instead, '#' rock, '.' floor, '/' steps, 'D' a door, 'I' a pillar, each as high as they say
    explicit Town(Span<const char* const> rows, Span<const PlacePlan::Home> homes = {}, Span<const char* const> levels = {}) {
        ready = static_cast<bool>(engine.initialize(nullptr)) && things.make(engine);
        if (!ready) return;
        kit.create(engine);
        PlacePlan plan;
        plan.resize(static_cast<u32>(StringView(rows[0]).size()), rows.size(), !levels.empty());
        for (u32 y = 0; y < plan.height; ++y) {
            for (u32 x = 0; x < plan.width; ++x) {
                const char c = rows[y][x];
                if (!levels.empty()) {
                    plan.set(x, y, placeCell(c == '#' ? "rock" : c == '/' ? "steps" : c == 'D' ? "door" : c == 'I' ? "pillar" : "floor"));
                    plan.raise(x, y, levels[y][x] - '4'); // (4 is 0: there is ground below that)
                    continue;
                }
                const bool house = c == '#' || c == '.' || c == 'D';
                plan.set(x, y, placeCell(c == '#' ? "timber_wall" : c == 'D' ? "door" : c == '.' ? "planks" : c == 'T' ? "tree" : c == '~' ? "water" : c == 'R' ? "masonry" : c >= 'a' ? "steps" : "grass"));
                plan.raise(x, y, house ? 2 : c == 'T' ? 0 : c == '~' || c == 'R' ? 1 : c >= 'a' ? c - 'a' : c - '0');
            }
        }
        for (const PlacePlan::Home& home : homes) plan.homes.push(home);
        place.build(engine, kit, things, plan);
        engine.update(1.0 / 60.0);
    }
    ~Town() { place.clear(), engine.shutdown(); }
    // Goes the way there on its own feet
    bool walks(Vec3 from, Vec3 to) {
        physics::CharacterDesc desc;
        desc.position = from + Vec3{0, desc.halfHeight + desc.radius + 0.05f, 0};
        physics::CharacterController who(engine.physics(), desc);
        const f32 dt = 1.0f / 60.0f, foot = desc.halfHeight + desc.radius;
        for (u32 i = 0; i < 3000; ++i) {
            const Vec3 feet = who.position() - Vec3{0, foot, 0}, next = place.way(1, feet, to) - feet, on{next.x, 0, next.z};
            if (length(Vec3{to.x - feet.x, 0, to.z - feet.z}) < 0.2f) return abs(feet.y - to.y) < 0.1f;
            if (length(on) < 1e-3f) return false;
            who.moveWithGravity(normalize(on) * 4.0f, dt);
            if (feet.y < place.relief().low() - 0.4f) return false; // fell out of the world
            engine.update(dt);
        }
        return false;
    }
};
} // namespace

NT_TEST(Relief, APlaceStandsOnItsHills) {
    const char* const rows[] = {"0000000000000000", "0T00000####00000", "0000012#..#21000", "0000012D..#21000", "0000012####21000", "0000011111110000", "00~~100000000000", "RRRR000000000000"};
    Town town(rows);
    NT_REQUIRE(town.ready);
    Place& place = town.place;
    // The house stands level and whole at its height, with its roof, and people come in by its door
    NT_EXPECT(place.houseAt(8, 2) != 0 && place.roofed(place.at(8, 2)));
    NT_EXPECT_NEAR(place.at(8, 2).y, 1.0f, 1e-3f);
    NT_EXPECT_NEAR(place.floorAt(place.at(9, 3)), 1.0f, 1e-3f);
    NT_EXPECT(town.walks(place.at(1, 3), place.at(8, 3)));
    NT_EXPECT(town.walks(place.at(8, 3), place.at(14, 6)));
    // Nobody looks through the hill it stands on
    NT_EXPECT(!place.sees(place.at(3, 5) + Vec3{0, 0.2f, 0}, place.at(13, 5) + Vec3{0, 0.2f, 0}) || place.relief().high() < 1.0f);
    NT_EXPECT(place.sees(place.at(3, 0) + Vec3{0, 1, 0}, place.at(13, 0) + Vec3{0, 1, 0}));
}

NT_TEST(Relief, TheWayGoesByTheStairsAndNotOverALedge) {
    const char* const rows[] = {"0000000000000000000000", "0000000333333330000000", "0000000333333330000000", "0000000333333330000000", "000000a333333330000000", "0000000333333330000000", "0000000000000000000000"};
    Town town(rows);
    NT_REQUIRE(town.ready);
    Place& place = town.place;
    const Vec3 below = place.at(16, 2), above = place.at(12, 2);
    NT_EXPECT_NEAR(above.y, 1.5f, 1e-3f);
    Array<Vec3> course;
    NT_REQUIRE(place.course(below, above, course));
    f32 far = 0.0f;
    for (u32 i = 1; i < course.size(); ++i) far += distance(course[i - 1], course[i]);
    NT_EXPECT(far > 30.0f); // around to the other side, where the stairs are
    NT_EXPECT(town.walks(below, above)); // over the seam of two sections as well
    NT_EXPECT(town.walks(above, below));
    // Somebody below the wall is not seen from the middle of the terrace, and from its edge they are
    NT_EXPECT(!place.sees(place.at(11, 2) + Vec3{0, 1, 0}, place.at(15, 2) + Vec3{-0.8f, 0.5f, 0}));
    NT_EXPECT(place.sees(place.at(14, 2) + Vec3{1.2f, 1.5f, 0}, place.at(17, 2) + Vec3{0, 1, 0}));
}

NT_TEST(Relief, AWholeHouseLevelsItsLot) {
    const u32 kind = packs::models::findKind("Buildings/House");
    const char* const rows[] = {"00000000000", "00000000000", "00111111100", "01222222110", "01222222110", "01222222110", "01111111100", "00000000000"};
    const PlacePlan::Home homes[] = {{.kind = kind, .x = 3, .y = 3, .w = 4, .h = 3, .door = 0, .luck = 5}};
    Town town(rows, homes);
    NT_REQUIRE(town.ready);
    const Relief& relief = town.place.relief();
    for (i32 y = 3; y < 6; ++y) {
        for (i32 x = 3; x < 7; ++x) NT_EXPECT(relief.level(x, y) == 2.0f && !town.place.open(x, y));
    }
    NT_EXPECT(relief.passes(4, 6, 4, 7)); // from the street to its door
}

NT_TEST(Relief, GroundIsLeveledWhileSomebodyStandsThere) {
    const char* const rows[] = {"0000000", "0000000", "0002200", "0002200", "0000000", "0000000"};
    Town town(rows);
    NT_REQUIRE(town.ready);
    Place& place = town.place;
    NT_EXPECT(!town.walks(place.at(1, 2), place.at(3, 2)));
    place.change(2, 2, placeCell("timber_steps"));
    place.update(1.0f / 60.0f, {}, {}), town.engine.update(1.0 / 60.0);
    NT_EXPECT(place.relief().way(2, 2) == 1 && town.walks(place.at(1, 2), place.at(3, 2)));
    place.raise(3, 2, 0), place.raise(3, 3, 0), place.raise(4, 2, 0), place.raise(4, 3, 0);
    place.update(1.0f / 60.0f, {}, {}), town.engine.update(1.0 / 60.0);
    NT_EXPECT(place.at(3, 2).y == 0.0f && town.walks(place.at(1, 2), place.at(3, 2)) && town.walks(place.at(1, 1), place.at(4, 5)));
    // And where all was flat (one cell alone is only a gentle rise)
    place.raise(5, 1, 1);
    place.update(1.0f / 60.0f, {}, {}), town.engine.update(1.0 / 60.0);
    NT_EXPECT(place.at(5, 1).y > 0.1f && town.walks(place.at(1, 1), place.at(5, 1)));
}

// A hall with a dais and a sunken end, and a passage from its door that climbs a meter: rooms below the earth have heights too
NT_TEST(Relief, HallsBelowTheEarthHaveHeightsUnderOneCeiling) {
    const char* const rows[] = {"##################", "#.......##########", "#.......##########", "#.../...D......###", "#.......######.###", "#.../...######.###", "#.......######.###", "##################"};
    const char* const levels[] = {"444444444444444444", "444666444444444444", "444666444444444444", "444444444566666444", "444444444444446444", "422222224444446444", "422222224444446444", "444444444444444444"};
    Town town(rows, {}, levels);
    NT_REQUIRE(town.ready);
    Place& place = town.place;
    const Relief& relief = place.relief();
    // Walls bend no floor and hold none: what they are said to be as high as does not matter
    NT_EXPECT_NEAR(relief.at(1 * kCell + 0.05f, 1.5f * kCell), 0.0f, 1e-3f);
    NT_EXPECT_NEAR(relief.corner(1, 1, 0), 0.0f, 1e-3f);
    Array<Relief::Quad> quads;
    for (i32 x = 0; x < 18; ++x) relief.cell(x, 0, quads), relief.cell(x, 7, quads);
    NT_EXPECT(quads.empty());
    // The hall has one ceiling, a room's height over its dais. The door has its own, and the passage climbs with its floor
    NT_EXPECT_NEAR(place.ceiling(1, 1), place.tall() + 1.0f, 1e-3f);
    NT_EXPECT_NEAR(place.ceiling(4, 2), place.tall() + 1.0f, 1e-3f);
    NT_EXPECT_NEAR(place.ceiling(2, 6), place.tall() + 1.0f, 1e-3f);
    NT_EXPECT_NEAR(place.ceiling(8, 3), place.tall(), 1e-3f);
    NT_EXPECT_NEAR(place.ceiling(14, 6), place.tall() + 1.0f, 1e-3f);
    // Down the steps into the sunken end, out of the door and up the passage, on their own feet
    NT_EXPECT_NEAR(place.at(1, 6).y, -1.0f, 1e-3f);
    NT_EXPECT(relief.way(4, 3) == 0 && relief.way(4, 5) == 0);
    NT_EXPECT(town.walks(place.at(4, 1), place.at(14, 6)));
    NT_EXPECT(town.walks(place.at(14, 6), place.at(1, 6)));
}

NT_TEST(Relief, StairsUpEndAtADoorInTheWall) {
    // Below the earth a flight of five steps against bare rock led nowhere. It has a landing now, as high as its last step
    const char* const rows[] = {"#####", "#...#", "#...#", "#####"};
    const char* const levels[] = {"44444", "44444", "44444", "44444"};
    Town town(rows, {}, levels);
    NT_REQUIRE(town.ready);
    town.place.change(2, 1, placeCell("stairs_up"));
    town.place.update(1.0f / 60.0f, {}, {}), town.engine.update(1.0 / 60.0);
    physics::RayHit hit;
    const Vec3 stair = town.place.at(2, 1);
    NT_REQUIRE(town.engine.physics().raycast(stair + Vec3{0, 2.5f, -1.3f}, {0, -1, 0}, 4.0f, hit));
    NT_EXPECT_NEAR(stair.y + 2.5f - hit.distance, 1.2f, 0.02f);
}
