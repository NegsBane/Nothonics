// Bodies that are held and pulled, and explosions.

#include <Nothonics/Physics/Hands.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {
BodyId box(World& world, Vec3 at, f32 mass, BodyType type = BodyType::Dynamic) {
    BodyDesc desc;
    desc.shape = Shape::makeBox(Vec3{0.25f});
    desc.position = at;
    desc.mass = mass;
    desc.type = type;
    return world.createBody(desc);
}
} // namespace

NT_TEST(Hands, PullsWhatItHoldsToTheGoal) {
    World world;
    const f32 masses[] = {1.0f, 80.0f};
    for (const f32 mass : masses) {
        const BodyId body = box(world, {0, 5, 0}, mass);
        Grab grab;
        NT_REQUIRE(grab.take(world, body, {0.2f, 5.2f, 0}));
        NT_EXPECT(grab.holds(world));
        NT_EXPECT_NEAR(length(grab.place(world) - Vec3{0.2f, 5.2f, 0}), 0.0f, 1e-4f);
        grab.goal = {3, 7, 1};
        for (u32 i = 0; i < 300; ++i) grab.pull(world), world.step(1.0f / 60.0f);
        // It hangs a little below: 9.81 / stiffness
        NT_EXPECT(length(grab.place(world) - grab.goal) < 0.2f);
        world.destroyBody(body);
        NT_EXPECT(!grab.holds(world));
        grab.pull(world); // nothing happens
    }
}

NT_TEST(Hands, TakesOnlyWhatMoves) {
    World world;
    Grab grab;
    NT_EXPECT(!grab.take(world, box(world, {}, 1.0f, BodyType::Static), {}));
    NT_EXPECT(!grab.holds(world));
    NT_EXPECT(!grab.take(world, {}, {}));
}

NT_TEST(Hands, BlastsThrowLessFartherAway) {
    World world;
    const BodyId near = box(world, {1, 0, 0}, 1.0f), heavy = box(world, {-1, 0, 0}, 50.0f), far = box(world, {3, 0, 0}, 1.0f), beyond = box(world, {9, 0, 0}, 1.0f);
    world.step(1.0f / 60.0f);
    blast(world, {}, {.radius = 5.0f, .speed = 10.0f});
    NT_EXPECT(world.velocity(near).x > 2.0f && world.velocity(near).y > 0.0f);
    NT_EXPECT(world.velocity(heavy).x < -2.0f);
    NT_EXPECT_NEAR(world.velocity(heavy).x, -world.velocity(near).x, 0.2f);
    NT_EXPECT(world.velocity(far).x > 0.1f && world.velocity(far).x < world.velocity(near).x);
    NT_EXPECT_NEAR(world.velocity(beyond).x, 0.0f, 1e-5f);
}
