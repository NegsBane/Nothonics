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
    ship.create(sea.engine, sea.kit, {}, 0.0f, pirateLook());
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
    pirate.create(sea.engine, sea.kit, {}, 0.0f, pirateLook());
    navy.create(sea.engine, sea.kit, {35.0f, 0, 0}, 0.0f, navyLook());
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
    ship.create(sea.engine, sea.kit, {}, 0.0f, navyLook());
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

NT_TEST(Seafaring, HolesArePatchedFromTheDeck) {
    Sea sea(0.2f, {0, 0, -3});
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, navyLook());
    sea.run(2.0f, [](f32) {});
    // Shots from beside it, into the waterline and into the rail above
    const Vec2 marks[] = {{0.05f, -3.0f}, {0.1f, -2.0f}, {0.05f, -1.0f}}; // height, place along it
    for (const Vec2 mark : marks) {
        runtime::ShotDesc shot;
        shot.from = ship.toWorld({9.0f, mark.x + 1.0f, mark.y});
        shot.velocity = normalize(ship.toWorld({2.7f, mark.x, mark.y}) - shot.from) * 90.0f;
        shot.radius = 0.1f, shot.mass = 6.0f, shot.pieces = 2, shot.reach = 0.7f, shot.impulse = 800.0f, shot.passes = 0.0f;
        shot.kind = ShipKit::kCannonball;
        sea.engine.shots().fire(shot);
        sea.run(0.5f, [](f32) {});
    }
    sea.run(5.0f, [](f32) {});
    const u32 lost = ship.lost();
    NT_REQUIRE(ship.vessel() != nullptr);
    const f32 water = ship.vessel()->flooded();
    NT_LOG_INFO("Ship", "%u lost, %u of them can be mended, %.3f flooded, %.3f m^3/s", lost, ship.damaged().size(), static_cast<f64>(water), static_cast<f64>(ship.vessel()->inflow()));
    NT_EXPECT(lost >= 3 && ship.damaged().size() >= 3);
    NT_EXPECT(ship.vessel()->inflow() > 0.003f && water > 0.0f);
    // From the bow nothing can be done, and from the other side not here: they have to walk there.
    NT_EXPECT(!ship.damage(ship.toWorld({0.0f, kForecastle, -9.0f})));
    const Ship::Damage across = ship.damage(ship.toWorld({-2.0f, kDeckHeight, -2.2f}));
    NT_EXPECT(!across || across.at.x < 0.3f);
    const auto feet = [&] {
        Vec3 to{2.1f, kDeckHeight, -2.2f};
        if (!ship.damaged().empty()) {
            const Aabb& box = sea.kit.plan.repairs[ship.damaged()[0]].box;
            to = {box.min.x + box.max.x < 0.0f ? -2.1f : 2.1f, kDeckHeight, clamp((box.min.z + box.max.z) * 0.5f, -5.0f, 2.0f)};
        }
        return ship.toWorld(to);
    };
    const Ship::Damage first = ship.damage(ship.toWorld({2.1f, kDeckHeight, -2.0f}));
    NT_REQUIRE(first);
    NT_EXPECT(first.leaks && first.at.x > 1.5f);
    u32 steps = 0;
    sea.run(1.0f + Ship::kMendTime * static_cast<f32>(lost + 2), [&](f32 dt) { steps += ship.mend(feet(), dt); });
    NT_LOG_INFO("Ship", "%u parts lost, %u patched, %u left, %u steps", lost, ship.patched(), ship.lost(), steps);
    NT_EXPECT(ship.patched() == lost && ship.lost() == 0);
    NT_EXPECT(ship.vessel()->inflow() < 0.003f);
    const f32 most = ship.vessel()->flooded();
    sea.run(10.0f, [](f32) {});
    NT_LOG_INFO("Ship", "flooded %.4f, then %.4f; %.4f m^3/s", static_cast<f64>(most), static_cast<f64>(ship.vessel()->flooded()), static_cast<f64>(ship.vessel()->inflow()));
    NT_EXPECT(ship.vessel()->flooded() < most || most < 0.001f); // the crew pumps
    NT_EXPECT(!ship.sunk() && ship.lost() + ship.patched() == lost);
}

NT_TEST(Seafaring, LooksAreForEveryList) {
    for (u32 i = 0; i < figureNames().size(); ++i) {
        const Stopwatch watch;
        const geometry::Mesh mesh = sculptFigure(static_cast<Figure>(i));
        NT_LOG_INFO("Ship", "%s: %u triangles, %.2f s", figureNames()[i], mesh.indices.size() / 3, watch.elapsed().seconds());
        if (static_cast<Figure>(i) == Figure::None) {
            NT_EXPECT(mesh.positions.empty());
            continue;
        }
        const Aabb box = mesh.bounds();
        NT_EXPECT(mesh.indices.size() > 3000 && mesh.volume() > 0.02f);
        NT_EXPECT(box.max.y < 0.85f && box.min.z < -0.45f && box.max.x < 0.75f);
    }
    // Paint for the sides repeats along the ship
    asset::Image boards;
    boards.width = boards.height = 4;
    boards.pixels.resize(64);
    for (u8& value : boards.pixels) value = 255;
    for (const SidePaint& paint : sidePaints()) {
        const asset::Image image = paintStripe(paint, boards, 256);
        NT_REQUIRE(image.width == 256 && image.height == 67);
        u32 jumps = 0;
        for (u32 y = 0; y < image.height; ++y) {
            const i32 a = image.at(255, y)[0], b = image.at(0, y)[0];
            jumps += abs(a - b) > 60;
        }
        NT_EXPECT(paint.pattern == Stripe::Checkers || jumps < 14);
    }
    for (u32 seed = 0; seed < 50; ++seed) {
        const ShipLook look = randomLook(seed);
        NT_EXPECT(look.wood < woodKinds().size() && look.paint < sidePaints().size() && look.sails < sailDesigns().size() && look.flag < flagDesigns().size());
        NT_EXPECT(look.cannons < cannonFinishes().size() && look.finish < figureFinishes().size() && look.figure < static_cast<u32>(Figure::None));
    }
}
