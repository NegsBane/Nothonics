#include <Nothonics/Core/Random.h>
#include <Nothonics/Physics/World.h>
#include <Nothonics/Test/Test.h>
#if __has_include(<Nothonics/Jobs/Jobs.h>)
#include <Nothonics/Jobs/Jobs.h>
#define NT_TEST_JOBS 1
#endif

#include "Collision.h"

using namespace nt;
using namespace nt::physics;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;

BodyId addGround(World& world, f32 friction = 0.6f) {
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox(Vec3{50, 1, 50});
    ground.position = Vec3{0, -1, 0};
    ground.material.friction = friction;
    return world.createBody(ground);
}
BodyId addBody(World& world, const Shape& shape, Vec3 position, f32 mass = 1.0f, Quat rotation = {}) {
    BodyDesc desc;
    desc.shape = shape;
    desc.position = position;
    desc.rotation = rotation;
    desc.mass = mass;
    return world.createBody(desc);
}
BodyId addStatic(World& world, const Shape& shape, Vec3 position, Quat rotation = {}) {
    BodyDesc desc;
    desc.type = BodyType::Static;
    desc.shape = shape;
    desc.position = position;
    desc.rotation = rotation;
    return world.createBody(desc);
}
void run(World& world, f32 seconds, f32 dt = kDt) {
    for (u32 i = 0, n = static_cast<u32>(seconds / dt + 0.5f); i < n; ++i) world.step(dt);
}
Quat randomRotation(Pcg32& random) {
    return normalize(Quat{random.nextFloat(-1, 1), random.nextFloat(-1, 1), random.nextFloat(-1, 1), random.nextFloat(-1, 1) + 1e-3f});
}
Vec3 randomVector(Pcg32& random, f32 extent) {
    return {random.nextFloat(-extent, extent), random.nextFloat(-extent, extent), random.nextFloat(-extent, extent)};
}
void boxPoints(Vec3 half, Vec3 (&out)[8]) {
    for (u32 i = 0; i < 8; ++i) out[i] = Vec3{(i & 1) ? half.x : -half.x, (i & 2) ? half.y : -half.y, (i & 4) ? half.z : -half.z};
}

} // namespace

// --- Shapes -----------------------------------------------------------------------------------------------

NT_TEST(Shapes, HullOfABoxEqualsTheBox) {
    Vec3 points[8];
    boxPoints(Vec3{1, 2, 3}, points);
    ConvexHullData hull;
    NT_REQUIRE(hull.build(points));
    NT_EXPECT_EQ(hull.vertices().size(), 8u);
    NT_EXPECT_EQ(hull.faces().size(), 6u); // triangles merged into quads
    NT_EXPECT_EQ(hull.edges().size(), 12u);
    const MassProperties a = computeMassProperties(Shape::makeConvexHull(hull), 2.0f);
    const MassProperties b = computeMassProperties(Shape::makeBox(Vec3{1, 2, 3}), 2.0f);
    NT_EXPECT_NEAR(a.mass, 96.0f, 1e-3f);
    NT_EXPECT_NEAR(length(a.center), 0.0f, 1e-5f);
    for (u32 i = 0; i < 3; ++i) {
        for (u32 j = 0; j < 3; ++j) NT_EXPECT_NEAR(a.inertia(i, j), b.inertia(i, j), 1e-2f);
    }
}

NT_TEST(Shapes, Cylinders) {
    ConvexHullData drum;
    const u32 sides[] = {3, 16, 32};
    for (const u32 n : sides) {
        NT_REQUIRE(drum.buildCylinder(0.5f, 1.0f, n));
        NT_EXPECT_EQ(drum.vertices().size(), n * 2u);
        NT_EXPECT_EQ(drum.faces().size(), n + 2u);
    }
    NT_EXPECT_NEAR(drum.unitMass().mass, kPi * 0.25f * 2.0f, 0.02f);
}

NT_TEST(Shapes, LargeHullsAreSimplified) {
    Array<Vec3> points;
    Pcg32 random(7);
    for (u32 i = 0; i < 500; ++i) points.push(normalize(randomVector(random, 1.0f)));
    ConvexHullData hull;
    NT_REQUIRE(hull.build(points, 40));
    NT_EXPECT(hull.vertices().size() <= 40u);
    NT_EXPECT(hull.unitMass().mass > 0.75f * 4.18879f); // still most of the ball
    NT_EXPECT(!hull.build(Span<const Vec3>(points.data(), 3)));
}

NT_TEST(Shapes, MassProperties) {
    // A long capsule approaches a rod; a capsule of no height is a ball.
    const MassProperties ball = computeMassProperties(Shape::makeSphere(0.5f)), flat = computeMassProperties(Shape::makeCapsule(0.0f, 0.5f));
    NT_EXPECT_NEAR(ball.mass, flat.mass, 1e-2f);
    NT_EXPECT_NEAR(ball.inertia(0, 0), flat.inertia(0, 0), 1e-2f);
    // Two halves of a box make the box.
    CompoundData halves;
    halves.add(Shape::makeBox(Vec3{0.5f, 1, 1}), Pose{Vec3{0.5f, 0, 0}, {}});
    halves.add(Shape::makeBox(Vec3{0.5f, 1, 1}), Pose{Vec3{1.5f, 0, 0}, {}});
    halves.finish();
    const MassProperties a = computeMassProperties(Shape::makeCompound(halves)), b = computeMassProperties(Shape::makeBox(Vec3{1, 1, 1}));
    NT_EXPECT_NEAR(a.mass, b.mass, 1e-1f);
    NT_EXPECT_NEAR(a.center.x, 1.0f, 1e-5f);
    NT_EXPECT_NEAR(a.inertia(1, 1), b.inertia(1, 1), 1.0f);
}

// --- Broadphase -------------------------------------------------------------------------------------------

NT_TEST(DynamicTree, MatchesBruteForceWhileBoxesMove) {
    DynamicTree tree(0.1f);
    Pcg32 random(3);
    Array<Aabb> boxes;
    Array<u32> proxies;
    for (u32 i = 0; i < 400; ++i) {
        boxes.push(Aabb::fromCenterExtents(randomVector(random, 20), Vec3{0.2f} + abs(randomVector(random, 1))));
        proxies.push(tree.insert(boxes[i], i));
    }
    for (u32 round = 0; round < 10; ++round) {
        for (u32 i = 0; i < boxes.size(); ++i) {
            const Vec3 d = randomVector(random, 1.0f);
            boxes[i] = Aabb{boxes[i].min + d, boxes[i].max + d};
            tree.move(proxies[i], boxes[i]);
        }
        if (round == 5) {
            for (u32 i = 300; i < 400; ++i) tree.remove(proxies[i]);
            boxes.resize(300);
            proxies.resize(300);
        }
        const Aabb query = Aabb::fromCenterExtents(randomVector(random, 15), Vec3{4});
        u32 found = 0, expected = 0;
        tree.query(query, [&](u32 i) {
            found += overlaps(boxes[i], query) ? 1u : 0u;
            return true;
        });
        for (const Aabb& box : boxes) expected += overlaps(box, query) ? 1u : 0u;
        NT_EXPECT_EQ(found, expected);
    }
    NT_EXPECT(tree.height() <= 20u);
    NT_EXPECT_EQ(tree.proxyCount(), 300u);
}

// --- Narrowphase ------------------------------------------------------------------------------------------

NT_TEST(Narrowphase, GjkDistanceMatchesExactBoxPointDistance) {
    Pcg32 random(11);
    for (u32 i = 0; i < 500; ++i) {
        const Vec3 half = Vec3{0.2f} + abs(randomVector(random, 1.0f));
        const Pose pose{randomVector(random, 1.0f), randomRotation(random)};
        const Vec3 point = randomVector(random, 4.0f);
        const collision::Convex box(Shape::makeBox(half), pose), sphere(Shape::makeSphere(0.0f), Pose{point, {}});
        collision::GjkResult g;
        collision::gjk(box, sphere, {}, kMaxF32, g);
        const Vec3 local = pose.toLocal(point);
        const f32 expected = length(local - clamp(local, -half, half));
        NT_EXPECT_NEAR(g.distance, expected, 2e-4f);
        NT_EXPECT(g.overlap == (expected == 0.0f) || expected < 1e-3f);
        if (!g.overlap && g.distance > 1e-2f) NT_EXPECT_NEAR(distance(g.a, pose.toWorld(clamp(local, -half, half))), 0.0f, 2e-3f);
    }
}

NT_TEST(Narrowphase, EpaDepthMatchesTheNearestFace) {
    Pcg32 random(12);
    for (u32 i = 0; i < 300; ++i) {
        const Vec3 half = Vec3{0.3f} + abs(randomVector(random, 1.0f));
        const Pose pose{randomVector(random, 1.0f), randomRotation(random)};
        const Vec3 local = randomVector(random, 0.95f) * half;
        const collision::Convex box(Shape::makeBox(half), pose), point(Shape::makeSphere(0.1f), Pose{pose.toWorld(local), {}});
        collision::GjkResult g;
        collision::gjk(box, point, {}, kMaxF32, g);
        NT_REQUIRE(g.overlap);
        collision::EpaResult e;
        NT_REQUIRE(collision::epa(box, point, {}, g, e));
        NT_EXPECT_NEAR(e.depth, minComponent(half - abs(local)), 1e-3f);
        NT_EXPECT_NEAR(length(e.normal), 1.0f, 1e-4f);
    }
}

NT_TEST(Narrowphase, SatAgreesWithGjkAndEpa) {
    // Random boxes and hulls: both methods agree on whether they overlap, and on how deep.
    Pcg32 random(13);
    Array<Vec3> cloud;
    for (u32 i = 0; i < 24; ++i) cloud.push(randomVector(random, 0.8f));
    ConvexHullData hull;
    NT_REQUIRE(hull.build(cloud));
    const Shape shapes[2] = {Shape::makeBox(Vec3{0.5f, 0.8f, 0.3f}), Shape::makeConvexHull(hull)};
    u32 overlapping = 0;
    for (u32 i = 0; i < 600; ++i) {
        const collision::Convex a(shapes[i & 1], Pose{{}, randomRotation(random)});
        const collision::Convex b(shapes[(i >> 1) & 1], Pose{randomVector(random, 1.1f), randomRotation(random)});
        collision::GjkResult g;
        collision::gjk(a, b, {}, kMaxF32, g);
        collision::Manifold m;
        const bool hit = collision::collideConvex(a, b, 0.0f, m);
        if (!g.overlap) {
            if (g.distance > 1e-3f) NT_EXPECT(!hit);
            continue;
        }
        collision::EpaResult e;
        if (!collision::epa(a, b, {}, g, e) || e.depth < 2e-3f) continue;
        ++overlapping;
        NT_REQUIRE(hit);
        // Moving b along the normal by EPA's depth separates them, so SAT cannot find less (beyond its
        // face preference).
        NT_EXPECT(m.depth() > e.depth - 5e-3f);
        const collision::Convex moved = b;
        collision::gjk(a, moved, m.normal * (m.depth() + 2e-3f), kMaxF32, g);
        NT_EXPECT(!g.overlap);
    }
    NT_EXPECT(overlapping > 100u);
}

NT_TEST(Narrowphase, ManifoldsSupportFaces) {
    collision::ManifoldSet set;
    // A box turned 45 degrees on a larger one: an octagon cut down to four points.
    collision::collide(Shape::makeBox(Vec3{1, 1, 1}), Pose{}, Shape::makeBox(Vec3{1.2f, 1, 1.2f}), Pose{Vec3{0, 1.99f, 0}, Quat::fromAxisAngle(Vec3{0, 1, 0}, kPi / 4)}, 0.0f, set);
    NT_REQUIRE(set.count == 1);
    NT_EXPECT_EQ(set.items[0].count, 4u);
    NT_EXPECT_NEAR(set.items[0].normal.y, 1.0f, 1e-5f);
    for (u32 i = 0; i < 4; ++i) NT_EXPECT_NEAR(set.items[0].points[i].separation, -0.01f, 1e-5f);
    // A lying capsule touches a box with two points, a standing one with one.
    set.count = 0;
    collision::collide(Shape::makeBox(Vec3{2, 1, 2}), Pose{}, Shape::makeCapsule(0.5f, 0.25f), Pose{Vec3{0, 1.24f, 0}, Quat::fromAxisAngle(Vec3{0, 0, 1}, kPi / 2)}, 0.0f, set);
    NT_REQUIRE(set.count == 1);
    NT_EXPECT_EQ(set.items[0].count, 2u);
    NT_EXPECT_NEAR(set.items[0].depth(), 0.01f, 1e-4f);
    set.count = 0;
    collision::collide(Shape::makeCapsule(0.5f, 0.25f), Pose{Vec3{0, 1.74f, 0}, {}}, Shape::makeBox(Vec3{2, 1, 2}), Pose{}, 0.0f, set);
    NT_REQUIRE(set.count == 1);
    NT_EXPECT_EQ(set.items[0].count, 1u);
    NT_EXPECT_NEAR(set.items[0].normal.y, -1.0f, 1e-4f);
    // Crossed edges.
    set.count = 0;
    const Quat tiltX = Quat::fromAxisAngle(Vec3{1, 0, 0}, kPi / 4), tiltZ = Quat::fromAxisAngle(Vec3{0, 0, 1}, kPi / 4);
    collision::collide(Shape::makeBox(Vec3{1, 1, 1}), Pose{{}, tiltX}, Shape::makeBox(Vec3{1, 1, 1}), Pose{Vec3{0, 2.80f, 0}, tiltZ}, 0.0f, set);
    NT_REQUIRE(set.count == 1);
    NT_EXPECT_EQ(set.items[0].count, 1u);
    NT_EXPECT_NEAR(set.items[0].depth(), 2.0f * sqrt(2.0f) - 2.80f, 1e-4f);
}

// --- Dynamics ---------------------------------------------------------------------------------------------

// Of many points four are kept, and among them those that touch: not only the ones farthest out, which may hang in the air
NT_TEST(Narrowphase, WhatIsKeptOfAContactCarries) {
    collision::ManifoldSet set;
    const auto foot = [&](f32 x, const f32 (&gaps)[4]) {
        collision::Manifold m;
        m.normal = {0, 1, 0}, m.count = 4;
        for (u32 i = 0; i < 4; ++i) m.points[i] = {{x + (i & 1 ? 0.2f : -0.2f), 0, i & 2 ? 0.5f : -0.5f}, gaps[i]};
        set.add(m);
    };
    foot(-1.0f, {-0.002f, 0.004f, 0.004f, -0.001f}); // each foot stands on two of its corners
    foot(1.0f, {-0.001f, 0.004f, 0.004f, -0.001f});
    NT_REQUIRE(set.count == 1 && set.items[0].count == 4);
    u32 left = 0, right = 0;
    for (const collision::ManifoldPoint& p : set.items[0].points) left += p.position.x < 0.0f && p.separation <= 0.0f, right += p.position.x > 0.0f && p.separation <= 0.0f;
    NT_EXPECT(left >= 1 && right >= 2);
}

NT_TEST(RigidBody, EveryShapeComesToRestOnTheGround) {
    World world;
    addGround(world);
    ConvexHullData hull;
    Vec3 points[8];
    boxPoints(Vec3{0.4f, 0.3f, 0.5f}, points);
    NT_REQUIRE(hull.build(points));
    CompoundData dumbbell;
    dumbbell.add(Shape::makeSphere(0.3f), Pose{Vec3{-0.6f, 0, 0}, {}});
    dumbbell.add(Shape::makeSphere(0.3f), Pose{Vec3{0.6f, 0, 0}, {}});
    dumbbell.add(Shape::makeCapsule(0.6f, 0.1f), Pose{{}, Quat::fromAxisAngle(Vec3{0, 0, 1}, kPi / 2)});
    dumbbell.finish();
    const BodyId box = addBody(world, Shape::makeBox(Vec3{0.5f, 0.25f, 0.5f}), Vec3{-6, 2, 0}, 1.0f, Quat::fromAxisAngle(normalize(Vec3{1, 0, 1}), 0.3f));
    const BodyId capsule = addBody(world, Shape::makeCapsule(0.5f, 0.2f), Vec3{-3, 2, 0}, 1.0f, Quat::fromAxisAngle(Vec3{0, 0, 1}, 1.2f));
    const BodyId hullBody = addBody(world, Shape::makeConvexHull(hull), Vec3{0, 2, 0}, 1.0f, Quat::fromAxisAngle(Vec3{1, 0, 0}, 0.2f));
    const BodyId pair = addBody(world, Shape::makeCompound(dumbbell), Vec3{3, 2, 0}, 1.0f, Quat::fromAxisAngle(Vec3{0, 0, 1}, 0.4f));
    run(world, 6.0f);
    NT_EXPECT_NEAR(world.position(box).y, 0.25f, 2e-3f);
    NT_EXPECT_NEAR(world.position(capsule).y, 0.2f, 2e-3f);
    NT_EXPECT_NEAR(world.position(hullBody).y, 0.3f, 2e-3f);
    NT_EXPECT_NEAR(world.position(pair).y, 0.3f, 2e-3f);
    const BodyId all[4] = {box, capsule, hullBody, pair};
    for (const BodyId id : all) NT_EXPECT(length(world.velocity(id)) < 0.1f);
}

NT_TEST(RigidBody, ATowerOfTenBoxesStands) {
    World world;
    addGround(world);
    BodyId boxes[10];
    for (u32 i = 0; i < 10; ++i) boxes[i] = addBody(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{0, 0.5f + static_cast<f32>(i), 0});
    run(world, 10.0f);
    for (u32 i = 0; i < 10; ++i) {
        const Vec3 p = world.position(boxes[i]);
        NT_EXPECT_NEAR(p.y, 0.5f + static_cast<f32>(i), 0.02f);
        NT_EXPECT(abs(p.x) < 0.01f && abs(p.z) < 0.01f);
        NT_EXPECT(!world.awake(boxes[i]));
    }
}

// The feet of a table that somebody made by hand are not quite even. It stands on those that touch, and falls asleep; it does not
// tip from one to the other for ever and wander off over the floor
NT_TEST(RigidBody, TablesWithUnevenFeetStandStill) {
    Pcg32 random(7);
    for (u32 trial = 0; trial < 24; ++trial) {
        World world;
        addGround(world);
        CompoundData table;
        table.add(Shape::makeBox(Vec3{0.95f, 0.04f, 0.45f}), Pose{{0, 0.72f, 0}, {}});
        ConvexHullData legs[4];
        for (u32 leg = 0; leg < 4; ++leg) { // each foot has eight corners, up to three millimeters apart
            Array<Vec3> points;
            for (u32 i = 0; i < 8; ++i) {
                const f32 a = static_cast<f32>(i) * kTwoPi / 8.0f;
                points.push(Vec3{0.06f * cos(a), random.nextFloat(0.0f, 0.003f), 0.22f * sin(a)}), points.push(Vec3{0.04f * cos(a), 0.7f, 0.04f * sin(a)});
            }
            NT_REQUIRE(legs[leg].build(points.span()));
            table.add(Shape::makeConvexHull(legs[leg]), Pose{{leg & 1 ? 0.8f : -0.8f, 0, leg & 2 ? 0.2f : -0.2f}, {}});
        }
        table.finish();
        const BodyId id = addBody(world, Shape::makeCompound(table), {0, 0.002f, 0}, 80.0f, Quat::fromAxisAngle({0, 1, 0}, random.nextFloat(0.0f, 3.0f)));
        run(world, 3.0f);
        const Vec3 stood = world.position(id);
        NT_EXPECT(length(Vec3{stood.x, 0, stood.z}) < 0.01f);
        run(world, 60.0f);
        NT_EXPECT(!world.awake(id) && distance(world.position(id), stood) < 1e-4f);
    }
}

NT_TEST(RigidBody, FrictionHoldsOrSlides) {
    // On a 20 degree slope (tangent 0.364) a box stays with friction 0.5 and slides with 0.2, at g (sin a - 0.2 cos a).
    const f32 angle = 20.0f * kDegreesToRadians;
    const Quat tilt = Quat::fromAxisAngle(Vec3{0, 0, 1}, -angle);
    for (u32 slippery = 0; slippery < 2; ++slippery) {
        World world;
        BodyDesc slope;
        slope.type = BodyType::Static;
        slope.shape = Shape::makeBox(Vec3{50, 1, 50});
        slope.rotation = tilt;
        slope.material.friction = slippery ? 0.2f : 0.5f;
        slope.material.frictionCombine = CombineMode::Minimum;
        world.createBody(slope);
        BodyDesc box;
        box.shape = Shape::makeBox(Vec3{0.5f, 0.25f, 0.5f});
        box.position = tilt.rotate(Vec3{0, 1.25f, 0});
        box.rotation = tilt;
        const BodyId id = world.createBody(box);
        run(world, 2.0f);
        const f32 travelled = dot(world.position(id) - box.position, tilt.rotate(Vec3{1, 0, 0}));
        const f32 expected = slippery ? 0.5f * 9.80665f * (sin(angle) - 0.2f * cos(angle)) * 4.0f : 0.0f;
        NT_EXPECT_NEAR(travelled, expected, slippery ? 0.15f : 0.005f);
    }
}

NT_TEST(RigidBody, ARollingBallAcceleratesAtFiveSeventhsOfSliding) {
    const f32 angle = 0.2f;
    const Quat tilt = Quat::fromAxisAngle(Vec3{0, 0, 1}, -angle);
    World world;
    addStatic(world, Shape::makeBox(Vec3{50, 1, 50}), Vec3{}, tilt);
    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.5f);
    ball.position = tilt.rotate(Vec3{0, 1.5f, 0});
    ball.angularDamping = 0.0f;
    const BodyId id = world.createBody(ball);
    run(world, 2.0f);
    NT_EXPECT_NEAR(length(world.position(id) - ball.position), 0.5f * (5.0f / 7.0f) * 9.80665f * sin(angle) * 4.0f, 0.05f);
}

NT_TEST(RigidBody, SpinningTopKeepsItsMomentum) {
    // Torque-free tumbling about the intermediate axis: the energy and angular momentum stay.
    World world(WorldDesc{Vec3{}});
    BodyDesc desc;
    desc.shape = Shape::makeBox(Vec3{0.2f, 0.5f, 1.0f});
    desc.angularVelocity = Vec3{0.05f, 6.0f, 0.02f};
    desc.angularDamping = 0.0f;
    const BodyId id = world.createBody(desc);
    auto momentum = [&] {
        const Body& b = world.body(id);
        return b.rotation.rotate(b.inertia * conjugate(b.rotation).rotate(b.angularVelocity));
    };
    const Vec3 before = momentum();
    f32 lowest = 1.0f;
    for (u32 i = 0; i < 1200; ++i) {
        world.step(1.0f / 240.0f);
        lowest = min(lowest, world.rotation(id).rotate(Vec3{0, 1, 0}).y);
    }
    NT_EXPECT(lowest < -0.8f); // the Dzhanibekov effect: it flips over
    NT_EXPECT_NEAR(length(momentum()) / length(before), 1.0f, 0.05f);
}

NT_TEST(RigidBody, OffsetCenterOfMassFallsStraight) {
    CompoundData hammer;
    hammer.add(Shape::makeBox(Vec3{0.1f, 0.5f, 0.1f}));
    hammer.add(Shape::makeBox(Vec3{0.4f, 0.2f, 0.2f}), Pose{Vec3{0, 0.7f, 0}, {}});
    hammer.finish();
    World world;
    BodyDesc desc;
    desc.shape = Shape::makeCompound(hammer);
    desc.position = Vec3{0, 20, 0};
    desc.angularVelocity = Vec3{0, 0, 4};
    const BodyId id = world.createBody(desc);
    const Vec3 center = world.body(id).centerOfMass();
    run(world, 1.0f);
    const Vec3 now = world.body(id).centerOfMass();
    NT_EXPECT_NEAR(now.x, center.x, 1e-3f);
    NT_EXPECT_NEAR(now.y, center.y - 0.5f * 9.80665f, 1e-2f);
}

NT_TEST(RigidBody, MeshAndHeightfieldFloorsAreSmooth) {
    // A box slides over a flat triangulated floor without catching on the inner edges.
    Array<Vec3> positions;
    Array<u32> indices;
    for (u32 z = 0; z <= 20; ++z) {
        for (u32 x = 0; x <= 20; ++x) positions.push(Vec3{static_cast<f32>(x) - 10.0f, 0, static_cast<f32>(z) - 10.0f});
    }
    for (u32 z = 0; z < 20; ++z) {
        for (u32 x = 0; x < 20; ++x) {
            const u32 i = z * 21 + x;
            indices.pushAll(i, i + 21, i + 22, i, i + 22, i + 1);
        }
    }
    TriangleMeshData mesh;
    NT_REQUIRE(mesh.build(positions, indices));
    f32 heights[21 * 21] = {};
    const Shape floors[2] = {Shape::makeTriangleMesh(mesh), Shape::makeHeightfield(heights, 21, 21, 1.0f)};
    const Vec3 origins[2] = {Vec3{}, Vec3{-10, 0, -10}};
    const Shape movers[3] = {Shape::makeBox(Vec3{0.3f, 0.3f, 0.3f}), Shape::makeSphere(0.3f), Shape::makeCapsule(0.3f, 0.3f)};
    for (u32 f = 0; f < 2; ++f) {
        for (const Shape& mover : movers) {
            World world;
            BodyDesc floor;
            floor.type = BodyType::Static;
            floor.shape = floors[f];
            floor.position = origins[f];
            floor.material.friction = 0.0f;
            world.createBody(floor);
            BodyDesc desc;
            desc.shape = mover;
            desc.position = Vec3{-8, mover.type == Shape::Type::Capsule ? 0.6f : 0.3f, 0.3f};
            desc.velocity = Vec3{6, 0, 0.7f};
            desc.fixedRotation = true;
            const BodyId id = world.createBody(desc);
            for (u32 i = 0; i < 120; ++i) {
                world.step(kDt);
                NT_EXPECT_NEAR(world.position(id).y, desc.position.y, 2e-3f);
            }
            NT_EXPECT_NEAR(world.position(id).x, 4.0f, 0.02f);
            NT_EXPECT_NEAR(world.velocity(id).x, 6.0f, 1e-2f);
        }
    }
}

NT_TEST(RigidBody, BoxesRestOnRoughTerrain) {
    f32 heights[33 * 33];
    for (u32 z = 0; z < 33; ++z) {
        for (u32 x = 0; x < 33; ++x) heights[z * 33 + x] = 0.4f * sin(static_cast<f32>(x) * 0.7f) * cos(static_cast<f32>(z) * 0.6f);
    }
    World world;
    addStatic(world, Shape::makeHeightfield(heights, 33, 33, 1.0f), Vec3{-16, 0, -16});
    Pcg32 random(5);
    Array<BodyId> bodies;
    for (u32 i = 0; i < 30; ++i) {
        const Shape shape = i % 3 == 0 ? Shape::makeBox(Vec3{0.4f, 0.3f, 0.5f}) : i % 3 == 1 ? Shape::makeCapsule(0.3f, 0.25f) : Shape::makeSphere(0.35f);
        BodyDesc desc;
        desc.shape = shape;
        desc.position = randomVector(random, 10.0f) * Vec3{1, 0, 1} + Vec3{0, 3, 0};
        desc.rotation = randomRotation(random);
        desc.material.rollingFriction = 0.02f;
        bodies.push(world.createBody(desc));
    }
    run(world, 12.0f);
    u32 slow = 0;
    for (const BodyId id : bodies) {
        const Vec3 p = world.position(id);
        NT_EXPECT(p.y > -0.4f && p.y < 1.6f); // neither below the ground nor thrown up
        slow += length(world.velocity(id)) < 0.1f ? 1u : 0u;
    }
    NT_EXPECT(slow >= 27u);
}

NT_TEST(RigidBody, ContinuousBodiesDoNotTunnel) {
    for (u32 continuous = 0; continuous < 2; ++continuous) {
        World world(WorldDesc{Vec3{}});
        addStatic(world, Shape::makeBox(Vec3{0.02f, 2, 2}), Vec3{5, 0, 0}); // a 4 cm wall
        BodyDesc bullet;
        bullet.shape = Shape::makeSphere(0.05f);
        bullet.velocity = Vec3{200, 0, 0}; // 3.3 m per step
        bullet.continuous = continuous != 0;
        bullet.material.restitution = 0.5f;
        const BodyId id = world.createBody(bullet);
        run(world, 0.5f);
        if (continuous) {
            NT_EXPECT(world.position(id).x < 5.0f);
            NT_EXPECT_NEAR(world.velocity(id).x, -100.0f, 1.0f);
        } else {
            NT_EXPECT(world.position(id).x > 5.0f);
        }
    }
    // Two bullets head on.
    World world(WorldDesc{Vec3{}});
    BodyDesc bullet;
    bullet.shape = Shape::makeSphere(0.05f);
    bullet.continuous = true;
    bullet.position = Vec3{-5, 0, 0};
    bullet.velocity = Vec3{150, 0, 0};
    const BodyId left = world.createBody(bullet);
    bullet.position = Vec3{5, 0, 0};
    bullet.velocity = Vec3{-150, 0, 0};
    const BodyId right = world.createBody(bullet);
    run(world, 0.5f);
    NT_EXPECT(world.position(left).x < world.position(right).x);
}

NT_TEST(RigidBody, SleepingAndWaking) {
    World world;
    addGround(world);
    const BodyId a = addBody(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{0, 0.5f, 0});
    const BodyId b = addBody(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{0, 1.5f, 0});
    const BodyId far = addBody(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{10, 0.5f, 0});
    run(world, 3.0f);
    NT_EXPECT_EQ(world.awakeBodyCount(), 0u);
    NT_EXPECT(world.touching(a, b)); // remembered while asleep
    world.applyImpulse(a, Vec3{0, 0, 0.5f});
    NT_EXPECT(world.awake(a) && world.awake(b) && !world.awake(far)); // the island wakes together
    run(world, 3.0f);
    NT_EXPECT_EQ(world.awakeBodyCount(), 0u);
    // Taking the support away wakes what rested on it.
    world.destroyBody(a);
    NT_EXPECT(world.awake(b));
    run(world, 2.0f);
    NT_EXPECT_NEAR(world.position(b).y, 0.5f, 5e-3f);
    // A falling body wakes the one it lands on.
    addBody(world, Shape::makeSphere(0.3f), Vec3{10, 4, 0}, 5.0f);
    bool woke = false;
    for (u32 i = 0; i < 120; ++i) {
        world.step(kDt);
        woke |= world.awake(far);
    }
    NT_EXPECT(woke);
    NT_EXPECT_EQ(world.bodyCount(), 4u);
}

NT_TEST(RigidBody, FilteringTriggersAndEvents) {
    World world;
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox(Vec3{10, 1, 10});
    ground.position = Vec3{0, -1, 0};
    ground.filter.layers = 1;
    world.createBody(ground);
    BodyDesc zone;
    zone.type = BodyType::Static;
    zone.trigger = true;
    zone.shape = Shape::makeBox(Vec3{1, 0.5f, 1});
    zone.position = Vec3{0, 3, 0};
    const BodyId trigger = world.createBody(zone);
    BodyDesc ball;
    ball.shape = Shape::makeSphere(0.25f);
    ball.position = Vec3{0, 5, 0};
    const BodyId solid = world.createBody(ball);
    ball.position = Vec3{5, 5, 0};
    ball.filter.mask = ~1u; // ignores layer 1
    const BodyId ghost = world.createBody(ball);
    u32 enter = 0, leave = 0, land = 0;
    for (u32 i = 0; i < 180; ++i) {
        world.step(kDt);
        for (const ContactEvent& e : world.events()) {
            if (e.trigger) {
                NT_EXPECT(e.a == trigger || e.b == trigger);
                NT_EXPECT(e.a == solid || e.b == solid);
                (e.type == ContactEvent::Type::Begin ? enter : leave) += 1;
            } else if (e.type == ContactEvent::Type::Begin) {
                ++land;
            }
        }
        for (const Contact& c : world.contacts()) NT_EXPECT(!(c.a == trigger) && !(c.b == trigger));
    }
    NT_EXPECT_EQ(enter, 1u);
    NT_EXPECT_EQ(leave, 1u);
    NT_EXPECT_EQ(land, 1u);
    NT_EXPECT_NEAR(world.position(solid).y, 0.25f, 2e-3f); // passed through the trigger
    NT_EXPECT(world.position(ghost).y < -5.0f);
    // Same group: no collision.
    CollisionFilter a, b;
    NT_EXPECT(a.accepts(b));
    a.group = b.group = 3;
    NT_EXPECT(!a.accepts(b));
    // Destroying a touching body ends its contact.
    world.destroyBody(solid);
    world.step(kDt);
    bool ended = false;
    for (const ContactEvent& e : world.events()) ended |= e.type == ContactEvent::Type::End && !e.trigger;
    NT_EXPECT(ended);
}

NT_TEST(RigidBody, KinematicPlatformCarriesABox) {
    World world;
    BodyDesc platform;
    platform.type = BodyType::Kinematic;
    platform.shape = Shape::makeBox(Vec3{2, 0.25f, 2});
    const BodyId lift = world.createBody(platform);
    const BodyId box = addBody(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{0, 0.75f, 0});
    run(world, 1.5f);
    for (u32 i = 1; i <= 120; ++i) {
        const f32 t = static_cast<f32>(i) * kDt;
        world.moveKinematic(lift, Pose{Vec3{t, 0.5f * t, 0}, {}}, kDt);
        world.step(kDt);
    }
    NT_EXPECT_NEAR(world.position(lift).x, 2.0f, 1e-3f);
    NT_EXPECT_NEAR(world.position(box).x, 2.0f, 0.1f);
    NT_EXPECT_NEAR(world.position(box).y, 1.75f, 0.02f);
}

// --- Joints -----------------------------------------------------------------------------------------------

NT_TEST(Joints, FixedHoldsACantilever) {
    World world;
    const BodyId wall = addStatic(world, Shape::makeBox(Vec3{0.5f, 2, 2}), Vec3{});
    const BodyId beam = addBody(world, Shape::makeBox(Vec3{1, 0.1f, 0.1f}), Vec3{1.5f, 0, 0}, 5.0f);
    world.createJoint(JointDesc::fixed(wall, beam, Vec3{0.5f, 0, 0}));
    run(world, 3.0f);
    NT_EXPECT_NEAR(distance(world.position(beam), Vec3{1.5f, 0, 0}), 0.0f, 0.01f);
    NT_EXPECT(angleBetween(world.rotation(beam), Quat{}) < 0.01f);
}

NT_TEST(Joints, HingeSwingsAsAPendulumWithLimitsAndMotor) {
    // A physical pendulum: a small ball on a 1 m arm; the small-angle period is 2 pi sqrt(L / g).
    World world;
    BodyDesc bob;
    bob.shape = Shape::makeSphere(0.05f);
    bob.position = Vec3{sin(0.1f), -cos(0.1f), 0};
    bob.angularDamping = 0.0f;
    bob.allowSleeping = false;
    const BodyId id = world.createBody(bob);
    const JointId hinge = world.createJoint(JointDesc::hinge(BodyId{}, id, Vec3{}, Vec3{0, 0, 1}));
    f32 crossings[2] = {};
    u32 found = 0;
    f32 previous = world.position(id).x;
    constexpr f32 dt = 1.0f / 240.0f;
    for (u32 i = 1; i < 2000 && found < 2; ++i) {
        world.step(dt);
        const f32 x = world.position(id).x;
        if (previous > 0.0f && x <= 0.0f) crossings[found++] = (static_cast<f32>(i) - x / (x - previous)) * dt;
        previous = x;
    }
    NT_REQUIRE(found == 2);
    NT_EXPECT_NEAR(crossings[1] - crossings[0], kTwoPi * sqrt(1.0f / 9.80665f), 0.02f);
    NT_EXPECT_NEAR(length(world.position(id)), 1.0f, 2e-3f);
    // Motor against gravity, up to a limit.
    JointAxis& axis = world.joint(hinge).desc.angular[0];
    axis.limit(-1.0f, 1.0f).drive(2.0f, 100.0f);
    run(world, 3.0f);
    NT_EXPECT_NEAR(world.hingeAngle(hinge), 1.0f, 0.03f);
    axis.drive(-2.0f, 100.0f);
    run(world, 3.0f);
    NT_EXPECT_NEAR(world.hingeAngle(hinge), -1.0f, 0.03f);
    // A spring drive holds an angle.
    axis.spring(0.5f, 10.0f);
    run(world, 3.0f);
    NT_EXPECT_NEAR(world.hingeAngle(hinge), 0.5f, 0.03f);
}

NT_TEST(Joints, ChainOfBallJointsHangsTogether) {
    WorldDesc worldDesc;
    worldDesc.substeps = 4;
    World world(worldDesc);
    BodyId previous;
    BodyId links[12];
    for (u32 i = 0; i < 12; ++i) {
        const f32 x = 0.5f * static_cast<f32>(i);
        links[i] = addBody(world, Shape::makeCapsule(0.18f, 0.05f), Vec3{x + 0.25f, 0, 0}, 1.0f, Quat::fromAxisAngle(Vec3{0, 0, 1}, kPi / 2));
        world.createJoint(JointDesc::ballAndSocket(previous, links[i], Vec3{x, 0, 0}));
        previous = links[i];
    }
    // A load of ten links' mass at the end.
    const BodyId load = addBody(world, Shape::makeSphere(0.3f), Vec3{6.0f, 0, 0}, 10.0f);
    world.createJoint(JointDesc::ballAndSocket(previous, load, Vec3{6.0f, 0, 0}));
    f32 worst = 0.0f;
    for (u32 i = 0; i < 600; ++i) {
        world.step(kDt);
        for (u32 k = 0; k + 1 < 12; ++k) {
            const Vec3 end = world.pose(links[k]).toWorld(Vec3{0, -0.25f, 0}), start = world.pose(links[k + 1]).toWorld(Vec3{0, 0.25f, 0});
            worst = max(worst, distance(end, start));
        }
    }
    NT_EXPECT(worst < 0.03f);
    NT_EXPECT(length(world.position(load)) < 6.05f);
}

NT_TEST(Joints, SliderDistanceConeAndSixDof) {
    World world;
    // Slider: falls along its axis to the limit.
    const BodyId car = addBody(world, Shape::makeBox(Vec3{0.2f, 0.2f, 0.2f}), Vec3{0, 0, 0});
    JointDesc slider = JointDesc::slider(BodyId{}, car, Vec3{}, normalize(Vec3{1, -1, 0}));
    slider.linear[0].limit(-1.0f, 2.0f);
    const JointId rail = world.createJoint(slider);
    // Distance: a rope of length 2, slack at first.
    const BodyId bucket = addBody(world, Shape::makeSphere(0.2f), Vec3{10, -1, 0});
    JointDesc rope = JointDesc::distance(BodyId{}, bucket, Vec3{10, 0, 0}, Vec3{10, -1, 0});
    rope.minDistance = 0.0f;
    rope.maxDistance = 2.0f;
    world.createJoint(rope);
    // A spring: mass 1 at 2 Hz sags g / omega^2.
    const BodyId hanging = addBody(world, Shape::makeSphere(0.2f), Vec3{20, -1, 0});
    JointDesc spring = JointDesc::distance(BodyId{}, hanging, Vec3{20, 0, 0}, Vec3{20, -1, 0});
    spring.frequency = 2.0f;
    spring.dampingRatio = 0.7f;
    world.createJoint(spring);
    // Cone-twist: a limb held out sideways drops until the cone stops it.
    const BodyId limb = addBody(world, Shape::makeCapsule(0.4f, 0.1f), Vec3{30.5f, 0, 0}, 1.0f, Quat::fromAxisAngle(Vec3{0, 0, 1}, kPi / 2));
    const JointId shoulder = world.createJoint(JointDesc::coneTwist(BodyId{}, limb, Vec3{30, 0, 0}, Vec3{1, 0, 0}, 0.6f, 0.6f, -0.3f, 0.3f));
    // Six-DOF: free to move along x only, spring-driven to 1.5.
    const BodyId puck = addBody(world, Shape::makeBox(Vec3{0.2f, 0.2f, 0.2f}), Vec3{40, 0, 0});
    JointDesc six = JointDesc::sixDof(BodyId{}, puck, Pose{Vec3{40, 0, 0}, {}});
    six.linear[0].free().spring(1.5f, 3.0f);
    const JointId drive = world.createJoint(six);
    run(world, 5.0f);
    NT_EXPECT_NEAR(world.sliderPosition(rail), 2.0f, 0.01f);
    NT_EXPECT_NEAR(world.position(car).x, sqrt(2.0f), 0.01f);
    NT_EXPECT_NEAR(world.position(bucket).y, -2.0f, 0.01f);
    NT_EXPECT_NEAR(world.position(hanging).y, -1.0f - 9.80665f / square(kTwoPi * 2.0f), 0.01f);
    const Vec3 direction = world.rotation(limb).rotate(Vec3{0, -1, 0});
    NT_EXPECT_NEAR(acos(clamp(direction.x, -1.0f, 1.0f)), 0.6f, 0.03f);
    Vec3 linear, angular;
    world.jointPosition(shoulder, linear, angular);
    NT_EXPECT(abs(angular.x) < 0.33f);
    world.jointPosition(drive, linear, angular);
    NT_EXPECT_NEAR(linear.x, 1.5f, 0.01f);
    NT_EXPECT(abs(linear.y) < 0.01f && abs(angular.z) < 0.01f);
    // Destroying a body destroys its joints.
    NT_EXPECT_EQ(world.jointCount(), 5u);
    world.destroyBody(limb);
    NT_EXPECT_EQ(world.jointCount(), 4u);
    NT_EXPECT(!world.alive(shoulder));
}

// --- Queries ----------------------------------------------------------------------------------------------

NT_TEST(Queries, RaycastAgainstEveryShape) {
    World world;
    Vec3 points[8];
    boxPoints(Vec3{0.5f, 0.5f, 0.5f}, points);
    ConvexHullData hull;
    NT_REQUIRE(hull.build(points));
    const Vec3 quad[4] = {{-1, 0.5f, -1}, {-1, 0.5f, 1}, {1, 0.5f, 1}, {1, 0.5f, -1}};
    const u32 quadIndices[6] = {0, 1, 2, 0, 2, 3};
    TriangleMeshData mesh;
    NT_REQUIRE(mesh.build(quad, quadIndices));
    CompoundData compound;
    compound.add(Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}));
    compound.add(Shape::makeSphere(0.1f), Pose{Vec3{2, 0, 0}, {}});
    compound.finish();
    f32 heights[9];
    for (f32& h : heights) h = 0.5f;
    const Shape shapes[7] = {Shape::makeSphere(0.5f), Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Shape::makeCapsule(0.25f, 0.25f), Shape::makeConvexHull(hull),
                             Shape::makeTriangleMesh(mesh), Shape::makeHeightfield(heights, 3, 3, 1.0f), Shape::makeCompound(compound)};
    BodyId ids[7];
    for (u32 i = 0; i < 7; ++i) ids[i] = addStatic(world, shapes[i], Vec3{static_cast<f32>(i) * 10.0f - (i == 5 ? 1.0f : 0.0f), 0, i == 5 ? -1.0f : 0.0f});
    for (u32 i = 0; i < 7; ++i) {
        RayHit hit;
        NT_REQUIRE(world.raycast(Vec3{static_cast<f32>(i) * 10.0f + 0.01f, 5, 0.02f}, Vec3{0, -1, 0}, 100.0f, hit));
        NT_EXPECT(hit.body == ids[i]);
        NT_EXPECT_NEAR(hit.distance, 4.5f, 2e-3f);
        NT_EXPECT(hit.normal.y > 0.99f);
        NT_EXPECT(!world.raycast(Vec3{static_cast<f32>(i) * 10.0f, 5, 0}, Vec3{0, -1, 0}, 4.0f, hit)); // too short
    }
    // Through several bodies: the closest, and all of them.
    RayHit hit;
    NT_REQUIRE(world.raycast(Vec3{-5, 0, 0}, Vec3{1, 0, 0}, 100.0f, hit));
    NT_EXPECT(hit.body == ids[0]);
    QueryFilter filter;
    filter.ignore = ids[0];
    NT_REQUIRE(world.raycast(Vec3{-5, 0, 0}, Vec3{1, 0, 0}, 100.0f, hit, filter));
    NT_EXPECT(hit.body == ids[1]);
    u32 count = 0;
    world.raycastAll(Vec3{-5, 0, 0}, Vec3{1, 0, 0}, 100.0f, [&](const RayHit&) { ++count; });
    NT_EXPECT_EQ(count, 5u); // the mesh and the heightfield are flat, above the ray
}

NT_TEST(Queries, ShapeCastAndOverlap) {
    World world;
    const BodyId ground = addGround(world);
    const BodyId crate = addStatic(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{3, 0.5f, 0}, Quat::fromAxisAngle(Vec3{0, 1, 0}, kPi / 4));
    ShapeHit hit;
    NT_REQUIRE(world.shapeCast(Shape::makeSphere(0.25f), Pose{Vec3{0, 2, 0}, {}}, Vec3{0, -4, 0}, hit));
    NT_EXPECT(hit.body == ground);
    NT_EXPECT_NEAR(hit.fraction * 4.0f, 1.75f, 2e-3f);
    NT_EXPECT_NEAR(hit.normal.y, 1.0f, 1e-3f);
    NT_REQUIRE(world.shapeCast(Shape::makeBox(Vec3{0.25f, 0.25f, 0.25f}), Pose{Vec3{0, 0.5f, 0}, {}}, Vec3{10, 0, 0}, hit));
    NT_EXPECT(hit.body == crate);
    NT_EXPECT_NEAR(hit.fraction * 10.0f, 3.0f - 0.5f * sqrt(2.0f) - 0.25f, 5e-3f);
    // Sliding along the ground does not hit it.
    QueryFilter noCrate;
    noCrate.ignore = crate;
    NT_EXPECT(!world.shapeCast(Shape::makeCapsule(0.5f, 0.25f), Pose{Vec3{0, 0.76f, 0}, {}}, Vec3{10, 0, 0}, hit, noCrate));
    u32 count = 0;
    f32 depth = 0.0f;
    world.overlap(Shape::makeSphere(0.5f), Pose{Vec3{3, 1.4f, 0}, {}}, [&](const OverlapHit& o) {
        ++count;
        depth = o.depth;
        NT_EXPECT(o.body == crate);
        NT_EXPECT_NEAR(o.normal.y, 1.0f, 1e-4f);
    });
    NT_EXPECT_EQ(count, 1u);
    NT_EXPECT_NEAR(depth, 0.1f, 1e-4f);
    NT_EXPECT(!world.overlaps(Shape::makeSphere(0.5f), Pose{Vec3{0, 5, 0}, {}}));
}

// --- Determinism ------------------------------------------------------------------------------------------

namespace {

// A pile of mixed shapes with a few joints.
void buildPile(World& world, const ConvexHullData& hull) {
    addGround(world);
    Pcg32 random(99);
    BodyId previous;
    for (u32 i = 0; i < 400; ++i) {
        const Shape shapes[4] = {Shape::makeBox(Vec3{0.3f, 0.2f, 0.4f}), Shape::makeSphere(0.3f), Shape::makeCapsule(0.25f, 0.2f), Shape::makeConvexHull(hull)};
        const Vec3 position{random.nextFloat(-3, 3), 1.0f + 0.05f * static_cast<f32>(i), random.nextFloat(-3, 3)};
        const BodyId id = addBody(world, shapes[i % 4], position, 1.0f, randomRotation(random));
        if (i % 20 == 1) world.createJoint(JointDesc::ballAndSocket(previous, id, (world.position(previous) + position) * 0.5f));
        previous = id;
    }
}

} // namespace

NT_TEST(Determinism, SameResultWithAnyThreadCountAndAfterRewinding) {
    ConvexHullData hull;
    Array<Vec3> cloud;
    Pcg32 random(21);
    for (u32 i = 0; i < 16; ++i) cloud.push(randomVector(random, 0.35f));
    NT_REQUIRE(hull.build(cloud));
    WorldDesc desc;
    desc.multithreaded = false;
    World serial(desc);
    buildPile(serial, hull);
    Array<u8> state;
    u64 halfway = 0;
    for (u32 i = 0; i < 180; ++i) {
        if (i == 120) {
            halfway = serial.stateHash();
            serial.saveState(state);
        }
        serial.step(kDt);
    }
    NT_EXPECT(serial.statistics().largestIsland > 512u); // large enough to be solved by color
    const u64 expected = serial.stateHash();
    NT_EXPECT_EQ(expected, 11725259138973130212ull); // the same on every platform; changes when the simulation does
#ifdef NT_TEST_JOBS
    jobs::initialize();
    desc.multithreaded = true;
    World parallel(desc);
    buildPile(parallel, hull);
    for (u32 i = 0; i < 180; ++i) {
        parallel.step(kDt);
        if (i == 119) NT_EXPECT(parallel.stateHash() == halfway);
    }
    NT_EXPECT(parallel.stateHash() == expected);
    jobs::shutdown();
#endif
    // Rewinding, here into another world, continues identically.
    World rewound;
    NT_REQUIRE(rewound.restoreState(state));
    NT_EXPECT(rewound.stateHash() == halfway);
    for (u32 i = 120; i < 180; ++i) rewound.step(kDt);
    NT_EXPECT(rewound.stateHash() == expected);
    NT_EXPECT(!rewound.restoreState(Span<const u8>(state.data(), 10)));
    u32 below = 0;
    serial.forEachBody([&](BodyId, const Body& body) { below += body.type == BodyType::Dynamic && body.position.y < -0.05f ? 1u : 0u; });
    NT_EXPECT_EQ(below, 0u);
}
