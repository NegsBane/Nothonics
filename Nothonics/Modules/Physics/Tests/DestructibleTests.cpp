#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Destructible.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

NT_TEST(Destructible, WallBreaksWhereItIsHit) {
    constexpr f32 kDt = 1.0f / 60.0f;
    World world;
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox(Vec3{50, 1, 50});
    ground.position = {0, -1, 0};
    world.createBody(ground);

    geometry::Fracture broken;
    geometry::FractureSettings settings;
    settings.pieces = 60;
    NT_REQUIRE(geometry::fractureMesh(geometry::makeCube({4, 2.5f, 0.3f}).toMesh(), settings, broken));
    DestructibleData data;
    NT_REQUIRE(data.build(broken));
    DestructibleDesc desc;
    desc.pose.position = {0, 1.25f, 0};
    desc.anchors = Aabb{{-5, -1.3f, -5}, {5, -1.2f, 5}};
    desc.userData = 77;
    Destructible wall(world, data, desc);
    NT_EXPECT_EQ(wall.groupCount(), 1u);
    NT_EXPECT(wall.group(0).anchored && world.body(wall.group(0).body).type == BodyType::Static);

    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.2f);
    ball.position = {1, 1.8f, 3};
    ball.velocity = {0, 1, -3};
    ball.mass = 1.0f;
    ball.continuous = true;
    const BodyId light = world.createBody(ball);
    auto run = [&](u32 steps) {
        for (u32 i = 0; i < steps; ++i) {
            world.step(kDt);
            wall.update(kDt);
        }
    };
    run(90);
    NT_EXPECT(wall.intact()); // a light ball bounces off
    NT_EXPECT(world.position(light).z > 0.3f);
    world.destroyBody(light);

    ball.mass = 40.0f;
    ball.velocity = {0, 1, -15};
    const BodyId cannonball = world.createBody(ball);
    f32 momentum = ball.mass * -15.0f;
    run(12);
    NT_EXPECT(!wall.intact());
    // The hole is where it was hit; the rest still stands.
    u32 anchored = 0, loose = 0;
    f32 forwards = world.velocity(cannonball).z * ball.mass;
    for (u32 g = 0; g < wall.groupCount(); ++g) {
        const Destructible::Group& group = wall.group(g);
        const Body& body = world.body(group.body);
        if (group.anchored) {
            anchored += group.pieces.size();
            NT_EXPECT(body.type == BodyType::Static);
            continue;
        }
        loose += group.pieces.size();
        NT_EXPECT(body.type == BodyType::Dynamic);
        forwards += body.velocity.z * body.mass();
        for (const u32 p : group.pieces) NT_EXPECT(distance(data.pieces()[p].center, Vec3{1, 0.6f, 0}) < 1.6f);
    }
    NT_LOG_INFO("PhysicsTests", "%u pieces: %u stand, %u loose in %u groups, %u of %u bonds broken; momentum %.0f to %.0f", broken.pieces.size(), anchored, loose,
                wall.groupCount(), wall.brokenBonds(), static_cast<u32>(data.bonds().size()), static_cast<f64>(momentum), static_cast<f64>(forwards));
    NT_EXPECT(anchored > broken.pieces.size() / 2 && loose >= 1);
    NT_EXPECT(forwards < 0.0f && forwards > 1.05f * momentum);
    run(300);
    // Whatever fell lies on the ground, and nothing went through it.
    for (u32 p = 0; p < broken.pieces.size(); ++p) {
        const Vec3 at = wall.piecePose(p).position;
        if (at.y < -0.05f) NT_LOG_INFO("PhysicsTests", "piece %u of group %u (%u pieces) at %.2f %.2f %.2f, volume %.5f", p, wall.groupOf(p), wall.group(wall.groupOf(p)).pieces.size(), static_cast<f64>(at.x), static_cast<f64>(at.y), static_cast<f64>(at.z), static_cast<f64>(data.pieces()[p].volume));
        NT_EXPECT(at.y > -0.05f);
    }

    // Without its foot all of it comes down.
    wall.damage(Vec3{0, 0.1f, 0}, 1e6f, 6.0f);
    for (u32 g = 0; g < wall.groupCount(); ++g) NT_EXPECT(!wall.group(g).anchored || wall.group(g).pieces.size() == 1);
    wall.shatter();
    NT_EXPECT_EQ(wall.groupCount(), broken.pieces.size());
    NT_EXPECT_EQ(wall.brokenBonds(), static_cast<u32>(data.bonds().size()));
}

NT_TEST(Destructible, FallsApartAndKeepsItsMotion) {
    constexpr f32 kDt = 1.0f / 60.0f;
    World world(WorldDesc{.gravity = Vec3{}});
    geometry::Fracture broken;
    geometry::FractureSettings settings;
    settings.pieces = 20;
    NT_REQUIRE(geometry::fractureMesh(geometry::makeUvSphere(0.5f, 20, 12).toMesh(), settings, broken));
    DestructibleData data;
    NT_REQUIRE(data.build(broken));
    DestructibleDesc desc;
    desc.velocity = {3, 0, 0};
    desc.angularVelocity = {0, 4, 0};
    desc.debrisSeconds = 0.5f;
    Destructible vase(world, data, desc);
    const Body& body = world.body(vase.body(0));
    NT_EXPECT_NEAR(body.mass(), 2000.0f * 4.0f / 3.0f * kPi * 0.125f, 60.0f);
    auto momentum = [&](Vec3& linear, Vec3& angular) {
        linear = angular = {};
        world.forEachBody([&](BodyId, const Body& b) {
            linear += b.velocity * b.mass();
            const Vec3 spin = b.rotation.rotate(b.inertia * conjugate(b.rotation).rotate(b.angularVelocity));
            angular += cross(b.centerOfMass(), b.velocity * b.mass()) + spin;
        });
    };
    Vec3 linear, angular, linearAfter, angularAfter;
    momentum(linear, angular);
    const f32 mass = body.mass();
    vase.shatter();
    momentum(linearAfter, angularAfter);
    f32 massAfter = 0.0f;
    world.forEachBody([&](BodyId, const Body& b) { massAfter += b.mass(); });
    NT_EXPECT_NEAR(massAfter / mass, 1.0f, 1e-3f);
    NT_EXPECT(length(linearAfter - linear) < 0.02f * length(linear));
    NT_EXPECT(length(angularAfter - angular) < 0.05f * length(angular));
    const Vec3 at = vase.piecePose(3).position;
    NT_EXPECT(length(at - broken.pieces[3].center) < 1e-4f);
    for (u32 i = 0; i < 40; ++i) {
        world.step(kDt);
        vase.update(kDt);
    }
    NT_EXPECT_EQ(vase.groupCount(), 0u); // the debris is gone
    NT_EXPECT_EQ(world.bodyCount(), 0u);
    NT_EXPECT_EQ(vase.groupOf(3), Destructible::kGone);
}
