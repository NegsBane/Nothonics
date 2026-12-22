#include <Nothonics/Core/Random.h>
#include <Nothonics/Physics/Physics2D.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;
constexpr f32 kG = 9.80665f;
constexpr Vec2 kTriangle[3] = {Vec2{0, 0}, Vec2{1, 0}, Vec2{0.4f, 0.8f}};

BodyId addFloor(World2D& world, f32 friction = 0.6f, f32 restitution = 0.0f) {
    Shape2DDesc desc;
    desc.material.friction = friction;
    desc.material.restitution = restitution;
    return world.createBody({.type = BodyType::Static}, Shape2D::makeBox(Vec2{100, 1}, Vec2{0, -1}), desc);
}
void run(World2D& world, f32 seconds) {
    for (u32 i = 0; i < static_cast<u32>(seconds / kDt + 0.5f); ++i) world.step(kDt);
}

} // namespace

NT_TEST(Physics2D, ShapesAndMass) {
    const MassProperties2D box = computeMassProperties(Shape2D::makeBox(Vec2{1, 2}, Vec2{3, 4}), 2.0f);
    NT_EXPECT_NEAR(box.mass, 16.0f, 1e-4f);
    NT_EXPECT_NEAR(box.center.x, 3.0f, 1e-5f);
    NT_EXPECT_NEAR(box.inertia, 16.0f * (4.0f + 16.0f) / 12.0f, 1e-3f);
    const MassProperties2D circle = computeMassProperties(Shape2D::makeCircle(0.5f), 1.0f);
    NT_EXPECT_NEAR(circle.mass, kPi * 0.25f, 1e-5f);
    NT_EXPECT_NEAR(circle.inertia, circle.mass * 0.125f, 1e-5f);
    // Rounded shapes, against sums over a fine grid.
    const Shape2D rounded[3] = {Shape2D::makeCapsule(Vec2{0, 0}, Vec2{1, 0.5f}, 0.3f), Shape2D::makeBox(Vec2{0.5f, 0.3f}, Vec2{0.2f, 0}, 0.4f, 0.2f),
                                Shape2D::makePolygon(kTriangle, 0.1f)};
    for (const Shape2D& s : rounded) {
        const MassProperties2D m = computeMassProperties(s, 1.0f);
        f32 area = 0.0f, inertia = 0.0f;
        Vec2 center{};
        constexpr f32 kStep = 0.01f;
        for (f32 y = -1.0f; y < 2.0f; y += kStep) {
            for (f32 x = -1.0f; x < 2.0f; x += kStep) {
                if (!s.contains(Vec2{x, y})) continue;
                area += kStep * kStep;
                center += Vec2{x, y} * (kStep * kStep);
                inertia += lengthSquared(Vec2{x, y} - m.center) * kStep * kStep;
            }
        }
        NT_EXPECT_NEAR(m.mass / area, 1.0f, 0.01f);
        NT_EXPECT_NEAR(length(center / area - m.center), 0.0f, 0.005f);
        NT_EXPECT_NEAR(m.inertia / inertia, 1.0f, 0.02f);
    }
    // A hull of many points keeps at most 8 corners.
    Array<Vec2> points;
    for (u32 i = 0; i < 100; ++i) points.push(Pose2D::fromAngle({}, static_cast<f32>(i) * 0.7f).rotate(Vec2{1, 0}));
    const Shape2D hull = Shape2D::makePolygon(points.span());
    NT_EXPECT_EQ(hull.count, 8u);
    NT_EXPECT(hull.contains(Vec2{0.85f, 0}));
    NT_EXPECT(!hull.contains(Vec2{1.01f, 0}));
}

NT_TEST(Physics2D, Manifolds) {
    const Shape2D box = Shape2D::makeBox(Vec2{0.5f, 0.5f}), circle = Shape2D::makeCircle(0.5f);
    const Shape2D capsule = Shape2D::makeCapsule(Vec2{-0.5f, 0}, Vec2{0.5f, 0}, 0.25f);
    Manifold2D m = collide(box, Pose2D{}, box, Pose2D{Vec2{0.2f, 0.95f}, {1, 0}});
    NT_REQUIRE(m.count == 2);
    NT_EXPECT_NEAR(m.normal.y, 1.0f, 1e-5f);
    NT_EXPECT_NEAR(m.points[0].separation, -0.05f, 1e-5f);
    NT_EXPECT_NEAR(abs(m.points[0].position.x - m.points[1].position.x), 0.8f, 1e-5f);
    m = collide(box, Pose2D{}, circle, Pose2D{Vec2{0.8f, 0.8f}, {1, 0}}); // at the corner
    NT_REQUIRE(m.count == 1);
    NT_EXPECT_NEAR(m.normal.x, sqrt(0.5f), 1e-5f);
    NT_EXPECT_NEAR(m.points[0].separation, 0.3f * sqrt(2.0f) - 0.5f, 1e-5f);
    NT_EXPECT_EQ(collide(box, Pose2D{}, circle, Pose2D{Vec2{0.9f, 0.9f}, {1, 0}}).count, 0u);
    m = collide(circle, Pose2D{Vec2{0, 0.9f}, {1, 0}}, box, Pose2D{});
    NT_REQUIRE(m.count == 1);
    NT_EXPECT_NEAR(m.normal.y, -1.0f, 1e-5f);
    m = collide(capsule, Pose2D{}, capsule, Pose2D{Vec2{0, 0.45f}, {1, 0}}); // side by side: two points
    NT_EXPECT_EQ(m.count, 2u);
    NT_EXPECT_NEAR(m.points[0].separation, -0.05f, 1e-5f);
    m = collide(capsule, Pose2D{}, capsule, Pose2D{Vec2{1.4f, 0}, {1, 0}}); // end to end
    NT_REQUIRE(m.count == 1);
    NT_EXPECT_NEAR(m.normal.x, 1.0f, 1e-4f);
    NT_EXPECT_NEAR(m.points[0].separation, -0.1f, 1e-4f);
    // Random pairs: the separation agrees with the distance, and pushing them apart separates them.
    Pcg32 rng(5);
    const Shape2D shapes[4] = {box, circle, capsule, Shape2D::makePolygon(kTriangle, 0.1f)};
    for (u32 i = 0; i < 4000; ++i) {
        const Shape2D &a = shapes[i % 4], &b = shapes[(i / 4) % 4];
        const Pose2D pa = Pose2D::fromAngle(Vec2{}, rng.nextFloat(-3, 3));
        Pose2D pb = Pose2D::fromAngle(Vec2{rng.nextFloat(-1.5f, 1.5f), rng.nextFloat(-1.5f, 1.5f)}, rng.nextFloat(-3, 3));
        const f32 d = distance(a, pa, b, pb);
        const Manifold2D contact = collide(a, pa, b, pb, 0.3f);
        if (d <= 0.0f) NT_EXPECT(contact.count > 0);
        if (contact.count == 0) continue;
        f32 nearest = contact.points[0].separation;
        if (contact.count == 2) nearest = min(nearest, contact.points[1].separation);
        if (d > 0.0f) NT_EXPECT_NEAR(nearest, d, 0.002f);
        else {
            pb.position += contact.normal * (0.002f - nearest);
            NT_EXPECT(distance(a, pa, b, pb) > 0.0f);
        }
    }
}

NT_TEST(Physics2D, FallSlideBounceAndRoll) {
    World2D world;
    addFloor(world);
    const BodyId box = world.createBody({.position = {0, 3}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}));
    run(world, 2.0f);
    NT_EXPECT_NEAR(world.position(box).y, 0.5f, 0.006f);
    NT_EXPECT_NEAR(world.angle(box), 0.0f, 1e-3f);
    // Slides to a stop in v^2 / (2 mu g).
    Shape2DDesc smooth;
    smooth.material.friction = 0.6f;
    const BodyId slider = world.createBody({.position = {5, 0.5f}, .velocity = {5, 0}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}), smooth);
    run(world, 2.0f);
    NT_EXPECT_NEAR(world.position(slider).x - 5.0f, 25.0f / (2.0f * 0.6f * kG), 0.06f);
    // Bounces to e^2 of the height.
    Shape2DDesc rubber;
    rubber.material.restitution = 0.8f;
    const BodyId ball = world.createBody({.position = {-10, 5.5f}}, Shape2D::makeCircle(0.5f), rubber);
    f32 top = 0.0f;
    bool bounced = false;
    for (u32 i = 0; i < 120; ++i) {
        world.step(kDt);
        bounced |= world.velocity(ball).y > 0.0f;
        if (bounced) top = max(top, world.position(ball).y - 0.5f);
    }
    NT_EXPECT_NEAR(top, 5.0f * 0.64f, 0.25f);
    // A disc rolls down a slope with 2/3 of the sliding acceleration.
    const f32 angle = 0.3f;
    world.createBody({.type = BodyType::Static, .position = {40, 10}, .angle = -angle}, Shape2D::makeBox(Vec2{10, 0.5f}));
    const Vec2 normal{sin(angle), cos(angle)};
    const BodyId disc = world.createBody({.position = Vec2{36, 10} + Vec2{0, 4 * tan(angle)} + normal * 0.0f + Vec2{0, 1.0f / cos(angle)}, .angularDamping = 0.0f},
                                         Shape2D::makeCircle(0.5f));
    const Vec2 start = world.position(disc);
    run(world, 1.0f);
    NT_EXPECT_NEAR(length(world.position(disc) - start), 0.5f * kG * sin(angle) * 2.0f / 3.0f, 0.03f);
}

NT_TEST(Physics2D, StacksStandAndSleep) {
    World2D world;
    addFloor(world);
    Array<BodyId> boxes;
    for (u32 row = 0; row < 12; ++row) { // a pyramid
        for (u32 i = 0; i < 12 - row; ++i) {
            const Vec2 p{(static_cast<f32>(i) - 0.5f * static_cast<f32>(11 - row)) * 1.05f, 0.5f + static_cast<f32>(row)};
            boxes.push(world.createBody({.position = p}, Shape2D::makeBox(Vec2{0.5f, 0.5f})));
        }
    }
    const BodyId tower = world.createBody({.position = {30, 0.5f}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}));
    BodyId top = tower;
    for (u32 i = 1; i < 15; ++i) top = world.createBody({.position = {30, 0.5f + static_cast<f32>(i)}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}));
    const Vec2 peak = world.position(boxes.back());
    run(world, 5.0f);
    NT_EXPECT_NEAR(length(world.position(boxes.back()) - peak), 0.0f, 0.06f);
    NT_EXPECT_NEAR(world.position(top).x, 30.0f, 0.02f);
    NT_EXPECT_NEAR(world.position(top).y, 14.5f, 0.08f);
    for (const BodyId id : boxes) NT_EXPECT(!world.body(id).awake);
    // A push wakes the whole pile; removing what it stands on too.
    world.applyImpulse(boxes[0], Vec2{-0.5f, 0});
    world.step(kDt);
    NT_EXPECT(world.body(boxes.back()).awake);
    world.destroyBody(tower);
    run(world, 1.0f);
    NT_EXPECT(world.position(top).y < 13.8f);
}

NT_TEST(Physics2D, FastBodiesDoNotPassThrough) {
    World2D world;
    const BodyId wall = world.createBody({.type = BodyType::Static}, Shape2D::makeSegment(Vec2{10, -10}, Vec2{10, 10}));
    const BodyId bullet = world.createBody({.velocity = {800, 0}, .gravityScale = 0.0f}, Shape2D::makeCircle(0.05f));
    const BodyId ghost = world.createBody({.position = {0, 2}, .velocity = {800, 0}, .gravityScale = 0.0f, .continuous = false}, Shape2D::makeCircle(0.05f));
    run(world, 0.2f);
    NT_EXPECT(world.position(bullet).x < 10.0f);
    NT_EXPECT(world.position(ghost).x > 10.0f);
    // Bullets stop at dynamic bodies as well.
    const BodyId target = world.createBody({.position = {5, 20}, .gravityScale = 0.0f}, Shape2D::makeBox(Vec2{0.05f, 1}));
    const BodyId shot = world.createBody({.position = {0, 20}, .velocity = {500, 0}, .gravityScale = 0.0f, .bullet = true}, Shape2D::makeCircle(0.05f));
    run(world, 0.1f);
    NT_EXPECT(world.velocity(target).x > 1.0f);
    NT_EXPECT(world.position(shot).x < world.position(target).x);
    NT_EXPECT(world.alive(wall));
}

NT_TEST(Physics2D, ChainsAreSmoothAndOneWayPlatformsLetThrough) {
    World2D world;
    const BodyId ground = world.createBody({.type = BodyType::Static});
    Array<Vec2> points;
    for (u32 i = 0; i <= 100; ++i) points.push(Vec2{static_cast<f32>(i) - 50.0f, 0.0f});
    Shape2DDesc ice;
    ice.material.friction = 0.0f;
    world.addChain(ground, points.span(), false, ice);
    const BodyId box = world.createBody({.position = {-40, 0.5f}, .velocity = {10, 0}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}), ice);
    const BodyId ball = world.createBody({.position = {-44, 0.3f}, .velocity = {10, 0}, .angularDamping = 0.0f}, Shape2D::makeCircle(0.3f), ice);
    f32 highest = 0.0f;
    for (u32 i = 0; i < 300; ++i) {
        world.step(kDt);
        highest = max(highest, max(world.position(box).y - 0.5f, world.position(ball).y - 0.3f));
    }
    NT_EXPECT_NEAR(world.velocity(box).x, 10.0f, 1e-3f);
    NT_EXPECT_NEAR(world.velocity(ball).x, 10.0f, 1e-3f);
    NT_EXPECT(highest < 0.002f);
    // From below nothing holds: a box under the chain falls away, one thrown up passes.
    const BodyId below = world.createBody({.position = {0, -2}, .velocity = {0, 10}}, Shape2D::makeBox(Vec2{0.3f, 0.3f}));
    run(world, 0.5f);
    NT_EXPECT(world.position(below).y > 0.5f);
    // One-way platform.
    Shape2DDesc oneWay;
    oneWay.oneWay = true;
    world.createBody({.type = BodyType::Static, .position = {0, 20}}, Shape2D::makeBox(Vec2{2, 0.2f}), oneWay);
    const BodyId jumper = world.createBody({.position = {0, 18}, .velocity = {0, 9}}, Shape2D::makeBox(Vec2{0.3f, 0.3f}));
    const BodyId faller = world.createBody({.position = {1.2f, 24}, .velocity = {0, -20}}, Shape2D::makeCircle(0.2f));
    f32 top = 0.0f;
    for (u32 i = 0; i < 180; ++i) {
        world.step(kDt);
        top = max(top, world.position(jumper).y);
    }
    NT_EXPECT_NEAR(top, 18.0f + 81.0f / (2.0f * kG), 0.15f); // not slowed on the way up
    NT_EXPECT_NEAR(world.position(jumper).y, 20.5f, 0.01f);  // and lands on it
    NT_EXPECT_NEAR(world.position(faller).y, 20.4f, 0.01f);
}

NT_TEST(Physics2D, Joints) {
    World2D world;
    const Shape2D bar = Shape2D::makeBox(Vec2{0.5f, 0.1f}), wheel = Shape2D::makeCircle(0.4f);
    // Pendulum: a point mass would swing in 2 pi sqrt(l / g); this one has some inertia.
    const BodyId bob = world.createBody({.position = {0.2f, -1.9899749f}, .angularDamping = 0.0f}, Shape2D::makeCircle(0.1f));
    world.createJoint(Joint2DDesc::revolute({}, bob, Vec2{}));
    u32 crossings = 0;
    f32 first = 0.0f, last = 0.0f, before = 0.2f;
    for (u32 i = 0; i < 1200; ++i) {
        world.step(kDt);
        const f32 x = world.position(bob).x;
        if (before > 0.0f && x <= 0.0f) {
            const f32 time = (static_cast<f32>(i) + before / (before - x)) * kDt;
            if (crossings++ == 0) first = time;
            last = time;
        }
        before = x;
    }
    NT_EXPECT_NEAR((last - first) / static_cast<f32>(crossings - 1), kTwoPi * sqrt((4.0f + 0.005f) / (2.0f * kG)), 0.02f);
    NT_EXPECT_NEAR(length(world.position(bob)), 2.0f, 0.003f);
    // Motor and limit.
    const BodyId arm = world.createBody({.position = {10.5f, 0}, .gravityScale = 0.0f}, bar);
    Joint2DDesc hinge = Joint2DDesc::revolute({}, arm, Vec2{10, 0});
    hinge.motor = true;
    hinge.motorSpeed = 2.0f;
    hinge.maxMotor = 5.0f;
    hinge.limited = true;
    hinge.lower = -1.0f;
    hinge.upper = 1.5f;
    const JointId hinged = world.createJoint(hinge);
    run(world, 0.5f);
    NT_EXPECT_NEAR(world.jointPosition(hinged), 1.0f, 0.04f); // less the time it takes to speed up
    run(world, 1.0f);
    NT_EXPECT_NEAR(world.jointPosition(hinged), 1.5f, 0.01f);
    // Slider, held by a motor against gravity, then let go to its limit.
    const BodyId lift = world.createBody({.position = {20, 0}}, bar);
    Joint2DDesc slide = Joint2DDesc::prismatic({}, lift, Vec2{20, 0}, Vec2{0, 1});
    slide.motor = true;
    slide.motorSpeed = 1.0f;
    slide.maxMotor = 50.0f;
    slide.limited = true;
    slide.lower = -2.0f;
    slide.upper = 5.0f;
    const JointId sliding = world.createJoint(slide);
    run(world, 2.0f);
    NT_EXPECT_NEAR(world.jointPosition(sliding), 2.0f, 0.03f);
    NT_EXPECT_NEAR(world.position(lift).x, 20.0f, 1e-3f);
    world.joint(sliding).desc.motor = false;
    world.wake(lift);
    run(world, 3.0f);
    NT_EXPECT_NEAR(world.jointPosition(sliding), -2.0f, 0.01f);
    NT_EXPECT_NEAR(world.angle(lift), 0.0f, 1e-3f);
    // Rod, rope and spring.
    const BodyId rod = world.createBody({.position = {31, 0}}, wheel), roped = world.createBody({.position = {41, 0}}, wheel);
    const BodyId sprung = world.createBody({.position = {50, -1}}, wheel);
    const JointId rodJoint = world.createJoint(Joint2DDesc::distance({}, rod, Vec2{30, 0}, Vec2{31, 0}));
    const JointId rope = world.createJoint(Joint2DDesc::rope({}, roped, Vec2{40, 0}, Vec2{41, 0}, 3.0f));
    world.createJoint(Joint2DDesc::spring({}, sprung, Vec2{50, 0}, Vec2{50, -1}, 2.0f, 0.5f));
    f32 longest = 0.0f;
    for (u32 i = 0; i < 400; ++i) {
        world.step(kDt);
        NT_EXPECT_NEAR(world.jointPosition(rodJoint), 1.0f, 0.01f);
        longest = max(longest, world.jointPosition(rope));
    }
    NT_EXPECT_NEAR(longest, 3.0f, 0.03f);
    NT_EXPECT_NEAR(world.position(sprung).y, -1.0f - kG / square(kTwoPi * 2.0f), 0.005f); // sags by g / omega^2
    // Welded beam, wheel on a suspension, and dragging.
    const BodyId first2 = world.createBody({.position = {60.5f, 0}}, bar), second = world.createBody({.position = {61.5f, 0}}, bar);
    world.createJoint(Joint2DDesc::weld({}, first2, Vec2{60, 0}));
    world.createJoint(Joint2DDesc::weld(first2, second, Vec2{61, 0}));
    run(world, 2.0f);
    NT_EXPECT_NEAR(world.position(second).y, 0.0f, 0.02f);
    const BodyId car = world.createBody({.position = {70, 0}, .gravityScale = 0.0f}, bar), tire = world.createBody({.position = {70, -0.5f}, .gravityScale = 0.0f}, wheel);
    Joint2DDesc suspension = Joint2DDesc::wheel(car, tire, Vec2{70, -0.5f}, Vec2{0, 1}, 4.0f, 0.7f);
    suspension.motor = true;
    suspension.motorSpeed = -10.0f;
    suspension.maxMotor = 1.0f;
    world.createJoint(suspension);
    run(world, 2.0f);
    NT_EXPECT_NEAR(world.body(tire).angularVelocity - world.body(car).angularVelocity, -10.0f, 0.1f);
    NT_EXPECT_NEAR(length(world.position(tire) - world.position(car)), 0.5f, 0.05f);
    const BodyId dragged = world.createBody({.position = {80, 0}}, wheel);
    const JointId mouse = world.createJoint(Joint2DDesc::target(dragged, Vec2{80, 0}, 1000.0f));
    world.setTarget(mouse, Vec2{83, 2});
    run(world, 2.0f);
    NT_EXPECT_NEAR(length(world.position(dragged) - Vec2{83, 2}), 0.0f, 0.03f);
}

NT_TEST(Physics2D, ChainOfLinksHoldsAHeavyWeight) {
    World2D world;
    BodyId last{};
    for (u32 i = 0; i < 20; ++i) {
        const f32 x = static_cast<f32>(i) * 0.5f;
        const BodyId link = world.createBody({.position = {x + 0.25f, 0}}, Shape2D::makeCapsule(Vec2{-0.2f, 0}, Vec2{0.2f, 0}, 0.05f));
        world.createJoint(Joint2DDesc::revolute(last, link, Vec2{x, 0}));
        last = link;
    }
    const BodyId weight = world.createBody({.position = {10.5f, 0}}, Shape2D::makeBox(Vec2{0.5f, 0.5f}));
    world.createJoint(Joint2DDesc::revolute(last, weight, Vec2{10, 0}));
    run(world, 10.0f);
    NT_EXPECT(length(world.position(weight)) < 10.8f); // of 10.5
}

NT_TEST(Physics2D, TriggersEventsFiltersAndQueries) {
    World2D world;
    const BodyId floor = addFloor(world);
    Shape2DDesc zone;
    zone.trigger = true;
    const BodyId sensor = world.createBody({.type = BodyType::Static, .position = {0, 3}}, Shape2D::makeCircle(0.5f), zone);
    const BodyId box = world.createBody({.position = {0, 5}, .allowSleeping = false}, Shape2D::makeBox(Vec2{0.25f, 0.25f}));
    u32 begun = 0, ended = 0, landed = 0;
    for (u32 i = 0; i < 120; ++i) {
        world.step(kDt);
        for (const ContactEvent2D& e : world.events()) {
            if (e.trigger) (e.type == ContactEvent2D::Type::Begin ? begun : ended) += 1;
            else if (e.type == ContactEvent2D::Type::Begin) ++landed;
        }
    }
    NT_EXPECT_EQ(begun, 1u);
    NT_EXPECT_EQ(ended, 1u);
    NT_EXPECT_EQ(landed, 1u);
    NT_REQUIRE(world.contacts().size() == 1);
    const Contact2D& c = world.contacts()[0];
    NT_EXPECT_NEAR(c.impulses[0] + c.impulses[1], 0.25f * kG * kDt, 1e-3f); // carries the weight
    world.destroyBody(box);
    world.step(kDt);
    NT_REQUIRE(world.events().size() == 1);
    NT_EXPECT(world.events()[0].type == ContactEvent2D::Type::End);
    // Filters.
    Shape2DDesc ghost;
    ghost.filter.mask = 2;
    const BodyId falling = world.createBody({.position = {10, 1}}, Shape2D::makeBox(Vec2{0.25f, 0.25f}), ghost);
    run(world, 1.0f);
    NT_EXPECT(world.position(falling).y < -1.0f);
    // Queries.
    RayHit2D hit;
    NT_REQUIRE(world.raycast(Vec2{20, 5}, Vec2{0, -1}, 100.0f, hit));
    NT_EXPECT(hit.body == floor);
    NT_EXPECT_NEAR(hit.distance, 5.0f, 1e-4f);
    NT_EXPECT_NEAR(hit.normal.y, 1.0f, 1e-5f);
    NT_EXPECT(!world.raycast(Vec2{20, 5}, Vec2{0, -1}, 4.9f, hit));
    const BodyId pill = world.createBody({.type = BodyType::Static, .position = {30, 5}}, Shape2D::makeCapsule(Vec2{-1, 0}, Vec2{1, 0}, 0.5f));
    NT_REQUIRE(world.raycast(Vec2{25, 5}, Vec2{1, 0}, 100.0f, hit));
    NT_EXPECT_NEAR(hit.distance, 3.5f, 1e-4f);
    NT_REQUIRE(world.raycast(Vec2{30.5f, 9}, Vec2{0, -1}, 100.0f, hit));
    NT_EXPECT_NEAR(hit.distance, 3.5f, 1e-4f);
    NT_REQUIRE(world.shapeCast(Shape2D::makeCircle(0.5f), Pose2D{Vec2{30, 9}, {1, 0}}, Vec2{0, -10}, hit));
    NT_EXPECT(hit.body == pill);
    NT_EXPECT_NEAR(hit.distance, 0.3f, 2e-3f);
    NT_EXPECT(world.bodyAt(Vec2{30.9f, 5.4f}) == pill);
    NT_EXPECT(!world.bodyAt(Vec2{0, 3}).valid());
    QueryFilter triggers;
    triggers.triggers = true;
    NT_EXPECT(world.bodyAt(Vec2{0, 3}, triggers) == sensor);
}

NT_TEST(Physics2D, SameInputSameBits) {
    u64 hash[2];
    for (u64& h : hash) {
        World2D world;
        addFloor(world);
        Pcg32 rng(9);
        for (u32 i = 0; i < 150; ++i) {
            const Vec2 p{rng.nextFloat(-5, 5), rng.nextFloat(1, 30)};
            const Shape2D shape = i % 3 == 0 ? Shape2D::makeCircle(0.3f) : i % 3 == 1 ? Shape2D::makeBox(Vec2{0.4f, 0.2f}) : Shape2D::makeCapsule(Vec2{-0.3f, 0}, Vec2{0.3f, 0}, 0.2f);
            world.createBody({.position = p, .angle = rng.nextFloat(-3, 3)}, shape);
        }
        f32 lowest = 0.0f;
        for (u32 i = 0; i < 300; ++i) world.step(kDt);
        for (u32 i = 2; i < 152; ++i) lowest = min(lowest, world.position(BodyId{i, 1}).y);
        NT_EXPECT(lowest > -0.1f);
        h = world.stateHash();
    }
    NT_EXPECT_EQ(hash[0], hash[1]);
    NT_EXPECT_EQ(hash[0], 2290903441099227503ull); // the same on every platform; changes when the simulation does
}
