#include "../Source/HouseShape.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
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

// Every ladder that somebody can go up is known rung by rung, and there is room to climb it at arm's length
NT_TEST(Houses, LaddersAreKnownRungByRung) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        models::Houses houses;
        houses.create(engine, library); // reads their shapes
        u32 known = 0;
        for (u32 kind = 0; kind < models::kinds(); ++kind) {
            for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
                if (!models::hasExtra(kind, version, models::Solid) || models::kindName(kind).startsWith("Ship/")) continue;
                const auto shape = engine.assets().load<models::HouseShape>(String::format("Models/%s_%u_solid.glb", String(models::kindName(kind)).cStr(), version).view());
                engine.assets().finishLoading();
                if (!shape.get()) continue;
                for (const models::HouseShape::Rungs& l : shape.get()->ladders) {
                    ++known;
                    const f32 off = length(Vec3{l.rung.x - l.foot.x, 0, l.rung.z - l.foot.z});
                    const Vec3 last = l.rung + l.next * static_cast<f32>(l.count - 1);
                    NT_LOG_INFO("Houses", "%s_%u: %u rungs, %.2f m apart, the first %.2f m before the climber; the way leans %.2f m; the last is %.2f m below the floor, and the rails end %.2f m above it", String(models::kindName(kind)).cStr(), version, l.count, static_cast<f64>(l.next.y), static_cast<f64>(off), static_cast<f64>(l.leans), static_cast<f64>(l.top.y - last.y), static_cast<f64>(l.ends.y - l.top.y));
                    NT_EXPECT(l.count >= 7 && l.next.y > 0.25f && l.next.y < 0.35f && l.width > 0.4f && l.width < 0.7f);
                    NT_EXPECT(off > 0.3f && off < 0.52f && l.leans > 0.1f);
                    // The last rung is no higher than the floor, over which one steps through between the rails
                    NT_EXPECT(last.y < l.top.y + 0.05f && last.y > l.top.y - 0.35f && l.ends.y > l.top.y + 0.7f);
                }
            }
        }
        NT_EXPECT(known >= 9);
    }
    engine.shutdown();
}

// Up and down every ladder, quickly and slowly, with a stop half way: a hand that bears weight is on a rung or on a rail that is
// really there, and what they carry is put away for as long
NT_TEST(Houses, HandsHoldTheLadder) {
    using namespace characters;
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        models::Houses houses;
        houses.create(engine, library);
        MotionSet motions;
        Array<u8> file;
        NT_REQUIRE(platform::readFile(NT_PACK_FOLDER "/Motions/Human.motions", file) == platform::FileError::None && motions.load(file.span()));
        ecs::World& world = engine.world();
        world.create(LocalTransform{Transform::fromTranslation({0, -1, 0})}, Collider{physics::Shape::makeBox({60, 1, 60}), {}, {}, false});
        PersonKit kit;
        kit.make(engine, {});
        kit.motions = &motions;
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, 0.7f);
        const Transform at{{3, 0, -2}, turn, Vec3{1.0f}};
        static constexpr const char* const kHouses[] = {"Buildings/Barn", "Buildings/House", "Buildings/Shop", "Buildings/Smithy", "Buildings/TowerHouse", "Landmarks/Camp"};
        for (const char* const name : kHouses) {
            const u32 kind = models::findKind(name);
            for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
                const auto shape = engine.assets().load<models::HouseShape>(String::format("Models/%s_%u_solid.glb", name, version).view());
                engine.assets().finishLoading();
                if (!shape.get() || shape.get()->ladders.empty()) continue;
                const u32 house = houses.add(kind, version, at, {.version = version});
                for (u32 i = 0; i < 6; ++i) library.update(at.translation), engine.assets().finishLoading(), houses.update(1.0f / 60.0f, {}), engine.update(1.0 / 60.0);
                const models::HouseShape::Rungs& l = shape.get()->ladders[0];
                NT_REQUIRE(l.count > 3);
                const auto toLine = [](Vec3 p, Vec3 a, Vec3 b) { return distance(p, a + (b - a) * saturate(dot(p - a, b - a) / max(lengthSquared(b - a), 1e-6f))); };
                const Vec3 ahead = normalize(Vec3{l.top.x - l.foot.x, 0, l.top.z - l.foot.z}), right{-ahead.z, 0, ahead.x};
                const auto toLadder = [&](Vec3 world_) {
                    const Vec3 p = Transform{conjugate(turn).rotate(-at.translation), conjugate(turn), Vec3{1.0f}}.transformPoint(world_), half = right * (0.5f * l.width);
                    f32 nearest = 9.0f;
                    for (u32 i = 0; i < l.count; ++i) nearest = min(nearest, toLine(p, l.rung + l.next * static_cast<f32>(i) - half, l.rung + l.next * static_cast<f32>(i) + half));
                    const Vec3 low = l.rung - l.next * 0.5f;
                    return min(nearest, min(toLine(p, low - half, l.ends - half), toLine(p, low + half, l.ends + half)));
                };
                static constexpr f32 kSizes[] = {1.0f, 0.7f, 1.12f};
                for (const f32 size : kSizes) {
                    for (u32 slow = 0; slow < 2; ++slow) {
                        Fighter who;
                        Arms arms;
                        who.create(engine, kit, arms, at.transformPoint(l.foot) + Vec3{0, 0.03f, 0}, 0.0f, size);
                        Command command;
                        f32 worst[2]{}, jump = 0.0f, bears = 0.0f, both = 0.0f, hung = 0.0f, feet = 0.0f;
                        Vec3 before[2]{};
                        u32 onIt = 0;
                        const auto run = [&](Vec3 way, u32 most, auto&& until) {
                            for (u32 i = 0; i < most && !until(); ++i) {
                                command.move = way * (slow ? 0.35f : 1.0f), command.run = !slow, command.face = way;
                                who.update(1.0f / 60.0f, command, who.person.feet() + way * 3.0f, false), who.step(1.0f / 60.0f), engine.update(1.0 / 60.0);
                                const Transform place = who.person.shownPlace();
                                Vec3 hands[2];
                                u32 holding = 0;
                                for (u32 side = 0; side < 2; ++side) {
                                    hands[side] = place.transformPoint(who.person.joints()[side ? kWristR : kWristL].transformPoint(kGrip));
                                    Vec3 on;
                                    if (who.person.climber.holds(side, on)) worst[side] = max(worst[side], toLadder(hands[side])), ++holding;
                                    if (onIt > 2 && who.person.onLadder()) jump = max(jump, distance(hands[side], before[side]));
                                    before[side] = hands[side];
                                }
                                if (!who.person.onLadder()) { onIt = 0; continue; }
                                const Character& body = *world.get<Character>(who.person.entity);
                                if (++onIt < 20 || body.stepsOver) continue;
                                hung += 1.0f, bears += holding > 0 ? 1.0f : 0.0f, both += holding > 1 ? 1.0f : 0.0f;
                                for (u32 foot = 2; foot < 4; ++foot) {
                                    Vec3 on;
                                    if (who.person.climber.holds(foot, on)) feet = max(feet, abs(who.person.joints()[foot == 3 ? kAnkleR : kAnkleL].translation.y - on.y - kAnkleHeight - 0.02f));
                                }
                            }
                        };
                        const Vec3 up = turn.rotate(ahead);
                        const f32 floor = at.transformPoint(l.top).y, ground = at.transformPoint(l.foot).y, middle = 0.5f * (floor + ground);
                        const auto height = [&] { return who.person.feet().y; };
                        run(up, 900, [&] { return height() > middle; });
                        run({}, 60, [] { return false; });
                        Vec3 on;
                        const bool rests = who.person.climber.holds(0, on) && who.person.climber.holds(1, on) && who.person.climber.holds(2, on) && who.person.climber.holds(3, on);
                        const f32 away = who.person.climbs();
                        run(up, 900, [&] { return !who.person.onLadder() && height() > floor - 0.1f; });
                        const bool above = height() > floor - 0.1f;
                        run({}, 40, [] { return false; });
                        const f32 back = who.person.climbs();
                        run(-up, 900, [&] { return height() < middle; });
                        run({}, 40, [] { return false; });
                        run(-up, 900, [&] { return !who.person.onLadder() && height() < ground + 0.1f; });
                        NT_LOG_INFO("Houses", "%s_%u, size %.2f, %s: a hand that holds is %.3f and %.3f m off, one holds %.0f%% of the time and both %.0f%%; a hand moves %.3f m a frame at most; soles %.3f off", name, version, static_cast<f64>(size), slow ? "slow" : "quick", static_cast<f64>(worst[0]), static_cast<f64>(worst[1]), static_cast<f64>(100.0f * bears / max(hung, 1.0f)), static_cast<f64>(100.0f * both / max(hung, 1.0f)), static_cast<f64>(jump), static_cast<f64>(feet));
                        NT_EXPECT(above && height() < ground + 0.15f && rests);
                        NT_EXPECT(away > 0.99f && back < 0.01f); // what they hold is away on it, and in their hands again above
                        NT_EXPECT(worst[0] < 0.04f && worst[1] < 0.04f);
                        NT_EXPECT(bears > hung * 0.9f);
                        NT_EXPECT(jump < 0.26f); // no hand is elsewhere at once; the fastest is that of somebody who turns around above
                        who.destroy();
                    }
                }
                houses.remove(house);
                engine.update(1.0 / 60.0);
            }
        }
        houses.clear(), library.clear();
    }
    engine.shutdown();
}
#endif
