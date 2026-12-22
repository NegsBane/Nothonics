#include <Nothonics/ECS/ECS.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::ecs;
using bench::doNotOptimize;

namespace {
struct Position { Vec3 value; };
struct Velocity { Vec3 value; };
struct Health { i32 value = 100; };

constexpr u32 kEntities = 1 << 20;

void populate(World& world) {
    for (u32 i = 0; i < kEntities; ++i) {
        world.create(Position{{static_cast<f32>(i), 0, 0}}, Velocity{{1, 2, 3}});
    }
}
} // namespace

// Position += Velocity * dt over a million entities.
NT_BENCHMARK(Ecs, IterateEach) {
    World world;
    populate(world);
    Query query = world.query(QueryDesc().write<Position>().read<Velocity>());
    while (state.keepRunning()) {
        query.each<Position, const Velocity>([](Position& p, const Velocity& v) { p.value += v.value * 0.016f; });
    }
    state.setItemsProcessed(kEntities);
}

NT_BENCHMARK(Ecs, IterateChunks) {
    World world;
    populate(world);
    Query query = world.query(QueryDesc().write<Position>().read<Velocity>());
    while (state.keepRunning()) {
        query.eachChunk([](ChunkView& chunk) {
            Position* p = chunk.write<Position>();
            const Velocity* v = chunk.read<Velocity>();
            for (u32 i = 0, n = chunk.count(); i < n; ++i) p[i].value += v[i].value * 0.016f;
        });
    }
    state.setItemsProcessed(kEntities);
}

NT_BENCHMARK(Ecs, IterateParallel) {
    jobs::initialize();
    {
        World world;
        populate(world);
        Query query = world.query(QueryDesc().write<Position>().read<Velocity>());
        while (state.keepRunning()) {
            query.parallelEachChunk([](ChunkView& chunk) {
                Position* p = chunk.write<Position>();
                const Velocity* v = chunk.read<Velocity>();
                for (u32 i = 0, n = chunk.count(); i < n; ++i) p[i].value += v[i].value * 0.016f;
            });
        }
    }
    jobs::shutdown();
    state.setItemsProcessed(kEntities);
}

NT_BENCHMARK(Ecs, CreateDestroy) {
    World world;
    Entity entities[1024];
    while (state.keepRunning()) {
        for (Entity& e : entities) e = world.create(Position{}, Velocity{});
        for (Entity e : entities) world.destroy(e);
    }
    state.setItemsProcessed(1024);
}

NT_BENCHMARK(Ecs, AddRemoveComponent) {
    World world;
    Entity entities[1024];
    for (Entity& e : entities) e = world.create(Position{}, Velocity{});
    while (state.keepRunning()) {
        for (Entity e : entities) world.add(e, Health{});
        for (Entity e : entities) world.remove<Health>(e);
    }
    state.setItemsProcessed(2048);
}

NT_BENCHMARK(Ecs, RandomGet) {
    World world;
    Entity entities[4096];
    for (Entity& e : entities) e = world.create(Position{}, Velocity{}, Health{});
    u32 index = 0;
    i64 sum = 0;
    while (state.keepRunning()) {
        index = index * 1664525u + 1013904223u;
        sum += world.get<Health>(entities[index & 4095])->value;
    }
    doNotOptimize(sum);
    state.setItemsProcessed(1);
}
