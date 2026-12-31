#include <Nothonics/Test/Test.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Medieval/Kit.h>
#include <Nothonics/Packs/Places/Place.h>
#include <Nothonics/Runtime/Engine.h>

// How a camera that follows somebody gets along in real places: whom it follows is seen, and it does not jump.
using namespace nt;
using namespace nt::runtime;
using namespace nt::packs::places;

#if !NT_PLATFORM_WEB // there are no files
namespace {

struct Hall {
    Engine engine;
    packs::medieval::MedievalKit things;
    PlaceKit kit;
    Place place;
    bool ready = false;

    // '#' wall, '.' floor, D door, X exit (an arch), T tent, ',' grass, t tree
    Hall(Span<const char* const> rows, bool inside, u32 seed = 1) {
        if (!engine.initialize(nullptr) || !things.make(engine)) return;
        kit.create(engine);
        PlacePlan plan;
        plan.resize(static_cast<u32>(StringView(rows[0]).size()), rows.size(), inside);
        plan.seed = seed;
        for (u32 y = 0; y < rows.size(); ++y) {
            for (u32 x = 0; x < plan.width; ++x) {
                const char c = rows[y][x];
                plan.set(x, y, placeCell(c == '#' ? "wall" : c == '.' ? "floor" : c == 'D' ? "door" : c == 'X' ? "exit" : c == 'T' ? "tent" : c == 't' ? "tree" : "grass"));
            }
        }
        place.build(engine, kit, things, plan);
        for (u32 i = 0; i < 30; ++i) engine.update(1.0 / 60.0); // the shapes of the models come from files
        ready = true;
    }
    ~Hall() {
        if (ready) place.clear();
        engine.shutdown();
    }
};

struct Walk {
    f32 seen = 0.0f;    // part of the frames in which nothing solid hides them
    f32 jump = 0.0f;    // the longest way of the camera in one frame, more than they went themselves, m
    f32 nearest = 9.0f; // to them
    f32 swings = 0.0f;  // how far it went in and out again, summed up, m
};

gameplay::FollowCamera behind() { // as characters::Leader has it
    gameplay::FollowCamera camera;
    camera.distance = 3.4f, camera.pivot = {0, 1.5f, 0}, camera.shoulder = {0.5f, 0.15f, 0}, camera.lag = 0.08f, camera.angles.pitch = -0.2f;
    camera.holdTime = 0.5f, camera.returnTime = 1.3f;
    return camera;
}

// Runs from cell to cell and looks where it goes, as a player does, or all the time to one side
Walk walk(Hall& hall, gameplay::FollowCamera camera, Span<const Vec2> cells, f32 look = 9.0f, f32 speed = 5.0f) {
    constexpr f32 dt = 1.0f / 60.0f;
    Engine& engine = hall.engine;
    const auto blocked = [&](Vec3 from, Vec3 to, f32 radius) { return engine.cameraBlocked(from, to, radius); };
    const auto at = [&](Vec2 cell) { return Vec3{(cell.x + 0.5f) * kCell, 0.0f, (cell.y + 0.5f) * kCell}; };
    Vec3 feet = at(cells[0]);
    const Vec3 first = at(cells[1]) - feet;
    camera.angles.yaw = look < 9.0f ? look : atan2(-first.x, -first.z);
    camera.jump(feet);
    engine.seeThrough(feet + Vec3{0, 1.1f, 0}, 1.25f);
    camera.update(dt, feet, blocked);
    Vec3 before = camera.pose().position;
    f32 far = distance(before, feet + camera.pivot);
    Walk out;
    u32 frames = 0, seen = 0;
    const auto frame = [&](Vec3 step) {
        feet += step;
        engine.seeThrough(feet + Vec3{0, 1.1f, 0}, 1.25f);
        camera.update(dt, feet, blocked);
        const Vec3 eye = camera.pose().position;
        u32 free = 0;
        constexpr f32 kHeights[] = {0.9f, 1.3f, 1.7f};
        for (const f32 high : kHeights) free += engine.cameraBlocked(eye, feet + Vec3{0, high, 0}, 0.02f) >= 1.0f;
        ++frames, seen += free >= 2;
        out.jump = max(out.jump, distance(eye, before) - length(step));
        const f32 now = distance(eye, feet + camera.pivot);
        out.nearest = min(out.nearest, now), out.swings += abs(now - far);
        far = now, before = eye;
    };
    for (u32 i = 1; i < cells.size(); ++i) {
        for (Vec3 off = at(cells[i]) - feet; length(off) > 0.05f; off = at(cells[i]) - feet) {
            const f32 turn = wrapAngle((look < 9.0f ? look : atan2(-off.x, -off.z)) - camera.angles.yaw);
            camera.rotate({clamp(turn * 6.0f, -3.0f, 3.0f) * dt, 0});
            frame(off * min(speed * dt / length(off), 1.0f));
        }
    }
    for (u32 i = 0; i < 90; ++i) frame({});
    out.seen = static_cast<f32>(seen) / static_cast<f32>(frames);
    return out;
}

void report(const char* what, const Walk& w) { NT_LOG_INFO("Camera", "%-28s seen %5.1f %%, longest jump %.3f m, nearest %.2f m, in and out %.1f m", what, static_cast<f64>(w.seen * 100.0f), static_cast<f64>(w.jump), static_cast<f64>(w.nearest), static_cast<f64>(w.swings)); }

} // namespace

// Pillars, corners and corridors of a dungeon: whom it follows is seen all the time, and what comes between does not make it jump
NT_TEST(Camera, WalksThroughADungeonWithoutJumps) {
    constexpr const char* kRows[] = {
        "####################",
        "#..................#",
        "#..#.#.#.#.#.#.#...#",
        "#..................#",
        "#..................#",
        "###.################",
        "###.####...........#",
        "###.####.#########.#",
        "###......#########.#",
        "########D#######...#",
        "#..............D...#",
        "#..............#...#",
        "####################"};
    Hall hall({kRows, 13}, true);
    NT_REQUIRE(hall.ready);
    const struct {
        const char* name;
        f32 look; // 9: where they go
        u32 count;
        Vec2 way[7];
    } kWays[] = {{"past a row of pillars", 9.0f, 2, {{2, 3}, {17, 3}}}, {"close by it", 9.0f, 2, {{17, 1.35f}, {2, 1.35f}}}, {"behind it, looking across", 0.0f, 2, {{2, 1}, {17, 1}}}, {"slalom", 9.0f, 7, {{4, 1}, {4, 3}, {6, 3}, {6, 1}, {8, 1}, {8, 3}, {10, 3}}},
                 {"into a corridor", 9.0f, 4, {{6, 3}, {3, 3}, {3, 8}, {8, 8}}}, {"around its corners", 9.0f, 6, {{3, 6}, {3, 8}, {8, 8}, {8, 6}, {18, 6}, {18, 9}}}, {"through doors", 9.0f, 4, {{8, 7}, {8, 10}, {13, 10}, {17, 10}}}};
    for (const auto& one : kWays) {
        gameplay::FollowCamera plain = behind(); // (0) in the log: as it is without feeling ahead, to compare
        plain.feel = 0.0f, plain.holdTime = 0.0f, plain.returnTime = 0.5f;
        report(String::format("%s (0)", one.name).cStr(), walk(hall, plain, Span<const Vec2>(one.way, one.count), one.look));
        const Walk w = walk(hall, behind(), Span<const Vec2>(one.way, one.count), one.look);
        report(one.name, w);
        NT_EXPECT(w.seen > 0.99f);
        // It went 1.9 m from one frame to the next when a pillar came between, and in and out again for each one
        NT_EXPECT(w.jump < 0.32f && w.nearest > 1.1f && w.swings < 9.0f);
    }
    // Standing between pillars and looking all around, first slowly and then fast
    constexpr f32 kSpeeds[] = {1.5f, 4.0f};
    for (u32 turn = 0; turn < 4; ++turn) {
        const f32 speed = kSpeeds[turn / 2];
        const bool feels = turn % 2 != 0;
        gameplay::FollowCamera camera = behind();
        if (!feels) camera.feel = 0.0f, camera.holdTime = 0.0f, camera.returnTime = 0.5f;
        const Vec3 feet{4.5f * kCell, 0, 2.5f * kCell};
        const auto blocked = [&](Vec3 from, Vec3 to, f32 radius) { return hall.engine.cameraBlocked(from, to, radius); };
        camera.jump(feet);
        for (u32 i = 0; i < 60; ++i) camera.update(1.0f / 60.0f, feet, blocked);
        f32 most = 0.0f, before = distance(camera.pose().position, feet);
        for (u32 i = 0; i < 480; ++i) {
            camera.rotate({speed / 60.0f, 0});
            camera.update(1.0f / 60.0f, feet, blocked);
            const f32 now = distance(camera.pose().position, feet);
            most = max(most, abs(now - before)), before = now;
        }
        NT_LOG_INFO("Camera", "Turning at %.1f rad/s%s: at most %.3f m nearer or farther in a frame", static_cast<f64>(speed), feels ? "" : " (0)", static_cast<f64>(most));
        NT_EXPECT(!feels || most < (speed < 2.0f ? 0.16f : 0.4f));
    }
}

// The entrance of a dungeon is an arch in the corner of its first room. It is no wall, so the camera stood in it or behind one
// of its piers: now it passes it and sees through it, and looks into the room
NT_TEST(Camera, WhoeverArrivesInAnArchIsSeen) {
    constexpr const char* kRows[] = {"##########", "##X......#", "#........#", "#........#", "#........#", "##########"};
    Hall hall({kRows, 6}, true);
    NT_REQUIRE(hall.ready);
    const auto blocked = [&](Vec3 from, Vec3 to, f32 radius) { return hall.engine.cameraBlocked(from, to, radius); };
    const auto at = [](f32 x, f32 y) { return Vec3{(x + 0.5f) * kCell, 0.0f, (y + 0.5f) * kCell}; };
    gameplay::FollowCamera camera = behind();
    // Any way that is asked for ends with room behind them and the room before them
    for (u32 i = 0; i < 12; ++i) {
        const Vec3 feet = at(2, 1);
        const f32 wanted = static_cast<f32>(i) * kPi / 6.0f;
        camera.angles.yaw = camera.clearYaw(feet, wanted, blocked);
        camera.jump(feet);
        camera.update(1.0f / 60.0f, feet, blocked);
        const Vec3 eyes = feet + Vec3{0, 1.5f, 0};
        NT_EXPECT(distance(camera.pose().position, eyes) > 1.0f);
        NT_EXPECT(hall.engine.cameraBlocked(eyes, eyes + camera.ahead() * 3.0f, 0.2f) > 0.7f);
    }
    // In the middle of a room nothing is wrong with the way that is asked for
    NT_EXPECT_EQ(camera.clearYaw(at(5, 3), 0.4f, blocked), 0.4f);
}

// In a tent the camera stood in its cloth, or in the head of whoever was in it. It stays outside, and the cloth gives way
NT_TEST(Camera, TentsAndTrunksGiveWay) {
    constexpr const char* kRows[] = {",,,,,,,", ",,,,,,,", ",,,T,,,", ",,,,t,,", ",,,,,,,"};
    for (u32 seed = 1; seed < 9; ++seed) {
        Hall hall({kRows, 5}, false, seed);
        NT_REQUIRE(hall.ready);
        Engine& engine = hall.engine;
        const Vec3 head = hall.place.at(3, 2) + Vec3{0, 1.5f, 0}, trunk = hall.place.at(4, 3) + Vec3{0, 1.5f, 0};
        physics::RayHit hit;
        for (u32 i = 0; i < 8; ++i) {
            const Vec3 way = Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(i) * kPi * 0.25f).rotate({0, 0.6f, 3.4f});
            engine.seeThrough(head, 1.25f);
            NT_EXPECT_EQ(engine.cameraBlocked(head, head + way, 0.2f), 1.0f);
            NT_EXPECT_EQ(engine.cameraBlocked(trunk + way, trunk - way, 0.2f), 1.0f);
            // For everybody else they are as solid as ever, and for a camera that cannot see through them
            NT_EXPECT(engine.physics().raycast(trunk + way, normalize(-way), 4.0f, hit));
            engine.seeThrough({}, 0.0f);
            NT_EXPECT(engine.cameraBlocked(trunk + way, trunk - way, 0.2f) < 1.0f);
        }
    }
}
#endif
