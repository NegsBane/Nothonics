#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>
#include <Nothonics/Navigation/PathFinder.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::navigation;

namespace {

f32 flatDistance(Vec3 a, Vec3 b) { return length(Vec2{a.x - b.x, a.z - b.z}); }

// A rectangle of squares, with the first corner at x, z.
NavMesh makeGrid(f32 x, f32 z, u32 columns, u32 rows, f32 size, f32 y = 0.0f) {
    Array<Vec3> positions;
    Array<u32> corners;
    Array<u16> counts;
    for (u32 r = 0; r <= rows; ++r) {
        for (u32 c = 0; c <= columns; ++c) positions.push({x + static_cast<f32>(c) * size, y, z + static_cast<f32>(r) * size});
    }
    for (u32 r = 0; r < rows; ++r) {
        for (u32 c = 0; c < columns; ++c) {
            const u32 at = r * (columns + 1) + c, below = at + columns + 1;
            corners.pushAll(at, below, below + 1, at + 1);
            counts.push(4);
        }
    }
    NavMesh mesh;
    NT_ASSERT(mesh.build(move(positions), move(corners), counts.span()), "");
    return mesh;
}

void addBox(NavGeometry& level, Vec3 center, Vec3 size, f32 yaw = 0.0f, f32 pitch = 0.0f, u8 area = 0) {
    level.add(geometry::makeCube(Vec3{1.0f}).toMesh(), Mat4::translation(center) * (Quat::fromAxisAngle({0, 1, 0}, yaw) * Quat::fromAxisAngle({0, 0, 1}, pitch)).toMat4() * Mat4::scale(size), area);
}

// Every step of a path can be walked, and it goes from here to there.
bool walkable(const NavWorld& world, const NavPath& path, Vec3 from, Vec3 to) {
    if (path.points.size() < 2 || distance(path.points[0].position, from) > 0.01f || distance(path.points.back().position, to) > 0.01f) return false;
    for (u32 i = 1; i < path.points.size(); ++i) {
        if (path.points[i - 1].link.valid()) continue;
        const NavHit hit = world.raycast({path.points[i - 1].polygon, path.points[i - 1].position}, path.points[i].position);
        if (hit.blocked && flatDistance(hit.end.position, path.points[i].position) > 0.01f) return false;
    }
    return true;
}

// The shortest way there is: over all corners of the borders that see each other.
f32 shortestWay(const NavWorld& world, const NavPoint& from, const NavPoint& to) {
    Array<NavPoint> places;
    places.push(from);
    places.push(to);
    for (u32 t = 0; t < world.tileCount(); ++t) {
        if (!world.tile(t)) continue;
        for (u32 p = 0; p < world.tile(t)->polygons().size(); ++p) {
            for (u32 c = 0; c < world.tile(t)->polygons()[p].count; ++c) places.push({NavWorld::polygonAt(t, p), world.corner(NavWorld::polygonAt(t, p), c)});
        }
    }
    Array<f32> best;
    Array<u8> done;
    for (u32 i = 0; i < places.size(); ++i) best.push(i == 0 ? 0.0f : kMaxF32), done.push(0);
    for (;;) {
        u32 at = ~0u;
        for (u32 i = 0; i < places.size(); ++i) {
            if (!done[i] && best[i] < kMaxF32 && (at == ~0u || best[i] < best[at])) at = i;
        }
        if (at == ~0u || at == 1) return best[1];
        done[at] = 1;
        for (u32 i = 0; i < places.size(); ++i) {
            const f32 there = best[at] + flatDistance(places[at].position, places[i].position);
            if (done[i] || there >= best[i]) continue;
            const NavHit hit = world.raycast(places[at], places[i].position);
            if (!hit.blocked || flatDistance(hit.end.position, places[i].position) < 0.01f) best[i] = there;
        }
    }
}

} // namespace

NT_TEST(NavWorld, MeshesThatTouchAreConnected) {
    // Squares of different sizes: their edges do not match, only the lines they are on do.
    NavWorld world;
    const Handle left = world.add(makeGrid(0, 0, 4, 4, 1.0f)), right = world.add(makeGrid(0, 0, 3, 3, 1.5f), {4.02f, 0.2f, 0.25f});
    const Handle high = world.add(makeGrid(0, 0, 2, 2, 1.0f), {0, 1.0f, 4.0f}); // too high to climb
    NT_EXPECT(world.nearest({1, 0, 1}).polygon == NavWorld::kNone && world.update() && !world.update());
    const NavPoint a = world.nearest({0.5f, 0, 0.5f}), b = world.nearest({8, 0.2f, 4}), c = world.nearest({1, 1, 5});
    NT_REQUIRE(a.valid() && b.valid() && c.valid());
    PathFinder finder;
    NavPath path;
    NT_REQUIRE(finder.find(world, a, b, path));
    NT_EXPECT(path.complete && path.points.size() == 2 && walkable(world, path, a.position, b.position) && isCurrent(world, path));
    NT_EXPECT(finder.find(world, a, c, path) && !path.complete);
    NT_EXPECT(!world.raycast(a, b.position).blocked && world.raycast(a, {0.5f, 0, 9}).blocked);

    // Without the right one, the path ends at the border.
    NT_REQUIRE(finder.find(world, a, b, path));
    world.remove(right);
    NT_EXPECT(isCurrent(world, path));
    world.update();
    NT_EXPECT(!isCurrent(world, path) && !world.nearest({8, 0.2f, 4}).valid() && world.raycast(a, {8, 0, 1}).blocked);
    // And at another place, everything is as before.
    world.remove(high);
    world.shift({1000, 0, -500});
    NT_EXPECT(world.update() && world.nearest({1000.5f, 0, -499.5f}).valid() && !world.nearest({0.5f, 0, 0.5f}).valid());
    world.remove(left);
    world.update();
    NT_EXPECT(world.nodeCount() == 0 && !world.nearest({1000.5f, 0, -499.5f}).valid());
}

NT_TEST(NavWorld, LargeMeshesAreSplit) {
    NavWorld world;
    world.add(makeGrid(0, 0, 60, 60, 1.0f));
    world.update();
    NT_EXPECT(world.tileCount() >= 8 && world.nodeCount() == 3600);
    PathFinder finder;
    NavPath path;
    NT_REQUIRE(finder.find(world, world.nearest({0.5f, 0, 0.5f}), world.nearest({59.5f, 0, 47.3f}), path));
    NT_EXPECT(path.complete && path.points.size() == 2);
}

NT_TEST(NavWorld, WalkingAlongBorders) {
    NavWorld world;
    world.add(makeGrid(0, 0, 10, 10, 1.0f));
    world.addObstacle(NavObstacle::makeBox({5, 0.5f, 5}, {1, 0.5f, 1}));
    world.update();
    const NavPoint start = world.nearest({1, 0, 5.2f});
    const NavHit hit = world.raycast(start, {9, 0, 5.2f});
    NT_EXPECT(hit.blocked && abs(hit.end.position.x - 3.6f) < 0.01f && length(hit.normal - Vec3{-1, 0, 0}) < 1e-3f && abs(hit.fraction - 2.6f / 8.0f) < 1e-3f);
    const NavPoint along = world.walk(start, {9, 0, 6.0f}); // it cannot go in, but down along the side
    NT_EXPECT(abs(along.position.x - 3.6f) < 0.02f && abs(along.position.z - 6.0f) < 0.02f);
    const NavPoint corner = world.walk(start, {-5, 0, -5});
    NT_EXPECT(length(corner.position) < 0.02f);
    NT_EXPECT(length(world.walk(start, {2, 0, 7}).position - Vec3{2, 0, 7}) < 1e-4f);

    Vec3 wall;
    NT_EXPECT(world.nearestWall(world.nearest({3, 0, 5}), 1.0f, wall) && length(wall - Vec3{3.6f, 0, 5}) < 0.01f);
    NT_EXPECT(!world.nearestWall(world.nearest({2, 0, 7.5f}), 1.0f, wall));
    // Thousands of steps in any direction never leave the ground.
    Pcg32 random(7);
    NavPoint at = start;
    bool stays = true;
    for (u32 i = 0; i < 5000; ++i) {
        at = world.walk(at, at.position + Vec3{random.nextFloat(-2, 2), 0, random.nextFloat(-2, 2)});
        const Vec3 p = at.position;
        stays &= p.x > -0.01f && p.z > -0.01f && p.x < 10.01f && p.z < 10.01f && (abs(p.x - 5) > 1.39f || abs(p.z - 5) > 1.39f);
        stays &= length(world.closestPoint(at.polygon, p) - p) < 0.01f;
    }
    NT_EXPECT(stays);
}

NT_TEST(NavWorld, Obstacles) {
    NavWorld world;
    world.add(makeGrid(0, 0, 10, 4, 1.0f));
    // A wall with a gap, and something that hangs above.
    const Handle wall = world.addObstacle(NavObstacle::makeBox({5, 1, 1.2f}, {0.2f, 1, 1.5f}));
    world.addObstacle(NavObstacle::makeBox({2, 3, 2}, {1, 0.2f, 1}));
    world.update();
    const NavPoint a = world.nearest({1, 0, 1}), b = world.nearest({9, 0, 1});
    PathFinder finder;
    NavPath path;
    NT_REQUIRE(finder.find(world, a, b, path) && path.complete);
    const f32 around = 2.0f * length(Vec2{3.4f, 2.1f}) + 1.2f;
    NT_EXPECT(path.points.size() == 4 && abs(path.length() - around) < 0.01f && walkable(world, path, a.position, b.position));
    NT_EXPECT(world.nearest({2, 0, 2}, 0.1f).valid() && !world.nearest({5, 0, 1}, 0.3f).valid());

    // The gap closes.
    NT_REQUIRE(world.setObstacle(wall, NavObstacle::makeBox({5, 1, 2}, {0.2f, 1, 3})));
    NT_EXPECT(isCurrent(world, path) && world.update() && !isCurrent(world, path));
    NT_EXPECT(finder.find(world, world.nearest(a.position), world.nearest(b.position), path) && !path.complete);
    NT_EXPECT(path.points.back().position.x > 4.0f && path.points.back().position.x < 4.41f);
    world.removeObstacle(wall);
    world.update();
    NT_EXPECT(finder.find(world, world.nearest(a.position), world.nearest(b.position), path) && path.complete && path.points.size() == 2);

    // Ground that costs more: a short way through is taken, a long one is not.
    NavMesh costly = makeGrid(0, 0, 10, 4, 1.0f);
    Array<NavArea> areas;
    areas.push({"Ground", 1.0f});
    areas.push({"Mud", 10.0f});
    costly.setAreas(move(areas));
    NavWorld second;
    second.add(costly);
    NavObstacle mud = NavObstacle::makeBox({5, 0, 1.5f}, {2, 0.5f, 1.5f});
    mud.area = 1;
    const Handle puddle = second.addObstacle(mud);
    second.update();
    const NavPoint from = second.nearest({1, 0, 1}), to = second.nearest({9, 0, 1});
    NT_REQUIRE(finder.find(second, from, to, path) && path.complete);
    NT_EXPECT(path.points.size() == 4 && abs(path.cost - (2.0f * length(Vec2{2, 2}) + 4.0f)) < 0.01f);
    NavFilter boots;
    boots.factors[1] = 0.1f;
    NT_EXPECT(finder.find(second, from, to, path, boots) && path.points.size() == 2);
    mud.corners[0].y = mud.corners[3].y = -1.0f;
    for (Vec2& corner : mud.corners) corner.y = corner.y > 2.0f ? 5.0f : corner.y;
    second.setObstacle(puddle, mud);
    second.update();
    NT_EXPECT(finder.find(second, second.nearest(from.position), second.nearest(to.position), path) && path.complete && path.cost > 40.0f);
    NavFilter shoes;
    shoes.allowed = ~2ull;
    NT_EXPECT(finder.find(second, second.nearest(from.position), second.nearest(to.position), path, shoes) && !path.complete);
}

NT_TEST(NavWorld, Links) {
    NavWorld world;
    world.add(makeGrid(0, 0, 4, 4, 1.0f));
    NavMesh other = makeGrid(8, 0, 4, 4, 1.0f, 2.0f);
    world.add(other);
    NavLink jump;
    jump.from = {3.8f, 0, 2};
    jump.to = {8.2f, 2, 2};
    const Handle door = world.addLink(jump);
    jump.from.z = jump.to.z = 3.8f;
    jump.twoWay = false;
    world.addLink(jump);
    world.update();
    const NavPoint a = world.nearest({1, 0, 2}), b = world.nearest({11, 2, 2});
    PathFinder finder;
    NavPath path;
    NT_REQUIRE(finder.find(world, a, b, path) && path.complete && path.points.size() == 4);
    NT_EXPECT(path.points[1].link == door && !path.points[1].backwards && length(path.points[2].position - Vec3{8.2f, 2, 2}) < 1e-5f);
    NT_REQUIRE(finder.find(world, b, a, path) && path.complete && path.points.size() == 4);
    NT_EXPECT(path.points[1].link == door && path.points[1].backwards && isCurrent(world, path));
    // A door that is locked: there is the other way, in one direction.
    world.setLinkEnabled(door, false);
    NT_EXPECT(!isCurrent(world, path) && finder.find(world, a, b, path) && path.complete && path.points[1].link != door && walkable(world, path, a.position, b.position));
    NT_EXPECT(finder.find(world, b, a, path) && !path.complete);
    NT_EXPECT(world.findLink({3.9f, 0, 2}) == door && !world.findLink({0, 0, 0}).valid());
    world.removeLink(door);
    NT_EXPECT(world.update() && !world.link(door));
}

NT_TEST(PathFinder, InSteps) {
    NavWorld world;
    world.add(makeGrid(0, 0, 40, 40, 1.0f));
    const Handle wall = world.addObstacle(NavObstacle::makeBox({20, 1, 18}, {0.2f, 1, 20}));
    world.update();
    const NavPoint a = world.nearest({2, 0, 2}), b = world.nearest({38, 0, 2});
    PathFinder whole, steps;
    NavPath expected, path;
    NT_REQUIRE(whole.find(world, a, b, expected) && expected.complete);
    steps.begin(a, b);
    u32 count = 0, used = 0;
    while (!steps.step(world, 50, path, &used) && count < 1000) ++count;
    NT_EXPECT(count > 5 && used <= 50 && path.complete && path.length() == expected.length());
    // The world changes in the middle: the result is one for the new world.
    steps.begin(a, b);
    steps.step(world, 50, path);
    world.removeObstacle(wall);
    world.update();
    while (!steps.step(world, 50, path)) {}
    NT_EXPECT(path.complete && path.points.size() == 2 && isCurrent(world, path));
    NavPathOptions few;
    few.maxPolygons = 10;
    NT_EXPECT(whole.find(world, world.nearest({2, 0, 2}), world.nearest({38, 0, 2}), path, {}, few) && !path.complete);
}

NT_TEST(PathFinder, IsNearlyShortest) {
    Pcg32 random(3);
    PathFinder finder;
    NavPath path;
    f32 worst = 1.0f, sum = 0.0f;
    u32 count = 0;
    bool fine = true;
    for (u32 scene = 0; scene < 12; ++scene) {
        NavWorld world;
        world.add(makeGrid(0, 0, 4, 4, 5.0f));
        for (u32 i = 0; i < 14; ++i) {
            world.addObstacle(NavObstacle::makeBox({random.nextFloat(1, 19), 0.5f, random.nextFloat(1, 19)}, {random.nextFloat(0.2f, 2.5f), 0.5f, random.nextFloat(0.2f, 1.0f)}, random.nextFloat(0, 3)));
        }
        world.update();
        for (u32 i = 0; i < 6; ++i) {
            const NavPoint a = world.randomPoint(random), b = world.randomPoint(random);
            const f32 best = shortestWay(world, a, b);
            if (!finder.find(world, a, b, path) || path.complete != (best < kMaxF32)) {
                fine = false;
                NT_LOG_ERROR("NavigationTests", "scene %u path %u: complete %d, shortest %g", scene, i, path.complete, static_cast<f64>(best));
                continue;
            }
            if (!path.complete) continue;
            if (!walkable(world, path, a.position, b.position)) NT_LOG_ERROR("NavigationTests", "scene %u path %u: not walkable", scene, i);
            fine &= walkable(world, path, a.position, b.position);
            const f32 ratio = path.length() / max(best, 1e-3f);
            fine &= ratio > 0.999f;
            worst = max(worst, ratio);
            sum += ratio;
            ++count;
        }
    }
    NT_LOG_INFO("NavigationTests", "%u paths, %.2f %% longer than the shortest on average, at most %.1f %%", count, static_cast<f64>((sum / static_cast<f32>(count) - 1.0f) * 100.0f), static_cast<f64>((worst - 1.0f) * 100.0f));
    NT_EXPECT(fine && count > 40 && sum / static_cast<f32>(count) < 1.02f && worst < 1.25f);
}

NT_TEST(PathFinder, RoundCorners) {
    NavWorld world;
    world.add(makeGrid(0, 0, 10, 10, 1.0f));
    world.addObstacle(NavObstacle::makeBox({5, 0.5f, 3}, {0.5f, 0.5f, 3.5f}));
    world.update();
    PathFinder finder;
    NavPath path;
    const NavPoint a = world.nearest({1, 0, 2}), b = world.nearest({9, 0, 2});
    NT_REQUIRE(finder.find(world, a, b, path) && path.complete);
    const auto sharpest = [&] {
        f32 most = 0.0f;
        for (u32 i = 1; i + 1 < path.points.size(); ++i) {
            const Vec3 in = normalize(path.points[i].position - path.points[i - 1].position), out = normalize(path.points[i + 1].position - path.points[i].position);
            most = max(most, acos(clamp(dot(in, out), -1.0f, 1.0f)));
        }
        return most;
    };
    const f32 sharp = sharpest(), before = path.length();
    roundCorners(world, path, 1.0f);
    NT_EXPECT(sharp > 0.8f && sharpest() < sharp * 0.6f && path.length() < before * 1.1f && walkable(world, path, a.position, b.position));
}

NT_TEST(NavMeshBuilder, Level) {
    // Ground with a pillar, a ramp up to a platform above the ground, stairs down from it, and a crate that is too high.
    NavGeometry level;
    addBox(level, {10, -0.5f, 10}, {60, 1, 60});
    addBox(level, {5, 2, 5}, {1, 4, 1}, 0.6f);
    addBox(level, {10, 2.9f, 14}, {8, 0.2f, 4});
    addBox(level, {3.0f, 1.45f, 14}, {7.0f, 0.2f, 3}, 0.0f, 0.44f); // up along x
    for (u32 i = 0; i < 10; ++i) addBox(level, {14.2f + 0.4f * static_cast<f32>(i), 1.35f - 0.15f * static_cast<f32>(i), 14}, {0.4f, 3.0f - 0.3f * static_cast<f32>(i), 3});
    addBox(level, {20, 0.5f, 5}, {3, 1, 3});
    NavMeshSettings settings;
    settings.tileSize = 12.0f;
    NavMeshBuilder builder(settings, level);
    NavMesh mesh;
    NT_REQUIRE(builder.build(mesh));
    NavWorld world, tiles;
    world.add(mesh);
    world.update();
    u32 polygons = 0;
    for (i32 z = builder.firstTile().y; z <= builder.lastTile().y; ++z) {
        for (i32 x = builder.firstTile().x; x <= builder.lastTile().x; ++x) {
            NavMesh tile;
            if (!builder.buildTile(x, z, tile)) continue;
            polygons += static_cast<u32>(tile.polygons().size());
            tiles.add(tile);
        }
    }
    tiles.update();
    NT_LOG_INFO("NavigationTests", "%u polygons in %u tiles", polygons, tiles.tileCount());
    NT_EXPECT(polygons == mesh.polygons().size() && polygons < 400);

    const NavWorld* const both[] = {&world, &tiles};
    for (const NavWorld* w : both) {
        const NavPoint ground = w->nearest({0, 0, 0}), under = w->nearest({10, 0, 14}, 1.0f), top = w->nearest({10, 3, 14}, 1.0f), crate = w->nearest({20, 1, 5}, 0.9f);
        NT_REQUIRE(ground.valid() && under.valid() && top.valid() && crate.valid());
        NT_EXPECT(abs(ground.position.y) < 0.05f && abs(under.position.y) < 0.05f && abs(top.position.y - 3.0f) < 0.05f);
        PathFinder finder;
        NavPath path;
        NT_REQUIRE(finder.find(*w, ground, top, path));
        NT_EXPECT(path.complete && walkable(*w, path, ground.position, top.position));
        // From below to above: over the ramp or the stairs, 7 meters or so to the side and back.
        NT_REQUIRE(finder.find(*w, under, top, path));
        NT_EXPECT(path.complete && path.length() > 14.0f && path.length() < 22.0f);
        NT_EXPECT(finder.find(*w, ground, crate, path) && !path.complete);
        // The radius is kept from the pillar, and from the edge of the platform.
        NT_EXPECT(!w->nearest({5, 0, 5}, 0.75f).valid() && !w->nearest({10, 3, 15.9f}, 0.2f).valid() && w->nearest({10, 3, 15.5f}, 0.15f).valid());
        // Points of the mesh are where the ground is: on the ramp too.
        const NavPoint ramp = w->nearest({3, 1.55f, 14}, 0.3f);
        NT_EXPECT(ramp.valid() && abs(ramp.position.y - 1.56f) < 0.12f);
    }
}

NT_TEST(NavMeshBuilder, RandomLevels) {
    // Whatever stands around, the ground that is not near anything is in the mesh, nothing else is, and tiles fit together.
    Pcg32 random(11);
    u32 missing = 0, wrong = 0, lost = 0, samples = 0;
    for (u32 scene = 0; scene < 8; ++scene) {
        NavGeometry level;
        addBox(level, {0, -0.5f, 0}, {40, 1, 40});
        struct Box {
            Vec3 center, half;
            f32 yaw;
        };
        Array<Box> boxes;
        for (u32 i = 0; i < 60; ++i) {
            const Box box{{random.nextFloat(-19, 19), 1, random.nextFloat(-19, 19)}, {random.nextFloat(0.2f, 1.5f), 1, random.nextFloat(0.2f, 1.5f)}, random.nextFloat(0, 3)};
            boxes.push(box);
            addBox(level, box.center, box.half * 2.0f, box.yaw);
        }
        NavMeshSettings settings;
        settings.tileSize = 9.0f;
        const NavMeshBuilder builder(settings, level);
        NavWorld world;
        for (i32 z = builder.firstTile().y; z <= builder.lastTile().y; ++z) {
            for (i32 x = builder.firstTile().x; x <= builder.lastTile().x; ++x) {
                NavMesh tile;
                if (builder.buildTile(x, z, tile)) world.add(tile);
            }
        }
        world.update();
        const auto room = [&](Vec3 p) { // to the nearest box or the edge of the ground
            f32 least = 20.0f - max(abs(p.x), abs(p.z));
            for (const Box& box : boxes) {
                const f32 dx = p.x - box.center.x, dz = p.z - box.center.z, c = cos(box.yaw), s = sin(box.yaw);
                const f32 x = max(abs(c * dx - s * dz) - box.half.x, 0.0f), z = max(abs(s * dx + c * dz) - box.half.z, 0.0f);
                least = min(least, length(Vec2{x, z}));
            }
            return least;
        };
        for (u32 i = 0; i < 2000; ++i) {
            const Vec3 p{random.nextFloat(-20, 20), 0, random.nextFloat(-20, 20)};
            const f32 space = room(p);
            const NavPoint found = world.nearest(p, 0.5f);
            const bool on = found.valid() && flatDistance(found.position, p) < 0.01f;
            ++samples;
            missing += !on && space > 0.85f; // more than an island has
            wrong += on && space < 0.1f;
        }
        // One can walk between all places that can be walked between: straight ways with room are never blocked.
        for (u32 i = 0; i < 400; ++i) {
            const Vec3 p{random.nextFloat(-18, 18), 0, random.nextFloat(-18, 18)}, q = p + Vec3{random.nextFloat(-6, 6), 0, random.nextFloat(-6, 6)};
            bool free = true;
            for (u32 k = 0; k <= 60 && free; ++k) free = room(lerp(p, q, static_cast<f32>(k) / 60.0f)) > 0.9f;
            const NavPoint from = world.nearest(p, 0.5f);
            if (free && (!from.valid() || world.raycast(from, q).blocked)) {
                ++lost;
                const NavHit hit = world.raycast(from, q);
                NT_LOG_ERROR("NavigationTests", "scene %u: %g %g to %g %g stops at %g %g, border %g %g, valid %d", scene, static_cast<f64>(p.x), static_cast<f64>(p.z), static_cast<f64>(q.x), static_cast<f64>(q.z), static_cast<f64>(hit.end.position.x), static_cast<f64>(hit.end.position.z), static_cast<f64>(hit.normal.x), static_cast<f64>(hit.normal.z), from.valid());
            }
        }
    }
    NT_LOG_INFO("NavigationTests", "%u samples: %u missing, %u wrong, %u ways lost", samples, missing, wrong, lost);
    NT_EXPECT(missing == 0 && wrong == 0 && lost == 0);
}

NT_TEST(NavMeshBuilder, Hills) {
    NavGeometry level;
    Array<Vec3> positions;
    Array<u32> indices;
    const auto height = [](f32 x, f32 z) { return 2.0f * sin(x * 0.25f) * cos(z * 0.2f); };
    constexpr u32 kSize = 80;
    for (u32 z = 0; z <= kSize; ++z) {
        for (u32 x = 0; x <= kSize; ++x) {
            const f32 px = static_cast<f32>(x) * 0.5f, pz = static_cast<f32>(z) * 0.5f;
            positions.push({px, height(px, pz), pz});
        }
    }
    for (u32 z = 0; z < kSize; ++z) {
        for (u32 x = 0; x < kSize; ++x) {
            const u32 at = z * (kSize + 1) + x, below = at + kSize + 1;
            indices.pushAll(at, below, below + 1, at, below + 1, at + 1);
        }
    }
    level.add(positions.span(), indices.span());
    NavMesh mesh;
    NT_REQUIRE(NavMeshBuilder({}, level).build(mesh));
    NavWorld world;
    world.add(mesh);
    world.update();
    Pcg32 random(5);
    f32 worst = 0.0f;
    u32 lost = 0;
    for (u32 i = 0; i < 20000; ++i) {
        const f32 x = random.nextFloat(1, 39), z = random.nextFloat(1, 39);
        const NavPoint point = world.nearest({x, height(x, z), z});
        if (!point.valid() || flatDistance(point.position, {x, 0, z}) > 0.5f) ++lost;
        else worst = max(worst, abs(world.heightAt(point.polygon, {x, 0, z}) - height(x, z)));
        const Vec3 to{random.nextFloat(1, 39), 0, random.nextFloat(1, 39)};
        if (point.valid() && world.raycast(point, to).blocked) {
            ++lost;
            const NavHit hit = world.raycast(point, to);
            NT_LOG_ERROR("NavigationTests", "to %g %g stops at %.5f %.5f, fraction %g", static_cast<f64>(to.x), static_cast<f64>(to.z), static_cast<f64>(hit.end.position.x), static_cast<f64>(hit.end.position.z), static_cast<f64>(hit.fraction));
        }
    }
    NT_LOG_INFO("NavigationTests", "hills: %u polygons, at most %.2f m off, %u lost", static_cast<u32>(mesh.polygons().size()), static_cast<f64>(worst), lost);
    NT_EXPECT(lost == 0 && worst < 0.45f);
}
