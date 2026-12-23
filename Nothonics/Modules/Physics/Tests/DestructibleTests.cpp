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

NT_TEST(Destructible, StrikesKnockPiecesOff) {
    constexpr f32 kDt = 1.0f / 60.0f;
    World world;
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox(Vec3{50, 1, 50});
    ground.position = {0, -1, 0};
    world.createBody(ground);
    // A crate of 16 boards around nothing.
    const geometry::Mesh board = geometry::makeCube({0.2f, 0.8f, 0.03f}).toMesh();
    Array<geometry::FracturePart> parts;
    for (u32 side = 0; side < 4; ++side) {
        for (u32 i = 0; i < 4; ++i) {
            geometry::FracturePart part;
            part.mesh = &board;
            part.place = Mat4::fromMat3(Mat3::rotationY(static_cast<f32>(side) * kHalfPi)) * Mat4::translation({-0.315f + 0.2f * static_cast<f32>(i), 0, 0.4f});
            parts.push(part);
        }
    }
    geometry::Fracture broken;
    NT_REQUIRE(geometry::assembleFracture(parts, {}, 0.002f, broken));
    DestructibleData data;
    NT_REQUIRE(data.build(broken));
    NT_EXPECT_EQ(data.pieces()[7].part, 7u);
    DestructibleDesc desc;
    desc.pose.position = {0, 0.4f, 0};
    desc.density = 600.0f;
    desc.toughness = 1e6f; // too much for a sword
    desc.debrisMass = 3.0f; // a board has 2.9 kg
    desc.debrisFilter.layers = 2;
    Destructible crate(world, data, desc);
    const auto run = [&](u32 steps) {
        bool broke = false;
        for (u32 i = 0; i < steps; ++i) {
            world.step(kDt);
            broke = crate.update(kDt) || broke;
        }
        return broke;
    };
    NT_EXPECT(!run(30));
    NT_EXPECT_EQ(crate.groupCount(), 1u);

    StrikeDesc blow;
    blow.point = {0.1f, 0.4f, 0.42f};
    blow.impulse = {0, 0, -30};
    NT_EXPECT_EQ(crate.strike(blow).pieces, 0u); // it only moves
    NT_EXPECT(crate.intact());
    NT_EXPECT(world.velocity(crate.body(0)).z < -0.3f && world.velocity(crate.body(0)).z > -1.0f);
    NT_EXPECT(!run(30));
    blow.point = world.pose(crate.body(0)).toWorld(Vec3{0.1f, 0, 0.42f});
    blow.pieces = 3;
    const StrikeResult result = crate.strike(blow);
    NT_EXPECT_EQ(result.pieces, 3u);
    NT_EXPECT_EQ(result.bonds, crate.brokenBonds());
    NT_EXPECT_EQ(crate.groupCount(), 4u);
    NT_EXPECT_NEAR(crate.largestPart(), 13.0f / 16.0f, 1e-3f);
    u32 loose = 0;
    f32 fastest = 0.0f;
    for (u32 g = 0; g < crate.groupCount(); ++g) {
        const Body& body = world.body(crate.group(g).body);
        if (crate.group(g).pieces.size() > 1) {
            NT_EXPECT_EQ(body.filter.layers, 1u);
            continue;
        }
        ++loose;
        NT_EXPECT_EQ(body.filter.layers, 2u);
        NT_EXPECT(body.velocity.z < 0.0f);
        fastest = max(fastest, length(body.velocity));
    }
    NT_EXPECT_EQ(loose, 3u);
    NT_EXPECT(fastest > 0.8f && fastest < blow.maxSpeed * (1.0f + blow.scatter));
    NT_EXPECT(run(1)); // told of what the game broke
    NT_EXPECT(!run(1) || crate.brokenBonds() > result.bonds);
    // Nothing left
    crate.shatter();
    NT_EXPECT_NEAR(crate.largestPart(), 1.0f / 16.0f, 1e-3f);
    run(400); // the boards lie across each other, and rest all the same
    for (u32 p = 0; p < 16; ++p) {
        NT_EXPECT(crate.piecePose(p).position.y > -0.05f && crate.piecePose(p).position.y < 0.9f);
        NT_EXPECT(!world.awake(crate.body(p)));
    }
}

NT_TEST(Destructible, CarriesItsOwnWeight) {
    World world;
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox(Vec3{50, 1, 50});
    ground.position = {0, -1, 0};
    world.createBody(ground);
    geometry::Fracture broken;
    geometry::FractureSettings settings;
    settings.pieces = 20;
    NT_REQUIRE(geometry::fractureMesh(geometry::makeCylinder(0.3f, 0.8f, 16).toMesh(), settings, broken));
    DestructibleData data;
    NT_REQUIRE(data.build(broken));
    DestructibleDesc desc;
    desc.pose.position = {0, 0.401f, 0};
    desc.toughness = 60.0f; // its weight pushes with 74 N s in each step, on bonds that hold much less
    Destructible vase(world, data, desc);
    const auto run = [&](u32 steps) {
        for (u32 i = 0; i < steps; ++i) {
            world.step(1.0f / 60.0f);
            vase.update(1.0f / 60.0f);
        }
    };
    run(300);
    NT_EXPECT(vase.intact());
    world.setPosition(vase.body(0), {0, 1.5f, 0}); // but not a fall
    run(60);
    NT_EXPECT(!vase.intact() && vase.groupCount() > 3);
}

NT_TEST(Destructible, FallsWhenItIsReleased) {
    World world;
    geometry::Fracture broken;
    geometry::FractureSettings settings;
    settings.pieces = 8;
    NT_REQUIRE(geometry::fractureMesh(geometry::makeCube(Vec3{1}).toMesh(), settings, broken));
    DestructibleData data;
    NT_REQUIRE(data.build(broken));
    DestructibleDesc desc;
    desc.pose.position = {0, 10, 0};
    desc.anchors = Aabb{{-1, 0.45f, -1}, {1, 1, 1}};
    Destructible lamp(world, data, desc);
    for (u32 i = 0; i < 30; ++i) {
        world.step(1.0f / 60.0f);
        lamp.update(1.0f / 60.0f);
    }
    NT_EXPECT_EQ(world.position(lamp.body(0)).y, 10.0f);
    lamp.release();
    NT_EXPECT(!lamp.group(0).anchored);
    for (u32 i = 0; i < 60; ++i) {
        world.step(1.0f / 60.0f);
        lamp.update(1.0f / 60.0f);
    }
    NT_EXPECT_NEAR(world.position(lamp.body(0)).y, 5.1f, 0.3f);
    NT_EXPECT_NEAR(world.body(lamp.body(0)).mass(), 2000.0f, 20.0f);
    NT_EXPECT(lamp.intact());
}

NT_TEST(Destructible, WhatHasComeOffIsMended) {
    constexpr f32 kDt = 1.0f / 60.0f;
    World world(WorldDesc{.gravity = Vec3{}});
    geometry::Fracture broken;
    geometry::FractureSettings settings;
    settings.pieces = 30;
    NT_REQUIRE(geometry::fractureMesh(geometry::makeCube({4, 2, 0.3f}).toMesh(), settings, broken));
    DestructibleData data;
    NT_REQUIRE(data.build(broken));
    DestructibleDesc desc;
    desc.velocity = {1, 0, 0};
    desc.debrisSeconds = 1.0f;
    Destructible raft(world, data, desc);
    const auto run = [&](u32 steps) {
        for (u32 i = 0; i < steps; ++i) world.step(kDt), raft.update(kDt);
    };
    const f32 mass = world.body(raft.body(0)).mass();
    const auto lost = [&] {
        Array<u32> list;
        for (u32 i = 0; i < data.pieces().size(); ++i) {
            if (raft.groupOf(i) != 0) list.push(i);
        }
        return list;
    };
    raft.strike({.point = {1.9f, 0, 0.2f}, .impulse = {0, 0, -40}, .pieces = 6});
    run(10);
    const Array<u32> off = lost();
    NT_EXPECT(off.size() >= 6);
    const u32 before = raft.version();
    const f32 lighter = world.body(raft.group(0).body).mass();
    NT_EXPECT(lighter < mass * 0.95f);

    // Nothing to do for what is in its place; one of those that are away comes back first.
    const u32 there[] = {raft.group(0).pieces[0]};
    NT_EXPECT_EQ(raft.mend(there), 0u);
    run(80); // single ones have vanished by now
    NT_EXPECT_EQ(raft.mend(off.span()), off.size());
    NT_EXPECT(raft.version() != before);
    NT_EXPECT_EQ(raft.groupCount(), 1u);
    NT_EXPECT(raft.intact());
    NT_EXPECT_NEAR(world.body(raft.group(0).body).mass(), mass, mass * 1e-3f);
    for (const u32 i : off) NT_EXPECT(length(raft.piecePose(i).position - world.pose(raft.group(0).body).toWorld(data.pieces()[i].center)) < 1e-4f);
    run(30);
    NT_EXPECT_EQ(raft.groupCount(), 1u);
    // And it breaks again.
    raft.strike({.point = world.pose(raft.group(0).body).toWorld({1.9f, 0, 0.2f}), .impulse = {0, 0, -40}, .pieces = 6});
    NT_EXPECT(lost().size() >= 6);
}
