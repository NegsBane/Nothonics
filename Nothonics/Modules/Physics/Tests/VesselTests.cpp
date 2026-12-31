// Ships: how they float, sail, turn, take on water and sink.
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Physics/Vessel.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {
constexpr f32 kDt = 1.0f / 60.0f;

struct Sea {
    World world;
    ForceFields fields;
    BodyId body;
    VesselDesc desc;
    Optional<Vessel> ship;
    u32 water = 0, wind = 0;

    explicit Sea(f32 mass = 20000.0f) {
        water = fields.add(ForceField::water(0.0f));
        BodyDesc hull;
        hull.shape = Shape::makeBox({3, 1.5f, 10});
        hull.position = {0, 0.4f, 0};
        hull.mass = mass;
        body = world.createBody(hull);
        makeFloatCells(geometry::makeCube({6, 3, 20}).toMesh(), 4, 10, desc.cells);
        divideHolds(desc.cells, 3);
        desc.waterline = -0.5f;
        desc.ballast = {0, -1.0f, 0};
        desc.rudderAt = {0, -1, 10};
    }
    Vessel& start() { return ship.emplace(world, body, desc); }
    void run(f32 seconds) {
        for (f32 t = 0.0f; t < seconds; t += kDt) ship->step(fields, kDt), fields.apply(world, kDt), world.step(kDt);
    }
    f32 heading() const {
        const Vec3 ahead = world.rotation(body).rotate({0, 0, -1});
        return atan2(-ahead.x, -ahead.z);
    }
    f32 upright() const { return world.rotation(body).rotate({0, 1, 0}).y; }
};
} // namespace

NT_TEST(Vessel, CellsHaveTheVolumeOfTheHull) {
    Array<FloatCell> cells;
    makeFloatCells(geometry::makeIcoSphere(2.0f, 3).toMesh(), 6, 6, cells);
    f32 volume = 0.0f, high = 0.0f;
    for (const FloatCell& cell : cells) volume += cell.area * cell.height, high += cell.area * cell.height * (cell.bottom.y + cell.height * 0.5f);
    NT_EXPECT_NEAR(volume, 4.0f / 3.0f * kPi * 8.0f, 1.5f);
    NT_EXPECT_NEAR(high / volume, 0.0f, 0.02f);
    divideHolds(cells, 2);
    u32 first = 0;
    for (const FloatCell& cell : cells) first += cell.hold == 0;
    NT_EXPECT_EQ(first * 2, cells.size());
}

NT_TEST(Vessel, SwimsAtItsWaterlineWhateverItWeighs) {
    const f32 masses[] = {5000.0f, 80000.0f};
    for (const f32 mass : masses) {
        Sea sea(mass);
        sea.start();
        sea.world.applyAngularImpulse(sea.body, {0, 0, mass * 6.0f}); // a push to the side
        sea.run(25.0f);
        NT_EXPECT_NEAR(sea.world.position(sea.body).y, 0.5f, 0.04f);
        NT_EXPECT(sea.upright() > 0.999f);
        NT_EXPECT_NEAR(sea.ship->flooded(), 0.0f, 1e-6f);
    }
}

NT_TEST(Vessel, SailsWithTheWindAndObeysTheRudder) {
    Sea sea;
    sea.wind = sea.fields.add(ForceField::wind({0, 0, -9}));
    sea.desc.sails.push({.center = {0, 8, 0}, .area = 200.0f});
    sea.desc.windPower = 3.0f;
    Vessel& ship = sea.start();
    ship.sails[0].set = 0.0f;
    sea.run(5.0f);
    NT_EXPECT(ship.speed() < 0.1f);
    ship.sails[0].set = 1.0f;
    sea.run(40.0f);
    const f32 full = ship.speed();
    NT_EXPECT(full > 3.0f && full < 9.0f);
    NT_EXPECT_NEAR(sea.heading(), 0.0f, 0.02f);
    NT_EXPECT_NEAR(ship.trim(), 1.0f, 0.01f);
    ship.rudder = 1.0f;
    sea.run(4.0f);
    NT_EXPECT(sea.heading() > 0.15f); // to the left
    NT_EXPECT(sea.upright() > 0.9f);
    ship.rudder = 0.0f;
    ship.sails[0].set = 0.0f;
    sea.run(40.0f);
    NT_EXPECT(abs(ship.speed()) < 0.6f * full);
}

NT_TEST(Vessel, YardsMustFitTheWind) {
    // The wind comes from the right side
    f32 speeds[3];
    const f32 angles[] = {0.0f, 0.75f, -0.75f};
    for (u32 i = 0; i < 3; ++i) {
        Sea sea;
        sea.fields.add(ForceField::wind({-9, 0, 0}));
        sea.desc.sails.push({.center = {0, 8, 0}, .area = 200.0f});
        sea.desc.windPower = 3.0f;
        Vessel& ship = sea.start();
        ship.sails[0].angle = angles[i];
        sea.run(12.0f);
        speeds[i] = ship.speed();
        if (i == 1) {
            NT_EXPECT_NEAR(ship.bestAngle(0), 0.75f, 0.35f);
            NT_EXPECT(ship.trim() > 0.8f);
        } else {
            NT_EXPECT(ship.trim() < 0.3f);
        }
    }
    NT_EXPECT(speeds[1] > 1.0f);
    NT_EXPECT(abs(speeds[0]) < 0.4f * speeds[1]);
    NT_EXPECT(speeds[2] < 0.0f); // the sails are aback
}

NT_TEST(Vessel, AHoleBelowTheWaterlineSinksIt) {
    Sea sea;
    const f32 along[] = {-6.0f, 0.0f, 6.0f};
    for (const f32 z : along) sea.desc.hatches.push({{0, 1.5f, z}, 0.6f}); // through which the last of it fills
    Vessel& ship = sea.start();
    sea.run(3.0f);
    ship.addHole({3, -1.0f, -8}, 0.25f); // in the bow, right
    sea.run(6.0f);
    const f32 inflow = ship.inflow();
    // Torricelli: half a meter to a meter below the surface
    NT_EXPECT(inflow > 0.3f && inflow < 0.9f);
    NT_EXPECT(ship.water(0) > 2.0f && ship.water(0) > 4.0f * ship.water(2));
    const f32 before = sea.world.position(sea.body).y;
    sea.run(40.0f);
    NT_EXPECT(sea.world.position(sea.body).y < before - 0.1f); // it lies deeper
    const Vec3 ahead = sea.world.rotation(sea.body).rotate({0, 0, -1});
    NT_EXPECT(ahead.y < -0.01f); // with the bow down
    NT_EXPECT(!ship.sunk());
    BodyDesc ground;
    ground.type = BodyType::Static;
    ground.shape = Shape::makeBox({100, 1, 100});
    ground.position = {0, -21, 0};
    sea.world.createBody(ground);
    for (u32 i = 0; i < 60 && !ship.sunk(); ++i) sea.run(10.0f);
    NT_EXPECT(ship.sunk());
    sea.run(40.0f);
    NT_EXPECT(sea.world.position(sea.body).y < -14.0f);          // on the ground
    NT_EXPECT(length(sea.world.velocity(sea.body)) < 0.3f);
}

NT_TEST(Vessel, AHoleIsClosedAndThePumpsWork) {
    Sea sea;
    Vessel& ship = sea.start();
    ship.addHole({3, -1.0f, 2}, 0.1f), ship.addHole({3, -1.0f, 2.3f}, 0.1f), ship.addHole({-3, -1.0f, -6}, 0.05f);
    NT_EXPECT_EQ(ship.holes().size(), 2u); // those near each other are one
    sea.run(5.0f);
    const f32 leaks = ship.inflow();
    NT_EXPECT_NEAR(ship.closeHole({3, -1.0f, 2.1f}, 0.1f), 0.1f, 1e-5f);
    NT_EXPECT_EQ(ship.holes().size(), 2u); // half of it
    NT_EXPECT_NEAR(ship.closeHole({3, -1.0f, 2.1f}, 0.3f), 0.1f, 1e-5f); // no more than there is
    NT_EXPECT_NEAR(ship.closeHole({0, 0, 9}, 0.3f), 0.0f, 1e-6f);        // too far away
    sea.run(1.0f);
    NT_EXPECT(ship.inflow() > 0.0f && ship.inflow() < 0.5f * leaks);
    ship.closeHole({-3, -1.0f, -6}, 1.0f);
    NT_EXPECT(ship.holes().empty());
    sea.run(1.0f);
    NT_EXPECT_NEAR(ship.inflow(), 0.0f, 1e-6f);
    const f32 water = ship.flooded();
    ship.pump = 0.5f;
    sea.run(4.0f);
    NT_EXPECT(water > 0.0f && ship.flooded() < water);
}

NT_TEST(Vessel, WavesReachAHoleAboveTheWaterline) {
    f32 water[2];
    for (u32 run = 0; run < 2; ++run) {
        Sea sea;
        // Short steep ones, that the ship does not follow
        if (run == 1) sea.fields.at(sea.water).waves[0] = {.direction = {1, 0}, .height = 0.6f, .length = 7.0f};
        Vessel& ship = sea.start();
        ship.addHole({3, -0.1f, 0}, 0.3f); // 0.4 m above it
        sea.run(30.0f);
        water[run] = ship.water(1);
        NT_EXPECT(sea.upright() > 0.9f);
    }
    NT_EXPECT_NEAR(water[0], 0.0f, 1e-3f);
    NT_EXPECT(water[1] > 0.5f);
}

// People have to stand on a small boat: she goes up and down with the waves, but leans less with their slopes
NT_TEST(Vessel, ASteadyOneLeansLessInTheSameWaves) {
    f32 leans[2]{}, rises[2]{};
    for (u32 i = 0; i < 2; ++i) {
        Sea sea;
        sea.fields.at(sea.water).waves[0] = {.direction = {1, 0}, .height = 0.5f, .length = 16.0f};
        sea.desc.steady = i ? 0.8f : 0.0f;
        sea.start();
        sea.run(5.0f);
        f32 low = 1e9f, high = -1e9f;
        for (f32 t = 0.0f; t < 20.0f; t += 0.1f) {
            sea.run(0.1f);
            leans[i] = max(leans[i], acos(min(sea.upright(), 1.0f)));
            low = min(low, sea.world.position(sea.body).y), high = max(high, sea.world.position(sea.body).y);
        }
        rises[i] = high - low;
    }
    NT_EXPECT(leans[0] > 0.02f && leans[1] < leans[0] * 0.6f);
    NT_EXPECT(rises[1] > rises[0] * 0.5f);
}

NT_TEST(Vessel, OrdinaryThingsStillFloatBesideIt) {
    Sea sea;
    sea.start();
    BodyDesc crate;
    crate.shape = Shape::makeBox({0.5f, 0.5f, 0.5f});
    crate.mass = 400.0f;
    crate.position = {8, 1, 0};
    const BodyId id = sea.world.createBody(crate);
    sea.run(10.0f);
    NT_EXPECT_NEAR(sea.world.position(id).y, 0.1f, 0.05f);
}

NT_TEST(Deformable, TearsAndTheWindGoesThrough) {
    Deformable sail;
    makeClothGrid(sail, 11, 11, 0.5f, 0.4f, Pose{{-2.5f, 5, 0}, {}});
    const u32 all = static_cast<u32>(sail.triangles().size());
    const u32 version = sail.version();
    NT_EXPECT_NEAR(sail.crossing({0.1f, 2.6f, 2}, {0.1f, 2.6f, -2}), 0.5f, 1e-3f);
    NT_EXPECT(sail.crossing({4, 2.6f, 2}, {4, 2.6f, -2}) > 1.0f);
    const u32 torn = sail.tear({0.1f, 2.6f, 0}, 0.8f);
    NT_EXPECT(torn >= 10 && torn < 30);
    NT_EXPECT_EQ(sail.triangles().size(), all - torn * 3);
    NT_EXPECT(sail.version() != version);
    NT_EXPECT(sail.crossing({0.1f, 2.6f, 2}, {0.1f, 2.6f, -2}) > 1.0f);
    NT_EXPECT_EQ(sail.tear({40, 0, 0}, 1.0f), 0u);
}

NT_TEST(Deformable, LimbsPushItAndStrutsKeepItOpen) {
    World world;
    Deformable cloth;
    makeClothGrid(cloth, 11, 11, 0.1f, 0.4f, Pose{{-0.5f, 2, 0}, {}});
    for (u32 c = 0; c < 11; ++c) cloth.pin(c);
    cloth.settings.damping = 2.0f;
    // An arm that comes from behind, goes forward and stays there
    RoundedCone arm{{-0.6f, 1.4f, -0.4f}, {0.6f, 1.4f, -0.4f}, 0.1f, 0.06f};
    for (u32 i = 0; i < 180; ++i) {
        const f32 z = min(-0.4f + static_cast<f32>(i) * 0.02f, 0.3f);
        arm.a.z = arm.b.z = z;
        cloth.setLimbs(Span<const RoundedCone>(&arm, 1));
        cloth.step(world, 1.0f / 60.0f);
    }
    for (const Vec3 p : cloth.positions()) {
        Vec3 q = p;
        NT_EXPECT(!pushOut(arm, 0.5f * cloth.settings.thickness, q));
        if (p.y < 1.42f && p.y > 1.38f) NT_EXPECT(p.z > 0.3f); // none is left behind it
    }

    Vec3 inside{0, 1.45f, 0.3f}, normal;
    f32 along = 0.0f;
    NT_EXPECT(pushOut(arm, 0.0f, inside, &normal, &along));
    NT_EXPECT_NEAR(along, 0.5f, 1e-3f);
    NT_EXPECT_NEAR(length(inside - Vec3{0, 1.4f, 0.3f}), 0.08f, 1e-4f);
    NT_EXPECT(normal.y > 0.99f);

    Deformable two;
    two.addParticle({0, 0, 0}, 0.0f), two.addParticle({0, -1.0f, 0}, 1.0f), two.addParticle({0, -0.95f, 0}, 1.0f);
    two.addDistance(0, 1), two.addStrut(1, 2, 0.5f), two.addStrut(0, 2, 0.1f);
    two.finish();
    for (u32 i = 0; i < 60; ++i) two.step(world, 1.0f / 60.0f);
    NT_EXPECT(two.length(1) > 0.49f);
    NT_EXPECT(two.length(2) > 0.4f); // may be longer
}
