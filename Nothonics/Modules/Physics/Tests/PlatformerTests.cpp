#include <Nothonics/Physics/Platformer2D.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {
constexpr f32 kStep = 1.0f / 60.0f;

struct Level {
    World2D world{{.gravity = {0.0f, -34.0f}}};
    Platformer2D hero;
    BodyId body;
    Level() {
        Body2DDesc desc;
        desc.position = {0, 0.7f};
        desc.type = BodyType::Dynamic;
        desc.fixedRotation = true;
        desc.allowSleeping = false;
        Shape2DDesc smooth;
        smooth.material.friction = 0.0f;
        body = world.createBody(desc, Shape2D::makeCapsule({0, -0.34f}, {0, 0.36f}, 0.32f), smooth);
        floor({0, -0.5f}, {10, 0.5f}); // from -10 to 10
    }
    BodyId floor(Vec2 at, Vec2 half, BodyType type = BodyType::Static) {
        Body2DDesc desc;
        desc.position = at;
        desc.type = type;
        return world.createBody(desc, Shape2D::makeBox(half));
    }
    // Returns the highest place.
    f32 run(u32 steps, f32 stick, bool held = false) {
        f32 top = -100.0f;
        for (u32 i = 0; i < steps; ++i) {
            const auto now = hero.update(world, body, stick, held, kStep);
            jumps += now.jumped, landings += now.landed;
            world.step(kStep);
            top = max(top, world.position(body).y);
        }
        return top;
    }
    u32 jumps = 0, landings = 0;
};
} // namespace

NT_TEST(Platformer2D, RunsAndStops) {
    Level level;
    level.run(30, 0.0f);
    NT_EXPECT(level.hero.grounded());
    level.run(30, 1.0f);
    NT_EXPECT_NEAR(level.world.velocity(level.body).x, 7.0f, 0.05f);
    level.run(20, 0.0f);
    NT_EXPECT_NEAR(level.world.velocity(level.body).x, 0.0f, 0.05f);
}

NT_TEST(Platformer2D, JumpsHigherTheLongerTheKeyIsHeld) {
    Level level;
    level.run(30, 0.0f);
    const f32 stands = level.world.position(level.body).y;
    level.hero.wantJump();
    const f32 high = level.run(70, 0.0f, true) - stands;
    NT_EXPECT_NEAR(high, 14.6f * 14.6f / (2.0f * 34.0f), 0.3f);
    NT_EXPECT(level.hero.grounded());
    level.hero.wantJump();
    NT_EXPECT(level.run(70, 0.0f, false) - stands < high * 0.4f);
    NT_EXPECT_EQ(level.jumps, 2u);
    NT_EXPECT_EQ(level.landings, 3u);
}

NT_TEST(Platformer2D, ForgivesEarlyAndLateKeys) {
    Level level;
    level.run(30, 0.0f);
    level.hero.wantJump();
    // A moment before the ground: jumps when it is there
    for (u32 i = 0; i < 200 && !(level.world.velocity(level.body).y < 0.0f && level.world.position(level.body).y < 1.3f); ++i) level.run(1, 0.0f, true);
    NT_EXPECT(!level.hero.grounded());
    level.hero.wantJump();
    level.run(8, 0.0f, true);
    NT_EXPECT_EQ(level.jumps, 2u);
    // A moment after the edge
    level.world.setPose(level.body, {9.0f, 0.7f}, 0.0f);
    level.world.setVelocity(level.body, {}, 0.0f);
    level.hero.reset();
    for (u32 i = 0; i < 200 && (level.hero.grounded() || i < 5); ++i) level.run(1, 1.0f);
    NT_EXPECT(level.world.position(level.body).x > 10.0f);
    level.run(2, 1.0f);
    level.hero.wantJump();
    level.run(1, 1.0f, true);
    NT_EXPECT_EQ(level.jumps, 3u);
    // But not in the middle of the air
    level.run(20, 1.0f, true);
    level.hero.wantJump();
    level.run(1, 1.0f, true);
    NT_EXPECT_EQ(level.jumps, 3u);
}

NT_TEST(Platformer2D, PlanksTakeAlongAndSpringsThrow) {
    Level level;
    const BodyId plank = level.floor({20, 0}, {2, 0.2f}, BodyType::Kinematic);
    level.world.setVelocity(plank, {2.0f, 0}, 0.0f);
    level.world.setPose(level.body, {20, 0.95f}, 0.0f);
    level.run(60, 0.0f);
    NT_EXPECT(level.hero.ground() == plank);
    NT_EXPECT_NEAR(level.world.velocity(level.body).x, 2.0f, 0.1f);
    NT_EXPECT(length(level.world.position(level.body) - level.world.position(plank)) < 1.2f);
    level.hero.bounce(level.world, level.body, 20.0f);
    const f32 from = level.world.position(level.body).y;
    NT_EXPECT(level.run(60, 0.0f) - from > 4.0f); // the key need not be held
}
