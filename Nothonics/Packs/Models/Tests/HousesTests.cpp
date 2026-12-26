#include "../Source/HouseShape.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs;
using namespace nt::runtime;

#if defined(NT_PACK_FOLDER) // there are no files on the Web
// Somebody comes from the street, goes to every floor of every building, and out again.
NT_TEST(Houses, EveryFloorCanBeReached) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        models::Houses houses;
        houses.create(engine, library);
        ecs::World& world = engine.world();
        world.create(LocalTransform{Transform::fromTranslation({0, -1, 0})}, Collider{physics::Shape::makeBox({60, 1, 60}), {}, {}, false});
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, 0.7f);
        static constexpr const char* const kKinds[] = {"Buildings/House", "Buildings/Shop", "Buildings/Tavern", "Buildings/Barn", "Buildings/Smithy", "Buildings/Temple", "Buildings/TowerHouse", "Landmarks/Mill", "Landmarks/TowerFar", "Landmarks/Lighthouse"};
        for (const char* const name : kKinds) {
            const u32 kind = models::findKind(name);
            NT_REQUIRE(kind != models::kNoKind);
            for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
                const u32 house = houses.add(kind, version * 7, Transform{{3, 0, -2}, turn, Vec3{1.0f}}, {.version = version});
                NT_REQUIRE(house != models::Houses::kNone);
                for (u32 i = 0; i < 6; ++i) library.update({3, 0, -2}), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
                const auto shape = engine.assets().load<models::HouseShape>(String::format("Models/%s_%u_solid.glb", name, version).view());
                NT_REQUIRE(shape.get() && houses.ready(house));
                Character body;
                const f32 middle = body.desc.halfHeight + body.desc.radius;
                const Vec3 street = houses.gate(house);
                NT_EXPECT(houses.at(street) == models::Houses::kNone && houses.at({3, 1, -2}) == house);
                const ecs::Entity walker = world.create(LocalTransform{Transform::fromTranslation(street + Vec3{0, middle + 0.05f, 0})}, body);
                const auto feet = [&] { return world.get<LocalTransform>(walker)->value.translation - Vec3{0, middle, 0}; };
                const auto goTo = [&](Vec3 goal) {
                    for (u32 step = 0; step < 60 * 45; ++step) {
                        const Vec3 at = feet(), off = goal - at;
                        if (length(Vec3{off.x, 0, off.z}) < 0.45f && abs(off.y) < 0.6f) return true;
                        Vec3 next = goal;
                        if (!houses.way(house, at, goal, next)) return false;
                        const Vec3 way{next.x - at.x, 0, next.z - at.z};
                        world.getMut<Character>(walker)->velocity = length(way) > 1e-3f ? normalize(way) * 2.0f : Vec3{};
                        houses.update(1.0f / 60.0f, Span<const Vec3>(&at, 1)), engine.update(1.0 / 60.0);
                    }
                    return false;
                };
                const auto check = [&](Vec3 goal, const char* what) {
                    const bool there = goTo(goal);
                    if (!there) NT_LOG_WARNING("Houses", "%s_%u: %s at %.1f %.1f %.1f is not reached, but %.1f %.1f %.1f", name, version, what, static_cast<f64>(goal.x), static_cast<f64>(goal.y), static_cast<f64>(goal.z), static_cast<f64>(feet().x), static_cast<f64>(feet().y), static_cast<f64>(feet().z));
                    NT_EXPECT(there);
                };
                const Transform at{{3, 0, -2}, turn, Vec3{1.0f}};
                // Most of what one can stand on up there can be reached, and somebody goes to the farthest of those places
                navigation::PathFinder finder;
                navigation::NavPath path;
                const navigation::NavWorld& ways = shape.get()->ways;
                const Transform back{conjugate(turn).rotate(-at.translation), conjugate(turn), Vec3{1.0f}};
                const navigation::NavPoint start = ways.nearest(back.transformPoint(street), 1.0f);
                NT_REQUIRE(start.valid());
                for (const Vec3& floor : shape.get()->floors) {
                    u32 places = 0, open = 0;
                    f32 farthest = 0.0f;
                    Vec3 goal{};
                    for (i32 i = 0; i < 15 * 15; ++i) {
                        const Vec3 p = floor + Vec3{static_cast<f32>(i % 15 - 7), 0, static_cast<f32>(i / 15 - 7)} * 0.4f;
                        const Aabb box = models::boundsOf(kind, version);
                        if (p.x < box.min.x + 1.5f || p.x > box.max.x - 1.5f || p.z < box.min.z + 1.5f || p.z > box.max.z - 1.5f) continue; // within the walls
                        const navigation::NavPoint on = ways.nearest(p, 0.2f);
                        if (!on.valid() || abs(on.position.y - floor.y) > 0.05f) continue;
                        ++places;
                        if (!finder.find(ways, start, on, path) || !path.complete) continue;
                        ++open;
                        if (path.cost > farthest) farthest = path.cost, goal = on.position;
                    }
                    if (open < 3 || open * 5 < places * 2) NT_LOG_WARNING("Houses", "%s_%u: %u of %u places on the floor at %.1f can be reached", name, version, open, places, static_cast<f64>(floor.y));
                    NT_EXPECT(open >= 3 && open * 5 >= places * 2);
                    if (!open) continue;
                    check(at.transformPoint(goal), "floor");
                    // The lighthouse's gallery is out in the open; its rooms are not
                    if (StringView(name) == "Landmarks/Lighthouse") NT_EXPECT(houses.inside(feet()) == (floor.y < 8.0f));
                }
                check(street, "street");
                world.destroyRecursive(walker);
                houses.remove(house);
                engine.update(1.0 / 60.0);
            }
        }
        houses.clear(), library.clear();
    }
    engine.shutdown();
}
#endif
