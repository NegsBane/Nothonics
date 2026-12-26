// Water, wind, zones, explosions, breaking joints, platforms and moving the origin.

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Character.h>
#include <Nothonics/Physics/ForceFields.h>
#include <Nothonics/Physics/Physics2D.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;
constexpr f32 kG = 9.80665f;

BodyId addBody(World& world, BodyType type, const Shape& shape, Vec3 position, f32 mass = 1.0f, Quat rotation = {}) {
    BodyDesc desc;
    desc.type = type;
    desc.shape = shape;
    desc.position = position;
    desc.rotation = rotation;
    desc.mass = mass;
    return world.createBody(desc);
}

} // namespace

NT_TEST(ForceFields, SubmergedVolumes) {
    const Vec3 up{0, 1, 0};
    const Quat tilt = Quat::fromAxisAngle(normalize(Vec3{1, 0.3f, -0.6f}), 0.7f);
    Vec3 c;
    // A box, upright: exact.
    const Shape box = Shape::makeBox(Vec3{1, 0.5f, 2});
    NT_EXPECT_NEAR(submergedVolume(box, Pose{{0, 0, 0}, {}}, up, -0.2f, c), 8.0f * 0.3f, 1e-4f);
    NT_EXPECT_NEAR(c.y, -0.35f, 1e-4f);
    NT_EXPECT_NEAR(submergedVolume(box, Pose{{3, 5, 1}, tilt}, up, 9.0f, c), 8.0f, 1e-3f);
    NT_EXPECT(length(c - Vec3{3, 5, 1}) < 1e-3f);
    // Half of anything symmetric lies below its middle, whichever way it is turned.
    const Shape shapes[] = {box, Shape::makeSphere(0.7f), Shape::makeCapsule(0.8f, 0.3f)};
    for (const Shape& shape : shapes) {
        const f32 whole = computeMassProperties(shape, 1.0f).mass;
        NT_EXPECT_NEAR(submergedVolume(shape, Pose{{0, 1, 0}, tilt}, up, 1.0f, c), 0.5f * whole, 0.004f * whole);
        NT_EXPECT_EQ(submergedVolume(shape, Pose{{0, 9, 0}, tilt}, up, 1.0f, c), 0.0f);
        // Without steps as it goes down.
        for (u32 upright = 0; upright < 2; ++upright) {
            f32 last = 0.0f, largest = 0.0f;
            for (u32 i = 0; i <= 200; ++i) {
                const f32 v = submergedVolume(shape, Pose{{0, 2.5f - 0.025f * static_cast<f32>(i), 0}, upright ? Quat{} : tilt}, up, 0.0f, c) / whole;
                NT_EXPECT(v >= last - 1e-4f);
                largest = max(largest, v - last);
                last = v;
            }
            NT_EXPECT_NEAR(last, 1.0f, 1e-3f);
            NT_EXPECT(largest < 0.05f);
        }
    }
    // A spherical cap: h^2 (3 r - h) pi / 3.
    NT_EXPECT_NEAR(submergedVolume(shapes[1], Pose{}, up, -0.3f, c), kPi * 0.16f * (2.1f - 0.4f) / 3.0f, 0.003f);
}

NT_TEST(ForceFields, ThingsFloatAsDeepAsTheirDensitySays) {
    World world;
    ForceFields fields;
    fields.add(ForceField::water(0.0f));
    struct Case {
        Shape shape;
        f32 density;
    };
    const Case cases[] = {{Shape::makeBox(Vec3{0.5f, 0.25f, 0.5f}), 500.0f},  // pine
                          {Shape::makeBox(Vec3{0.5f, 0.05f, 0.5f}), 50.0f},   // foam: a stiff spring
                          {Shape::makeSphere(0.4f), 250.0f},
                          {Shape::makeCapsule(0.6f, 0.25f), 800.0f},
                          {Shape::makeSphere(0.3f), 7800.0f}};                // steel
    BodyId bodies[5];
    for (u32 i = 0; i < 5; ++i) {
        const f32 volume = computeMassProperties(cases[i].shape, 1.0f).mass;
        bodies[i] = addBody(world, BodyType::Dynamic, cases[i].shape, Vec3{4.0f * static_cast<f32>(i), 1.0f, 0}, volume * cases[i].density,
                            Quat::fromAxisAngle({0, 0, 1}, 0.3f));
    }
    f32 highest = 0.0f;
    for (u32 step = 0; step < 1200; ++step) {
        fields.apply(world, kDt);
        world.step(kDt);
        for (u32 i = 0; i < 4; ++i) highest = max(highest, world.position(bodies[i]).y);
    }
    NT_EXPECT(highest < 1.01f); // nothing gains energy
    for (u32 i = 0; i < 4; ++i) {
        const Body& b = world.body(bodies[i]);
        Vec3 c;
        const f32 wet = submergedVolume(b.shape, b.pose(), Vec3{0, 1, 0}, 0.0f, c) / computeMassProperties(b.shape, 1.0f).mass;
        NT_EXPECT_NEAR(wet, cases[i].density / 1000.0f, 0.01f);
        NT_EXPECT(length(b.velocity) < 0.02f);
        if (b.awake) NT_LOG_INFO("PhysicsTests", "%u awake: wet %.5f v %.5f w %.5f", i, static_cast<f64>(wet), static_cast<f64>(length(b.velocity)), static_cast<f64>(length(b.angularVelocity)));
        NT_EXPECT(!b.awake); // calm water lets things sleep
    }
    // Capsules lie down, though they fell in almost upright. The steel ball sinks, at the speed where its drag carries it.
    NT_EXPECT(abs(world.rotation(bodies[3]).rotate(Vec3{0, 1, 0}).y) < 0.05f);
    const f32 r = 0.3f, volume = 4.0f / 3.0f * kPi * r * r * r;
    const f32 fall = -world.velocity(bodies[4]).y;
    const f32 held = 0.5f * 1000.0f * kPi * r * r * fall * fall + 0.5f * 1000.0f * volume * fall;
    NT_EXPECT_NEAR(held / (volume * 6800.0f * kG), 1.0f, 0.03f);
    NT_LOG_INFO("PhysicsTests", "Steel ball sinks at %.2f m/s", static_cast<f64>(fall));
}

NT_TEST(ForceFields, WavesCurrentsAndVolumes) {
    World world;
    ForceFields fields;
    ForceField sea = ForceField::water(0.0f, Vec3{1.5f, 0, 0});
    sea.waves[0] = {{1, 0}, 0.4f, 14.0f};
    fields.add(sea);
    const BodyId raft = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{0.6f, 0.15f, 0.6f}), Vec3{0, 0, 0}, 160.0f);
    f32 low = 9.0f, high = -9.0f, worst = 0.0f;
    for (u32 i = 0; i < 900; ++i) {
        fields.apply(world, kDt);
        world.step(kDt);
        if (i < 300) continue;
        const Vec3 p = world.position(raft);
        f32 surface = 0.0f;
        NT_EXPECT(fields.fluidAt(p, surface));
        low = min(low, p.y);
        high = max(high, p.y);
        worst = max(worst, abs(p.y - surface));
    }
    NT_EXPECT(high > 0.25f && low < -0.25f); // rides the waves
    NT_EXPECT(worst < 0.2f);
    NT_EXPECT(world.position(raft).x > 15.0f); // and drifts with the current
    // The same sea after the origin moves with everything.
    const Vec3 shift{100, 0, -40};
    const Vec3 at = world.position(raft);
    f32 before = 0.0f, after = 0.0f;
    NT_EXPECT(fields.fluidAt(at, before));
    fields.shiftOrigin(shift);
    NT_EXPECT(fields.fluidAt(at - shift, after));
    NT_EXPECT_NEAR(before, after, 1e-3f);

    // A basin: only what is in it floats.
    World dry;
    ForceFields pools;
    pools.add(ForceField::waterIn(Shape::makeBox(Vec3{2, 1, 2}), Pose{{0, -1, 0}, {}}));
    const BodyId in = addBody(dry, BodyType::Dynamic, Shape::makeSphere(0.3f), Vec3{0, 0.5f, 0}, 30.0f);
    const BodyId out = addBody(dry, BodyType::Dynamic, Shape::makeSphere(0.3f), Vec3{5, 0.5f, 0}, 30.0f);
    for (u32 i = 0; i < 300; ++i) {
        pools.apply(dry, kDt);
        dry.step(kDt);
    }
    NT_EXPECT(abs(dry.position(in).y) < 0.3f);
    NT_EXPECT(dry.position(out).y < -50.0f);
    f32 surface;
    NT_EXPECT(!pools.fluidAt(Vec3{5, -1, 0}, surface));
    NT_EXPECT(pools.fluidAt(Vec3{1, -1, 0}, surface) && abs(surface) < 1e-4f);
}

NT_TEST(ForceFields, WindZonesPlanetsAndWhirls) {
    World world(WorldDesc{.gravity = Vec3{}});
    ForceFields fields;
    const u32 wind = fields.add(ForceField::wind(Vec3{10, 0, 0}));
    const BodyId ball = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.5f), Vec3{0, 0, 0}, 0.5f);
    const BodyId heavy = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.5f), Vec3{0, 5, 0}, 500.0f);
    // The first step's force: 1/2 rho v^2 cd A.
    fields.apply(world, kDt);
    world.step(kDt);
    NT_EXPECT_NEAR(world.velocity(heavy).x, 0.5f * 1.2f * 100.0f * kPi * 0.25f / 500.0f * kDt, 2e-5f);
    for (u32 i = 0; i < 600; ++i) {
        fields.apply(world, kDt);
        world.step(kDt);
    }
    NT_EXPECT(world.velocity(ball).x > 9.0f && world.velocity(ball).x <= 10.0f);
    NT_EXPECT(world.velocity(heavy).x < 2.0f);
    // Gusts vary around the mean and stay bounded.
    fields.at(wind).gusts = 0.5f;
    Vec3 mean{};
    f32 least = 99.0f, most = 0.0f;
    for (u32 i = 0; i < 4000; ++i) {
        const Vec3 v = fields.windAt(Vec3{static_cast<f32>(i % 63) * 7.3f, 1.0f, static_cast<f32>(i / 63) * 9.1f});
        mean += v / 4000.0f;
        least = min(least, length(v));
        most = max(most, length(v));
    }
    NT_EXPECT_NEAR(mean.x, 10.0f, 1.0f);
    NT_EXPECT(least < 7.0f && most > 13.0f && most < 18.0f);
    fields.remove(wind);

    // Shelter behind a wall.
    ForceField breeze = ForceField::wind(Vec3{10, 0, 0});
    breeze.shelter = 5.0f;
    const u32 sheltered = fields.add(breeze);
    addBody(world, BodyType::Static, Shape::makeBox(Vec3{0.1f, 3, 3}), Vec3{-2, 100, 0});
    const BodyId behind = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.5f), Vec3{0, 100, 0});
    const BodyId open = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.5f), Vec3{0, 108, 0});
    fields.apply(world, kDt);
    world.step(kDt);
    NT_EXPECT_EQ(world.velocity(behind).x, 0.0f);
    NT_EXPECT(world.velocity(open).x > 0.1f);
    fields.remove(sheltered);

    // An orbit around a small planet: a circle takes 2 pi sqrt(r / g).
    const Vec3 center{0, 0, 500};
    fields.add(ForceField::planet(center, 10.0f, 8.0f));
    const f32 orbit = 20.0f, g = 8.0f * 0.25f;
    BodyDesc moon;
    moon.shape = Shape::makeSphere(0.5f);
    moon.position = center + Vec3{orbit, 0, 0};
    moon.velocity = Vec3{0, 0, sqrt(g * orbit)};
    const BodyId satellite = world.createBody(moon);
    f32 farthest = 0.0f;
    const u32 steps = static_cast<u32>(kTwoPi * sqrt(orbit / g) / kDt + 0.5f);
    for (u32 i = 0; i < steps; ++i) {
        fields.apply(world, kDt);
        world.step(kDt);
        farthest = max(farthest, abs(length(world.position(satellite) - center) - orbit));
    }
    NT_EXPECT(farthest < 0.1f);
    NT_EXPECT(length(world.position(satellite) - moon.position) < 1.0f);
    fields.clear();

    // A whirl draws in, turns and lifts.
    fields.add(ForceField::whirl(Pose{{0, 0, -500}, {}}, 6.0f, 15.0f, 8.0f, 3.0f));
    const Vec3 pull = fields.accelerationAt(Vec3{5, 0, -500});
    NT_EXPECT(pull.x < -4.0f && pull.y > 1.5f && abs(pull.z) > 3.0f);
    NT_EXPECT(fields.accelerationAt(Vec3{16, 0, -500}) == Vec3{});
}

NT_TEST(ForceFields, Explosion) {
    World world(WorldDesc{.gravity = Vec3{}});
    const BodyId near = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{0.25f}), Vec3{2, 0, 0}, 10.0f);
    const BodyId far = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{0.25f}), Vec3{-4, 0, 0}, 10.0f);
    const BodyId hidden = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{0.25f}), Vec3{0, 0, 3}, 10.0f);
    const BodyId outside = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{0.25f}), Vec3{0, 0, -9}, 10.0f);
    addBody(world, BodyType::Static, Shape::makeBox(Vec3{1, 1, 0.1f}), Vec3{0, 0, 1.5f});
    ExplosionDesc desc;
    desc.radius = 6.0f;
    f32 total = 0.0f;
    NT_EXPECT_EQ(explode(world, desc, [&](BodyId, Vec3 impulse) { total += length(impulse); }), 2u);
    NT_EXPECT(world.velocity(near).x > 1.5f * -world.velocity(far).x && world.velocity(far).x < -0.2f);
    NT_EXPECT(world.velocity(near).y > 0.0f);
    NT_EXPECT_NEAR(total, 10.0f * (length(world.velocity(near)) + length(world.velocity(far))), 1e-2f);
    NT_EXPECT(world.velocity(hidden) == Vec3{} && world.velocity(outside) == Vec3{});
}

NT_TEST(Joints, BreakUnderLoad) {
    World world;
    // Two weights on rods: one too heavy.
    BodyId weights[2];
    JointId rods[2];
    for (u32 i = 0; i < 2; ++i) {
        const Vec3 at{4.0f * static_cast<f32>(i), -1, 0};
        weights[i] = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.2f), at, i == 0 ? 9.0f : 11.0f);
        JointDesc rod = JointDesc::ballAndSocket(BodyId{}, weights[i], at + Vec3{0, 1, 0});
        rod.breakForce = 10.0f * kG;
        rods[i] = world.createJoint(rod);
    }
    // A cantilever: holds a torque of m g l.
    const BodyId beam = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{1, 0.05f, 0.05f}), Vec3{1, 0, 5}, 2.0f);
    JointDesc wall = JointDesc::fixed(BodyId{}, beam, Vec3{0, 0, 5});
    wall.breakTorque = 2.2f * kG;
    const JointId fixture = world.createJoint(wall);
    u32 broken = 0;
    for (u32 i = 0; i < 60; ++i) {
        world.step(kDt);
        for (const JointBreak& b : world.brokenJoints()) {
            ++broken;
            NT_EXPECT(b.joint == rods[1] && b.b == weights[1]);
            NT_EXPECT_NEAR(b.force, 11.0f * kG, 2.0f);
        }
    }
    NT_EXPECT_EQ(broken, 1u);
    NT_EXPECT(world.alive(rods[0]) && !world.alive(rods[1]) && world.alive(fixture));
    NT_EXPECT(world.position(weights[1]).y < -3.0f);
    f32 force, torque;
    world.jointLoad(rods[0], force, torque);
    NT_EXPECT_NEAR(force, 9.0f * kG, 0.5f);
    world.jointLoad(fixture, force, torque);
    NT_EXPECT_NEAR(torque, 2.0f * kG, 0.5f);
    NT_EXPECT_NEAR(force, 2.0f * kG, 0.5f);
    // Someone hangs on to the beam.
    for (u32 i = 0; i < 30 && world.alive(fixture); ++i) {
        world.applyForceAt(beam, Vec3{0, -20, 0}, Vec3{2, 0, 5});
        world.step(kDt);
    }
    NT_EXPECT(!world.alive(fixture));

    World2D flat;
    Body2DDesc desc;
    desc.position = {0, -1};
    const BodyId hanging = flat.createBody(desc, Shape2D::makeCircle(0.5f));
    const f32 weight = flat.body(hanging).mass * kG;
    Joint2DDesc rope = Joint2DDesc::distance(BodyId{}, hanging, {0, 0}, {0, -1});
    rope.breakForce = 1.2f * weight;
    const JointId joint = flat.createJoint(rope);
    for (u32 i = 0; i < 60; ++i) flat.step(kDt);
    NT_EXPECT(flat.alive(joint));
    flat.jointLoad(joint, force, torque);
    NT_EXPECT_NEAR(force / weight, 1.0f, 0.02f);
    u32 breaks = 0;
    for (u32 i = 0; i < 30; ++i) {
        flat.applyForce(hanging, {0, -0.5f * weight});
        flat.step(kDt);
        breaks += static_cast<u32>(flat.brokenJoints().size());
    }
    NT_EXPECT_EQ(breaks, 1u);
    NT_EXPECT(!flat.alive(joint));
}

NT_TEST(Character, MovingPlatforms) {
    World world;
    addBody(world, BodyType::Static, Shape::makeBox(Vec3{100, 1, 100}), Vec3{0, -1, 0});
    const Shape slab = Shape::makeBox(Vec3{3, 0.25f, 3});
    CharacterDesc desc;
    auto run = [&](CharacterController& c, Vec3 walk, u32 steps) {
        for (u32 i = 0; i < steps; ++i) {
            c.moveWithGravity(walk, kDt);
            world.step(kDt);
        }
    };
    // A turntable: exactly in circles, and the character is told how far to turn.
    const BodyId table = addBody(world, BodyType::Kinematic, slab, Vec3{0, 0.25f, 0});
    world.setAngularVelocity(table, Vec3{0, 1.0f, 0});
    desc.position = Vec3{2, 1.45f, 0};
    {
        CharacterController c(world, desc);
        f32 turned = 0.0f;
        for (u32 i = 0; i < 377; ++i) {
            run(c, {}, 1);
            turned += c.groundTurn();
        }
        NT_EXPECT_NEAR(turned, 377.0f * kDt, 0.03f);
        NT_EXPECT_NEAR(length(Vec2{c.position().x, c.position().z}), 2.0f, 0.02f);
        NT_EXPECT_NEAR(c.position().x, 2.0f * cos(377.0f * kDt), 0.06f);
    }
    // A train: jumping up inside lands at the same place of it.
    const BodyId train = addBody(world, BodyType::Kinematic, slab, Vec3{20, 0.25f, 0});
    world.setVelocity(train, Vec3{8, 0, 0});
    desc.position = Vec3{20, 1.45f, 0};
    for (u32 keeps = 0; keeps < 2; ++keeps) {
        world.setPosition(train, Vec3{20, 0.25f, 0});
        desc.keepsMomentum = keeps == 1;
        CharacterController c(world, desc);
        run(c, {}, 10);
        NT_EXPECT_NEAR(c.groundVelocity().x, 8.0f, 1e-3f);
        const f32 place = c.position().x - world.position(train).x;
        c.jump(3.0f);
        run(c, {}, 45);
        if (keeps == 1) NT_EXPECT_NEAR(c.position().x - world.position(train).x, place, 0.2f);
        else NT_EXPECT(c.position().x - world.position(train).x < place - 3.0f);
        NT_EXPECT(c.grounded());
    }
    // A lift adds to a jump, and one that drops leaves its passenger behind.
    const BodyId lift = addBody(world, BodyType::Kinematic, slab, Vec3{0, 0.25f, 30});
    desc.position = Vec3{0, 1.45f, 30};
    {
        CharacterController c(world, desc);
        world.setVelocity(lift, Vec3{0, 3, 0});
        run(c, {}, 30);
        NT_EXPECT(c.grounded());
        NT_EXPECT_NEAR(c.position().y - world.position(lift).y, 0.25f + 0.9f + 0.02f, 0.02f);
        const f32 start = c.position().y;
        c.jump(3.0f);
        world.setVelocity(lift, {});
        run(c, {}, 1);
        // (The lift stood still by then: only its own speed counts.)
        f32 top = start;
        for (u32 i = 0; i < 40; ++i) {
            run(c, {}, 1);
            top = max(top, c.position().y);
        }
        NT_EXPECT_NEAR(top - start, 9.0f / (2.0f * kG), 0.05f);
        run(c, {}, 60);
        NT_EXPECT(c.grounded());
        world.setVelocity(lift, Vec3{0, -30, 0});
        const f32 high = c.position().y;
        run(c, {}, 15);
        NT_EXPECT(!c.grounded());
        NT_EXPECT_NEAR(high - c.position().y, 0.5f * kG * square(15.0f * kDt), 0.08f);
        world.destroyBody(lift);
    }
    // A door pushes it along without touching it, and crushes it at the wall.
    const BodyId door = addBody(world, BodyType::Kinematic, Shape::makeBox(Vec3{0.2f, 2, 2}), Vec3{-23, 2, 0});
    addBody(world, BodyType::Static, Shape::makeBox(Vec3{0.5f, 2, 2}), Vec3{-19, 2, 0});
    world.setVelocity(door, Vec3{2, 0, 0});
    desc.position = Vec3{-21.5f, 0.92f, 0};
    {
        CharacterController c(world, desc);
        bool crushed = false;
        for (u32 i = 0; i < 110 && !crushed; ++i) {
            run(c, {}, 1);
            crushed = c.crushed();
            if (!crushed) NT_EXPECT(c.position().x - world.position(door).x > 0.2f + 0.3f - 0.06f);
        }
        NT_EXPECT(crushed);
        NT_EXPECT(world.position(door).x > -20.5f);
    }
    // Its weight presses a raft down.
    ForceFields fields;
    ForceField pool = ForceField::water(3.0f);
    pool.everywhere = false;
    pool.volume = Shape::makeBox(Vec3{4, 1.4f, 4});
    pool.pose.position = Vec3{0, 1.6f, -40};
    fields.add(pool);
    const BodyId raft = addBody(world, BodyType::Dynamic, Shape::makeBox(Vec3{1, 0.2f, 1}), Vec3{0, 3, -40}, 400.0f);
    for (u32 i = 0; i < 300; ++i) {
        fields.apply(world, kDt);
        world.step(kDt);
    }
    const f32 empty = world.position(raft).y;
    desc.position = Vec3{0, empty + 0.2f + 0.95f, -40};
    CharacterController c(world, desc);
    for (u32 i = 0; i < 300; ++i) {
        fields.apply(world, kDt);
        c.moveWithGravity({}, kDt);
        world.step(kDt);
    }
    NT_EXPECT(c.grounded() && c.groundBody() == raft);
    NT_EXPECT_NEAR(empty - world.position(raft).y, 80.0f / (1000.0f * 4.0f), 0.004f);
}

NT_TEST(World, ShiftedOriginChangesNothing) {
    // Whole meters are exact in floating point: the same simulation to the bit, but for rounding on the way.
    auto build = [](World& world, Vec3 at) {
        addBody(world, BodyType::Static, Shape::makeBox(Vec3{20, 1, 20}), at + Vec3{0, -1, 0});
        for (u32 i = 0; i < 12; ++i) {
            addBody(world, BodyType::Dynamic, i % 3 ? Shape::makeBox(Vec3{0.3f, 0.2f, 0.4f}) : Shape::makeSphere(0.25f),
                    at + Vec3{static_cast<f32>(i % 4) * 0.5f, 0.5f + 0.6f * static_cast<f32>(i), static_cast<f32>(i % 2) * 0.25f}, 2.0f);
        }
        const BodyId swing = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.2f), at + Vec3{8, 4, 0}, 1.0f);
        world.createJoint(JointDesc::ballAndSocket(BodyId{}, swing, at + Vec3{6, 4, 0}));
        return swing;
    };
    World still, shifted;
    const BodyId a = build(still, {}), b = build(shifted, {});
    const Vec3 offset{1024, 0, -2048};
    for (u32 i = 0; i < 40; ++i) still.step(kDt), shifted.step(kDt);
    const u32 pairs = shifted.statistics().pairs;
    shifted.shiftOrigin(offset);
    NT_EXPECT(shifted.position(b) == still.position(a) - offset);
    RayHit hit;
    NT_EXPECT(shifted.raycast(Vec3{10, 5, 10} - offset, Vec3{0, -1, 0}, 10.0f, hit));
    NT_EXPECT_NEAR(hit.position.y, 0.0f, 1e-4f);
    still.step(kDt), shifted.step(kDt);
    NT_EXPECT(shifted.statistics().pairs + 3 > pairs && shifted.statistics().pairs < pairs + 3);
    u32 events = 0;
    for (u32 i = 0; i < 20; ++i) {
        still.step(kDt), shifted.step(kDt);
        events += static_cast<u32>(shifted.events().size() > 6 ? 1 : 0);
    }
    NT_EXPECT_EQ(events, 0u); // no pair was lost and found again
    f32 worst = 0.0f;
    still.forEachBody([&](BodyId id, const Body& body) { worst = max(worst, length(shifted.position(id) + offset - body.position)); });
    NT_EXPECT(worst < 0.05f);
    NT_EXPECT_NEAR(length(shifted.position(b) - (Vec3{6, 4, 0} - offset)), 2.0f, 0.01f);

    World2D flat;
    Body2DDesc desc;
    desc.type = BodyType::Static;
    flat.createBody(desc, Shape2D::makeBox({50, 1}));
    desc.type = BodyType::Dynamic;
    desc.position = {0, 2};
    const BodyId box = flat.createBody(desc, Shape2D::makeBox({0.5f, 0.5f}));
    desc.position = {5, 4};
    const BodyId bob = flat.createBody(desc, Shape2D::makeCircle(0.2f));
    flat.createJoint(Joint2DDesc::distance(BodyId{}, bob, {5, 6}, {5, 4}));
    for (u32 i = 0; i < 90; ++i) flat.step(kDt);
    const Vec2 rest = flat.position(box);
    flat.shiftOrigin({4096, 512});
    for (u32 i = 0; i < 90; ++i) flat.step(kDt);
    NT_EXPECT(length(flat.position(box) + Vec2{4096, 512} - rest) < 0.005f);
    NT_EXPECT(length(flat.position(bob) - (Vec2{5, 4} - Vec2{4096, 512})) < 0.01f);
}

NT_TEST(Character, IsNotCaughtBetweenAPlatformAndAWall) {
    World world;
    BodyDesc desc;
    desc.type = BodyType::Static;
    desc.shape = Shape::makeBox(Vec3{20, 0.5f, 20});
    desc.position = Vec3{0, -0.5f, 0};
    world.createBody(desc);
    desc.shape = Shape::makeBox(Vec3{1.5f, 0.81f, 1.8f});
    desc.position = Vec3{0, 0.81f, -2.7f};
    world.createBody(desc);
    desc.type = BodyType::Kinematic;
    desc.shape = Shape::makeBox(Vec3{1.1f, 0.1f, 1.1f});
    desc.position = Vec3{0, 1.52f, -8.0f};
    const BodyId platform = world.createBody(desc);
    CharacterDesc c;
    c.radius = 0.28f, c.halfHeight = 0.62f;
    c.position = Vec3{0.2f, 0.92f, -5.2f};
    CharacterController who(world, c);
    const auto step = [&](Vec3 wish, Vec3 goal) {
        world.moveKinematic(platform, Pose{goal, {}}, kDt);
        who.moveWithGravity(wish, kDt);
        world.step(kDt);
    };
    // It pushes the character to the wall, and on.
    for (u32 i = 0; i < 100; ++i) step({}, Vec3{0, 1.52f, min(-8.0f + 0.03f * static_cast<f32>(i), -5.7f)});
    NT_EXPECT(who.crushed() && who.grounded());
    NT_EXPECT_NEAR(who.position().y, 0.92f, 0.05f);
    // It can walk away, along the wall, and is held by the platform again from then on.
    for (u32 i = 0; i < 60; ++i) step(Vec3{3, 0, 0}, world.position(platform));
    NT_EXPECT(!who.crushed());
    NT_EXPECT(who.position().x > 2.8f);
    for (u32 i = 0; i < 20; ++i) step(Vec3{0, 0, -3}, world.position(platform));
    for (u32 i = 0; i < 90; ++i) step(Vec3{-3, 0, 0}, world.position(platform));
    NT_EXPECT_NEAR(who.position().x, 1.4f, 0.05f);
}

NT_TEST(Character, WalksFromWhereItTouchesTheGround) {
    World world;
    addBody(world, BodyType::Static, Shape::makeBox(Vec3{100, 1, 100}), Vec3{0, -1, 0});
    CharacterDesc desc;
    desc.position = Vec3{0, desc.halfHeight + desc.radius, 0}; // no gap at all
    CharacterController c(world, desc);
    for (u32 i = 0; i < 60; ++i) {
        c.moveWithGravity(Vec3{2, 0, 0}, kDt);
        world.step(kDt);
    }
    NT_EXPECT(c.grounded());
    NT_EXPECT_NEAR(c.position().x, 60 * 2 * kDt, 0.01f);
}

NT_TEST(ForceFields, NothingSwimsInsideOfAHull) {
    World world;
    ForceFields fields;
    fields.add(ForceField::water(0.0f));
    DryPlace place;
    place.space.setHeights(-8.0f, 2.0f), place.space.front = -3.0f, place.space.back = 3.0f;
    for (auto& row : place.space.half) {
        for (f32& half : row) half = 2.0f;
    }
    fields.setDry({&place, 1});
    const BodyId inside = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.3f), Vec3{0, 0, 0}, 30.0f);
    const BodyId outside = addBody(world, BodyType::Dynamic, Shape::makeSphere(0.3f), Vec3{5, 0, 0}, 30.0f);
    for (u32 i = 0; i < 60; ++i) {
        fields.apply(world, kDt);
        world.step(kDt);
    }
    NT_EXPECT_NEAR(world.position(inside).y, -4.9f, 0.2f); // falls as in air
    NT_EXPECT(abs(world.position(outside).y) < 0.3f);
    // The hull itself still finds the sea there
    f32 surface;
    NT_EXPECT(fields.dryAt({0, -1, 0}) && fields.fluidAt({0, -1, 0}, surface));
    NT_EXPECT(!fields.dryAt({5, -1, 0}));
    fields.shiftOrigin({100, 0, 0});
    NT_EXPECT(fields.dryAt({-100, -1, 0}) && !fields.dryAt({0, -1, 0}));
}
