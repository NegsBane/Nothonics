#ifdef NT_NAVIGATION_JOBS
#include <Nothonics/Jobs/Jobs.h>
#endif
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/Crowd.h>
#include <Nothonics/Navigation/Grid.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::navigation;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;

// 128 by 128 meters with 1200 boxes.
struct Level {
    NavGeometry geometry;
    NavWorld world;
    Level() {
        const geometry::Mesh cube = geometry::makeCube(Vec3{1.0f}).toMesh();
        geometry.add(cube, Mat4::translation({64, -0.5f, 64}) * Mat4::scale({128, 1, 128}));
        Pcg32 random(1);
        for (u32 i = 0; i < 1200; ++i) {
            geometry.add(cube, Mat4::translation({random.nextFloat(2, 126), 1, random.nextFloat(2, 126)}) * Mat4::scale({random.nextFloat(0.5f, 3), 2, random.nextFloat(0.5f, 3)}));
        }
        const NavMeshBuilder builder({}, geometry);
        for (i32 z = builder.firstTile().y; z <= builder.lastTile().y; ++z) {
            for (i32 x = builder.firstTile().x; x <= builder.lastTile().x; ++x) {
                NavMesh tile;
                if (builder.buildTile(x, z, tile)) world.add(tile);
            }
        }
        world.update();
    }
};
Level& level() {
    static Level l;
    return l;
}

void walkCrowd(bench::State& state, u32 count, bool multithreaded) {
#ifdef NT_NAVIGATION_JOBS
    jobs::initialize();
#endif
    CrowdDesc desc;
    desc.multithreaded = multithreaded;
    Crowd crowd(level().world, desc);
    Pcg32 random(2);
    Array<AgentId> ids;
    for (u32 i = 0; i < count; ++i) {
        AgentDesc agent;
        agent.position = level().world.randomPoint(random).position;
        ids.push(crowd.add(agent));
    }
    u32 frame = 0;
    const auto step = [&] {
        for (u32 i = 0; i < count; ++i) {
            if ((frame + i) % 600 == 0) crowd.setGoal(ids[i], level().world.randomPoint(random).position);
        }
        crowd.update(kDt);
        ++frame;
    };
    for (u32 i = 0; i < 600; ++i) step();
    while (state.keepRunning()) step();
    state.setItemsProcessed(count);
#ifdef NT_NAVIGATION_JOBS
    jobs::shutdown();
#endif
}

} // namespace

NT_BENCHMARK(Navigation, BuildTile) { // 32 by 32 meters
    const NavMeshBuilder builder({}, level().geometry);
    NavMesh tile;
    i32 i = 0;
    while (state.keepRunning()) {
        builder.buildTile(i & 3, i >> 2 & 3, tile);
        ++i;
    }
}

NT_BENCHMARK(Navigation, MoveObstacle) {
    NavWorld& world = level().world;
    const Handle handle = world.addObstacle(NavObstacle::makeBox({60, 0.5f, 60}, {1, 0.5f, 1}));
    f32 angle = 0.0f;
    while (state.keepRunning()) {
        angle += 0.1f;
        world.setObstacle(handle, NavObstacle::makeBox({60 + sin(angle), 0.5f, 60}, {1, 0.5f, 1}, angle));
        world.update();
    }
    world.removeObstacle(handle);
    world.update();
}

NT_BENCHMARK(Navigation, FindPath) { // across all of it
    const NavWorld& world = level().world;
    PathFinder finder;
    NavPath path;
    Pcg32 random(3);
    NavPoint points[64];
    for (NavPoint& point : points) point = world.randomPoint(random);
    u32 i = 0;
    while (state.keepRunning()) {
        finder.find(world, points[i & 63], points[(i * 7 + 13) & 63], path);
        ++i;
    }
}

NT_BENCHMARK(Navigation, Raycast) {
    const NavWorld& world = level().world;
    Pcg32 random(3);
    NavPoint points[64];
    for (NavPoint& point : points) point = world.randomPoint(random);
    u32 i = 0;
    f32 sum = 0.0f;
    while (state.keepRunning()) {
        sum += world.raycast(points[i & 63], points[(i * 7 + 13) & 63].position).fraction;
        ++i;
    }
    bench::doNotOptimize(sum);
}

NT_BENCHMARK(Navigation, Crowd1000) { walkCrowd(state, 1000, false); }
NT_BENCHMARK(Navigation, Crowd1000Parallel) { walkCrowd(state, 1000, true); }

NT_BENCHMARK(Navigation, GridPath256) {
    GridMap map(256, 256);
    Pcg32 random(5);
    for (u32 i = 0; i < 256 * 256; ++i) {
        if (random.nextU32() % 100 < 25) map.setCost(map.cellOf(i), 0);
    }
    map.fill({0, 0}, {4, 4}, 1);
    map.fill({251, 251}, {255, 255}, 1);
    GridPathFinder finder;
    Array<Vec2i> path;
    while (state.keepRunning()) finder.find(map, {0, 0}, {255, 255}, path);
}

NT_BENCHMARK(Navigation, FlowField256) {
    GridMap map(256, 256);
    Pcg32 random(5);
    for (u32 i = 0; i < 256 * 256; ++i) {
        if (random.nextU32() % 100 < 25) map.setCost(map.cellOf(i), 0);
    }
    FlowField field;
    const Vec2i goal{128, 128};
    while (state.keepRunning()) field.build(map, {&goal, 1});
    state.setItemsProcessed(256 * 256);
}
