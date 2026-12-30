// What somebody looks at, the way that lights show them, and where they stand to work, without a GPU.

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Places/Guide.h>
#include <Nothonics/Packs/Places/Place.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::places;
using namespace nt::runtime;

namespace {
struct Yard {
    Engine engine;
    PlaceKit kit;
    packs::medieval::MedievalKit things;
    Place place;
    bool ready = false;

    // '#' wall, 'R' rock, 'D' door, 't' table, 'T' tree, '.' grass
    explicit Yard(Span<const char* const> rows, bool inside = false) {
        ready = static_cast<bool>(engine.initialize(nullptr)) && things.make(engine);
        if (!ready) return;
        kit.create(engine);
        PlacePlan plan;
        plan.resize(static_cast<u32>(StringView(rows[0]).size()), rows.size(), inside);
        for (u32 y = 0; y < plan.height; ++y) {
            for (u32 x = 0; x < plan.width; ++x) {
                const char c = rows[y][x];
                plan.set(x, y, placeCell(c == '#' ? "timber_wall" : c == 'R' ? "rock" : c == 'D' ? "door" : c == 't' ? "table" : c == 'T' ? "tree" : inside ? "floor" : "grass"));
            }
        }
        place.build(engine, kit, things, plan);
        for (u32 i = 0; i < 4; ++i) place.update(1.0f / 60.0f, {}, {}), engine.update(1.0 / 60.0);
    }
    ~Yard() { place.clear(), engine.shutdown(); }
    // Somebody in the middle of a cell looks over their shoulder at a point, as Leader has the camera
    Place::Sight looks(Vec3 feet, Vec3 at, f32 reach = 12.0f) const {
        const Vec3 to = normalize(at - (feet + Vec3{0, 1.6f, 0})), eye = feet + Vec3{0, 1.6f, 0} - to * 3.4f;
        return place.lookedAt(eye, to, feet, reach);
    }
};
constexpr const char* kYard[] = {"..............", "..............", "......T.......", "..............", "..R...........", "..............", ".........###..", ".........#.#..", ".........###..", ".............."};
bool is(const Place::Sight& s, i32 x, i32 y) { return s.x == x && s.y == y; }
} // namespace

// The tile in the middle of the view, near or some way off, and not the one before one's feet
NT_TEST(Places, OneLooksAtTheTileInTheMiddleOfTheView) {
    Yard yard(kYard);
    NT_REQUIRE(yard.ready);
    const Place& place = yard.place;
    const Vec3 feet = place.at(4, 6);
    for (i32 x = 1; x <= 8; ++x) {
        for (i32 y = 3; y <= 9; ++y) {
            const Vec3 at = place.at(x, y);
            if (length(at - feet) > 11.0f || length(at - feet) < 2.0f || (x <= 2 && y <= 4)) continue; // (the boulder, and what it hides)
            const Place::Sight seen = yard.looks(feet, at);
            NT_EXPECT(is(seen, x, y) && !seen.thing);
        }
    }
    // What stands there counts from where it is seen: a boulder, a trunk, a wall
    NT_EXPECT(is(yard.looks(place.at(2, 7), place.at(2, 4) + Vec3{0, 1.0f, 0}), 2, 4));
    NT_EXPECT(yard.looks(place.at(2, 7), place.at(2, 4) + Vec3{0, 1.0f, 0}).thing);
    const Place::Sight tree = yard.looks(place.at(6, 5), place.at(6, 2) + Vec3{0, 1.3f, 0});
    NT_EXPECT(is(tree, 6, 2) && tree.thing);
    NT_EXPECT(is(yard.looks(place.at(10, 3), place.at(10, 6) + Vec3{0, 1.6f, 0}), 10, 6));
    // Never farther than one can reach, also where the look goes far over the ground; and nothing in the sky
    const Place::Sight far = yard.looks(place.at(3, 1), place.at(13, 1) + Vec3{0, 1.4f, 0});
    NT_EXPECT(far.y == 1 && far.x == 7);
    NT_EXPECT(yard.looks(feet, feet + Vec3{1, 6, -2}).x < 0);
    // At the edge of the plan the last cell that way
    NT_EXPECT(is(yard.looks(place.at(12, 1), place.at(13, 1) + Vec3{9, 0, 0}), 13, 1));
}

// Between two cells the look stays with the one it was on, and it does not follow a hand that trembles
NT_TEST(Places, ALookDoesNotFlicker) {
    Yard yard(kYard);
    NT_REQUIRE(yard.ready);
    const Place& place = yard.place;
    const Vec3 feet = place.at(4, 8);
    Gaze gaze;
    u32 changes = 0;
    const auto look = [&](Vec3 at, u32 frames) {
        for (u32 i = 0; i < frames; ++i) {
            const Vec3 to = normalize(at - (feet + Vec3{0, 1.6f, 0}));
            changes += gaze.update(place, feet + Vec3{0, 1.6f, 0} - to * 3.4f, to, feet, 12.0f, 1.0f / 60.0f);
        }
    };
    look(place.at(4, 6), 20);
    NT_EXPECT_EQ(changes, 1u);
    NT_EXPECT(is(gaze.now(), 4, 6));
    const Vec3 border = place.at(4, 6) + Vec3{0.5f * kCell, 0, 0};
    for (u32 i = 0; i < 120; ++i) look(border + Vec3{i % 2 ? 0.12f : -0.12f, 0, 0}, 1);
    NT_EXPECT_EQ(changes, 1u);
    look(place.at(5, 6), 12);
    NT_EXPECT_EQ(changes, 2u);
    NT_EXPECT(is(gaze.now(), 5, 6));
    for (u32 i = 0; i < 120; ++i) look(border + Vec3{i % 2 ? 0.12f : -0.12f, 0, 0}, 1);
    NT_EXPECT_EQ(changes, 2u);
}

// Lights lead around the walls to the end, stay where they are while somebody walks along them, and are gone when they are there
NT_TEST(Places, LightsLeadAroundWallsToTheEnd) {
    static constexpr const char* kMaze[] = {"RRRRRRRRRRR", "R...R.....R", "R...R.R...R", "R...R.R...R", "R.....R...R", "RRRRRRRRRRR"};
    Yard yard(kMaze, true);
    NT_REQUIRE(yard.ready);
    Place& place = yard.place;
    Guide guide;
    guide.create(yard.engine);
    const Vec3 end = place.at(9, 1);
    Vec3 feet = place.at(1, 1);
    const auto way = [&](Vec3 from, Vec3 to, Array<Vec3>& points) { return place.course(from, to, points); };
    const auto ground = [&](Vec3 at) { return place.floorAt(at); };
    NT_EXPECT(!guide.update(1.0f / 60.0f, feet, way, ground));
    NT_EXPECT(guide.lights().empty()); // nobody has asked for it
    guide.lead(end, 1.8f);
    for (u32 i = 0; i < 60; ++i) NT_EXPECT(!guide.update(1.0f / 60.0f, feet, way, ground));
    NT_EXPECT(guide.lights().size() > 8u && guide.lights().size() <= Guide::kMost && !guide.blocked());
    for (const Guide::Light& light : guide.lights()) {
        i32 x, y;
        x = static_cast<i32>(floor(light.at.x / kCell)), y = static_cast<i32>(floor(light.at.z / kCell));
        NT_EXPECT(place.open(x, y) && light.at.y > 0.1f && light.at.y < 0.8f);
    }
    // One of them, far along the way: it does not move while they walk
    const Guide::Light seen = guide.lights()[2];
    bool there = false;
    u32 steps = 0;
    for (; steps < 1200 && !there; ++steps) {
        const Vec3 next = place.way(1, feet, end) - feet;
        feet = feet + next * (min(0.06f, length(next)) / max(length(next), 1e-4f));
        there = guide.update(1.0f / 60.0f, feet, way, ground);
        if (steps != 40) continue;
        for (const Guide::Light& light : guide.lights()) {
            if (light.index == seen.index) NT_EXPECT(distance(light.at, seen.at) < 0.3f);
        }
    }
    NT_EXPECT(there && !guide.leads() && distance(feet, end) < 2.0f);
    for (u32 i = 0; i < 90; ++i) NT_EXPECT(!guide.update(1.0f / 60.0f, feet, way, ground)); // told once
    NT_EXPECT(guide.lights().empty());
    // A wall is built across the only way: no lights lead into it
    feet = place.at(1, 1);
    guide.lead(end, 1.8f);
    place.change(4, 4, placeCell("rock"));
    for (u32 i = 0; i < 30; ++i) guide.update(1.0f / 60.0f, feet, way, ground);
    NT_EXPECT(guide.blocked() && guide.lights().empty() && guide.leads());
    place.change(4, 4, placeCell("floor"));
    for (u32 i = 0; i < 60; ++i) guide.update(1.0f / 60.0f, feet, way, ground);
    NT_EXPECT(!guide.blocked() && !guide.lights().empty());
    guide.clear();
}

// Whoever hunts somebody behind closed walls comes as near as one can, and in when a wall falls
NT_TEST(Places, WaysLeadAsNearAsOneGets) {
    Yard yard(kYard);
    NT_REQUIRE(yard.ready);
    Place& place = yard.place;
    const Vec3 within = place.at(10, 7);
    const auto walk = [&](Vec3 from) {
        for (u32 i = 0; i < 1500; ++i) {
            const Vec3 next = place.way(1, from, within, 0.3f, true) - from;
            const f32 off = length(next);
            if (off < 1e-3f) break;
            from = from + next * (min(0.1f, off) / off);
            place.update(1.0f / 60.0f, {}, from);
        }
        return from;
    };
    NT_EXPECT_NEAR(distance(place.way(2, place.at(1, 1), within), place.at(1, 1)), 0.0f, 1e-3f); // others do not come
    const Vec3 near = walk(place.at(1, 1));
    NT_EXPECT(distance(near, within) < 7.5f && distance(near, within) > 2.0f);
    place.change(9, 7, placeCell("grass"));
    NT_EXPECT(distance(walk(near), within) < 0.2f);
}

// Whoever works on a tree or a boulder stands beside it, on the side they come from
NT_TEST(Places, WorkersStandBesideWhatTheyWorkOn) {
    Yard yard(kYard);
    NT_REQUIRE(yard.ready);
    const Place& place = yard.place;
    Vec3 at;
    NT_REQUIRE(place.beside(6, 2, place.at(6, 6), at));
    NT_EXPECT_NEAR(at.x, place.at(6, 2).x, 0.01f);
    NT_EXPECT(at.z > place.at(6, 2).z + 1.5f && at.z < place.at(6, 3).z);
    NT_REQUIRE(place.beside(3, 3, place.at(0, 0), at));
    NT_EXPECT(distance(at, place.at(3, 3)) < 0.01f);
}
