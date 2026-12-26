// Ships that lose their planks, what is shot at them, and people in the water.

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using physics::Shape;

namespace {

struct Harbor {
    Engine engine;
    ecs::World* world = nullptr;
    ecs::EventCursor<ShotEvent> heard;
    u32 struck = 0, tore = 0, splashes = 0, skipped = 0, over = 0, parts = 0;
    ShotEvent last;

    Harbor() {
        if (engine.initialize(nullptr)) world = &engine.world();
    }
    Entity sea(f32 depth = 50.0f) {
        WaterSurface water;
        water.sea.height = 0.0f;
        water.look.size = 400.0f;
        water.depth = depth;
        return world->create(LocalTransform{}, water);
    }
    void run(f32 seconds) {
        for (f32 t = 0.0f; t < seconds; t += 1.0f / 60.0f) {
            engine.update(1.0 / 60.0);
            world->read(heard, [&](const ShotEvent& e) {
                struck += e.kind == ShotEvent::Kind::Struck, tore += e.kind == ShotEvent::Kind::Tore, splashes += e.kind == ShotEvent::Kind::Splash, skipped += e.kind == ShotEvent::Kind::Skipped, over += e.kind == ShotEvent::Kind::Over;
                parts += e.parts;
                if (e.kind != ShotEvent::Kind::Over) last = e;
            });
        }
    }
};

// A box of planks, 4 m wide, 3 m high and 12 m long, open inside
struct Barge {
    Array<geometry::Mesh> meshes;
    Array<geometry::FracturePart> parts;
    Array<f32> skin;
    BreakableModel model;
    physics::VesselDesc vessel;

    bool build() {
        constexpr f32 kThick = 0.2f;
        meshes.reserve(200);
        const auto add = [&](Vec3 at, Vec3 size) {
            meshes.push(geometry::makeCube(size).toMesh());
            parts.push({&meshes.back(), Mat4::translation(at)});
            skin.push(kThick);
        };
        constexpr f32 kSides[] = {-1.0f, 1.0f};
        for (u32 k = 0; k < 6; ++k) {
            const f32 z = -5.0f + 2.0f * static_cast<f32>(k);
            for (const f32 x : kSides) {
                for (u32 row = 0; row < 6; ++row) add({x * 1.9f, -1.05f + 0.5f * static_cast<f32>(row), z}, {kThick, 0.5f, 2.0f});
            }
            add({0, -1.4f, z}, {4.0f, kThick, 2.0f}), add({0, 1.8f, z}, {4.0f, kThick, 2.0f});
        }
        for (const f32 z : kSides) add({0, 0.2f, z * 5.9f}, {3.6f, 3.0f, kThick});
        physics::makeFloatCells(geometry::makeCube({4, 3, 12}).toMesh(), 3, 8, vessel.cells);
        physics::divideHolds(vessel.cells, 2);
        for (physics::FloatCell& cell : vessel.cells) cell.bottom.y += 0.1f;
        vessel.waterline = 0.0f;
        vessel.ballast = {0, -1.2f, 0};
        return model.build(nullptr, parts, {}, 0.01f, {});
    }
    Entity launch(ecs::World& world, Vec3 at) {
        Breakable hull;
        hull.model = &model;
        hull.desc.density = 600.0f;
        hull.desc.toughness = 40000.0f;
        return world.create(LocalTransform{Transform::fromTranslation(at)}, hull, SailingVessel{&vessel, &skin});
    }
};

} // namespace

NT_TEST(Sea, ACannonballKnocksPlanksOutAndTheShipGoesDown) {
    Harbor h;
    Barge barge;
    NT_REQUIRE(h.world && barge.build());
    h.sea();
    const Entity ship = barge.launch(*h.world, {0, 0.2f, 0});
    h.run(3.0f);
    physics::Vessel* const vessel = h.engine.vesselOf(ship);
    NT_REQUIRE(vessel);
    NT_EXPECT_NEAR(h.world->get<LocalTransform>(ship)->value.translation.y, 0.0f, 0.05f);
    NT_EXPECT_EQ(vessel->holes().size(), 0u);

    // At the waterline from the side
    Vec3 way;
    NT_REQUIRE(Shots::aimAt({40, 3, -3}, {2, -0.1f, -3}, 80.0f, way));
    h.engine.shots().fire({.from = {40, 3, -3}, .velocity = way * 80.0f, .pieces = 2});
    h.run(1.0f);
    NT_EXPECT(h.struck >= 1 && h.last.entity == ship);
    NT_EXPECT(h.parts >= 2);
    NT_REQUIRE(vessel->holes().size() >= 1);
    f32 open = 0.0f;
    for (const physics::VesselHole& hole : vessel->holes()) open += hole.area;
    NT_EXPECT(open > 1.5f); // planks of 1 m^2
    NT_EXPECT_NEAR(vessel->holes()[0].at.x, 1.9f, 0.1f);
    NT_EXPECT_NEAR(vessel->holes()[0].at.z, -3.0f, 1.1f);
    h.run(5.0f);
    NT_EXPECT(vessel->flooded() > 0.05f);
    // The planks swim
    const physics::Destructible& parts = *h.engine.destructibleOf(ship);
    NT_REQUIRE(parts.groupCount() > 1);
    NT_EXPECT(h.engine.physics().position(parts.group(0).body).y > -2.0f);
    h.run(60.0f);
    NT_EXPECT(h.world->get<LocalTransform>(ship)->value.translation.y < -3.0f);
    // The planks that were blown out of it still swim
    u32 swims = 0;
    for (u32 g = 1; g < parts.groupCount(); ++g) swims += abs(h.engine.physics().body(parts.group(g).body).centerOfMass().y) < 0.4f;
    NT_EXPECT(swims >= 1);
    // What is made anew is whole again
    h.world->destroyRecursive(ship);
    const Entity next = barge.launch(*h.world, {0, 0.2f, 20});
    h.run(2.0f);
    NT_REQUIRE(h.engine.vesselOf(next));
    NT_EXPECT_NEAR(h.engine.vesselOf(next)->flooded(), 0.0f, 1e-6f);
}

NT_TEST(Sea, ShotsFlySplashAndSkip) {
    Harbor h;
    NT_REQUIRE(h.world);
    h.sea();
    h.run(0.1f);
    // Down into the water, where landsAt says
    const Vec3 from{0, 6, 0}, velocity{0, 20, -40};
    Vec3 at;
    f32 seconds;
    NT_REQUIRE(Shots::landsAt(from, velocity, 0.0008f, 0.0f, at, seconds));
    h.engine.shots().fire({.from = from, .velocity = velocity});
    h.run(seconds + 0.2f);
    NT_EXPECT_EQ(h.splashes, 1u);
    NT_EXPECT_NEAR(length(h.last.at - at), 0.0f, 0.7f);
    // Flat over the water
    h.engine.shots().fire({.from = {0, 1, 0}, .velocity = {90, 0, 0}});
    h.run(4.0f);
    NT_EXPECT(h.skipped >= 1);
    NT_EXPECT_EQ(h.splashes, 2u);
    h.run(9.0f);
    NT_EXPECT_EQ(h.over, 2u);
    NT_EXPECT_EQ(h.engine.shots().count(), 0u);
}

NT_TEST(Sea, ShotsTearSails) {
    Harbor h;
    NT_REQUIRE(h.world);
    physics::Deformable sail;
    physics::makeClothGrid(sail, 9, 9, 0.5f, 0.4f, physics::Pose{{-2, 6, -10}, {}});
    for (u32 i = 0; i < 9; ++i) sail.pin(i), sail.pin(72 + i);
    SoftBody cloth;
    cloth.body = &sail;
    cloth.tears = true;
    const Entity entity = h.world->create(LocalTransform{}, move(cloth));
    h.run(0.1f);
    const usize before = sail.triangles().size();
    h.engine.shots().fire({.from = {0, 4, 0}, .velocity = {0, 0, -60}});
    h.run(0.5f);
    NT_EXPECT_EQ(h.tore, 1u);
    NT_EXPECT(h.last.entity == entity);
    NT_EXPECT(sail.triangles().size() < before);
    h.world->destroy(entity);
    h.run(0.1f);
}

NT_TEST(Sea, WhoFallsInSwimsAndWalksOut) {
    Harbor h;
    NT_REQUIRE(h.world);
    h.sea();
    // A beach that rises out of the water along +x
    h.world->create(LocalTransform{Transform{{20, -2.0f, 0}, Quat::fromAxisAngle({0, 0, 1}, 0.2f), Vec3{1.0f}}}, Collider{Shape::makeBox({15, 0.5f, 10}), {}, {}, false});
    Character swimmer;
    swimmer.swimsAt = 0.55f;
    const Entity who = h.world->create(LocalTransform{Transform::fromTranslation({0, 5, 0})}, swimmer);
    h.run(0.5f);
    NT_EXPECT(!h.world->get<Character>(who)->swimming);
    h.run(4.0f);
    NT_EXPECT(h.world->get<Character>(who)->swimming);
    NT_EXPECT_NEAR(h.world->get<LocalTransform>(who)->value.translation.y, -0.55f, 0.1f); // the head is out of the water
    h.world->getMut<Character>(who)->velocity = {2, 0, 0};
    h.run(17.0f);
    NT_EXPECT(!h.world->get<Character>(who)->swimming);
    NT_EXPECT(h.world->get<Character>(who)->grounded);
    NT_EXPECT(h.world->get<LocalTransform>(who)->value.translation.y > 0.5f);
}

NT_TEST(Sea, InsideOfAShipNobodySwimsUntilWaterComesIn) {
    Harbor h;
    Barge barge;
    NT_REQUIRE(h.world && barge.build());
    h.sea();
    DrySpace inside;
    inside.setHeights(-1.4f, 1.7f), inside.front = -5.8f, inside.back = 5.8f;
    for (auto& row : inside.half) {
        for (f32& half : row) half = 1.85f;
    }
    const Entity ship = barge.launch(*h.world, {0, 0.2f, 0});
    h.world->getMut<SailingVessel>(ship)->dry = &inside;
    Character sailor;
    sailor.swimsAt = 0.55f;
    const Entity who = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.1f, 0})}, sailor);
    h.run(3.0f);
    const auto deep = [&] { return h.world->get<LocalTransform>(who)->value.translation.y; };
    NT_EXPECT(!h.world->get<Character>(who)->swimming);
    NT_EXPECT(h.world->get<Character>(who)->grounded);
    NT_EXPECT(deep() < 0.0f); // on the floor, below the sea
    physics::Vessel* const vessel = h.engine.vesselOf(ship);
    NT_REQUIRE(vessel);
    NT_EXPECT(vessel->level() < -100.0f);
    // The camera stays in there too; on deck nothing of the ship holds it up.
    NT_EXPECT_NEAR(h.engine.cameraBlocked({0, 0.2f, 0}, {4, 0.2f, 0}, 0.1f, who), (1.8f - 0.1f) / 4.0f, 0.03f);
    NT_EXPECT_EQ(h.engine.cameraBlocked({0, 3.0f, 0}, {0, -3.0f, 0}, 0.1f, who), 1.0f);
    // Up to the knees: still nobody swims. Up to the neck: they do.
    for (u32 hold = 0; hold < vessel->holdCount(); ++hold) vessel->addWater(hold, vessel->room(hold) * 0.08f);
    h.run(0.2f);
    NT_EXPECT(vessel->level() > -3.0f && vessel->level() < deep());
    NT_EXPECT(!h.world->get<Character>(who)->swimming);
    for (u32 hold = 0; hold < vessel->holdCount(); ++hold) vessel->addWater(hold, vessel->room(hold) * 0.8f);
    h.run(0.5f);
    NT_EXPECT(vessel->level() > deep());
    NT_EXPECT(h.world->get<Character>(who)->swimming);
}
