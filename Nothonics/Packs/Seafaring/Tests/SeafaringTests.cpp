#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Seafaring/Captain.h>
#include <Nothonics/Packs/Seafaring/ShipModel.h>
#include <Nothonics/Physics/Destructible.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::seafaring;

NT_TEST(Seafaring, TheShipIsBuiltOfPartsThatHoldTogether) {
    ShipParts parts;
    ShipPlan plan;
    buildShip(parts, plan);
    NT_EXPECT_EQ(plan.skin.size(), parts.parts.size());
    u32 open = 0;
    for (u32 i = 0; i < parts.meshes.size(); ++i) {
        const bool closed = geometry::EditableMesh::fromMesh(*parts.meshes[i]).isClosed();
        const f32 volume = parts.meshes[i]->volume();
        if (!closed || volume <= 0.0f) {
            const Aabb box = parts.meshes[i]->bounds();
            NT_LOG_WARNING("Ship", "part %u: closed %u, volume %.4f, around %.2f %.2f %.2f", i, closed ? 1u : 0u, volume, (box.min.x + box.max.x) * 0.5f, (box.min.y + box.max.y) * 0.5f, (box.min.z + box.max.z) * 0.5f);
            ++open;
        }
    }
    NT_EXPECT_EQ(open, 0u);
    geometry::Fracture broken;
    const Stopwatch watch;
    NT_REQUIRE(geometry::assembleFracture(parts.parts, {}, 0.03f, broken));
    NT_LOG_INFO("Ship", "%u parts, %u bonds, %.2f s", broken.pieces.size(), broken.bonds.size(), watch.elapsed().seconds());
    // All of it in one piece
    Array<u32> group;
    for (u32 i = 0; i < broken.pieces.size(); ++i) group.push(i);
    const auto root = [&](u32 i) {
        while (group[i] != i) i = group[i];
        return i;
    };
    for (const geometry::FractureBond& bond : broken.bonds) group[root(bond.a)] = root(bond.b);
    u32 loose = 0;
    for (u32 i = 0; i < broken.pieces.size(); ++i) {
        if (root(i) == root(0)) continue;
        ++loose;
        NT_LOG_WARNING("Ship", "part %u is loose, at %.2f %.2f %.2f", i, broken.pieces[i].center.x, broken.pieces[i].center.y, broken.pieces[i].center.z);
    }
    NT_EXPECT_EQ(loose, 0u);
}

namespace {

// Two ships on a sea, without a picture
struct Sea {
    runtime::Engine engine;
    ShipKit kit;
    Ship ships[2];
    bool ready = false;

    explicit Sea(f32 waves, Vec3 wind) {
        if (!engine.initialize(nullptr) || !kit.make(engine)) return;
        runtime::WaterSurface water;
        water.sea.height = waves;
        water.look.size = 600.0f;
        water.depth = 40.0f;
        engine.world().create(runtime::LocalTransform{}, water);
        engine.forceFields().add(physics::ForceField::wind(wind, 0.0f));
        ready = true;
    }
    ~Sea() {
        for (Ship& ship : ships) ship.destroy();
    }
    template <typename F>
    void run(f32 seconds, F&& each) {
        constexpr f32 kStep = 1.0f / 60.0f;
        for (f32 t = 0.0f; t < seconds; t += kStep) {
            each(kStep);
            for (Ship& ship : ships) {
                if (ship.exists()) ship.step(kStep);
            }
            engine.update(1.0 / 60.0);
        }
    }
};

f32 upright(const Ship& ship) { return ship.place().rotation.rotate({0, 1, 0}).y; }
f32 speedOf(const Ship& ship) { return length(Vec3{ship.velocity().x, 0, ship.velocity().z}); }

} // namespace

NT_TEST(Seafaring, SailsBeforeTheWindAndTurns) {
    Sea sea(0.4f, {0, 0, -10}); // towards -z, where the ship looks
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, ShipColors::Pirate);
    f32 leans = 1.0f;
    const auto watch = [&](f32) { leans = min(leans, upright(ship)); };
    sea.run(8.0f, watch);
    const f32 drifting = speedOf(ship);
    ship.orders.set = 1.0f, ship.orders.trims = true;
    sea.run(25.0f, watch);
    const f32 sailing = speedOf(ship);
    NT_EXPECT(sailing > 3.0f && sailing > drifting * 2.0f);
    NT_EXPECT(ship.place().translation.z < -40.0f);
    NT_EXPECT_NEAR(ship.yaw(), 0.0f, 0.4f);
    // The wheel to the left: so goes the ship
    const f32 before = ship.yaw();
    ship.orders.wheel = 1.0f;
    sea.run(5.0f, watch);
    NT_EXPECT(ship.spin() > 0.02f && ship.yaw() - before > 0.1f);
    NT_EXPECT(leans > 0.8f);
    NT_REQUIRE(ship.vessel() != nullptr);
    NT_EXPECT(ship.vessel()->flooded() < 0.01f && ship.lost() == 0 && !ship.sunk());
}

NT_TEST(Seafaring, HolesAtTheWaterSinkIt) {
    Sea sea(0.3f, {0, 0, -4});
    NT_REQUIRE(sea.ready);
    Ship& pirate = sea.ships[0];
    Ship& navy = sea.ships[1];
    pirate.create(sea.engine, sea.kit, {}, 0.0f, ShipColors::Pirate);
    navy.create(sea.engine, sea.kit, {35.0f, 0, 0}, 0.0f, ShipColors::Navy);
    sea.run(3.0f, [](f32) {});
    u32 fired = 0;
    f32 lowest = navy.place().translation.y, seconds = 0.0f, sunkAt = 0.0f, listed = 0.0f;
    // The guns of its right side, low, until enough of them have hit
    for (; seconds < 100.0f && sunkAt == 0.0f; seconds += 1.0f) {
        sea.run(1.0f, [&](f32) {
            for (u32 g = 0; g < kGuns && fired < 24; ++g) {
                if (sea.kit.plan.guns[g].side < 0.0f || !pirate.ready(g)) continue;
                pirate.aim(g, navy.toWorld({-2.0f, 0.1f, static_cast<f32>(g % 4) * 2.0f - 3.0f}), navy.velocity());
                fired += pirate.fire(g);
            }
        });
        lowest = min(lowest, navy.place().translation.y);
        listed = max(listed, navy.vessel() ? navy.vessel()->flooded() : 0.0f);
        if (navy.sunk()) sunkAt = seconds;
    }
    NT_LOG_INFO("Ship", "%u shots, %u parts lost, sunk after %.0f s", fired, navy.lost(), static_cast<f64>(sunkAt));
    NT_EXPECT(navy.lost() > 4);
    NT_EXPECT(listed > 0.5f);
    NT_EXPECT(sunkAt > 10.0f); // it takes its time
    sea.run(12.0f, [](f32) {});
    NT_EXPECT(navy.place().translation.y < -6.0f);
    NT_EXPECT(pirate.lost() == 0 && !pirate.sunk());
    NT_EXPECT(pirate.place().translation.y > -1.5f);
}

NT_TEST(Seafaring, TheCaptainKeepsOffTheShoal) {
    const Vec3 wind{0, 0, -9};
    Sea sea(0.3f, wind);
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, ShipColors::Navy);
    Captain captain;
    captain.shoals.push({{0, -90.0f}, 50.0f}); // straight ahead, before the wind
    captain.home = {0, -200.0f};
    f32 nearest = 1e9f;
    sea.run(60.0f, [&](f32 dt) {
        captain.command(ship, nullptr, wind, dt);
        const Vec3 at = ship.place().translation;
        nearest = min(nearest, length(Vec2{at.x, at.z + 90.0f}));
    });
    NT_LOG_INFO("Ship", "Never nearer than %.0f m", static_cast<f64>(nearest));
    NT_EXPECT(nearest > 45.0f);
    NT_EXPECT(length(ship.place().translation) > 30.0f);
}
