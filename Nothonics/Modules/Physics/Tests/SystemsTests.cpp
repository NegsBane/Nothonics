#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Physics/Character.h>
#include <Nothonics/Physics/DebugDraw.h>
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Physics/Ragdoll.h>
#include <Nothonics/Physics/Vehicle.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;

BodyId addStatic(World& world, const Shape& shape, Vec3 position, Quat rotation = {}, f32 friction = 0.6f) {
    BodyDesc desc;
    desc.type = BodyType::Static;
    desc.shape = shape;
    desc.position = position;
    desc.rotation = rotation;
    desc.material.friction = friction;
    return world.createBody(desc);
}
BodyId addGround(World& world) { return addStatic(world, Shape::makeBox(Vec3{200, 1, 200}), Vec3{0, -1, 0}); }
BodyId addBody(World& world, const Shape& shape, Vec3 position, f32 mass) {
    BodyDesc desc;
    desc.shape = shape;
    desc.position = position;
    desc.mass = mass;
    return world.createBody(desc);
}

} // namespace

// --- Character controller ---------------------------------------------------------------------------------

NT_TEST(Character, WalksClimbsStepsAndStopsAtWalls) {
    World world;
    addGround(world);
    // Stairs of 0.25 m from x = 2, then a wall at the top.
    for (u32 i = 0; i < 4; ++i) {
        const f32 h = 0.125f * static_cast<f32>(i + 1);
        addStatic(world, Shape::makeBox(Vec3{0.3f, h, 2}), Vec3{2.3f + 0.6f * static_cast<f32>(i), h, 0});
    }
    addStatic(world, Shape::makeBox(Vec3{5, 0.5f, 2}), Vec3{9.4f, 0.5f, 0});
    addStatic(world, Shape::makeBox(Vec3{0.5f, 3, 2}), Vec3{8, 3, 0});
    CharacterDesc desc;
    desc.position = Vec3{0, 1.0f, 0};
    CharacterController character(world, desc);
    for (u32 i = 0; i < 30; ++i) {
        character.moveWithGravity(Vec3{}, kDt);
        world.step(kDt);
    }
    NT_EXPECT(character.grounded());
    NT_EXPECT_NEAR(character.position().y, 0.9f, 0.04f);
    for (u32 i = 0; i < 30; ++i) {
        character.moveWithGravity(Vec3{2, 0, 0}, kDt);
        world.step(kDt);
    }
    NT_EXPECT_NEAR(character.position().x, 1.0f, 0.02f); // on the flat: exactly the speed asked for
    for (u32 i = 0; i < 300; ++i) {
        character.moveWithGravity(Vec3{2, 0, 0.0f}, kDt);
        world.step(kDt);
    }
    NT_EXPECT(character.grounded());
    NT_EXPECT_NEAR(character.position().y, 1.9f, 0.06f);
    NT_EXPECT_NEAR(character.position().x, 7.5f - 0.3f, 0.05f); // at the wall
    NT_EXPECT_NEAR(distance(world.position(character.body()), character.position()), 0.0f, 1e-3f);
    // Along the wall at an angle: slides.
    for (u32 i = 0; i < 30; ++i) {
        character.moveWithGravity(Vec3{2, 0, 2}, kDt);
        world.step(kDt);
    }
    NT_EXPECT_NEAR(character.position().z, 1.0f, 0.1f);
    NT_EXPECT_NEAR(character.position().x, 7.2f, 0.05f);
}

NT_TEST(Character, KicksDebrisOutOfItsWay) {
    World world;
    addGround(world);
    Array<BodyId> bricks;
    for (u32 i = 0; i < 24; ++i) {
        BodyDesc brick;
        brick.shape = Shape::makeBox(Vec3{0.1f, 0.05f, 0.05f});
        brick.position = Vec3{2.0f + 0.12f * static_cast<f32>(i % 6), 0.06f + 0.11f * static_cast<f32>(i / 6), i % 2 ? 0.1f : -0.1f};
        brick.mass = 2.0f;
        brick.filter.layers = 2;
        bricks.push(world.createBody(brick));
    }
    CharacterDesc desc;
    desc.position = Vec3{0, 0.92f, 0};
    desc.kickLayers = 2;
    CharacterController character(world, desc);
    f32 highest = 0.0f;
    for (u32 i = 0; i < 150; ++i) {
        character.moveWithGravity(Vec3{2, 0, 0}, kDt);
        world.step(kDt);
        highest = max(highest, character.position().y);
    }
    NT_EXPECT_NEAR(character.position().x, 5.0f, 0.02f); // nothing has stopped or lifted it
    NT_EXPECT(highest < 0.95f);
    u32 moved = 0;
    for (u32 i = 0; i < bricks.size(); ++i) {
        const Vec3 at = world.position(bricks[i]);
        moved += distance(at, Vec3{2.0f + 0.12f * static_cast<f32>(i % 6), at.y, i % 2 ? 0.1f : -0.1f}) > 0.2f ? 1 : 0;
        NT_EXPECT(at.y > 0.0f && length(world.velocity(bricks[i])) < 5.0f);
    }
    NT_EXPECT(moved > 12);
}

// Loose chunks tip over and spring away under its feet. None of them is heavy enough to throw it into the air.
NT_TEST(Character, IsNotThrownByRubble) {
    f32 fastest = 0.0f, highest = 0.0f, tallest = 0.0f;
    for (u32 seed = 0; seed < 12; ++seed) {
        World world;
        addGround(world);
        Pcg32 random(seed + 1);
        const auto part = [&](f32 least, f32 most) { return least + (most - least) * random.nextFloat(); };
        Array<BodyId> chunks;
        for (u32 i = 0; i < 70; ++i) {
            BodyDesc chunk;
            const Vec3 half = i % 3 == 0 ? Vec3{part(0.2f, 0.6f), part(0.01f, 0.03f), part(0.04f, 0.1f)} : Vec3{part(0.06f, 0.22f), part(0.05f, 0.15f), part(0.05f, 0.18f)};
            chunk.shape = Shape::makeBox(half);
            chunk.position = Vec3{part(-1.5f, 1.5f), 0.2f + 0.03f * static_cast<f32>(i), part(-1.5f, 1.5f)};
            chunk.rotation = Quat::fromAxisAngle(normalize(Vec3{part(-1, 1), part(-1, 1), part(0.1f, 1)}), part(0, 6));
            chunk.mass = 8.0f * half.x * half.y * half.z * (i % 3 == 0 ? 600.0f : 1500.0f) * (seed % 3 == 2 ? 8.0f : 1.0f); // some of it as heavy as somebody
            chunks.push(world.createBody(chunk));
        }
        for (u32 i = 0; i < 180; ++i) world.step(kDt);
        for (const BodyId chunk : chunks) tallest = max(tallest, world.body(chunk).bounds.max.y);
        CharacterDesc desc;
        desc.position = Vec3{-3, 0.92f, 0};
        CharacterController character(world, desc);
        for (u32 i = 0; i < 1500; ++i) {
            // Back and forth across the heap, faster and slower
            const f32 t = static_cast<f32>(i) * kDt;
            const Vec3 goal{2.5f * sin(1.4f * t + 4.7f), 0, 1.3f * sin(0.9f * t)};
            Vec3 way = goal - character.position();
            way.y = 0.0f;
            character.moveWithGravity(way * min(4.5f / max(length(way), 0.1f), 6.0f), kDt);
            world.step(kDt);
            fastest = max(fastest, character.fallSpeed());
            highest = max(highest, character.position().y - 0.9f);
        }
    }
    NT_LOG_INFO("PhysicsTests", "Rubble %.2f m high: thrown at %.2f m/s, feet %.2f m up", static_cast<f64>(tallest), static_cast<f64>(fastest), static_cast<f64>(highest));
    NT_EXPECT(fastest < 0.5f);
    NT_EXPECT(highest < tallest + 0.1f);
}

NT_TEST(Character, SlopesJumpsAndPlatforms) {
    World world;
    addGround(world);
    const f32 gentle = 0.5f, steep = 1.1f;
    // Ramps whose top surface starts at the ground at x = 3.
    auto ramp = [&](f32 z, f32 angle) {
        const Quat tilt = Quat::fromAxisAngle(Vec3{0, 0, 1}, angle);
        addStatic(world, Shape::makeBox(Vec3{10, 0.5f, 2}), Vec3{3, 0, z} + tilt.rotate(Vec3{10, -0.5f, 0}), tilt);
    };
    ramp(0, gentle);
    ramp(20, steep);
    for (u32 k = 0; k < 2; ++k) {
        CharacterDesc desc;
        desc.position = Vec3{0, 0.92f, k == 0 ? 0.0f : 20.0f};
        CharacterController character(world, desc);
        for (u32 i = 0; i < 240; ++i) character.moveWithGravity(Vec3{2, 0, 0}, kDt);
        if (k == 0) {
            NT_EXPECT(character.grounded());
            NT_EXPECT_NEAR(character.position().x, 8.0f, 0.3f);
            NT_EXPECT(character.position().y > 0.9f + 4.0f * sin(gentle));
        } else {
            NT_EXPECT(character.position().x < 3.6f); // cannot climb it
            NT_EXPECT(character.position().y < 1.3f);
        }
    }
    // Jump: the height is v^2 / 2g.
    CharacterDesc desc;
    desc.position = Vec3{-10, 0.92f, 0};
    CharacterController character(world, desc);
    character.moveWithGravity(Vec3{}, kDt);
    const f32 floor = character.position().y;
    character.jump(4.0f);
    f32 top = 0.0f;
    for (u32 i = 0; i < 60; ++i) {
        character.moveWithGravity(Vec3{}, kDt);
        top = max(top, character.position().y - floor);
    }
    NT_EXPECT_NEAR(top, 16.0f / (2.0f * 9.80665f), 0.02f);
    NT_EXPECT(character.grounded());
    NT_EXPECT_NEAR(character.position().y, floor, 0.01f);
    // Riding a platform.
    BodyDesc platform;
    platform.type = BodyType::Kinematic;
    platform.shape = Shape::makeBox(Vec3{1, 0.1f, 1});
    platform.position = Vec3{-20, 0.1f, 0};
    platform.velocity = Vec3{1, 0, 0};
    world.createBody(platform);
    character.teleport(Vec3{-20, 1.13f, 0});
    for (u32 i = 0; i < 60; ++i) {
        character.moveWithGravity(Vec3{}, kDt);
        world.step(kDt);
    }
    NT_EXPECT_NEAR(character.position().x, -19.0f, 0.05f);
    // Pushing a crate; crouching.
    const BodyId crate = addBody(world, Shape::makeBox(Vec3{0.4f, 0.4f, 0.4f}), Vec3{-8, 0.4f, 0}, 10.0f);
    character.teleport(Vec3{-10, 0.93f, 0});
    for (u32 i = 0; i < 120; ++i) {
        character.moveWithGravity(Vec3{1.5f, 0, 0}, kDt);
        world.step(kDt);
    }
    NT_EXPECT(world.position(crate).x > -7.0f);
    const f32 feet = character.position().y - 0.9f;
    NT_EXPECT(character.setHalfHeight(0.2f));
    NT_EXPECT_NEAR(character.position().y - 0.5f, feet, 1e-3f);
    addStatic(world, Shape::makeBox(Vec3{1, 0.1f, 1}), character.position() + Vec3{0, 0.8f, 0});
    NT_EXPECT(!character.setHalfHeight(0.6f)); // no room to stand up
}

// --- Vehicle ----------------------------------------------------------------------------------------------

NT_TEST(Vehicle, IsPutBackOnItsWheels) {
    World world;
    addGround(world);
    CompoundData shape;
    shape.add(Shape::makeBox(Vec3{0.9f, 0.25f, 2.0f}));
    shape.add(Shape::makeBox(Vec3{0.7f, 0.25f, 0.8f}), Pose{{0, 0.5f, 0}, {}}, 0.1f);
    shape.finish();
    // What is light counts little
    const MassProperties mass = computeMassProperties(Shape::makeCompound(shape), 1.0f);
    NT_EXPECT_NEAR(mass.mass, 3.6f + 0.112f, 1e-3f);
    NT_EXPECT_NEAR(mass.center.y, 0.5f * 0.112f / 3.712f, 1e-3f);

    const Quat over = Quat::fromAxisAngle(Vec3{0, 1, 0}, 0.7f) * Quat::fromAxisAngle(Vec3{0, 0, 1}, kPi);
    BodyDesc body;
    body.shape = Shape::makeCompound(shape);
    body.position = Vec3{0, 0.8f, 0};
    body.rotation = over;
    body.mass = 1200.0f;
    const BodyId chassis = world.createBody(body);
    WheelDesc wheels[4];
    for (u32 i = 0; i < 4; ++i) wheels[i].mount = Vec3{(i & 1) ? 0.8f : -0.8f, 0.0f, i < 2 ? -1.3f : 1.3f};
    VehicleDesc desc;
    desc.chassis = chassis;
    Vehicle car(world, desc, wheels);
    const auto run = [&] {
        for (u32 i = 0; i < 120; ++i) car.update({}, kDt), world.step(kDt);
    };
    const auto stands = [&] {
        for (const Vehicle::Wheel& w : car.wheels()) {
            if (!w.grounded) return false;
        }
        return !car.overturned();
    };
    const auto put = [&](const Pose& pose) {
        world.setPose(chassis, pose);
        world.setVelocity(chassis, {});
        world.setAngularVelocity(chassis, {});
        world.wake(chassis);
        car.reset();
    };
    run();
    NT_EXPECT(car.overturned() && !stands());
    // In the open: where it lies, with the same heading
    Pose pose;
    NT_REQUIRE(car.findUpright(pose));
    const Vec3 lay = world.position(chassis);
    NT_EXPECT(abs(pose.position.x - lay.x) < 1e-3f && abs(pose.position.z - lay.z) < 1e-3f);
    const Vec3 ahead = pose.rotation.rotate(Vec3{0, 0, -1});
    NT_EXPECT_NEAR(ahead.x, -sin(0.7f), 0.02f);
    NT_EXPECT_NEAR(ahead.z, -cos(0.7f), 0.02f);
    put(pose);
    run();
    NT_EXPECT(stands());
    // Under a low roof, with a wall on one side: outside, on the other side of which there is room
    const BodyId roof = addStatic(world, Shape::makeBox(Vec3{3, 0.1f, 3}), Vec3{0, 1.25f, 0});
    const BodyId wall = addStatic(world, Shape::makeBox(Vec3{0.2f, 6, 30}), Vec3{4.0f, 6, 0});
    put(Pose{{0, 0.6f, 0}, over});
    NT_REQUIRE(car.findUpright(pose));
    NT_EXPECT(max(abs(pose.position.x), abs(pose.position.z)) > 2.0f && pose.position.x < 3.0f && pose.position.y < 1.5f);
    put(pose);
    run();
    NT_EXPECT(stands());
    // No room at all
    world.destroyBody(roof);
    world.destroyBody(wall);
    addStatic(world, Shape::makeBox(Vec3{30, 0.1f, 30}), Vec3{0, 1.2f, 0});
    put(Pose{{0, 0.6f, 0}, over});
    NT_EXPECT(!car.findUpright(pose, 3.0f) || pose.position.y > 1.3f);
}

NT_TEST(Vehicle, DrivesBrakesAndSteers) {
    World world;
    addGround(world);
    BodyDesc body;
    CompoundData chassisShape;
    chassisShape.add(Shape::makeBox(Vec3{0.9f, 0.25f, 2.0f}));
    chassisShape.finish();
    body.shape = Shape::makeCompound(chassisShape);
    body.position = Vec3{0, 1.0f, 0};
    body.mass = 1200.0f;
    const BodyId chassis = world.createBody(body);
    WheelDesc wheels[4];
    for (u32 i = 0; i < 4; ++i) {
        wheels[i].mount = Vec3{(i & 1) ? 0.8f : -0.8f, 0.0f, i < 2 ? -1.3f : 1.3f};
        wheels[i].steered = i < 2;
        wheels[i].driven = i >= 2;
        wheels[i].handbraked = i >= 2;
    }
    VehicleDesc desc;
    desc.chassis = chassis;
    desc.antiRoll = 8000.0f;
    Vehicle car(world, desc, wheels);
    VehicleInput input;
    auto run = [&](f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds / kDt + 0.5f); ++i) {
            car.update(input, kDt);
            world.step(kDt);
        }
    };
    run(2.0f);
    f32 load = 0.0f;
    for (const Vehicle::Wheel& w : car.wheels()) {
        NT_EXPECT(w.grounded);
        load += w.load;
    }
    NT_EXPECT_NEAR(load / (1200.0f * 9.80665f), 1.0f, 0.02f); // the springs carry the weight
    NT_EXPECT(length(world.velocity(chassis)) < 0.02f);
    input.throttle = 1.0f;
    run(6.0f);
    const f32 speed = car.forwardSpeed();
    NT_EXPECT(speed > 15.0f && speed < 60.0f);
    NT_EXPECT(car.gear() > 1);
    NT_EXPECT(world.position(chassis).z < -30.0f); // forward is -z
    NT_EXPECT(abs(world.position(chassis).x) < 0.5f);
    // Braking distance: v^2 / (2 mu g) at best.
    input.throttle = 0.0f;
    input.brake = 1.0f;
    const Vec3 start = world.position(chassis);
    run(6.0f);
    const f32 braking = distance(world.position(chassis), start);
    NT_EXPECT(abs(car.forwardSpeed()) < 0.05f);
    NT_EXPECT(braking > 0.8f * speed * speed / (2.0f * 1.2f * 9.81f) && braking < 1.6f * speed * speed / (2.0f * 1.2f * 9.81f));
    // Turning right (towards +x while heading -z), without rolling over.
    input.brake = 0.0f;
    input.throttle = 0.4f;
    input.steer = 0.5f;
    run(3.0f);
    const Vec3 heading = world.rotation(chassis).rotate(Vec3{0, 0, -1});
    NT_EXPECT(cross(Vec3{0, 0, -1}, heading).y < -0.1f || heading.z > 0.0f);
    NT_EXPECT(world.rotation(chassis).rotate(Vec3{0, 1, 0}).y > 0.95f);
    // Reverse.
    input = {};
    input.brake = 1.0f;
    run(4.0f);
    input = {};
    input.reverse = true;
    input.throttle = 0.5f;
    run(2.0f);
    NT_EXPECT(car.forwardSpeed() < -1.0f);
    NT_EXPECT_EQ(car.gear(), -1);
}

// --- Ragdoll ----------------------------------------------------------------------------------------------

NT_TEST(Ragdoll, FallsLimpAndFollowsAPose) {
    WorldDesc worldDesc;
    worldDesc.substeps = 2;
    World world(worldDesc);
    addGround(world);
    Array<RagdollBone> bones;
    Array<Pose> bind;
    makeHumanRagdoll(1.8f, 75.0f, bones, bind);
    NT_EXPECT_EQ(bones.size(), static_cast<u32>(HumanBone::Count));
    f32 total = 0.0f;
    for (const RagdollBone& bone : bones) total += bone.mass;
    NT_EXPECT_NEAR(total, 75.0f, 1.5f);
    for (Pose& pose : bind) pose.position.y += 0.5f;
    CollisionFilter filter;
    filter.group = 1;
    Ragdoll ragdoll(world);
    ragdoll.create(bones, bind, {}, filter);
    for (u32 i = 0; i < bones.size(); ++i) NT_EXPECT_NEAR(distance(ragdoll.bonePose(i).position, bind[i].position), 0.0f, 1e-4f);
    world.applyImpulse(ragdoll.body(static_cast<u32>(HumanBone::Chest)), Vec3{20, 0, 30});
    f32 fastest = 0.0f;
    for (u32 i = 0; i < 360; ++i) {
        world.step(kDt);
        for (u32 b = 0; b < bones.size(); ++b) fastest = max(fastest, length(world.velocity(ragdoll.body(b))));
    }
    NT_EXPECT(fastest < 12.0f); // no explosion
    NT_EXPECT(ragdoll.bonePose(static_cast<u32>(HumanBone::Head)).position.y < 0.6f); // lies down
    for (u32 b = 1; b < bones.size(); ++b) {
        // Joints hold: a bone starts where it is attached to its parent.
        const u32 parent = static_cast<u32>(bones[b].parent);
        const Vec3 expected = ragdoll.bonePose(parent).toWorld(bind[parent].toLocal(bind[b].position));
        NT_EXPECT(distance(ragdoll.bonePose(b).position, expected) < 0.02f);
        if (!bones[b].hinge) continue;
        const f32 angle = world.hingeAngle(ragdoll.joint(b));
        NT_EXPECT(angle > bones[b].hingeLower - 0.06f && angle < bones[b].hingeUpper + 0.06f);
    }
    // Powered, floating without gravity: raises an arm and bends a knee.
    world.setGravity(Vec3{});
    for (Pose& pose : bind) pose.position.y += 2.0f;
    ragdoll.setPoses(bind);
    Array<Pose> target = bind;
    const Quat raise = Quat::fromAxisAngle(Vec3{1, 0, 0}, 1.0f), bend = Quat::fromAxisAngle(Vec3{1, 0, 0}, -1.2f);
    auto turn = [&](HumanBone bone, HumanBone child, Quat q) {
        const u32 b = static_cast<u32>(bone), c = static_cast<u32>(child);
        const Vec3 pivot = target[b].position;
        target[b].rotation = q * target[b].rotation;
        if (b == c) return;
        target[c].rotation = q * target[c].rotation;
        target[c].position = pivot + q.rotate(target[c].position - pivot);
    };
    turn(HumanBone::UpperArmL, HumanBone::LowerArmL, raise);
    turn(HumanBone::LowerLegR, HumanBone::LowerLegR, bend);
    for (u32 i = 0; i < 180; ++i) {
        ragdoll.drive(target);
        world.step(kDt);
    }
    auto relative = [&](Span<const Pose> poses, u32 b) { return conjugate(poses[static_cast<u32>(bones[b].parent)].rotation) * poses[b].rotation; };
    Array<Pose> reached;
    reached.resize(bones.size());
    ragdoll.bonePoses(reached);
    for (u32 b = 1; b < bones.size(); ++b) NT_EXPECT(angleBetween(relative(reached, b), relative(target, b)) < 0.05f);
}

// --- Cloth and soft bodies --------------------------------------------------------------------------------

NT_TEST(Deformable, ClothHangsAndDrapesOverABall) {
    World world;
    Deformable cloth;
    makeClothGrid(cloth, 16, 16, 0.1f, 0.2f, Pose{});
    cloth.pin(0);
    cloth.pin(15);
    const Vec3 corner = cloth.positions()[0];
    for (u32 i = 0; i < 180; ++i) cloth.step(world, kDt);
    NT_EXPECT(cloth.positions()[0] == corner);
    f32 stretch = 0.0f;
    for (u32 y = 0; y + 1 < 16; ++y) stretch = max(stretch, distance(cloth.positions()[y * 16], cloth.positions()[(y + 1) * 16]) / 0.1f);
    NT_EXPECT(stretch < 1.1f);
    NT_EXPECT(cloth.positions()[15 * 16 + 8].y < -1.3f);
    // Wind blows it aside.
    cloth.settings.wind = Vec3{0, 0, 8};
    for (u32 i = 0; i < 120; ++i) cloth.step(world, kDt);
    NT_EXPECT(cloth.positions()[15 * 16 + 8].z > 0.2f);
    // Falls on a ball and stays on top of it.
    addStatic(world, Shape::makeSphere(0.5f), Vec3{10, 0, 0});
    Deformable sheet;
    makeClothGrid(sheet, 20, 20, 0.08f, 0.2f, Pose{Vec3{9.24f, 0.8f, -0.76f}, Quat::fromAxisAngle(Vec3{1, 0, 0}, -kPi / 2)});
    sheet.settings.friction = 0.8f;
    sheet.settings.selfCollision = true;
    for (u32 i = 0; i < 180; ++i) sheet.step(world, kDt);
    f32 closest = kMaxF32;
    for (const Vec3& p : sheet.positions()) closest = min(closest, distance(p, Vec3{10, 0, 0}));
    NT_EXPECT_NEAR(closest, 0.52f, 0.01f);
    NT_EXPECT_NEAR(sheet.bounds().max.y, 0.52f, 0.05f);
    NT_EXPECT(sheet.bounds().min.y < 0.0f); // hangs over
    NT_EXPECT_NEAR(length(sheet.normals()[190]), 1.0f, 1e-4f);
}

NT_TEST(Deformable, AttachedClothPullsItsBody) {
    World world;
    // A rope of cloth holding a weight.
    const BodyId weight = addBody(world, Shape::makeBox(Vec3{0.1f, 0.1f, 0.1f}), Vec3{0.05f, -1.1f, 0}, 0.5f);
    Deformable strap;
    makeClothGrid(strap, 2, 11, 0.1f, 5.0f, Pose{});
    strap.settings.collideWorld = false;
    strap.settings.substeps = 20;
    strap.pin(0);
    strap.pin(1);
    strap.attach(20, world, weight);
    strap.attach(21, world, weight);
    for (u32 i = 0; i < 300; ++i) {
        strap.step(world, kDt);
        world.step(kDt);
    }
    NT_EXPECT(world.position(weight).y > -1.5f);
    NT_EXPECT(world.position(weight).y < -0.9f);
}

NT_TEST(Deformable, SoftBodiesKeepTheirVolumeAndPushBack) {
    World world;
    addGround(world);
    Deformable jelly;
    makeSoftBox(jelly, Vec3{0.3f, 0.3f, 0.3f}, 4, 2.0f, Pose{Vec3{0, 1, 0}, {}}, 1e-4f);
    NT_EXPECT_NEAR(jelly.restVolume(), 0.216f, 1e-4f);
    f32 lowest = 1.0f;
    for (u32 i = 0; i < 240; ++i) {
        jelly.step(world, kDt);
        lowest = min(lowest, jelly.volume() / jelly.restVolume());
    }
    NT_EXPECT(lowest > 0.8f);
    NT_EXPECT_NEAR(jelly.volume() / jelly.restVolume(), 1.0f, 0.05f);
    NT_EXPECT_NEAR(jelly.bounds().min.y, 0.02f, 0.01f);
    // A ball lands on it and is held up.
    const BodyId ball = addBody(world, Shape::makeSphere(0.2f), Vec3{0, 1.2f, 0}, 0.5f);
    for (u32 i = 0; i < 180; ++i) {
        jelly.step(world, kDt);
        world.step(kDt);
        if (i % 20 == 19) NT_EXPECT(world.position(ball).y > 0.5f);
    }
    // From a closed mesh, with the mesh bound to the lattice.
    const geometry::Mesh sphere = geometry::makeUvSphere(0.5f).toMesh();
    Deformable blob;
    Array<SoftBinding> binding;
    NT_REQUIRE(makeSoftMesh(blob, sphere.positions, sphere.indices, 8, 1.0f, 1e-4f, &binding));
    NT_EXPECT_NEAR(blob.restVolume(), 0.5236f, 0.1f);
    NT_EXPECT_EQ(binding.size(), sphere.positions.size());
    Array<Vec3> deformed;
    deformed.resize(sphere.positions.size());
    deformMesh(blob, binding, deformed);
    for (u32 i = 0; i < deformed.size(); ++i) NT_EXPECT_NEAR(distance(deformed[i], sphere.positions[i]), 0.0f, 1e-4f);
}

// --- Debug drawing ----------------------------------------------------------------------------------------

NT_TEST(DebugDraw, DrawsShapesContactsAndJoints) {
    struct Counter : DebugDrawer {
        u32 lines = 0;
        Aabb box = Aabb::empty();
        void line(Vec3 a, Vec3 b, Vec4) override {
            ++lines;
            box.expand(a);
            box.expand(b);
        }
    };
    Counter shapes;
    drawShape(shapes, Shape::makeBox(Vec3{1, 2, 3}), Pose{Vec3{1, 0, 0}, {}}, Vec4{1, 1, 1, 1});
    NT_EXPECT_EQ(shapes.lines, 12u);
    NT_EXPECT_NEAR(shapes.box.max.x, 2.0f, 1e-5f);
    drawShape(shapes, Shape::makeCapsule(1, 0.5f), Pose{Vec3{0, 5, 0}, {}}, Vec4{1, 1, 1, 1});
    NT_EXPECT_NEAR(shapes.box.max.y, 6.5f, 1e-3f);
    World world;
    addGround(world);
    const BodyId box = addBody(world, Shape::makeBox(Vec3{0.5f, 0.5f, 0.5f}), Vec3{0, 0.5f, 0}, 1.0f);
    world.createJoint(JointDesc::coneTwist(BodyId{}, box, Vec3{0, 1, 0}, Vec3{0, 1, 0}, 0.5f, 0.5f, -0.5f, 0.5f));
    world.step(kDt);
    DebugDrawOptions options;
    options.joints = options.contacts = false;
    Counter plain, full;
    world.debugDraw(plain, options);
    NT_EXPECT_EQ(plain.lines, 24u);
    options = {};
    options.bounds = options.centers = options.velocities = true;
    world.debugDraw(full, options);
    NT_EXPECT(full.lines > 24u + 4u * 4u + 20u);
}
