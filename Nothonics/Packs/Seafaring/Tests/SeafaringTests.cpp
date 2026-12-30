#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Packs/Seafaring/Captain.h>
#include <Nothonics/Packs/Seafaring/Sailors.h>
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
    packs::models::ModelLibrary library;
    ShipKit kit;
    Ship ships[2];
    bool ready = false;

    explicit Sea(f32 waves, Vec3 wind, u32 version = 0) { // 0: the ship without files
        if (!engine.initialize(nullptr)) return;
        if (version && !library.create(engine)) return;
        if (!kit.make(engine, version ? &library : nullptr, version)) return;
        for (u32 i = 0; i < 200 && !kit.update(); ++i) engine.assets().finishLoading(), engine.update(1.0 / 60.0);
        if (!kit.ready()) return;
        runtime::WaterSurface water;
        water.sea.height = waves;
        water.look.size = 4000.0f; // a ship that sails for minutes stays on it
        water.depth = 40.0f;
        engine.world().create(runtime::LocalTransform{}, water);
        engine.forceFields().add(physics::ForceField::wind(wind, 0.0f));
        ready = true;
    }
    ~Sea() {
        for (Ship& ship : ships) ship.destroy();
        library.clear();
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

namespace {

// Somebody who walks from place to place on a ship, in its space
struct Walker {
    Sea& sea;
    Ship& ship;
    f32 tall;
    runtime::Entity entity;
    bool alwaysAboard = true, everSwam = false;

    Walker(Sea& sea_, Ship& ship_, Vec3 at, f32 height) : sea(sea_), ship(ship_), tall(height) {
        runtime::Character character;
        character.desc.radius = 0.35f, character.desc.halfHeight = height * 0.5f - 0.35f;
        character.swimsAt = 0.45f;
        entity = sea.engine.world().create(runtime::LocalTransform{Transform::fromTranslation(ship.toWorld(at + Vec3{0, height * 0.5f + 0.05f, 0}))}, character);
    }
    ~Walker() { sea.engine.world().destroy(entity); }
    runtime::Character& character() { return *sea.engine.world().getMut<runtime::Character>(entity); }
    Vec3 middle() { return sea.engine.world().get<runtime::LocalTransform>(entity)->value.translation; }
    Vec3 feet() { return ship.toShip(middle() - Vec3{0, tall * 0.5f, 0}); }
    // False if it does not get there. y counts, too.
    bool walk(Vec3 to, f32 seconds = 6.0f, f32 speed = 1.6f) {
        bool there = false;
        for (f32 t = 0.0f; t < seconds && !there; t += 0.1f) {
            sea.run(0.09f, [&](f32) {
                const Vec3 way = to - feet();
                const f32 far = length(Vec2{way.x, way.z});
                const Vec3 wanted = far > 1e-3f ? ship.place().rotation.rotate(Vec3{way.x, 0, way.z} * (min(speed, far * 8.0f) / far)) : Vec3{};
                character().velocity = {wanted.x, 0, wanted.z};
                alwaysAboard = alwaysAboard && ship.aboard(middle() - Vec3{0, tall * 0.5f - 0.2f, 0});
                everSwam = everSwam || character().swimming;
            });
            const Vec3 off = feet() - to;
            there = length(Vec2{off.x, off.z}) < 0.15f && abs(off.y) < 0.4f;
        }
        character().velocity = {};
        if (!there) {
            const Vec3 at = feet();
            NT_LOG_WARNING("Ship", "%.1f m tall: stopped at %.2f %.2f %.2f on the way to %.2f %.2f %.2f", tall, at.x, at.y, at.z, to.x, to.y, to.z);
        }
        return there;
    }
    bool walk(Span<const Vec3> way) {
        for (const Vec3 to : way) {
            if (!walk(to)) return false;
        }
        return true;
    }
};

void logLost(Sea& sea, Ship& ship) {
    const physics::Destructible& thing = *sea.engine.destructibleOf(ship.entity);
    for (u32 i = 0; i < thing.data().pieces().size(); ++i) {
        const Vec3 at = thing.data().pieces()[i].center;
        if (thing.groupOf(i) != 0) NT_LOG_WARNING("Ship", "part %u is lost, from %.2f %.2f %.2f", i, at.x, at.y, at.z);
    }
}

// Through the door, around the cabin and out; down the stair, along the lower deck and up; and to the helm and down again
constexpr f32 kD = kDeckHeight, kL = kLowerDeck, kQ = kQuarterdeck;
constexpr Vec3 kCabinWay[] = {{0, kD, 3.4f}, {0, kD, 5.6f}, {-0.8f, kD, 6.4f}, {-0.7f, kD, 8.2f}, {0.2f, kD, 8.5f}, {0.55f, kD, 6.4f}, {1.4f, kD, 6.2f}, {0, kD, 5.6f}, {0, kD, 3.4f}};
constexpr Vec3 kLowerWay[] = {{1.2f, kD, 2.4f}, {1.2f, kD, -4.9f}, {0, kD, -5.0f}, {0, kL, -1.4f}, {0.75f, kL, -0.35f}, {0, kL, 0.8f}, {0, kL, 5.5f}, {0, kL, 0.8f}, {-0.75f, kL, -0.35f}, {-1.25f, kL, -2.0f}, {-1.1f, kL, -5.0f}, {-1.25f, kL, -2.0f}, {0, kL, -1.4f}, {0, kD, -5.0f}, {-1.2f, kD, -4.9f}, {-1.2f, kD, 1.0f}};
constexpr Vec3 kHelmWay[] = {{-1.95f, kD, 1.9f}, {-1.95f, kQ, 5.0f}, {0, kQ, 6.05f}, {1.95f, kQ, 5.0f}, {1.95f, kD, 1.9f}, {0.9f, kD, 2.6f}};

} // namespace

NT_TEST(Seafaring, PeopleWalkOnAllThreeLevels) {
    Sea sea(0.05f, {0, 0, -2});
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, navyLook());
    sea.run(4.0f, [](f32) {});
    NT_LOG_INFO("Ship", "%.1f t, lies at %.3f, upright %.4f", sea.engine.physics().body(ship.vessel()->body()).mass() * 0.001f, ship.place().translation.y, upright(ship));
    NT_EXPECT(abs(ship.place().translation.y) < 0.15f && upright(ship) > 0.998f);
    const f32 heights[] = {1.8f, 2.1f};
    for (const f32 tall : heights) {
        Walker walker(sea, ship, {0, kD, 3.0f}, tall);
        // The door is closed
        ship.orders.door = false;
        sea.run(1.5f, [](f32) {});
        NT_EXPECT(ship.door() == 0.0f && ship.nearDoor(ship.toWorld(walker.feet())));
        NT_EXPECT(!walker.walk({0, kD, 6.0f}, 3.0f));
        NT_EXPECT(walker.feet().z < kQuarterFront - 0.2f);
        ship.orders.door = true;
        sea.run(1.5f, [](f32) {});
        NT_EXPECT(ship.door() == 1.0f);
        NT_EXPECT(walker.walk(kCabinWay));
        NT_EXPECT(walker.walk(kHelmWay));
        NT_EXPECT(walker.walk(kLowerWay));
        NT_EXPECT(walker.alwaysAboard && !walker.everSwam);
        // Shut in: the wall and the door hold from inside, too
        NT_EXPECT(walker.walk(Vec3{-1.2f, kD, 2.4f}) && walker.walk(Vec3{0, kD, 3.4f}) && walker.walk(Vec3{0, kD, 5.9f}));
        ship.orders.door = false;
        sea.run(1.5f, [](f32) {});
        NT_EXPECT(!walker.walk({0, kD, 3.0f}, 3.0f) && walker.feet().z > kQuarterFront + 0.2f);
        ship.orders.door = true;
        sea.run(1.5f, [](f32) {});
        // The walls hold: against the hull below, at the end of the lower deck, and at the side of the cabin
        NT_EXPECT(!walker.walk({-3.5f, kD, 6.6f}, 3.0f) && walker.feet().x > -2.6f && walker.feet().y > kD - 0.1f);
    }
    Walker walker(sea, ship, {0, kL, 0.8f}, 1.8f);
    const Vec3 outside[] = {{3.5f, kL, 0.8f}, {-3.5f, kL, 0.8f}, {0, kL, 0.8f}, {0, kL, 9.0f}, {0, kL, 0.8f}, {0.9f, kL, -0.35f}, {1.2f, kL, -4.0f}, {0.6f, kL, -9.0f}};
    for (const Vec3 to : outside) {
        walker.walk(to, 4.0f);
        const Vec3 at = walker.feet();
        NT_EXPECT(at.y > kL - 0.1f && at.y < kL + 0.45f && abs(at.x) < 2.4f && abs(at.z) < kLowerEnd);
    }
    NT_EXPECT(walker.alwaysAboard && !walker.everSwam);
    NT_EXPECT(ship.lost() == 0);
    // Stations are free to stand at, and none is offered through a deck
    const f32 yard = kLowerDeck + 0.1f;
    for (u32 g = 0; g < kGuns; ++g) {
        const Vec3 at{sea.kit.plan.guns[g].at.x - sea.kit.plan.guns[g].side * 0.95f, kD, sea.kit.plan.guns[g].at.z + 0.78f};
        const Ship::Station station = ship.station(ship.toWorld(at));
        NT_EXPECT(station.kind == Ship::Station::Kind::Gun && station.gun == g);
        Walker gunner(sea, ship, at, 1.8f);
        sea.run(0.5f, [](f32) {});
        const f32 off = length(gunner.feet() - at);
        if (off >= 0.15f) NT_LOG_WARNING("Ship", "gun %u: %.2f m aside, at %.2f %.2f %.2f", g, off, gunner.feet().x, gunner.feet().y, gunner.feet().z);
        NT_EXPECT(off < 0.15f);
        NT_EXPECT(ship.station(ship.toWorld({at.x, yard, at.z})).kind == Ship::Station::Kind::None);
    }
    NT_EXPECT(ship.station(ship.toWorld({0, kD, 6.0f})).kind == Ship::Station::Kind::None);
}

NT_TEST(Seafaring, PeopleWalkInAShipThatSails) {
    const f32 waves[] = {0.4f, 0.8f};
    for (const f32 height : waves) {
        Sea sea(height, {0, 0, -10});
        NT_REQUIRE(sea.ready);
        Ship& ship = sea.ships[0];
        ship.create(sea.engine, sea.kit, {}, 0.0f, pirateLook());
        ship.orders.set = 1.0f, ship.orders.trims = true, ship.orders.door = true;
        sea.run(15.0f, [](f32) {});
        const f32 speed = speedOf(ship);
        Walker walker(sea, ship, {0, kD, 3.0f}, 1.8f);
        NT_EXPECT(walker.walk(kCabinWay));
        // It leans, and turns below them
        f32 way = 1.0f, leans = 1.0f;
        for (const Vec3 to : kLowerWay) {
            ship.orders.wheel = 0.6f * way, way = -way;
            NT_EXPECT(walker.walk(to));
            leans = min(leans, upright(ship));
        }
        ship.orders.wheel = 0.0f;
        NT_EXPECT(walker.walk(kHelmWay));
        NT_EXPECT(walker.walk(kLowerWay) && walker.walk(kCabinWay));
        NT_EXPECT(walker.alwaysAboard && !walker.everSwam);
        NT_LOG_INFO("Ship", "Waves of %.1f m: %.1f m/s, then %.1f, leans to %.0f degrees", height, speed, speedOf(ship), acos(leans) * 180.0f / kPi);
        logLost(sea, ship);
        NT_EXPECT(speed > 2.5f && speedOf(ship) > 1.0f && ship.lost() == 0);
    }
}

#if !NT_PLATFORM_WEB // there are no files on the Web
NT_TEST(Seafaring, ShipsOfTheLibraryAreAsGood) {
    for (u32 version = 1; version <= ShipKit::kVersions; ++version) {
        const Stopwatch watch;
        Sea sea(0.6f, {0, 0, -10}, version);
        NT_REQUIRE(sea.ready && sea.kit.shape() != nullptr);
        const f64 seconds = watch.elapsed().seconds();
        // Nothing is loose
        const auto& data = sea.kit.hull().data();
        Array<u32> group;
        for (u32 i = 0; i < data.pieces().size(); ++i) group.push(i);
        const auto root = [&](u32 i) {
            while (group[i] != i) i = group[i];
            return i;
        };
        for (const auto& bond : data.bonds()) group[root(bond.a)] = root(bond.b);
        u32 loose = 0;
        for (u32 i = 0; i < data.pieces().size(); ++i) {
            if (root(i) == root(0)) continue;
            ++loose;
            NT_LOG_WARNING("Ship", "%u: part %u is loose", version, i);
        }
        NT_EXPECT_EQ(loose, 0u);
        Ship& ship = sea.ships[0];
        ship.create(sea.engine, sea.kit, {}, 0.0f, randomLook(version));
        ship.orders.door = true;
        sea.run(4.0f, [](f32) {});
        NT_LOG_INFO("Ship", "%u: ready after %.1f s, %u parts, %u bonds, %.1f t, lies at %.3f", version, seconds, static_cast<u32>(data.pieces().size()), static_cast<u32>(data.bonds().size()), sea.engine.physics().body(ship.vessel()->body()).mass() * 0.001f, ship.place().translation.y);
        NT_EXPECT(abs(ship.place().translation.y) < 0.6f && upright(ship) > 0.9f);
        const f32 heights[] = {1.8f, 2.1f};
        for (const f32 tall : heights) {
            Walker walker(sea, ship, {0, kD, 3.0f}, tall);
            if (tall > 2.0f) ship.orders.set = 1.0f, ship.orders.trims = true;
            NT_EXPECT(walker.walk(kCabinWay));
            NT_EXPECT(walker.walk(kHelmWay));
            NT_EXPECT(walker.walk(kLowerWay));
            NT_EXPECT(walker.alwaysAboard && !walker.everSwam);
        }
        logLost(sea, ship);
        NT_EXPECT(ship.lost() == 0 && !ship.sunk() && speedOf(ship) > 1.0f);
    }
}
#endif

NT_TEST(Seafaring, TheHoldAndTheCabinAreDry) {
    Sea sea(0.3f, {0, 0, -4});
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, navyLook());
    ship.orders.door = true;
    Walker below(sea, ship, {0, kL, 2.0f}, 1.8f), inside(sea, ship, {0, kD, 5.6f}, 1.8f), above(sea, ship, {1.2f, kD, -1.0f}, 1.8f);
    bool swam = false;
    sea.run(6.0f, [&](f32) { swam = swam || below.character().swimming || inside.character().swimming || above.character().swimming; });
    NT_EXPECT(!swam);
    const physics::ForceFields& fields = sea.engine.forceFields();
    NT_EXPECT(fields.dryAt(below.middle()) && fields.dryAt(inside.middle()) && !fields.dryAt(above.middle()));
    const auto dry = [&](Vec3 at) { return fields.dryAt(ship.toWorld(at)); };
    // The middle of a body and the camera's pivot, just inside the door and just in front of it
    NT_EXPECT(dry({0, 2.2f, 4.9f}) && dry({0, 2.8f, 4.9f}) && !dry({0, 2.2f, 4.1f}) && !dry({0, 2.8f, 4.1f}));
    NT_EXPECT(!dry({0, 2.2f, -4.4f}) && !dry({0, 1.6f, 0.0f}) && !dry({0, kQ + 0.9f, 6.0f}));
    NT_EXPECT(dry({0, 0.0f, -5.5f}) && dry({0, 0.55f, 5.5f}) && dry({2.0f, 0.55f, 0.0f}) && dry({0, -1.4f, 0.0f}));
    NT_EXPECT(!dry({3.3f, 0.0f, 0.0f}) && !dry({0, -2.0f, 0.0f}) && !dry({0, 0.0f, 10.0f}));
    // What is dry lies within the planks; the keel, which rises at both ends, is too deep to matter
    const DrySpace& space = sea.kit.plan.dry;
    f32 most = -1.0f;
    for (f32 y = -0.9f; y < kQ - 0.1f; y += 0.13f) {
        for (f32 z = space.front; z < space.back; z += 0.37f) most = max(most, space.halfAt(y, z) - hullWidth(y, z));
    }
    NT_EXPECT(most <= 0.0f);
    // The walls hold the camera
    NT_EXPECT(sea.engine.cameraBlocked(ship.toWorld({0, 2.8f, 6.2f}), ship.toWorld({6.0f, 2.9f, 6.2f}), 0.2f, inside.entity) < 1.0f);
    NT_EXPECT(sea.engine.cameraBlocked(ship.toWorld({0, 0.55f, 2.0f}), ship.toWorld({6.0f, 0.6f, 2.0f}), 0.2f, below.entity) < 1.0f);
    // Somebody beside the ship is not aboard, however low
    NT_EXPECT(!ship.aboard(ship.toWorld({3.4f, -0.6f, 0.0f})) && !ship.aboard(ship.toWorld({0, -2.2f, 0.0f})) && ship.aboard(ship.toWorld({0, kL + 0.2f, 3.0f})));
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

// The people of the sea in words, for the Wardrobe of the Models pack: coats for the captain and the officer, and a scarf
// around the head of the deckhand, who needs nothing besides.
NT_TEST(Seafaring, SailorsAreDressedByTheirWords) {
    const auto wears = [](const Array<String>& outfit, StringView part) {
        for (const String& name : outfit) {
            if (name.view().startsWith(part)) return true;
        }
        return false;
    };
    for (u32 luck = 1; luck < 12; ++luck) {
        NT_EXPECT(wears(packs::models::outfitOf(sailorLook(Sailor::Pirate), luck), "People/CoatM_") && wears(packs::models::outfitOf(sailorLook(Sailor::Pirate), luck), "People/BeardFull_"));
        NT_EXPECT(wears(packs::models::outfitOf(sailorLook(Sailor::Officer), luck), "People/CoatM_"));
        const Array<String> hand = packs::models::outfitOf(sailorLook(Sailor::Deckhand), luck);
        NT_EXPECT(wears(hand, "People/Scarf_") && !wears(hand, "People/CoatM_") && !wears(hand, "People/Boots_"));
    }
    NT_EXPECT(sailorLook(Sailor::Pirate).main != sailorLook(Sailor::Officer).main);
}
