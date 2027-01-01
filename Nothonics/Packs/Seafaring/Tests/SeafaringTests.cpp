#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Packs/Seafaring/Captain.h>
#include <Nothonics/Packs/Seafaring/Sailors.h>
#include <Nothonics/Packs/Seafaring/ShipModel.h>
#include <Nothonics/Packs/Seafaring/Voyage.h>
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

    explicit Sea(f32 waves, Vec3 wind, u32 version = 0, ShipKind kind = ShipKind::GreatShip) { // 0: the ship without files
        if (!engine.initialize(nullptr)) return;
        if (version && !library.create(engine)) return;
        if (!kit.make(engine, version ? &library : nullptr, max(version, 1u), kind)) return;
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
    // As those do who are after somebody: Ship::way says where to go next
    bool find(Vec3 to, f32 seconds = 30.0f, f32 speed = 2.2f) {
        for (f32 t = 0.0f; t < seconds; t += 0.05f) {
            sea.run(0.049f, [&](f32) {
                const Vec3 next = ship.toShip(ship.way(ship.toWorld(feet()), ship.toWorld(to))), way = next - feet();
                const f32 far = length(Vec2{way.x, way.z});
                const Vec3 wanted = far > 1e-3f ? ship.place().rotation.rotate(Vec3{way.x, 0, way.z} * (min(speed, far * 8.0f) / far)) : Vec3{};
                character().velocity = {wanted.x, 0, wanted.z};
                alwaysAboard = alwaysAboard && ship.aboard(middle() - Vec3{0, tall * 0.5f - 0.2f, 0});
                everSwam = everSwam || character().swimming;
            });
            const Vec3 off = feet() - to;
            if (length(Vec2{off.x, off.z}) < 0.2f && abs(off.y) < 0.5f) return character().velocity = {}, true;
        }
        const Vec3 at = feet();
        NT_LOG_WARNING("Ship", "%s, %.1f m tall: stopped at %.2f %.2f %.2f on the way to %.2f %.2f %.2f", shipName(ship.plan().kind), tall, at.x, at.y, at.z, to.x, to.y, to.z);
        return false;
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

// Somebody who comes aboard in the same moment as their body is made, as from the saddle: on her deck, and not in her way
NT_TEST(Seafaring, SomebodyMadeOnTheDeckDoesNotPushTheShip) {
    Sea sea(0.2f, {});
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, pirateLook());
    sea.run(1.0f, [](f32) {});
    runtime::Character body;
    const u32 land = body.desc.filter.group;
    const runtime::Entity who = sea.engine.world().create(runtime::LocalTransform{Transform::fromTranslation(ship.toWorld({0, kQuarterdeck + 0.3f, 6.0f}))}, body);
    f32 fastest = 0.0f;
    sea.run(3.0f, [&](f32) { fastest = max(fastest, speedOf(ship)); });
    NT_EXPECT(fastest < 1.0f && length(ship.place().translation) < 3.0f);
    // And they are of the land again when they leave it
    NT_EXPECT_EQ(sea.engine.world().get<runtime::Character>(who)->desc.filter.group, land);
}

// She runs onto a bank, the sails cannot push her over it, and the crew rows her off again
NT_TEST(Seafaring, AShipThatRunsAgroundIsRowedOff) {
    Sea sea(0.2f, {});
    NT_REQUIRE(sea.ready);
    runtime::Collider bank{physics::Shape::makeBox({30.0f, 6.0f, 12.0f}), {}, {}, false};
    sea.engine.world().create(runtime::LocalTransform{Transform::fromTranslation({0, -6.4f, -60.0f})}, bank);
    Voyage voyage;
    voyage.create(sea.engine, sea.kit, {0, 0.1f, 0}, 0.0f, pirateLook());
    voyage.wind = 14.0f;
    voyage.relieve(0, 7); // somebody is at the helm
    bool stuck = false;
    sea.run(60.0f, [&](f32 dt) { voyage.step(dt, {0, 1.0f}), stuck |= voyage.aground(); });
    const f32 ran = voyage.ship.place().translation.z;
    NT_EXPECT(stuck && ran < -20.0f);
    sea.run(50.0f, [&](f32 dt) { voyage.step(dt, {0, -1.0f}); });
    const f32 back = voyage.ship.place().translation.z;
    NT_LOG_INFO("Ship", "Aground at %.1f m, rowed back to %.1f m, %.1f m/s", ran, back, speedOf(voyage.ship));
    NT_EXPECT(back > ran + 20.0f && !voyage.aground() && speedOf(voyage.ship) < voyage.astern + 0.5f);
    voyage.destroy();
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

#if !NT_PLATFORM_WEB
namespace {
constexpr ShipKind kSmall[] = {ShipKind::FishingBoat, ShipKind::Cog, ShipKind::Unireme, ShipKind::Bireme};
constexpr Vec3 kCogStair[] = {{-2.0f, 1.25f, 2.1f}, {-2.0f, 3.57f, 5.2f}}; // to the castle: its foot and its top
}

// Each of the smaller vessels holds together, lies level, and has room for a party that steers, stands at its places and fights
NT_TEST(Seafaring, SmallerVesselsCarryAParty) {
    for (const ShipKind kind : kSmall) {
        for (u32 version = 1; version <= ShipKit::versions(kind); ++version) {
            const Stopwatch watch;
            Sea sea(0.3f, {0, 0, -6}, version, kind);
            NT_REQUIRE(sea.ready && sea.kit.shape() != nullptr && sea.kit.plan.kind == kind);
            const f64 seconds = watch.elapsed().seconds();
            const ShipPlan& plan = sea.kit.plan;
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
                const Vec3 at = data.pieces()[i].center;
                NT_LOG_WARNING("Ship", "%s %u: part %u is loose, at %.2f %.2f %.2f", shipName(kind), version, i, at.x, at.y, at.z);
            }
            NT_EXPECT_EQ(loose, 0u);
            NT_EXPECT(plan.posts.size() >= 6 && plan.boarding.size() >= 8 && !plan.rudders.empty() && plan.gunCount == 0 && plan.doorCount == (kind == ShipKind::Cog ? 2u : 0u));
            Ship& ship = sea.ships[0];
            ship.create(sea.engine, sea.kit, {}, 0.0f, vesselLook(kind, version));
            sea.run(5.0f, [](f32) {});
            const Vec3 nose = ship.place().rotation.rotate({0, 0, -1});
            NT_LOG_INFO("Ship", "%s %u: ready after %.1f s, %u parts, %u bonds, %.1f t, lies at %.3f, upright %.3f, bow %.3f", shipName(kind), version, seconds, static_cast<u32>(data.pieces().size()), static_cast<u32>(data.bonds().size()),
                sea.engine.physics().body(ship.vessel()->body()).mass() * 0.001f, ship.place().translation.y, upright(ship), nose.y);
            NT_EXPECT(abs(ship.place().translation.y) < 0.35f && upright(ship) > 0.98f && abs(nose.y) < 0.08f);
            const f32 heights[] = {1.8f, 2.1f};
            for (const f32 tall : heights) {
                // From where boarders come over the rail to every place of the crew, and to the helm
                Walker walker(sea, ship, plan.boarding[0], tall);
                if (tall > 2.0f) ship.orders.set = 1.0f, ship.orders.trims = true, ship.orders.row = plan.rowsAlways ? 1.0f : 0.0f;
                for (const Vec3 post : plan.posts) {
                    if (post.y < plan.deck + 1.0f) NT_EXPECT(walker.find(post));
                }
                if (kind == ShipKind::Cog) { // up its stair, and over to the place beside the helm
                    NT_EXPECT(walker.find(kCogStair[0]) && walker.walk(kCogStair[1]));
                    for (const Vec3 post : plan.posts) {
                        if (post.y > plan.deck + 1.0f) NT_EXPECT(walker.walk(post));
                    }
                }
                NT_EXPECT((kind == ShipKind::Cog ? walker.walk(plan.helmFeet) : walker.find(plan.helmFeet)) && ship.station(ship.toWorld(walker.feet())).kind == Ship::Station::Kind::Helm);
                NT_EXPECT(walker.alwaysAboard && !walker.everSwam);
                // Rails hold whoever is pushed against them, also while she rolls
                if (kind == ShipKind::Unireme || kind == ShipKind::Bireme) NT_EXPECT(walker.find(plan.posts[1]) && !walker.walk({9.0f, plan.deck, 2.0f}, 6.0f) && walker.alwaysAboard && !walker.everSwam);
                if (kind == ShipKind::Cog) {
                    NT_EXPECT(walker.walk(kCogStair[1]) && walker.walk(kCogStair[0]) && walker.find({1.6f, plan.deck, 0.0f}));
                    NT_EXPECT(!walker.walk({9.0f, plan.deck, 0.0f}, 3.0f) && walker.alwaysAboard && !walker.everSwam);
                }
            }
            for (const Vec3 at : plan.boarding) NT_EXPECT(ship.aboard(ship.toWorld(at + Vec3{0, 0.2f, 0})));
            // Somebody who swims beside her is not aboard, and she can be climbed where the deck is
            NT_EXPECT(!ship.aboard(ship.toWorld({plan.width(0.0f, 0.0f) + 0.5f, -1.0f, 0.0f})));
            NT_EXPECT(ship.aboard(ship.toWorld({plan.width(plan.deck, plan.climbBack) - plan.climbIn, plan.deck + 0.2f, plan.climbBack})));
            logLost(sea, ship);
            NT_EXPECT(ship.lost() == 0 && !ship.sunk() && ship.vessel()->flooded() < 0.05f);
        }
    }
}

// All decks are walked on: from the helm down to the lowest and up again, also while she sails, turns and leans; people of
// 2.1 m go upright along the middle, and two of them pass each other
NT_TEST(Seafaring, EveryDeckOfAVesselIsWalkedOn) {
    for (const ShipKind kind : kSmall) {
        if (kind == ShipKind::FishingBoat) continue;
        for (u32 version = 1; version <= ShipKit::versions(kind); ++version) {
            Sea sea(0.35f, {0, 0, -12}, version, kind);
            NT_REQUIRE(sea.ready);
            const ShipPlan& plan = sea.kit.plan;
            NT_EXPECT_EQ(plan.floors.size(), kind == ShipKind::Bireme ? 2u : 1u);
            NT_EXPECT_EQ(plan.ways.size(), plan.floors.size());
            Ship& ship = sea.ships[0];
            ship.create(sea.engine, sea.kit, {0, 0.1f, 0}, 0.0f, vesselLook(kind, version));
            sea.run(3.0f, [](f32) {});
            // How high and how wide it is along the middle
            const physics::World& physics = sea.engine.physics();
            for (u32 i = 0; i < plan.floors.size(); ++i) {
                f32 low = 9.0f, narrow = 9.0f, from = 1e9f, to = -1e9f;
                for (f32 z = plan.front; z < plan.back; z += 0.25f) {
                    bool free = abs(z - plan.masts[0].foot.z) > 0.7f;
                    for (const ShipPlan::Way& stair : plan.ways) free = free && (z < min(stair.top.z, stair.foot.z) - 0.6f || z > max(stair.top.z, stair.foot.z) + 0.6f || plan.deckOf(stair.top.y) > i + 1 || plan.deckOf(stair.foot.y) < i + 1);
                    const Vec3 feet{0.13f, plan.floors[i] + 0.12f, z}; // not between two boards
                    physics::RayHit hit;
                    const auto reach = [&](Vec3 at, Vec3 way) { return physics.raycast(ship.toWorld(at), ship.place().rotation.rotate(way), 8.0f, hit) ? hit.distance : 8.0f; };
                    // Where there is a floor at all, with room beside the middle
                    if (!free || reach(feet, {0, -1, 0}) > 0.4f || plan.width(plan.floors[i], z) < 1.5f) continue;
                    const f32 high = reach(feet, {0, 1, 0}) + 0.12f;
                    if (high > 3.0f || high < 0.2f) continue; // below an opening, outside, or in a wall
                    from = min(from, z), to = max(to, z);
                    low = min(low, high);
                    for (f32 y = 0.0f; y < 1.8f; y += 0.4f) narrow = min(narrow, reach(feet + Vec3{0, y, 0}, {1, 0, 0}) + reach(feet + Vec3{0, y, 0}, {-1, 0, 0}));
                }
                NT_LOG_INFO("Ship", "%s %u, deck %u below: from %.1f to %.1f m, %.2f m high, %.2f m wide in the middle", shipName(kind), version, i + 1, from, to, low, narrow);
                NT_EXPECT(low > 1.95f && narrow > 1.4f && to - from > 6.0f);
            }
            const f32 heights[] = {1.8f, 2.1f};
            for (const f32 tall : heights) {
                Walker walker(sea, ship, plan.boarding[0], tall);
                f32 way = 1.0f;
                const auto goes = [&](Vec3 to) {
                    ship.orders.wheel = 0.5f * way, way = -way;
                    return walker.find(to, 80.0f);
                };
                if (tall > 2.0f) ship.orders.set = 1.0f, ship.orders.trims = true, ship.orders.row = plan.rowsAlways ? 1.0f : 0.0f, sea.run(6.0f, [](f32) {});
                bool all = true;
                for (u32 i = 0; i < plan.floors.size(); ++i) { // both ends of the deck
                    const f32 y = plan.floors[i], near = kind == ShipKind::Cog ? -2.6f : -5.6f, far = kind == ShipKind::Cog ? 4.2f : 5.4f;
                    all = goes({0, y, near}) && goes({0, y, far}) && all;
                }
                all = goes(plan.posts[2]) && all;
                NT_EXPECT(all);
                // Whoever steers the cog stands on the castle: from the hold to them, and into the cabin
                if (plan.hasCabin) {
                    ship.orders.door = true;
                    NT_EXPECT(goes({0, plan.floors[0], -2.6f}) && goes(plan.helmFeet) && goes({0, plan.deck, plan.cabin.z + 1.2f}) && goes(plan.helmFeet) && goes(plan.posts[1]));
                    ship.orders.door = false;
                }
                // Straight from the lowest to the highest, and to somebody who is halfway
                NT_EXPECT(goes({0.2f, plan.floors.back(), kind == ShipKind::Cog ? 4.5f : 2.0f}) && goes(plan.posts[1]));
                NT_EXPECT(walker.alwaysAboard && !walker.everSwam && !ship.sheltered(ship.toWorld(plan.posts[1])));
            }
            // It is dry there, and one is below
            for (const f32 y : plan.floors) {
                const f32 at = kind == ShipKind::Cog ? 3.6f : 4.6f;
                NT_EXPECT(sea.engine.forceFields().dryAt(ship.toWorld({0, y + 0.3f, at})) && ship.sheltered(ship.toWorld({0, y, at})) && ship.aboard(ship.toWorld({0, y + 0.2f, at})));
                NT_EXPECT(sea.engine.forceFields().dryAt(ship.toWorld({plan.width(y, at) - 0.1f, y + 0.1f, at})));
            }
            logLost(sea, ship);
            NT_EXPECT(ship.lost() == 0);
        }
    }
    // The cabin of the cog has a door
    Sea sea(0.3f, {0, 0, -6}, 1, ShipKind::Cog);
    NT_REQUIRE(sea.ready && sea.kit.plan.doorCount == 2 && sea.kit.plan.hasCabin);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, vesselLook(ShipKind::Cog, 1));
    const f32 deck = sea.kit.plan.deck, front = sea.kit.plan.cabin.z;
    const f32 heights[] = {1.8f, 2.1f};
    for (const f32 tall : heights) {
        ship.orders.door = false;
        Walker walker(sea, ship, {0.3f, deck, front - 0.6f}, tall);
        sea.run(1.5f, [](f32) {});
        NT_EXPECT(ship.nearDoor(ship.toWorld(walker.feet())) && !walker.walk({0, deck, front + 1.2f}, 2.0f));
        ship.orders.door = true;
        sea.run(1.5f, [](f32) {});
        NT_EXPECT(walker.walk(Vec3{0, deck, front + 1.2f}) && ship.sheltered(ship.toWorld(walker.feet())) && walker.walk(Vec3{0.2f, deck, front - 0.6f}));
        NT_EXPECT(!ship.sheltered(ship.toWorld(walker.feet())));
    }
}

// The faster the boat is on the map, the faster it sails here: the fishing boat, the unireme, the cog, the bireme
NT_TEST(Seafaring, EveryVesselSailsInItsOwnWay) {
    f32 speeds[static_cast<u32>(ShipKind::Count)]{}, turns[static_cast<u32>(ShipKind::Count)]{};
    for (u32 k = 0; k < static_cast<u32>(ShipKind::Count); ++k) {
        const ShipKind kind = static_cast<ShipKind>(k);
        Sea sea(0.35f, {}, 1, kind);
        NT_REQUIRE(sea.ready);
        Voyage voyage;
        voyage.create(sea.engine, sea.kit, {0, 0.1f, 0}, 0.0f, vesselLook(kind, 1));
        voyage.wind = 14.0f;
        voyage.relieve(0, 7); // somebody is at the helm
        f32 leans = 1.0f, soon = 0.0f;
        sea.run(12.0f, [&](f32 dt) { voyage.step(dt, {0, 1.0f}); });
        soon = speedOf(voyage.ship);
        sea.run(38.0f, [&](f32 dt) { voyage.step(dt, {0, 1.0f}), leans = min(leans, upright(voyage.ship)); });
        sea.run(16.0f, [&](f32 dt) { voyage.step(dt, {0, 1.0f}), speeds[k] += speedOf(voyage.ship) * dt / 16.0f; });
        const bool rows = voyage.ship.plan().rowsAlways || voyage.ship.plan().oarsOnly();
        NT_EXPECT(rows == (voyage.ship.rowing() > 0.9f));
        sea.run(3.0f, [&](f32 dt) { voyage.step(dt, {-1.0f, 0}); });
        sea.run(5.0f, [&](f32 dt) { voyage.step(dt, {-1.0f, 0}), leans = min(leans, upright(voyage.ship)), turns[k] += voyage.ship.spin() * dt / 5.0f; });
        NT_EXPECT(turns[k] > 0.1f); // to the left
        // With the sails down she comes to rest, and the crew rows her astern
        sea.run(40.0f, [&](f32 dt) { voyage.step(dt, {0, -1.0f}); });
        const f32 astern = dot(voyage.ship.velocity(), voyage.ship.place().rotation.rotate({0, 0, 1}));
        NT_LOG_INFO("Ship", "%s: %.1f m/s after 12 s, then %.1f m/s, turns %.0f degrees a second, leans to %.0f degrees, astern %.1f m/s", shipName(kind), soon, speeds[k], turns[k] * 180.0f / kPi, acos(leans) * 180.0f / kPi, astern);
        NT_EXPECT(leans > 0.93f && astern > 0.7f && voyage.ship.lost() == 0 && voyage.ship.vessel()->flooded() < 0.05f);
        voyage.destroy();
    }
    const f32 fishing = speeds[1], cog = speeds[2], unireme = speeds[3], bireme = speeds[4], rowed = speeds[5], paddled = speeds[6];
    NT_EXPECT(rowed > 2.5f && paddled > rowed * 1.03f && fishing > paddled * 1.03f && turns[5] > turns[1] && turns[6] > turns[1]);
    NT_EXPECT(fishing > 3.0f && unireme > fishing * 1.03f && cog > unireme * 1.03f && bireme > cog * 1.03f);
    NT_EXPECT(turns[1] > turns[3] && turns[1] > turns[4]); // the galleys are long, and turn slowly
}

namespace {
struct Nobody final : characters::FrayRules { // is hit
    f32 worth(const characters::Strike&) override { return 0.0f; }
    void falls(characters::FrayMember&, const characters::Strike&) override {}
};
} // namespace

// A boat for two: they sit in it, on the bench and on the water, and their hands are on what they row with through the whole stroke
NT_TEST(Seafaring, TwoSitInASmallBoatAndRow) {
    constexpr ShipKind kKinds[] = {ShipKind::RowBoat, ShipKind::Canoe};
    for (const ShipKind kind : kKinds) {
        for (u32 version = 1; version <= ShipKit::versions(kind); ++version) {
            Sea sea(0.3f, {}, version, kind);
            NT_REQUIRE(sea.ready);
            const ShipPlan& plan = sea.kit.plan;
            NT_REQUIRE(plan.seats.size() == 2 && plan.oars.size() == 2 && plan.sailCount == 0 && plan.mastCount == 0 && plan.flagCount == 0);
            // One piece, afloat, level
            const auto& data = sea.kit.hull().data();
            Array<u32> group;
            for (u32 i = 0; i < data.pieces().size(); ++i) group.push(i);
            const auto root = [&](u32 i) {
                while (group[i] != i) i = group[i];
                return i;
            };
            for (const auto& bond : data.bonds()) group[root(bond.a)] = root(bond.b);
            u32 loose = 0;
            for (u32 i = 0; i < data.pieces().size(); ++i) loose += root(i) != root(0);
            NT_EXPECT_EQ(loose, 0u);

            characters::PersonKit body;
            characters::makeFolk(sea.engine, {}, body);
            characters::Fighter fighters[2];
            characters::Fray fray;
            Nobody rules;
            fray.create(sea.engine, rules);
            Voyage voyage;
            voyage.create(sea.engine, sea.kit, {0, 0.1f, 0}, 0.0f, vesselLook(kind, version));
            u32 party[2];
            for (u32 i = 0; i < 2; ++i) {
                fighters[i].create(sea.engine, body, {}, {static_cast<f32>(i), 1.0f, 0}, 0.0f, i ? 0.62f : 1.0f); // a halfling at the back
                party[i] = fray.add(fighters[i], 0);
            }
            fray.find(party[0])->led = true;
            voyage.board(fray, {party, 2});
            NT_EXPECT(voyage.seated() && voyage.helmsman() == party[0] && voyage.ship.manned == (plan.paddled ? 3u : 0u));
            f32 farthest = 0.0f, lowest = 9.0f, highest = -9.0f;
            const auto run = [&](f32 seconds, Vec2 stick) {
                sea.run(seconds, [&](f32 dt) {
                    voyage.step(dt, stick), voyage.update(dt);
                    for (u32 i = 0; i < 2; ++i) {
                        const characters::Person& person = fighters[i].person;
                        if (!person.sits() || !person.rower.on || person.rower.holds() < 1.0f) continue;
                        for (u32 side = 0; side < 2; ++side) {
                            const Transform hand = person.joints()[side ? characters::kWristR : characters::kWristL];
                            const f32 off = distance(hand.transformPoint(characters::kGrip), person.rower.grips.hands[side]);
                            if (i == 0) farthest = max(farthest, off);
                        }
                    }
                    if (voyage.ship.rowing() > 0.5f) {
                        const Transform oar = voyage.ship.oar(0);
                        const f32 blade = oar.transformPoint({plan.oarLength[0] - 0.2f, 0, 0}).y;
                        lowest = min(lowest, blade), highest = max(highest, blade);
                    }
                });
            };
            run(2.0f, {});
            NT_EXPECT(fighters[0].person.inBoat() && fighters[1].person.inBoat());
            run(10.0f, {0, 1.0f});
            const f32 speed = speedOf(voyage.ship);
            NT_LOG_INFO("Ship", "%s %u: %u parts, %.0f kg, %.1f m/s, upright %.3f, hands off by %.0f mm at most, the blade from %.2f to %.2f m", shipName(kind), version, static_cast<u32>(data.pieces().size()), static_cast<f64>(sea.engine.physics().body(voyage.ship.vessel()->body()).mass()), static_cast<f64>(speed), static_cast<f64>(upright(voyage.ship)), static_cast<f64>(farthest * 1000.0f), static_cast<f64>(lowest), static_cast<f64>(highest));
            NT_EXPECT(speed > 2.0f && upright(voyage.ship) > 0.96f && farthest < 0.05f && lowest < -0.08f && highest > 0.1f);
            // They go along with her, and look where their seats do
            const Vec3 hips = voyage.ship.toShip(sea.engine.shownTransform(fighters[0].person.entity).translation);
            NT_EXPECT(abs(hips.x) < 0.1f && abs(hips.z - plan.seats[0].at.z) < 0.2f);
            NT_EXPECT(dot(fighters[0].person.facing(), voyage.ship.place().rotation.rotate({0, 0, -1})) * (plan.paddled ? 1.0f : -1.0f) > 0.9f);
            // Ashore they stand on their own feet again
            voyage.destroy();
            NT_EXPECT(!fighters[0].person.sits() && !fighters[1].person.sits() && sea.engine.world().alive(fighters[0].person.entity) && sea.engine.world().get<runtime::Character>(fighters[1].person.entity) != nullptr);
            fray.clear();
        }
    }
}

// Whoever is built in another way reaches what they row with, too: dwarves, gnomes, halflings, orcs and elves
NT_TEST(Seafaring, EverybodyReachesTheOars) {
    struct Built {
        const char* name;
        f32 size, torso, neck, head, upperArm, forearm, hand, thigh, shin, foot, shoulders, hips, belly;
    };
    constexpr Built kBuilt[] = {{"dwarf", 0.72f, 1.25f, 0.64f, 1.38f, 1.02f, 1.04f, 1.76f, 0.74f, 0.6f, 1.62f, 1.75f, 1.75f, 0.09f}, {"gnome", 0.57f, 1.02f, 0.72f, 1.68f, 0.9f, 0.95f, 1.48f, 0.72f, 0.66f, 1.4f, 1.14f, 1.4f, 0.03f}, {"halfling", 0.56f, 1, 0.9f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0}, {"orc", 1.12f, 1.08f, 0.74f, 1.06f, 1.08f, 1.08f, 1.56f, 0.92f, 0.9f, 1.5f, 1.46f, 1.34f, 0.02f}, {"elf", 1.05f, 1, 0.98f, 0.96f, 1.02f, 1.04f, 1.02f, 1.04f, 1.05f, 0.97f, 0.98f, 0.98f, 0}};
    constexpr ShipKind kKinds[] = {ShipKind::RowBoat, ShipKind::Canoe};
    for (const ShipKind kind : kKinds) {
        for (const Built& built : kBuilt) {
            Sea sea(0.3f, {}, 1, kind);
            NT_REQUIRE(sea.ready);
            characters::PersonKit body;
            characters::makeFolk(sea.engine, {}, body);
            characters::Proportions& own = body.built;
            own.torso = built.torso, own.neck = built.neck, own.head = built.head, own.upperArm = built.upperArm, own.forearm = built.forearm, own.hand = built.hand, own.thigh = built.thigh, own.shin = built.shin, own.foot = built.foot, own.shoulders = built.shoulders, own.hips = built.hips, own.belly = built.belly;
            body.skeleton = characters::makeHumanSkeleton(own);
            characters::Fighter fighter;
            characters::Fray fray;
            Nobody rules;
            fray.create(sea.engine, rules);
            Voyage voyage;
            voyage.create(sea.engine, sea.kit, {0, 0.1f, 0}, 0.0f, vesselLook(kind, 1));
            fighter.create(sea.engine, body, {}, {0, 1.0f, 0}, 0.0f, built.size);
            const u32 id = fray.add(fighter, 0);
            fray.find(id)->led = true;
            voyage.board(fray, {&id, 1});
            f32 farthest = 0.0f, seconds = 0.0f;
            sea.run(8.0f, [&](f32 dt) {
                voyage.step(dt, {0, 1.0f}), voyage.update(dt);
                const characters::Person& person = fighter.person;
                seconds += dt;
                if (!person.sits() || !person.rower.on || seconds < 2.0f) return; // (at first they put the oars out)
                for (u32 side = 0; side < 2; ++side) farthest = max(farthest, distance(person.joints()[side ? characters::kWristR : characters::kWristL].transformPoint(person.lengths().grip()), person.rower.grips.hands[side]) * built.size);
            });
            NT_LOG_INFO("Ship", "%s in a %s: hands off by %.0f mm at most", built.name, shipName(kind), static_cast<f64>(farthest * 1000.0f));
            NT_EXPECT(farthest < 0.06f);
            voyage.destroy(), fray.clear();
        }
    }
}

// They run onto a bank as the great ship does, stay whole, and are rowed off again
NT_TEST(Seafaring, SmallerVesselsAreRowedOffABank) {
    for (const ShipKind kind : kSmall) {
        Sea sea(0.2f, {}, 1, kind);
        NT_REQUIRE(sea.ready);
        runtime::Collider bank{physics::Shape::makeBox({30.0f, 6.0f, 12.0f}), {}, {}, false};
        sea.engine.world().create(runtime::LocalTransform{Transform::fromTranslation({0, -6.4f, -50.0f})}, bank); // 40 cm below the water
        Voyage voyage;
        voyage.create(sea.engine, sea.kit, {0, 0.1f, 0}, 0.0f, vesselLook(kind, 1));
        voyage.wind = 14.0f;
        voyage.relieve(0, 7);
        bool stuck = false;
        sea.run(40.0f, [&](f32 dt) { voyage.step(dt, {0, 1.0f}), stuck |= voyage.aground(); });
        const f32 ran = voyage.ship.place().translation.z;
        sea.run(45.0f, [&](f32 dt) { voyage.step(dt, {0, -1.0f}); });
        const f32 back = voyage.ship.place().translation.z;
        NT_LOG_INFO("Ship", "%s: aground at %.1f m, rowed back to %.1f m, %u parts lost, upright %.2f", shipName(kind), ran, back, voyage.ship.lost(), upright(voyage.ship));
        logLost(sea, voyage.ship);
        NT_EXPECT(stuck && ran < -15.0f && back > ran + 12.0f && !voyage.aground());
        NT_EXPECT(voyage.ship.lost() <= 6 && !voyage.ship.sunk() && upright(voyage.ship) > 0.9f);
        voyage.destroy();
    }
}

// A galley moves by its oars alone; and a hole in her side can be mended from the deck
NT_TEST(Seafaring, GalleysRowAndAreMended) {
    Sea sea(0.2f, {}, 1, ShipKind::Unireme);
    NT_REQUIRE(sea.ready);
    Ship& ship = sea.ships[0];
    ship.create(sea.engine, sea.kit, {}, 0.0f, vesselLook(ShipKind::Unireme, 1));
    ship.orders.row = 1.0f;
    sea.run(25.0f, [](f32) {});
    NT_EXPECT(speedOf(ship) > 2.5f && speedOf(ship) < rowingOf(ShipKind::Unireme).speed + 0.3f && ship.place().translation.z < -30.0f);
    ship.orders.row = 0.0f;
    // A plank near the water, in the middle of a side
    const ShipPlan& plan = sea.kit.plan;
    u32 plank = kMaxU32;
    for (u32 i = 0; i < plan.repairs.size() && plank == kMaxU32; ++i) {
        const Vec3 middle = (plan.repairs[i].box.min + plan.repairs[i].box.max) * 0.5f;
        if (plan.skin[i] > 0.0f && middle.x > 0.0f && abs(middle.z) < 2.0f && abs(middle.y - 0.1f) < 0.2f) plank = i;
    }
    NT_REQUIRE(plank != kMaxU32);
    NT_EXPECT(plan.repairs[plank].patch.rotation.rotate({0, 0, 1}).x > 0.6f); // the boards go on from outside
    const Vec3 hit = (plan.repairs[plank].box.min + plan.repairs[plank].box.max) * 0.5f;
    for (u32 i = 0; i < 3; ++i) {
        runtime::ShotDesc shot;
        shot.from = ship.toWorld(hit + Vec3{7.0f, 1.0f, 0});
        shot.velocity = normalize(ship.toWorld(hit) - shot.from) * 90.0f;
        shot.radius = 0.1f, shot.mass = 6.0f, shot.pieces = 2, shot.reach = 0.7f, shot.impulse = 800.0f, shot.passes = 0.0f;
        shot.kind = ShipKit::kCannonball;
        sea.engine.shots().fire(shot);
        sea.run(0.5f, [](f32) {});
    }
    NT_EXPECT(ship.lost() > 0 && !ship.damaged().empty());
    const u32 lost = ship.lost();
    for (u32 i = 0; i < 60 * 30 && !ship.damaged().empty(); ++i) {
        const Vec3 part = (plan.repairs[ship.damaged()[0]].box.min + plan.repairs[ship.damaged()[0]].box.max) * 0.5f;
        const Vec3 feet = ship.toWorld({(part.x < 0.0f ? -1.0f : 1.0f) * (plan.width(plan.deck, part.z) - 0.4f), plan.deck, part.z});
        sea.run(0.016f, [&](f32 dt) { static_cast<void>(ship.mend(feet, dt)); });
    }
    NT_LOG_INFO("Ship", "%u parts were lost, %u put back", lost, ship.patched());
    NT_EXPECT(ship.patched() > 0 && ship.lost() < lost && !ship.sunk());
}

// The blade goes aft in the water and forward above it
NT_TEST(Seafaring, AnOarPullsInTheWater) {
    constexpr f32 kHigh = 0.5f, kLong = 3.3f;
    f32 before = 0.0f, down = 0.0f;
    Ship::stroke(-0.01f, kHigh, kLong, before, down);
    for (f32 p = 0.0f; p < 1.0f; p += 0.01f) {
        f32 ahead = 0.0f;
        Ship::stroke(p, kHigh, kLong, ahead, down);
        const f32 blade = kHigh - sin(down) * kLong; // its height over the water
        if (blade < -0.05f) NT_EXPECT(ahead <= before + 1e-3f);
        if (p > 0.5f && p < 0.92f) NT_EXPECT(blade > 0.08f && ahead >= before);
        NT_EXPECT(abs(ahead - before) < 0.06f && blade > -0.35f);
        before = ahead;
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
