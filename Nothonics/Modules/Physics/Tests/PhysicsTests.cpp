#include <Nothonics/Physics/Gravity.h>
#include <Nothonics/Physics/World.h>
#include <Nothonics/Test/Test.h>

#include "Collision.h"

using namespace nt;
using namespace nt::physics;

namespace {

constexpr f32 kDt = 1.0f / 240.0f;

struct DropResult {
    bool landed = false;
    f64 fallTime = 0.0;
    f64 impactSpeed = 0.0;
};

// Drops a ball (bottom at `height` above a platform's top surface at y = 0) and measures the impact.
DropResult dropBall(f64 g, f32 height, f32 mass = 1.0f) {
    World world(WorldDesc{Vec3{0.0f, static_cast<f32>(-g), 0.0f}});
    BodyDesc platform;
    platform.type = BodyType::Static;
    platform.shape = Shape::makeBox(Vec3{1.0f, 0.25f, 1.0f});
    platform.position = Vec3{0.0f, -0.25f, 0.0f};
    world.createBody(platform);

    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.5f);
    ball.position = Vec3{0.0f, height + 0.5f, 0.0f};
    ball.mass = mass;
    world.createBody(ball);

    DropResult result;
    f64 time = 0.0;
    for (int step = 0; step < 240 * 60 && !result.landed; ++step) {
        world.step(kDt);
        time += kDt;
        for (const Contact& contact : world.contacts()) {
            if (contact.approachSpeed > 0.0f) {
                const f64 sinceImpact = timeSinceImpact(contact.depth, contact.approachSpeed, g);
                result.landed = true;
                result.fallTime = time - sinceImpact;
                result.impactSpeed = contact.approachSpeed - g * sinceImpact;
            }
        }
    }
    return result;
}

} // namespace

NT_TEST(Gravity, SurfaceGravityFromMassAndRadius) {
    NT_EXPECT_NEAR(surfaceGravity(bodies::kEarth), 9.798, 0.005);
    NT_EXPECT_NEAR(surfaceGravity(bodies::kMoon), 1.622, 0.005);
    NT_EXPECT_NEAR(surfaceGravity(bodies::kMars), 3.713, 0.005);
    NT_EXPECT_NEAR(surfaceGravity(bodies::kJupiter), 24.79, 0.01);
}

NT_TEST(Gravity, FreeFallFormulas) {
    NT_EXPECT_NEAR(freeFallTime(10.0, kStandardGravity), 1.4280, 1e-4);
    NT_EXPECT_NEAR(freeFallSpeed(10.0, kStandardGravity), 14.0047, 1e-4);
    NT_EXPECT_NEAR(timeSinceImpact(0.0, 5.0, 9.8), 0.0, 1e-12);
    // A body that hit at 5 m/s 0.01 s ago under g = 9.8 now moves at 5.098 m/s and is 0.05049 m deep.
    NT_EXPECT_NEAR(timeSinceImpact(0.05049, 5.098, 9.8), 0.01, 1e-6);
}

NT_TEST(World, FreeFallMatchesAnalyticSolution) {
    const f32 g = 9.80665f;
    World world(WorldDesc{Vec3{0.0f, -g, 0.0f}});
    BodyDesc ball;
    ball.position = Vec3{0.0f, 100.0f, 0.0f};
    const BodyId id = world.createBody(ball);

    const int steps = 480; // 2 seconds
    for (int i = 0; i < steps; ++i) {
        world.step(kDt);
    }
    const f64 t = steps * static_cast<f64>(kDt);
    NT_EXPECT_NEAR(world.position(id).y, 100.0 - 0.5 * g * t * t, 2e-3);
    NT_EXPECT_NEAR(world.velocity(id).y, -g * t, 1e-3);
}

NT_TEST(World, FallTimeMatchesTheoryOnEachBody) {
    const CelestialBody planets[] = {bodies::kMoon, bodies::kMars, bodies::kEarth, bodies::kJupiter};
    for (const CelestialBody& body : planets) {
        const f64 g = surfaceGravity(body);
        const DropResult drop = dropBall(g, 10.0f);
        NT_REQUIRE(drop.landed);
        NT_EXPECT_NEAR(drop.fallTime, freeFallTime(10.0, g), 1e-3);
        NT_EXPECT_NEAR(drop.impactSpeed, freeFallSpeed(10.0, g), 1e-2);
    }
}

NT_TEST(World, MoonFallsSlowerThanJupiterByTheSquareRootOfGravityRatio) {
    const f64 gMoon = surfaceGravity(bodies::kMoon);
    const f64 gJupiter = surfaceGravity(bodies::kJupiter);
    const DropResult moon = dropBall(gMoon, 10.0f);
    const DropResult jupiter = dropBall(gJupiter, 10.0f);
    NT_REQUIRE(moon.landed && jupiter.landed);
    NT_EXPECT_NEAR(moon.fallTime / jupiter.fallTime, sqrt(gJupiter / gMoon), 1e-3);
}

NT_TEST(World, MassDoesNotChangeFallTime) {
    const DropResult light = dropBall(kStandardGravity, 10.0f, 0.1f);
    const DropResult heavy = dropBall(kStandardGravity, 10.0f, 1000.0f);
    NT_REQUIRE(light.landed && heavy.landed);
    NT_EXPECT_NEAR(light.fallTime, heavy.fallTime, 1e-9);
}

NT_TEST(World, RestitutionScalesReboundSpeed) {
    World world(WorldDesc{Vec3{0.0f, -9.8f, 0.0f}});
    BodyDesc platform;
    platform.type = BodyType::Static;
    platform.shape = Shape::makeBox(Vec3{1.0f, 0.25f, 1.0f});
    platform.position = Vec3{0.0f, -0.25f, 0.0f};
    world.createBody(platform);
    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.5f);
    ball.position = Vec3{0.0f, 5.5f, 0.0f};
    ball.material.restitution = 0.5f;
    const BodyId id = world.createBody(ball);

    for (int i = 0; i < 240 * 5; ++i) {
        world.step(kDt);
        if (!world.contacts().empty()) {
            const f32 impact = world.contacts()[0].approachSpeed;
            NT_EXPECT_NEAR(world.velocity(id).y, 0.5f * impact, 1e-3);
            return;
        }
    }
    NT_EXPECT(false); // never landed
}

NT_TEST(World, BouncingBallComesToRestOnTheSurface) {
    World world(WorldDesc{Vec3{0.0f, -24.79f, 0.0f}});
    BodyDesc platform;
    platform.type = BodyType::Static;
    platform.shape = Shape::makeBox(Vec3{1.0f, 0.25f, 1.0f});
    platform.position = Vec3{0.0f, -0.25f, 0.0f};
    world.createBody(platform);
    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.5f);
    ball.position = Vec3{0.0f, 10.5f, 0.0f};
    ball.material.restitution = 0.6f;
    const BodyId id = world.createBody(ball);

    for (int i = 0; i < 240 * 20; ++i) {
        world.step(kDt);
    }
    NT_EXPECT_NEAR(world.position(id).y, 0.5, 1e-3);
    NT_EXPECT_NEAR(world.velocity(id).y, 0.0, 1e-3);
}

NT_TEST(World, StaticAndKinematicBodies) {
    World world;
    BodyDesc fixed;
    fixed.type = BodyType::Static;
    fixed.position = Vec3{1.0f, 2.0f, 3.0f};
    fixed.velocity = Vec3{5.0f, 0.0f, 0.0f};
    const BodyId staticId = world.createBody(fixed);

    BodyDesc mover;
    mover.type = BodyType::Kinematic;
    mover.velocity = Vec3{2.0f, 0.0f, 0.0f};
    const BodyId kinematicId = world.createBody(mover);

    for (int i = 0; i < 240; ++i) {
        world.step(kDt);
    }
    NT_EXPECT((world.position(staticId) == Vec3{1.0f, 2.0f, 3.0f}));
    NT_EXPECT_NEAR(world.position(kinematicId).x, 2.0, 1e-4);
    NT_EXPECT_NEAR(world.position(kinematicId).y, 0.0, 1e-9);
}

namespace {

// The single manifold between two shapes.
bool collidePair(const Shape& a, const Pose& poseA, const Shape& b, const Pose& poseB, collision::Manifold& out, f32 margin = 0.0f) {
    collision::ManifoldSet set;
    collision::collide(a, poseA, b, poseB, margin, set);
    if (set.count > 0) out = set.items[0];
    return set.count == 1;
}

} // namespace

NT_TEST(Collision, SphereBox) {
    const Shape sphere = Shape::makeSphere(0.5f), box = Shape::makeBox(Vec3{1, 1, 1});
    collision::Manifold m;
    NT_EXPECT(!collidePair(sphere, Pose{Vec3{0, 2, 0}, {}}, box, Pose{}, m));
    NT_REQUIRE(collidePair(sphere, Pose{Vec3{0, 1.4f, 0}, {}}, box, Pose{}, m));
    NT_EXPECT_NEAR(m.normal.y, -1.0, 1e-6); // sphere -> box points down
    NT_EXPECT_NEAR(m.depth(), 0.1, 1e-5);
    NT_REQUIRE(collidePair(sphere, Pose{Vec3{0, 0.9f, 0}, {}}, box, Pose{}, m)); // center inside
    NT_EXPECT_NEAR(m.normal.y, -1.0, 1e-6);
    NT_EXPECT_NEAR(m.depth(), 0.6, 1e-5);
}

NT_TEST(Collision, SphereSphereAndBoxBox) {
    const Shape sphere = Shape::makeSphere(1.0f), box = Shape::makeBox(Vec3{1, 1, 1});
    collision::Manifold m;
    NT_REQUIRE(collidePair(sphere, Pose{}, sphere, Pose{Vec3{1.5f, 0, 0}, {}}, m));
    NT_EXPECT_NEAR(m.normal.x, 1.0, 1e-6);
    NT_EXPECT_NEAR(m.depth(), 0.5, 1e-6);
    NT_REQUIRE(collidePair(box, Pose{}, box, Pose{Vec3{0, 1.8f, 0}, {}}, m));
    NT_EXPECT_NEAR(m.normal.y, 1.0, 1e-6);
    NT_EXPECT_NEAR(m.depth(), 0.2, 1e-5);
    NT_EXPECT_EQ(m.count, 4u);
}

// --- Heightfield (terrain) colliders ---------------------------------------------------------------------------

namespace {
// 17x17 samples, 1 m apart: flat for x <= 4, then rising 0.25 m per meter along x.
struct Slope {
    f32 heights[17 * 17];
    Slope() {
        for (u32 z = 0; z < 17; ++z) {
            for (u32 x = 0; x < 17; ++x) heights[z * 17 + x] = 0.25f * static_cast<f32>(x > 4 ? x - 4 : 0);
        }
    }
};
} // namespace

NT_TEST(Heightfield, SurfaceQueryMatchesTriangles) {
    Slope slope;
    const HeightfieldShape shape = Shape::makeHeightfield(slope.heights, 17, 17, 1.0f).heightfield;
    f32 h;
    Vec3 n;
    NT_REQUIRE(collision::heightfieldSurface(shape, 8.3f, 10.7f, h, n));
    NT_EXPECT_NEAR(h, 0.25f * 4.3f, 1e-5f);
    NT_EXPECT_NEAR(dot(n, normalize(Vec3{-0.25f, 1, 0})), 1.0f, 1e-5f);
    NT_EXPECT(!collision::heightfieldSurface(shape, 28.0f, 8.0f, h, n));
}

NT_TEST(Heightfield, BodiesRestOnTerrainAndFallThroughHoles) {
    Slope slope;
    u8 holes[16 * 16] = {};
    holes[8 * 16 + 12] = 1; // the cell from x 12..13, z 8..9 (world x 4..5, z 0..1)
    World world;
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeHeightfield(slope.heights, 17, 17, 1.0f, holes);
    ground.position = Vec3{-8, 0, -8};
    world.createBody(ground);
    // A ball dropped onto the slope comes to rest touching it.
    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.5f);
    ball.position = Vec3{0, 6, 0};
    const BodyId sphere = world.createBody(ball);
    // A box dropped onto the flat-topped region (uses the corner test).
    BodyDesc box;
    box.shape = Shape::makeBox(Vec3{0.4f, 0.4f, 0.4f});
    box.position = Vec3{-6, 5, -6};
    const BodyId crate = world.createBody(box);
    // A ball over the hole falls through.
    ball.position = Vec3{4.5f, 8, 0.5f};
    ball.shape = Shape::makeSphere(0.2f);
    const BodyId faller = world.createBody(ball);
    for (u32 i = 0; i < 240; ++i) world.step(1.0f / 120.0f);
    const f32 groundAtBall = 0.25f * max(world.position(sphere).x + 8.0f - 4.0f, 0.0f);
    // On a slope without friction the ball slides down, but it stays on the surface.
    const f32 clearance = (world.position(sphere).y - groundAtBall) * normalize(Vec3{-0.25f, 1, 0}).y;
    NT_EXPECT(clearance > 0.4f && clearance < 0.56f);
    NT_EXPECT(world.position(sphere).x < 0.0f);
    NT_EXPECT_NEAR(world.position(crate).y, 0.4f, 0.05f); // resting on the flat part
    NT_EXPECT(world.position(faller).y < 0.0f);
}
