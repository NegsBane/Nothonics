#ifdef NT_PHYSICS_JOBS
#include <Nothonics/Jobs/Jobs.h>
#endif
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Physics/Physics2D.h>
#include <Nothonics/Physics/World.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::physics;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;

void addGround(World& world) {
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox(Vec3{200, 1, 200});
    ground.position = Vec3{0, -1, 0};
    world.createBody(ground);
}

// 1000 boxes in 40 towers.
void stepTowers(bench::State& state, bool multithreaded) {
    WorldDesc desc;
    desc.allowSleeping = false;
    desc.multithreaded = multithreaded;
    World world(desc);
    addGround(world);
    BodyDesc box;
    box.shape = Shape::makeBox(Vec3{0.5f});
    for (u32 i = 0; i < 1000; ++i) {
        box.position = Vec3{static_cast<f32>(i % 8) * 3.0f, 0.5f + static_cast<f32>(i / 40), static_cast<f32>((i / 8) % 5) * 3.0f};
        world.createBody(box);
    }
    for (u32 i = 0; i < 30; ++i) world.step(kDt);
    while (state.keepRunning()) world.step(kDt);
    state.setItemsProcessed(1000);
}

} // namespace

NT_BENCHMARK(Physics, Step1000BoxesOneThread) { stepTowers(state, false); }
#ifdef NT_PHYSICS_JOBS
NT_BENCHMARK(Physics, Step1000Boxes) {
    jobs::initialize();
    stepTowers(state, true);
    jobs::shutdown();
}
#endif

NT_BENCHMARK(Physics, Raycast) {
    World world;
    BodyDesc ball;
    ball.type = BodyType::Static;
    ball.shape = Shape::makeSphere(0.4f);
    for (u32 i = 0; i < 10000; ++i) {
        ball.position = Vec3{static_cast<f32>(i % 100), 0, static_cast<f32>(i / 100)};
        world.createBody(ball);
    }
    u32 i = 0, hits = 0;
    while (state.keepRunning()) {
        ++i;
        RayHit hit;
        hits += world.raycast(Vec3{static_cast<f32>(i % 100), 5, -5}, normalize(Vec3{0.1f, -1, static_cast<f32>(i % 17)}), 200.0f, hit) ? 1u : 0u;
    }
    bench::doNotOptimize(hits);
}

NT_BENCHMARK(Physics, Step2DPyramid) {
    World2DDesc desc;
    desc.allowSleeping = false;
    World2D world(desc);
    world.createBody({.type = BodyType::Static}, Shape2D::makeBox(Vec2{100, 1}, Vec2{0, -1}));
    u32 count = 0;
    for (u32 row = 0; row < 40; ++row) {
        for (u32 i = 0; i < 40 - row; ++i, ++count) {
            world.createBody({.position = {static_cast<f32>(i) * 1.05f + static_cast<f32>(row) * 0.525f, 0.5f + static_cast<f32>(row)}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}));
        }
    }
    for (u32 i = 0; i < 30; ++i) world.step(kDt);
    while (state.keepRunning()) world.step(kDt);
    state.setItemsProcessed(count);
}

NT_BENCHMARK(Physics, StepCloth32x32) {
    World world;
    Deformable cloth;
    makeClothGrid(cloth, 32, 32, 0.05f, 0.2f, Pose{});
    cloth.pin(0);
    cloth.pin(31);
    while (state.keepRunning()) cloth.step(world, kDt);
    state.setItemsProcessed(cloth.particleCount());
}
