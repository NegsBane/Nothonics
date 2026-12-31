// The engine without a GPU: frame order, time, physics, animation, models.

#include <Nothonics/Animation/Import.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Game.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using physics::BodyType;
using physics::Shape;

namespace {

constexpr f64 kStep = 1.0 / 60.0;

struct Headless {
    Engine engine;
    ecs::World* world = nullptr;
    explicit Headless(const EngineDesc& desc = {}) {
        const Result<void> started = engine.initialize(nullptr, desc);
        if (started) world = &engine.world();
    }
    void run(u32 frames, f64 dt = kStep) {
        for (u32 i = 0; i < frames; ++i) engine.update(dt);
    }
    Vec3 position(Entity e) const { return world->get<LocalTransform>(e)->value.translation; }
    Vec3 drawn(Entity e) const { return world->get<WorldTransform>(e)->matrix.translation(); }
    Entity ground() {
        return world->create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{Shape::makeBox({50, 0.5f, 50}), {}, {}, false});
    }
    Entity ball(Vec3 at, RigidBody body = {}) {
        return world->create(LocalTransform{Transform::fromTranslation(at)}, Collider{Shape::makeSphere(0.5f), {}, {}, false}, move(body));
    }
};

struct Order {
    Array<u32> calls;
};
template <u32 Id>
void note(ecs::SystemContext& context) {
    context.world.resource<Order>()->calls.push(Id);
}

} // namespace

NT_TEST(Runtime, FrameOrderAndTime) {
    Headless h;
    h.world->setResource(Order{});
    h.engine.lateSystems.add({"late", &note<4>});
    h.engine.frameSystems.add({"frame", &note<3>});
    h.engine.physicsSystems.add({"physics", &note<2>});
    h.engine.fixedSystems.add({"fixed", &note<1>});
    Array<u32>& calls = h.world->resource<Order>()->calls;
    h.engine.update(2.5 * kStep); // two steps
    const u32 expected[] = {1, 2, 1, 2, 3, 4};
    NT_REQUIRE(calls.size() == 6u);
    for (u32 i = 0; i < 6; ++i) NT_EXPECT_EQ(calls[i], expected[i]);
    NT_EXPECT_EQ(h.engine.time().fixedSteps, 2u);
    NT_EXPECT_NEAR(h.engine.time().elapsed, 2.5 * kStep, 1e-12);

    // Paused: no steps, but the game's frame systems go on without time.
    calls.clear();
    h.engine.setPaused(true);
    h.engine.update(0.1);
    NT_REQUIRE(calls.size() == 2u);
    NT_EXPECT_EQ(calls[0], 3u);
    NT_EXPECT_EQ(h.world->resource<GameTime>()->delta, 0.0);
    NT_EXPECT_EQ(h.world->resource<GameTime>()->realDelta, 0.1);
    h.engine.stepOnce();
    h.run(3, 0.1);
    NT_EXPECT_EQ(h.engine.time().fixedSteps, 3u);

    // Slow motion
    h.engine.setPaused(false);
    h.engine.setTimeScale(0.25);
    const u64 before = h.engine.time().fixedSteps;
    h.run(40);
    NT_EXPECT_NEAR(static_cast<f64>(h.engine.time().fixedSteps - before), 10.0, 1.0);
    // A stall does not cause an avalanche of steps.
    h.engine.setTimeScale(1.0);
    const u64 stalled = h.engine.time().fixedSteps;
    h.engine.update(10.0);
    NT_EXPECT_EQ(h.engine.time().fixedSteps - stalled, 8u);
}

NT_TEST(Runtime, BodiesFallAndAreInterpolated) {
    Headless h;
    const Entity ball = h.ball({0, 100, 0});
    h.run(60);
    const f32 fallen = 100.0f - h.position(ball).y;
    NT_EXPECT_NEAR(fallen, 0.5f * 9.80665f, 0.01f);
    NT_EXPECT(h.world->has<WorldTransform>(ball));
    // Half a step later nothing has moved, but the ball is drawn half way between the last two steps.
    const Vec3 last = h.position(ball);
    const u64 steps = h.engine.time().fixedSteps;
    h.engine.update(1.5 * kStep);
    NT_REQUIRE(h.engine.time().fixedSteps == steps + 1);
    NT_EXPECT_NEAR(h.drawn(ball).y, (last.y + h.position(ball).y) * 0.5f, 1e-3f);
    NT_EXPECT(h.position(ball).y < last.y);

    // Teleporting shows at once, keeps the velocity, and does not sweep through the space between.
    h.world->getMut<LocalTransform>(ball)->value.translation = {5, 200, 0};
    h.engine.update(0.0);
    NT_EXPECT_NEAR(h.drawn(ball).y, 200.0f, 1e-4f);
    h.run(1);
    NT_EXPECT_NEAR(h.position(ball).x, 5.0f, 1e-4f);
    NT_EXPECT(h.position(ball).y < 199.9f && h.position(ball).y > 199.0f);
}

NT_TEST(Runtime, BodiesFollowTheirComponents) {
    Headless h;
    h.ground();
    const Entity ball = h.ball({0, 3, 0});
    const Entity wall = h.world->create(LocalTransform{Transform::fromTranslation({10, 0, 0})}, Collider{Shape::makeBox({1, 1, 1}), {}, {}, false});
    h.run(1);
    NT_EXPECT_EQ(h.engine.physics().bodyCount(), 3u);
    NT_EXPECT(h.engine.entityOf(h.engine.bodyOf(ball)) == ball);
    // Without its RigidBody it stays where it is...
    h.world->remove<RigidBody>(ball);
    h.run(1);
    const Vec3 still = h.position(ball);
    h.run(30);
    NT_EXPECT(h.position(ball) == still);
    // ...and with one it falls again, onto the ground.
    h.world->add(ball, RigidBody{});
    h.run(180);
    NT_EXPECT_NEAR(h.position(ball).y, 0.5f, 0.02f);
    // A new shape
    h.world->getMut<Collider>(ball)->shape = Shape::makeSphere(1.0f);
    h.run(120);
    NT_EXPECT_NEAR(h.position(ball).y, 1.0f, 0.03f);
    // Static things can be moved.
    h.world->getMut<LocalTransform>(wall)->value.translation = {20, 0, 0};
    h.run(1);
    NT_EXPECT_NEAR(h.engine.physics().position(h.engine.bodyOf(wall)).x, 20.0f, 1e-5f);
    // Entities take their bodies along.
    h.world->destroy(ball);
    h.world->remove<LocalTransform>(wall);
    h.run(1);
    NT_EXPECT_EQ(h.engine.physics().bodyCount(), 1u);
    h.world->add(wall, LocalTransform{});
    h.run(1);
    NT_EXPECT_EQ(h.engine.physics().bodyCount(), 2u);
}

NT_TEST(Runtime, KinematicBodiesCarryOthers) {
    Headless h;
    RigidBody kinematic;
    kinematic.type = BodyType::Kinematic;
    const Entity lift = h.world->create(LocalTransform{}, Collider{Shape::makeBox({2, 0.25f, 2}), {}, {}, false}, move(kinematic));
    const Entity crate = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.75f, 0})}, Collider{Shape::makeBox({0.5f, 0.5f, 0.5f}), {}, {}, false}, RigidBody{});
    h.run(30);
    for (u32 i = 0; i < 120; ++i) {
        h.world->getMut<LocalTransform>(lift)->value.translation.y += 0.02f;
        h.run(1);
    }
    NT_EXPECT_NEAR(h.position(lift).y, 2.4f, 1e-3f);
    NT_EXPECT_NEAR(h.position(crate).y, 2.4f + 0.75f, 0.03f);
    h.run(60);
    NT_EXPECT_NEAR(h.position(lift).y, 2.4f, 1e-3f); // stops
}

NT_TEST(Runtime, ChildBodies) {
    // A body below a turned parent: its LocalTransform is relative, its motion is in the world.
    Headless h;
    Transform turned = Transform::fromRotation(Quat::fromAxisAngle({0, 0, 1}, kPi * 0.5f));
    turned.translation = {10, 0, 0};
    const Entity parent = h.world->create(LocalTransform{turned});
    const Entity ball = h.ball({5, 0, 0});
    ecs::setParent(*h.world, ball, parent);
    h.run(60);
    NT_EXPECT_NEAR(h.drawn(ball).x, 10.0f, 1e-3f);
    NT_EXPECT_NEAR(h.position(ball).x, 5.0f - 0.5f * 9.80665f, 0.01f); // the parent's x axis points up
    NT_EXPECT_NEAR(h.drawn(ball).y, h.position(ball).x, 9.80665f * static_cast<f32>(kStep) + 1e-3f); // up to a step behind
    NT_EXPECT_NEAR(h.position(ball).y, 0.0f, 1e-3f);
}

NT_TEST(Runtime, CollisionEvents) {
    Headless h;
    const Entity ground = h.ground();
    const Entity zone = h.world->create(LocalTransform{Transform::fromTranslation({0, 3, 0})}, Collider{Shape::makeBox({1, 0.5f, 1}), {}, {}, true});
    const Entity ball = h.ball({0, 6, 0});
    ecs::EventCursor<CollisionEvent> cursor;
    u32 entered = 0, left = 0, landed = 0, gone = 0;
    const auto read = [&] {
        h.world->read(cursor, [&](const CollisionEvent& e) {
            const bool hasBall = e.a == ball || e.b == ball;
            NT_EXPECT(hasBall);
            if (e.trigger) {
                NT_EXPECT(e.a == zone || e.b == zone);
                ++(e.begin ? entered : left);
            } else if (e.begin) {
                NT_EXPECT(e.a == ground || e.b == ground);
                NT_EXPECT(e.impulse > 1.0f);
                NT_EXPECT_NEAR(e.normal.y, e.a == ground ? 1.0f : -1.0f, 1e-3f);
                NT_EXPECT_NEAR(e.position.y, 0.0f, 0.2f);
                ++landed;
            } else {
                ++gone;
            }
        });
    };
    for (u32 i = 0; i < 120; ++i) h.run(1), read();
    NT_EXPECT_EQ(entered, 1u);
    NT_EXPECT_EQ(left, 1u);
    NT_EXPECT_EQ(landed, 1u);
    // Destroying the ball ends its contact, and the event still says whose it was.
    h.world->destroy(ball);
    for (u32 i = 0; i < 3; ++i) h.run(1), read();
    NT_EXPECT_EQ(gone, 1u);
}

NT_TEST(Runtime, JointsAndCharacters) {
    Headless h;
    h.ground();
    const Entity bob = h.ball({2, 5, 0});
    BodyJoint joint;
    joint.b = bob;
    joint.desc = physics::JointDesc::distance({}, {}, {0, 5, 0}, {2, 5, 0});
    const Entity rope = h.world->create(move(joint));
    Character walker;
    walker.velocity = {2, 0, 0};
    const Entity hero = h.world->create(LocalTransform{Transform::fromTranslation({0, 1.0f, 10})}, move(walker));
    h.run(60);
    NT_EXPECT(h.engine.jointOf(rope).valid());
    NT_EXPECT_NEAR(distance(h.position(bob), Vec3{0, 5, 0}), 2.0f, 0.02f);
    NT_EXPECT(h.world->get<Character>(hero)->grounded);
    NT_EXPECT_NEAR(h.position(hero).x, 2.0f, 0.1f);
    NT_EXPECT(h.engine.entityOf(h.engine.bodyOf(hero)) == hero);
    h.world->getMut<Character>(hero)->jumpSpeed = 4.0f;
    h.run(20);
    NT_EXPECT(!h.world->get<Character>(hero)->grounded);
    NT_EXPECT(h.position(hero).y > 1.4f);
    // Cutting the rope
    h.world->destroy(rope);
    h.world->destroy(hero);
    h.run(120);
    NT_EXPECT_NEAR(h.position(bob).y, 0.5f, 0.05f);
    NT_EXPECT_EQ(h.engine.physics().bodyCount(), 2u);
}

NT_TEST(Runtime, JointsBreakAndZonesPush) {
    Headless h;
    h.ground();
    const Entity bob = h.ball({0, 5, 0});
    h.world->getMut<RigidBody>(bob);
    BodyJoint joint;
    joint.b = bob;
    joint.desc = physics::JointDesc::distance({}, {}, {0, 7, 0}, {0, 5, 0});
    joint.desc.breakForce = 30.0f; // N: three times its weight
    const Entity rope = h.world->create(move(joint));
    h.run(60);
    NT_EXPECT_NEAR(h.position(bob).y, 5.0f, 0.02f);
    // Wind blows it up until the rope tears.
    ForceZone zone;
    zone.field = physics::ForceField::zone(Shape::makeBox({2, 20, 2}), {}, {0, -40, 0});
    const Entity blower = h.world->create(LocalTransform{Transform::fromTranslation({50, 0, 0})}, zone);
    h.run(10);
    NT_EXPECT(h.world->has<BodyJoint>(rope));
    h.world->getMut<LocalTransform>(blower)->value.translation = {};
    ecs::EventCursor<JointBreakEvent> cursor;
    u32 breaks = 0;
    for (u32 i = 0; i < 90; ++i) {
        h.run(1);
        h.world->read(cursor, [&](const JointBreakEvent& event) {
            ++breaks;
            NT_EXPECT(event.joint == rope && event.b == bob && event.a.isNull());
            NT_EXPECT(event.force > 30.0f);
        });
    }
    NT_EXPECT_EQ(breaks, 1u);
    NT_EXPECT(!h.world->has<BodyJoint>(rope) && !h.engine.jointOf(rope).valid());
    NT_EXPECT_NEAR(h.position(bob).y, 0.5f, 0.05f);
    // Water from an entity that goes away again
    h.world->destroy(blower);
    ForceZone water;
    water.field = physics::ForceField::water(0.0f);
    const Entity lake = h.world->create(LocalTransform{Transform::fromTranslation({0, 3, 0})}, water);
    const Entity cork = h.ball({4, 1, 0}, RigidBody{.type = BodyType::Dynamic, .mass = 100.0f}); // half a cubic meter
    h.run(300);
    NT_EXPECT(h.position(cork).y > 2.5f && h.position(cork).y < 3.5f);
    h.world->destroy(lake);
    h.run(120);
    NT_EXPECT_NEAR(h.position(cork).y, 0.5f, 0.05f);
    NT_EXPECT_EQ(h.engine.forceFields().count(), 0u);
}

NT_TEST(Runtime, LaddersAreClimbedBothWays) {
    Headless h;
    h.ground();
    // A loft 3 m up, its edge 0.45 m behind the ladder's line, and a wall below the edge
    h.world->create(LocalTransform{Transform::fromTranslation({0, 2.9f, -2.45f})}, Collider{physics::Shape::makeBox({2, 0.1f, 2}), {}, {}, false});
    h.world->create(LocalTransform{Transform::fromTranslation({0, 1.4f, -0.55f})}, Collider{physics::Shape::makeBox({2, 1.4f, 0.1f}), {}, {}, false});
    const Entity ladder = h.world->create(LocalTransform{}, Ladder{{0, 0, 0}, {0, 3.0f, -1.2f}});
    const Entity who = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.92f, 2})}, Character{});
    const auto wants = [&](Vec3 velocity) { h.world->getMut<Character>(who)->velocity = velocity; };
    const auto is = [&]() -> const Character& { return *h.world->get<Character>(who); };
    const auto feet = [&] { return h.position(who).y - 0.9f; };
    h.run(5);
    NT_EXPECT(!is().climbing);
    wants({0, 0, -2});
    h.run(100);
    NT_EXPECT(is().climbing && !is().grounded);
    NT_EXPECT(is().ladder.z < -0.99f);
    // Who wants nothing hangs on
    wants({});
    h.run(30);
    const f32 hangs = feet();
    NT_EXPECT(hangs > 0.3f && hangs < 2.7f);
    h.run(60);
    NT_EXPECT(is().climbing);
    NT_EXPECT_NEAR(feet(), hangs, 0.03f);
    wants({0, 0, -2});
    for (u32 i = 0; i < 300 && (is().climbing || h.position(who).z > -1.5f); ++i) h.run(1);
    NT_EXPECT(!is().climbing && is().grounded);
    NT_EXPECT_NEAR(feet(), 3.0f, 0.06f);
    NT_EXPECT(h.position(who).z < -1.0f);
    // Back over the edge and down
    wants({0, 0, 1.5f});
    f32 fastest = 0.0f;
    for (u32 i = 0; i < 420 && h.position(who).z < 1.0f; ++i) h.run(1), fastest = min(fastest, is().achieved.y);
    NT_EXPECT(fastest > -2.5f && fastest < -1.0f); // did not fall
    NT_EXPECT_NEAR(feet(), 0.0f, 0.06f);
    NT_EXPECT(is().grounded && !is().climbing);
    // Beside it there is nothing to climb, and a jump lets go
    h.world->getMut<LocalTransform>(who)->value.translation = {1.0f, 0.92f, 1.0f};
    wants({0, 0, -2});
    h.run(90);
    NT_EXPECT(!is().climbing && feet() < 0.1f);
    h.world->getMut<LocalTransform>(who)->value.translation = {0, 0.92f, 1.0f};
    h.run(90);
    NT_EXPECT(is().climbing && feet() > 0.5f);
    wants({});
    h.world->getMut<Character>(who)->jumpSpeed = 3.0f;
    h.run(70);
    NT_EXPECT(!is().climbing && is().grounded && feet() < 0.1f);
    h.world->getMut<Ladder>(ladder)->enabled = false;
    wants({0, 0, -2});
    h.run(90);
    NT_EXPECT(!is().climbing);
}

// Beside a ladder that leans the way up leans too, so that whoever climbs stays within an arm's length of its rungs
NT_TEST(Runtime, TheWayUpLeansWithTheLadder) {
    Headless h;
    h.ground();
    h.world->create(LocalTransform{Transform::fromTranslation({0, 2.9f, -2.95f})}, Collider{physics::Shape::makeBox({2, 0.1f, 2}), {}, {}, false});
    const Entity ladder = h.world->create(LocalTransform{}, Ladder{.foot = {0, 0, 0}, .top = {0, 3.0f, -1.5f}, .leans = 0.45f});
    const Entity who = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.92f, 0.2f})}, Character{});
    const auto is = [&]() -> const Character& { return *h.world->get<Character>(who); };
    f32 off = 0.0f;
    u32 over = 0, up = 0;
    h.world->getMut<Character>(who)->velocity = {0, 0, -2};
    for (u32 i = 0; i < 400 && (i < 30 || is().climbing); ++i) {
        h.run(1);
        const Vec3 at = h.position(who) - Vec3{0, 0.9f, 0};
        if (!is().climbing) continue;
        NT_EXPECT(is().on == ladder);
        if (is().stepsOver) ++over;
        else if (at.y > 0.3f) ++up, off = max(off, abs(at.z + 0.45f * at.y / 3.0f));
    }
    NT_EXPECT(up > 60 && off < 0.06f);
    NT_EXPECT(over > 10 && !is().climbing && is().on.isNull() && !is().stepsOver);
    NT_EXPECT_NEAR(h.position(who).y - 0.9f, 3.0f, 0.06f);
}

NT_TEST(Runtime, CharactersTurnWithTheirGround) {
    Headless h;
    const Entity table = h.world->create(LocalTransform{Transform::fromTranslation({0, -0.1f, 0})}, Collider{.shape = Shape::makeBox({3, 0.1f, 3}), .material = {}, .filter = {}}, RigidBody{.type = BodyType::Kinematic});
    Character character;
    const Entity walker = h.world->create(LocalTransform{Transform::fromTranslation({1, 0.92f, 0})}, character);
    h.run(10);
    f32 turned = 0.0f;
    for (u32 i = 1; i <= 100; ++i) {
        h.world->getMut<LocalTransform>(table)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, 0.01f * static_cast<f32>(i));
        h.run(1);
        turned += h.world->get<Character>(walker)->turned;
    }
    const Vec3 ahead = h.world->get<LocalTransform>(walker)->value.rotation.rotate({0, 0, -1});
    NT_EXPECT_NEAR(atan2(-ahead.x, -ahead.z), 1.0f, 0.03f);
    NT_EXPECT_NEAR(turned, 1.0f, 0.03f);
    NT_EXPECT_NEAR(h.position(walker).x, cos(1.0f), 0.03f);
    NT_EXPECT_NEAR(h.position(walker).z, -sin(1.0f), 0.03f);

    // What the game turns in a step is shown between steps, what it turns after one at once.
    const auto shown = [&] {
        const Vec3 way = h.engine.shownTransform(walker).rotation.rotate({0, 0, -1});
        return atan2(-way.x, -way.z);
    };
    h.world->destroy(table);
    h.world->getMut<LocalTransform>(walker)->value.rotation = {};
    NT_EXPECT_NEAR(shown(), 0.0f, 1e-4f);
    h.run(2);
    h.world->getMut<LocalTransform>(walker)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, 0.4f);
    NT_EXPECT_NEAR(shown(), 0.4f, 1e-4f);
    h.engine.update(1.5 / 60.0);
    NT_EXPECT(shown() > 0.1f && shown() < 0.3f);
}

NT_TEST(Runtime, RaysThroughPixelsNeedNoInterface) {
    EngineDesc desc;
    desc.ui = false;
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr, desc));
    CameraView camera;
    camera.lens.fovY = kPi * 0.5f;
    engine.world().create(LocalTransform{Transform::fromTranslation({1, 2, 3})}, camera);
    engine.update(1.0 / 60.0);
    Ray ray;
    NT_REQUIRE(engine.rayThrough({640.0f, 360.0f}, ray)); // the middle of 1280 x 720
    NT_EXPECT(length(ray.origin - Vec3{1, 2, 3}) < 1e-4f && length(ray.direction - Vec3{0, 0, -1}) < 1e-4f);
    NT_REQUIRE(engine.rayThrough({640.0f, 0.0f}, ray));
    NT_EXPECT(length(ray.direction - normalize(Vec3{0, 1, -1})) < 1e-4f);
}

NT_TEST(Runtime, ThingsRideTheWaves) {
    Headless h;
    WaterSurface sea;
    sea.look.size = 100.0f;
    sea.sea = {.height = 0.8f, .length = 30.0f};
    const Entity lake = h.world->create(LocalTransform{Transform::fromTranslation({0, 3, 0})}, sea);
    const Entity cork = h.ball({4, 3, 0}, RigidBody{.type = BodyType::Dynamic, .mass = 100.0f});
    h.run(300);
    f32 lowest = 1e9f, highest = -1e9f, off = 0.0f;
    for (u32 i = 0; i < 100; ++i) {
        h.run(6);
        const Vec3 at = h.position(cork);
        f32 level = 0.0f;
        NT_REQUIRE(h.engine.forceFields().fluidAt(at, level));
        lowest = min(lowest, at.y), highest = max(highest, at.y);
        off = max(off, abs(at.y - level));
    }
    NT_EXPECT(highest - lowest > 0.8f); // up and down with them
    NT_EXPECT(off < 0.35f);             // and always at the surface
    // The level can rise and fall, and water can be only to look at.
    h.world->getMut<LocalTransform>(lake)->value.translation.y = 10.0f;
    h.run(600);
    NT_EXPECT_NEAR(h.position(cork).y, 10.0f, 1.5f);
    h.world->getMut<WaterSurface>(lake)->floats = false;
    h.run(1);
    NT_EXPECT_EQ(h.engine.forceFields().count(), 0u);
}

NT_TEST(Runtime, ThingsBreak) {
    Headless h;
    h.ground();
    BreakableModel model;
    geometry::FractureSettings settings;
    settings.pieces = 25;
    NT_REQUIRE(model.build(nullptr, geometry::makeCube({2, 2, 0.2f}).toMesh(), settings, {}));
    Breakable breakable;
    breakable.model = &model;
    breakable.desc.toughness = 40.0f; // glass
    breakable.desc.anchors = Aabb{{-2, -1.1f, -1}, {2, -0.95f, 1}};
    const Entity pane = h.world->create(LocalTransform{Transform::fromTranslation({0, 1, 0})}, breakable);
    h.run(5);
    const physics::BodyId body = h.engine.destructibleOf(pane)->body(0);
    NT_EXPECT(h.engine.entityOf(body) == pane);
    h.world->getMut<LocalTransform>(pane)->value.translation = {0, 1, 1}; // moved while whole
    h.run(5);
    NT_EXPECT_NEAR(h.engine.physics().position(body).z, 1.0f, 1e-5f);
    ecs::EventCursor<BreakEvent> cursor;
    u32 first = 0;
    ecs::Query pieces = h.world->query(ecs::QueryDesc().read<BreakablePiece>().read<LocalTransform>());
    NT_EXPECT_EQ(pieces.count(), 0u);
    RigidBody fast;
    fast.mass = 20.0f;
    fast.velocity = {0, 1, 12};
    h.ball({0, 1.3f, -2}, fast);
    for (u32 i = 0; i < 90; ++i) {
        h.run(1);
        h.world->read(cursor, [&](const BreakEvent& event) {
            NT_EXPECT(event.entity == pane && event.parts > 1);
            first += event.first ? 1 : 0;
        });
    }
    NT_EXPECT_EQ(first, 1u);
    NT_EXPECT_EQ(pieces.count(), model.data().pieces().size());
    f32 farthest = 0.0f;
    pieces.each<const BreakablePiece, const LocalTransform>([&](Entity, const BreakablePiece& piece, const LocalTransform& at) {
        NT_EXPECT(piece.whole == pane);
        farthest = max(farthest, distance(at.value.translation, h.engine.destructibleOf(pane)->piecePose(piece.index).position));
        NT_EXPECT(at.value.translation.y > -0.05f);
    });
    NT_EXPECT(farthest < 0.3f); // drawn between two steps
    h.world->destroy(pane);
    h.run(2);
    NT_EXPECT_EQ(pieces.count(), 0u);
    NT_EXPECT_EQ(h.engine.physics().bodyCount(), 2u); // ground and ball

    // Built of parts, and broken by the game instead of a collision
    const geometry::Mesh plate = geometry::makeCube({0.5f, 0.1f, 0.5f}).toMesh();
    geometry::FracturePart parts[6];
    for (u32 i = 0; i < 6; ++i) {
        parts[i].mesh = &plate;
        parts[i].place = Mat4::translation({0, 0.05f + 0.1f * static_cast<f32>(i), 0});
    }
    BreakableModel stack;
    NT_REQUIRE(stack.build(nullptr, parts, {}, 0.002f, {}));
    breakable.model = &stack;
    breakable.desc = {};
    const Entity pile = h.world->create(LocalTransform{Transform::fromTranslation({5, 0, 0})}, breakable);
    h.run(3);
    physics::StrikeDesc blow;
    blow.point = {5, 0.55f, 0.25f};
    blow.impulse = {0, 0, -60};
    blow.radius = 0.1f;
    blow.pieces = 1;
    NT_EXPECT_EQ(h.engine.destructibleOf(pile)->strike(blow).pieces, 1u);
    h.run(1);
    u32 told = 0;
    h.world->read(cursor, [&](const BreakEvent& event) { told += event.entity == pile && event.first && event.parts >= 2 ? 1 : 0; });
    NT_EXPECT_EQ(told, 1u);
    NT_EXPECT_EQ(pieces.count(), 6u);
    NT_EXPECT(h.engine.entityOf(h.engine.destructibleOf(pile)->body(5)) == pile);
}

NT_TEST(Runtime, OriginFollowsTheCamera) {
    // Two worlds with the same things: one whose origin moves along, and one that never shifts.
    EngineDesc desc;
    desc.maxOriginDistance = 100.0f;
    Headless fixed;
    Headless shifting(desc);
    Headless* all[] = {&fixed, &shifting};
    struct Things {
        Entity ground, ball, child, hero, bob, rope, camera, still;
    } things[2];
    for (u32 k = 0; k < 2; ++k) {
        Headless& h = *all[k];
        Things& t = things[k];
        t.ground = h.world->create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{Shape::makeBox({500, 0.5f, 50}), {}, {}, false});
        RigidBody rolling;
        rolling.velocity = {8, 0, 0};
        t.ball = h.ball({0, 0.5f, 0}, rolling);
        t.child = h.world->create(LocalTransform{Transform::fromTranslation({0, 2, 0})});
        ecs::setParent(*h.world, t.child, t.ball);
        t.still = h.world->create(LocalTransform{Transform::fromTranslation({3, 4, 5})});
        Character walker;
        walker.velocity = {4, 0, 0};
        t.hero = h.world->create(LocalTransform{Transform::fromTranslation({0, 1.0f, 10})}, move(walker));
        t.bob = h.ball({2, 5, -10});
        BodyJoint joint;
        joint.b = t.bob;
        joint.desc = physics::JointDesc::distance({}, {}, {0, 5, -10}, {2, 5, -10});
        t.rope = h.world->create(move(joint));
        CameraView view;
        t.camera = h.world->create(LocalTransform{Transform::fromTranslation({0, 5, 20})}, move(view));
    }
    ecs::EventCursor<OriginShifted> cursor;
    u32 shifts = 0;
    Vec3 total{};
    f32 worst = 0.0f, worstDrawn = 0.0f;
    for (u32 frame = 0; frame < 600; ++frame) {
        for (u32 k = 0; k < 2; ++k) {
            all[k]->world->getMut<LocalTransform>(things[k].camera)->value.translation.x += 0.5f;
            all[k]->run(1, frame % 3 == 0 ? 0.021 : 0.013);
        }
        shifting.world->read(cursor, [&](const OriginShifted& event) {
            ++shifts;
            total += event.offset;
        });
        const auto off = [&](Entity a, Entity b, bool drawn) {
            const Vec3 p = drawn ? fixed.drawn(a) : fixed.position(a), q = drawn ? shifting.drawn(b) : shifting.position(b);
            const WorldPosition w = shifting.engine.toWorld(q);
            return length(p - Vec3{static_cast<f32>(w.x), static_cast<f32>(w.y), static_cast<f32>(w.z)});
        };
        const Entity a[] = {things[0].ball, things[0].hero, things[0].bob, things[0].camera, things[0].still};
        const Entity b[] = {things[1].ball, things[1].hero, things[1].bob, things[1].camera, things[1].still};
        for (u32 i = 0; i < 5; ++i) {
            worst = max(worst, off(a[i], b[i], false));
            worstDrawn = max(worstDrawn, off(a[i], b[i], true));
        }
        worstDrawn = max(worstDrawn, off(things[0].child, things[1].child, true));
    }
    NT_LOG_INFO("RuntimeTests", "Origin shifted %u times, by %.0f m; positions differ by %.5f, drawn by %.5f", shifts, static_cast<f64>(total.x), static_cast<f64>(worst),
                static_cast<f64>(worstDrawn));
    NT_EXPECT(shifts >= 2 && total.x >= 192.0f);
    NT_EXPECT_NEAR(static_cast<f32>(shifting.engine.toWorld({}).x), total.x, 0.0f);
    NT_EXPECT(length(shifting.position(things[1].camera)) < 105.0f);
    NT_EXPECT(worst < 0.02f && worstDrawn < 0.02f);
    NT_EXPECT(shifting.world->get<Character>(things[1].hero)->grounded);
    const Vec3 place{1, 2, 3};
    NT_EXPECT(shifting.engine.fromWorld(shifting.engine.toWorld(place)) == place);
}

NT_TEST(Runtime, JointSurvivesChangeOfType) {
    Headless h;
    const Entity bob = h.ball({2, 5, 0});
    BodyJoint joint;
    joint.b = bob;
    joint.desc = physics::JointDesc::distance({}, {}, {0, 5, 0}, {2, 5, 0});
    const Entity rope = h.world->create(move(joint));
    h.run(20);
    const physics::JointId id = h.engine.jointOf(rope);
    h.world->getMut<RigidBody>(bob)->type = BodyType::Kinematic;
    h.run(20);
    const Vec3 held = h.position(bob);
    h.run(20);
    NT_EXPECT(h.position(bob) == held);
    h.world->getMut<RigidBody>(bob)->type = BodyType::Dynamic;
    h.run(60);
    NT_EXPECT(h.engine.jointOf(rope) == id && h.engine.physics().alive(id));
    NT_EXPECT_NEAR(distance(h.position(bob), Vec3{0, 5, 0}), 2.0f, 0.02f);
    NT_EXPECT(h.position(bob) != held);
}

NT_TEST(Runtime, Physics2D) {
    Headless h;
    const Entity ground = h.world->create(LocalTransform{}, Collider2D{physics::Shape2D::makeBox({20, 0.5f}), {}});
    const Entity box = h.world->create(LocalTransform{Transform::fromTranslation({0, 4, 7})}, Collider2D{physics::Shape2D::makeBox({0.5f, 0.5f}), {}}, RigidBody2D{});
    ecs::EventCursor<CollisionEvent2D> cursor;
    u32 landed = 0;
    for (u32 i = 0; i < 120; ++i) {
        h.run(1);
        h.world->read(cursor, [&](const CollisionEvent2D& e) {
            landed += e.begin ? 1 : 0;
            NT_EXPECT((e.a == ground && e.b == box) || (e.a == box && e.b == ground));
        });
    }
    NT_EXPECT_EQ(landed, 1u);
    NT_EXPECT_NEAR(h.position(box).y, 1.0f, 0.02f);
    NT_EXPECT_EQ(h.position(box).z, 7.0f); // depth is for drawing
    h.world->remove<RigidBody2D>(box);
    h.world->destroy(ground);
    h.run(30);
    NT_EXPECT_NEAR(h.position(box).y, 1.0f, 0.02f);
    h.world->add(box, RigidBody2D{});
    h.run(60);
    NT_EXPECT(h.position(box).y < -3.0f);
}

NT_TEST(Runtime, TerrainCollides) {
    Headless h;
    terrain::Heightfield field(33, 33, 1.0f, {-16, 0, -16});
    field.fill(2.0f);
    TerrainSurface surface;
    surface.field = &field;
    const Entity land = h.world->create(move(surface));
    const Entity ball = h.ball({0, 5, 0});
    h.run(120);
    NT_EXPECT_NEAR(h.position(ball).y, 2.5f, 0.05f);
    physics::RayHit hit;
    NT_EXPECT(h.engine.physics().raycast({3.3f, 10, 3.3f}, {0, -1, 0}, 20.0f, hit));
    NT_EXPECT(h.engine.entityOf(hit.body) == land);
    // Dug away under the ball
    for (u32 z = 10; z < 23; ++z) {
        for (u32 x = 10; x < 23; ++x) field.setHeight(x, z, 0.0f);
    }
    h.run(120);
    NT_EXPECT_NEAR(h.position(ball).y, 0.5f, 0.05f);
    h.world->destroy(land);
    h.run(1);
    NT_EXPECT_EQ(h.engine.physics().bodyCount(), 1u);
}

// --- Animation and models -----------------------------------------------------------------------------------------

namespace {

// A root and an arm; the clip moves the root along x at 2 m/s and swings the arm by a right angle.
struct Arm {
    animation::Skeleton skeleton;
    animation::KeyframeClip clip;
    Arm() {
        const u32 root = skeleton.addJoint(Name("root"), -1, Transform::identity());
        skeleton.addJoint(Name("arm"), static_cast<i32>(root), Transform::fromTranslation({0, 1, 0}));
        clip.joints.resize(2);
        clip.joints[0].translation.key(0.0f, {0, 0, 0});
        clip.joints[0].translation.key(1.0f, {2, 0, 0});
        clip.joints[1].rotation.key(0.0f, Quat{});
        clip.joints[1].rotation.key(1.0f, Quat::fromAxisAngle({0, 0, 1}, kPi * 0.5f));
        clip.events.push(animation::ClipEvent{0.5f, Name("half"), 3.0f});
        clip.updateDuration();
    }
};

void raiseArm(ecs::World&, Entity, const animation::Skeleton&, Span<Transform> local, void* user) { local[1].translation.y = *static_cast<f32*>(user); }

} // namespace

NT_TEST(Runtime, AnimationPlayers) {
    Headless h;
    Arm arm;
    arm.clip.loops = false;
    AnimationPlayer player;
    player.skeleton = &arm.skeleton;
    player.clip = &arm.clip;
    const Entity actor = h.world->create(LocalTransform{Transform::fromTranslation({0, 0, 5})}, move(player));
    const Entity hat = h.world->create(LocalTransform{}, JointAttachment{1, Transform::fromTranslation({1, 0, 0})});
    ecs::setParent(*h.world, hat, actor);
    ecs::EventCursor<AnimationEvent> cursor;
    u32 events = 0;
    for (u32 i = 0; i < 90; ++i) {
        h.run(1);
        h.world->read(cursor, [&](const AnimationEvent& e) {
            ++events;
            NT_EXPECT(e.entity == actor && e.value == 3.0f && e.name == Name("half"));
            NT_EXPECT_NEAR(h.engine.time().elapsed, 0.5, 0.02);
        });
    }
    NT_EXPECT_EQ(events, 1u);
    NT_EXPECT(!h.world->get<AnimationPlayer>(actor)->playing); // at the end
    const Transform joint = h.engine.jointTransform(actor, 1);
    NT_EXPECT_NEAR(joint.translation.x, 2.0f, 1e-4f);
    NT_EXPECT_NEAR(joint.translation.y, 1.0f, 1e-4f);
    // One meter along the arm, which now points up.
    NT_EXPECT_NEAR(h.drawn(hat).x, 2.0f, 1e-3f);
    NT_EXPECT_NEAR(h.drawn(hat).y, 2.0f, 1e-3f);
    NT_EXPECT_NEAR(h.drawn(hat).z, 5.0f, 1e-3f);
    // Modified poses
    f32 height = 3.0f;
    h.world->add(actor, PoseModifier{&raiseArm, &height});
    h.run(1);
    NT_EXPECT_NEAR(h.drawn(hat).y, 4.0f, 1e-3f);
    h.world->remove<AnimationPlayer>(actor);
    h.run(1);
    NT_EXPECT(h.engine.poseOf(actor) == nullptr);
}

NT_TEST(Runtime, AnimatorMovesTheEntity) {
    Headless h;
    Arm arm;
    animation::AnimationGraph graph;
    const u32 go = graph.addBool("go");
    animation::KeyframeClip idle;
    idle.duration = 1.0f;
    const u32 standing = graph.addState("idle", idle), walking = graph.addState("walk", arm.clip);
    graph.addTransition(standing, walking, 0.0f).when(go);
    Animator animator;
    animator.skeleton = &arm.skeleton;
    animator.graph = &graph;
    animator.rootMotion = true;
    const Entity actor = h.world->create(LocalTransform{Transform::fromRotation(Quat::fromAxisAngle({0, 1, 0}, kPi * 0.5f))}, move(animator));
    NT_REQUIRE(h.engine.machineOf(actor) != nullptr);
    h.run(30);
    NT_EXPECT_NEAR(length(h.position(actor)), 0.0f, 1e-4f);
    h.engine.machineOf(actor)->setBool(go, true);
    h.run(121);
    NT_EXPECT_EQ(h.engine.machineOf(actor)->state(), walking);
    NT_EXPECT_NEAR(h.position(actor).z, -4.0f, 0.08f); // its x axis points along -z
    NT_EXPECT_NEAR(h.position(actor).x, 0.0f, 1e-3f);
}

NT_TEST(Runtime, ModelsBecomeEntities) {
    // A lamp on a turning arm.
    geometry::ModelData data;
    data.meshes.push(geometry::makeCube(Vec3{1.0f}).toMesh());
    const char* const names[] = {"base", "arm", "lamp"};
    for (i32 n = 0; n < 3; ++n) {
        geometry::NodeInfo node;
        node.name = String(names[n]);
        node.parent = n - 1;
        if (n > 0) node.local = Mat4::translation({static_cast<f32>(n), 0, 0});
        if (n == 2) node.mesh = 0;
        else node.children.push(n + 1);
        data.nodes.push(move(node));
    }
    data.roots.push(0);
    geometry::AnimationInfo turn;
    turn.name = String("turn");
    geometry::AnimationChannel channel;
    channel.node = 1;
    channel.path = geometry::AnimationChannel::Path::Rotation;
    const f32 half = sqrt(0.5f);
    channel.times.pushAll(0.0f, 1.0f);
    channel.values.pushAll(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, half, half);
    turn.channels.push(move(channel));
    data.animations.push(move(turn));

    Headless h;
    Model model;
    NT_REQUIRE(model.create(data, nullptr));
    NT_EXPECT_NEAR(model.bounds().max.x, 3.5f, 1e-4f);
    const Entity root = model.spawn(*h.world, Transform::fromTranslation({0, 10, 0}));
    const Entity second = model.spawn(*h.world, Transform::fromTranslation({0, 20, 0}));
    const Entity lamp = findByName(*h.world, root, "lamp");
    NT_REQUIRE(!lamp.isNull());
    h.run(1);
    NT_EXPECT_NEAR(h.drawn(lamp).x, 3.0f, 1e-4f);
    model.play(*h.world, root, model.findAnimation("turn"), false);
    h.run(70);
    NT_EXPECT_NEAR(h.drawn(lamp).x, 1.0f, 1e-3f);
    NT_EXPECT_NEAR(h.drawn(lamp).y, 12.0f, 1e-3f);
    NT_EXPECT_NEAR(h.drawn(findByName(*h.world, second, "lamp")).x, 3.0f, 1e-4f); // the other one stands still
    NT_EXPECT_EQ(model.findAnimation("jump"), Model::kNoAnimation);
    h.world->destroyRecursive(root);
    h.run(1);
    NT_EXPECT(!h.world->alive(lamp));
}

NT_TEST(Runtime, ModelAssetsLoadAndReload) {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsRuntimeTests");
    platform::createDirectory(folder.cStr());
    const String path = platform::pathJoin(folder, "Box.glb");
    const auto save = [&](const char* nodeName) {
        geometry::ModelData data;
        data.meshes.push(geometry::makeCube(Vec3{1.0f}).toMesh());
        geometry::NodeInfo node;
        node.name = String(nodeName);
        node.mesh = 0;
        node.local = Mat4::translation({1, 0, 0});
        data.nodes.push(move(node));
        data.roots.push(0);
        Array<u8> file;
        geometry::exportGltf(data, geometry::GltfFormat::Binary, file);
        platform::writeFile(path.cStr(), file.data(), file.size());
    };
    save("first");
    Headless h;
    asset::AssetManager& assets = h.engine.assets();
    NT_REQUIRE(assets.mountDirectory(folder));
    const Entity entity = h.world->create(LocalTransform{Transform::fromTranslation({0, 5, 0})}, ModelAsset{assets.load<Model>("Box.glb")});
    h.run(1);
    NT_REQUIRE(assets.finishLoading());
    h.run(1);
    const Entity first = findByName(*h.world, entity, "first");
    NT_REQUIRE(!first.isNull());
    NT_EXPECT(h.engine.modelRootOf(entity) != entity);
    NT_EXPECT_NEAR(h.drawn(first).x, 1.0f, 1e-4f);
    NT_EXPECT_NEAR(h.drawn(first).y, 5.0f, 1e-4f);

    save("second");
    assets.reload("Box.glb");
    NT_REQUIRE(assets.finishLoading());
    NT_EXPECT(!h.world->alive(first)); // before the model it showed was gone
    h.run(1);
    const Entity second = findByName(*h.world, entity, "second");
    NT_REQUIRE(!second.isNull());

    h.world->remove<ModelAsset>(entity);
    h.run(1);
    NT_EXPECT(h.world->alive(entity) && !h.world->alive(second));
    h.run(1);
    NT_EXPECT_EQ(assets.assetCount(), 0u); // the component held the only handle
    platform::deleteFile(path.cStr());
}

NT_TEST(Runtime, HeadlessGame) {
    struct Drop final : Game {
        Entity ball;
        f32 height = 0.0f;
        bool stopped = false, headless = false;
        bool onStart(Engine& engine) override {
            headless = engine.headless();
            ball = engine.world().create(LocalTransform{Transform::fromTranslation({0, 10, 0})}, Collider{Shape::makeSphere(0.5f), {}, {}, false}, RigidBody{});
            return true;
        }
        void onUpdate(Engine& engine, f64) override {
            if (engine.time().frame == 30) requestQuit(3);
        }
        void onStop(Engine& engine) override {
            height = engine.world().get<LocalTransform>(ball)->value.translation.y;
            stopped = true;
        }
    } game;
    HeadlessDesc desc;
    desc.realTime = false;
    desc.frames = 1000;
    NT_EXPECT_EQ(runHeadless(game, desc), 3); // the code the game quits with
    NT_EXPECT(game.stopped && game.headless);
    NT_EXPECT_NEAR(game.height, 10.0f - 0.5f * 9.80665f * 0.516667f * 0.516667f, 0.02f);
}

NT_TEST(Runtime, SoundsFollowEntities) {
    Array<f32> wave;
    for (u32 i = 0; i < 48000; ++i) wave.push(0.5f * sin(kTwoPi * static_cast<f32>(i % 96) / 96.0f));
    const audio::Sound tone = audio::Sound::fromSamples(Span<const f32>(wave.data(), wave.size()), 1, 48000);
    Headless h;
    audio::AudioSystem& audio = h.engine.audio();
    const Entity ear = h.world->create(LocalTransform{}, AudioListener{});
    const Entity source = h.world->create(LocalTransform{Transform::fromTranslation({0, 0, -4})}, AudioSource(tone, true));
    const Entity once = h.world->create(LocalTransform{Transform::fromTranslation({500, 0, 0})}, AudioSource(tone));
    h.run(3);
    const audio::VoiceId voice = h.engine.voiceOf(source);
    NT_EXPECT(audio.isPlaying(voice) && audio.isPlaying(h.engine.voiceOf(once)));
    Array<audio::VoiceInfo> voices;
    const auto loudness = [&](Entity e) {
        audio.listVoices(voices);
        for (const audio::VoiceInfo& v : voices) {
            if (v.voice == h.engine.voiceOf(e)) return v.loudness;
        }
        return -1.0f;
    };
    NT_EXPECT_NEAR(loudness(source), 0.25f, 0.01f);
    NT_EXPECT_EQ(loudness(once), 0.0f); // too far away
    h.world->getMut<LocalTransform>(ear)->value.translation = {0, 0, -2};
    h.run(3);
    NT_EXPECT_NEAR(loudness(source), 0.5f, 0.01f);
    // A wall between them
    h.world->getMut<AudioSource>(source)->occluded = true;
    const Entity wall = h.world->create(LocalTransform{Transform::fromTranslation({0, 0, -3})}, Collider{Shape::makeBox({2, 2, 0.1f}), {}, {}, false});
    h.run(40);
    NT_EXPECT(loudness(source) < 0.3f);
    h.world->destroy(wall);
    h.run(40);
    NT_EXPECT_NEAR(loudness(source), 0.5f, 0.01f);
    // Volume, pause, stop and start
    h.world->getMut<AudioSource>(source)->voice.volume = 0.5f;
    h.run(10);
    NT_EXPECT_NEAR(loudness(source), 0.25f, 0.01f);
    h.engine.setPaused(true);
    h.run(3);
    const f64 at = audio.position(voice);
    h.run(10);
    NT_EXPECT(audio.position(voice) == at);
    h.engine.setPaused(false);
    h.run(3);
    NT_EXPECT(audio.position(voice) != at);
    h.world->getMut<AudioSource>(source)->playing = false;
    h.run(5);
    NT_EXPECT(!audio.isPlaying(voice));
    h.world->getMut<AudioSource>(source)->playing = true;
    h.run(3);
    NT_EXPECT(audio.isPlaying(h.engine.voiceOf(source)));
    // The end
    h.run(60);
    NT_EXPECT(!h.world->get<AudioSource>(once)->playing);
    h.world->destroy(source);
    h.run(10);
    NT_EXPECT_EQ(audio.stats().voices, 0u);
}

NT_TEST(Runtime, UserInterfaceTakesItsEvents) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    u32 clicks = 0;
    Vec2 button;
    const auto frame = [&] {
        engine.update(1.0 / 60.0); // without render, as when minimized
        if (engine.ui().beginWindow("Menu", {.position = {10, 10}, .size = {200, 200}})) {
            clicks += engine.ui().button("Go");
            button = engine.ui().lastRect().min + Vec2{4, 4};
        }
        engine.ui().endWindow();
    };
    const auto mouse = [&](platform::EventType type, Vec2 p) {
        platform::Event event;
        event.type = type;
        event.mouseButton = {};
        event.mouseButton.x = static_cast<i32>(p.x);
        event.mouseButton.y = static_cast<i32>(p.y);
        return engine.handleEvent(event);
    };
    for (u32 i = 0; i < 4; ++i) frame();
    using platform::EventType;
    NT_EXPECT(mouse(EventType::MouseButtonDown, button));
    frame();
    NT_EXPECT(mouse(EventType::MouseButtonUp, button));
    frame();
    frame();
    NT_EXPECT_EQ(clicks, 1u);
    // The game's press stays the game's, though it ends over the window.
    NT_EXPECT(!mouse(EventType::MouseButtonDown, {600, 500}));
    frame();
    NT_EXPECT(!mouse(EventType::MouseButtonUp, button));
    frame();
    NT_EXPECT_EQ(clicks, 1u);

    EngineDesc without;
    without.ui = false;
    NT_REQUIRE(engine.initialize(nullptr, without));
    NT_EXPECT(!engine.hasUi());
    engine.update(1.0 / 60.0);
}

NT_TEST(Runtime, StartsAgainAfterShutdown) {
    Engine engine;
    for (u32 round = 0; round < 3; ++round) {
        NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
        const Entity ball = engine.world().create(LocalTransform{}, Collider{}, RigidBody{});
        engine.world().setResource(Order{});
        engine.frameSystems.add({"frame", &note<3>});
        for (u32 i = 0; i < 10; ++i) engine.update(kStep);
        NT_EXPECT_EQ(engine.world().resource<Order>()->calls.size(), 10u);
        NT_EXPECT(engine.world().get<LocalTransform>(ball)->value.translation.y < -0.1f);
        engine.shutdown();
    }
}

NT_TEST(Runtime, ClothMovesWithThePhysics) {
    Headless h;
    const Entity pole = h.world->create(LocalTransform{Transform::fromTranslation({0, 1.5f, 0.05f})}, Collider{Shape::makeSphere(0.4f), {}, {}, false});
    physics::Deformable cloth;
    physics::makeClothGrid(cloth, 12, 12, 0.1f, 0.3f, physics::Pose{{-0.55f, 2.5f, 0.0f}, Quat::fromAxisAngle({1, 0, 0}, -kPi * 0.5f)});
    cloth.pin(0);
    SoftBody soft;
    soft.body = &cloth;
    const Entity entity = h.world->create(move(soft));
    const Vec3 corner = cloth.positions()[0], other = cloth.positions()[143];
    h.run(90);
    NT_EXPECT(distance(cloth.positions()[0], corner) < 1e-4f);
    NT_EXPECT(cloth.positions()[143].y < other.y - 0.3f);
    // It lies on the ball, and goes along when the origin moves.
    h.engine.shiftOrigin({64, 0, 0});
    h.run(1);
    NT_EXPECT_NEAR(cloth.positions()[0].x, corner.x - 64.0f, 1e-3f);
    NT_EXPECT_NEAR(h.position(pole).x, -64.0f, 1e-5f);
    const Vec3 last = cloth.positions()[143];
    h.world->destroy(entity);
    h.run(5);
    NT_EXPECT(cloth.positions()[143] == last); // nobody moves it any more
}
