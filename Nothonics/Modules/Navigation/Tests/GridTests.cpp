#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/Grid.h>
#include <Nothonics/Navigation/NavWorld.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::navigation;

namespace {

GridMap fromText(const char* const* rows, u32 count) {
    u32 width = 0;
    while (rows[0][width]) ++width;
    GridMap map(width, count);
    for (u32 y = 0; y < count; ++y) {
        for (u32 x = 0; x < width; ++x) {
            const char c = rows[y][x];
            map.setCost({static_cast<i32>(x), static_cast<i32>(y)}, c == '#' ? GridMap::kBlocked : c == '.' ? static_cast<u8>(1) : static_cast<u8>(c - '0'));
        }
    }
    return map;
}

f32 costOf(const GridMap& map, const Array<Vec2i>& path) {
    f32 sum = 0.0f;
    for (u32 i = 1; i < path.size(); ++i) {
        const bool diagonal = path[i].x != path[i - 1].x && path[i].y != path[i - 1].y;
        sum += static_cast<f32>(map.cost(path[i])) * (diagonal ? 1.414f : 1.0f);
    }
    return sum;
}

GridMap randomMap(Pcg32& random, u32 width, u32 height) {
    GridMap map(width, height);
    for (u32 i = 0; i < width * height; ++i) map.setCost(map.cellOf(i), random.nextU32() % 100 < 28 ? GridMap::kBlocked : random.nextU32() % 10 < 2 ? static_cast<u8>(3) : static_cast<u8>(1));
    return map;
}

} // namespace

NT_TEST(Grid, Paths) {
    const char* const rows[] = {"........", ".####.#.", ".#....#.", ".#.####.", "...#...."};
    const GridMap map = fromText(rows, 5);
    GridPathFinder finder;
    Array<Vec2i> path;
    GridPathOptions straight;
    straight.diagonal = false;
    NT_REQUIRE(finder.find(map, {0, 0}, {5, 2}, path, straight));
    NT_EXPECT(path.size() == 8 && path[0] == Vec2i(0, 0) && path.back() == Vec2i(5, 2)); // over the gap in the first wall
    NT_REQUIRE(finder.find(map, {0, 0}, {5, 4}, path));
    bool steps = true;
    for (u32 i = 1; i < path.size(); ++i) {
        const Vec2i a = path[i - 1], b = path[i];
        steps &= abs(a.x - b.x) <= 1 && abs(a.y - b.y) <= 1 && map.cost(b) != 0 && map.cost({a.x, b.y}) != 0 && map.cost({b.x, a.y}) != 0;
    }
    NT_EXPECT(steps);

    // A closed room: the way leads next to it. Large characters do not fit through gaps.
    const char* const closed[] = {"......", "..###.", "..#.#.", "..###.", "......"};
    const GridMap room = fromText(closed, 5);
    NT_EXPECT(!finder.find(room, {0, 2}, {3, 2}, path) && path.back() == Vec2i(1, 2) && !finder.find(room, {2, 1}, {0, 0}, path) && path.empty());
    const char* const gaps[] = {"....#...", "....#...", "........", "....#...", "....#...", "........", "........", "....#..."};
    const GridMap wall = fromText(gaps, 8);
    GridPathOptions large;
    large.size = 2;
    NT_REQUIRE(finder.find(wall, {1, 1}, {6, 1}, path, large));
    bool low = false;
    for (const Vec2i cell : path) low |= cell.y == 5;
    NT_EXPECT(low);
    // Expensive ground is avoided if the way around is not longer than it is worth.
    const char* const mud[] = {".....", ".999.", "....."};
    NT_REQUIRE(finder.find(fromText(mud, 3), {0, 1}, {4, 1}, path));
    NT_EXPECT(path[2].y != 1);
}

NT_TEST(Grid, FlowFieldsAgreeWithPaths) {
    Pcg32 random(21);
    GridPathFinder finder;
    Array<Vec2i> path;
    FlowField field;
    bool same = true, leads = true;
    u32 found = 0;
    for (u32 round = 0; round < 20; ++round) {
        const GridMap map = randomMap(random, 40, 30);
        const Vec2i goal{static_cast<i32>(random.nextU32() % 40), static_cast<i32>(random.nextU32() % 30)};
        GridPathOptions options;
        options.diagonal = round % 4 != 0;
        options.cutCorners = round % 4 == 1;
        field.build(map, {&goal, 1}, options);
        for (u32 i = 0; i < 30; ++i) {
            const Vec2i from{static_cast<i32>(random.nextU32() % 40), static_cast<i32>(random.nextU32() % 30)};
            const bool reached = finder.find(map, from, goal, path, options);
            same &= reached == (field.distance(from) < FlowField::kUnreachable);
            if (!reached) continue;
            ++found;
            same &= abs(costOf(map, path) - field.distance(from)) < 0.01f; // both are the best there is
            Vec2i at = from;
            for (u32 s = 0; s < 2000 && !(at == goal); ++s) at = field.next(at);
            leads &= at == goal;
        }
    }
    NT_EXPECT(same && leads && found > 200);
}

NT_TEST(Grid, FlowFieldDirections) {
    const char* const rows[] = {"............", "............", ".....##.....", ".....##.....", "............", "............"};
    const GridMap map = fromText(rows, 6);
    FlowField field;
    const Vec2i goals[] = {{11, 3}, {30, 3}};
    field.build(map, goals);
    // Points that follow it from anywhere come to the goal and touch nothing.
    Pcg32 random(4);
    bool arrive = true, free = true;
    for (u32 i = 0; i < 200; ++i) {
        Vec2 p{random.nextFloat(0, 4.9f), random.nextFloat(0, 6)};
        u32 steps = 0;
        for (; steps < 400 && !(floor(p.x) == 11.0f && floor(p.y) == 3.0f); ++steps) {
            p += field.direction(p) * 0.1f;
            free &= map.cost({static_cast<i32>(floor(p.x)), static_cast<i32>(floor(p.y))}) != 0;
        }
        arrive &= steps < 400;
    }
    NT_EXPECT(arrive);
    NT_EXPECT(free);
    NT_EXPECT(field.direction({5.5f, 2.5f}) == Vec2{} && field.direction({-3, 1}) == Vec2{} && field.distance({11, 3}) == 0.0f);
}

NT_TEST(Grid, StraightWays) {
    const char* const rows[] = {".........", ".........", "....#....", ".........", "........."};
    const GridMap map = fromText(rows, 5);
    NT_EXPECT(gridLineOfSight(map, {0, 0}, {8, 1}) && !gridLineOfSight(map, {0, 0}, {8, 4}) && !gridLineOfSight(map, {3, 2}, {4, 3}) && gridLineOfSight(map, {2, 2}, {2, 2}));
    GridPathFinder finder;
    Array<Vec2i> path;
    NT_REQUIRE(finder.find(map, {0, 2}, {8, 2}, path));
    const Vec2i last = path.back();
    smoothGridPath(map, path);
    NT_EXPECT(path.size() >= 3 && path.size() <= 4 && path[0] == Vec2i(0, 2) && path.back() == last);
    bool free = true;
    for (u32 i = 1; i < path.size(); ++i) free &= gridLineOfSight(map, path[i - 1], path[i]);
    NT_EXPECT(free);
}

NT_TEST(Grid, FromWorld) {
    Array<Vec3> positions;
    positions.pushAll(Vec3{0, 0, 0}, Vec3{0, 0, 10}, Vec3{10, 0, 10}, Vec3{10, 0, 0});
    Array<u32> corners;
    corners.pushAll(0u, 1u, 2u, 3u);
    const u16 counts[] = {4};
    NavMesh mesh;
    NT_REQUIRE(mesh.build(move(positions), move(corners), counts));
    NavWorldDesc desc;
    desc.agentRadius = 0.0f;
    NavWorld world(desc);
    world.add(mesh);
    world.addObstacle(NavObstacle::makeBox({5, 0.5f, 5}, {1, 0.5f, 2}));
    world.update();
    const GridMap map = gridFromWorld(world, {{0, -1, 0}, {12, 1, 10}}, 0.5f);
    u32 free = 0;
    for (u32 i = 0; i < map.width() * map.height(); ++i) free += map.cost(map.cellOf(i)) != 0;
    NT_EXPECT(map.width() == 24 && map.height() == 20 && free == 20 * 20 - 4 * 8 && map.cost({10, 10}) == 0 && map.cost({21, 10}) == 0 && map.cost({6, 10}) == 1);
}
