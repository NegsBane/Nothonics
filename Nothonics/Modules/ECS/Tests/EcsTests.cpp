#include <Nothonics/Core/Random.h>
#include <Nothonics/ECS/ECS.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::ecs;

// --- Test components ---------------------------------------------------------------------------

struct Position { Vec3 value; };
struct Velocity { Vec3 value; };
struct Health { i32 value = 100; };
struct Name { String text; };
struct Frozen {}; // a tag
enum class Team : u8 { Red, Blue, Green };
struct Membership { Team team = Team::Red; u16 rank = 0; };
struct Gravity { f32 strength = 9.81f; }; // used as a resource
struct Hit { Entity target; i32 damage; };  // an event

// Two versions of a component, for schema evolution: saved as V1, loaded as V2.
struct SettingsV1 { i32 a = 0; f32 b = 0; String c; };
struct SettingsV2 { f32 b = 0; i64 a = 0; i32 d = 7; };

// Not reflectable (an array): saved with custom functions.
struct Inventory { Array<u32> items; };

NT_REFLECT_STRUCT_BEGIN(Position)
NT_REFLECT_FIELD(value)
NT_REFLECT_STRUCT_END()
NT_REFLECT_STRUCT_BEGIN(Health)
NT_REFLECT_FIELD(value)
NT_REFLECT_STRUCT_END()
NT_REFLECT_STRUCT_BEGIN(Name)
NT_REFLECT_FIELD(text)
NT_REFLECT_STRUCT_END()
NT_REFLECT_ENUM_BEGIN(Team)
NT_REFLECT_ENUM_VALUE(Red)
NT_REFLECT_ENUM_VALUE(Blue)
NT_REFLECT_ENUM_VALUE(Green)
NT_REFLECT_ENUM_END()
NT_REFLECT_STRUCT_BEGIN(Membership)
NT_REFLECT_FIELD(team)
NT_REFLECT_FIELD(rank)
NT_REFLECT_STRUCT_END()
NT_REFLECT_STRUCT_BEGIN(Gravity)
NT_REFLECT_FIELD(strength)
NT_REFLECT_STRUCT_END()
NT_REFLECT_STRUCT_BEGIN(SettingsV1)
NT_REFLECT_FIELD(a)
NT_REFLECT_FIELD(b)
NT_REFLECT_FIELD(c)
NT_REFLECT_STRUCT_END()
NT_REFLECT_STRUCT_BEGIN(SettingsV2)
NT_REFLECT_FIELD(b)
NT_REFLECT_FIELD(a)
NT_REFLECT_FIELD(d)
NT_REFLECT_STRUCT_END()

namespace {
bool near(Vec3 a, Vec3 b, f32 tolerance = 1e-4f) { return length(a - b) < tolerance; }
} // namespace

// --- Entities and components -------------------------------------------------------------------

NT_TEST(Ecs, EntityGenerations) {
    World world;
    const Entity a = world.create();
    NT_EXPECT(world.alive(a));
    NT_EXPECT(!a.isNull());
    world.destroy(a);
    NT_EXPECT(!world.alive(a));
    const Entity b = world.create(); // reuses the index with a new generation
    NT_EXPECT_EQ(b.index, a.index);
    NT_EXPECT(b.generation != a.generation);
    NT_EXPECT(!world.alive(a)); // the stale handle stays dead
    NT_EXPECT(world.alive(b));
    NT_EXPECT(!world.alive(Entity::null()));
    NT_EXPECT_EQ(world.entityCount(), 1u);
    world.destroy(a); // destroying a stale handle does nothing
    NT_EXPECT(world.alive(b));
}

NT_TEST(Ecs, ComponentRegistration) {
    const ComponentId position = componentId<Position>();
    NT_EXPECT_EQ(componentId<Position>(), position); // stable
    NT_EXPECT(componentId<const Position&>() == position);
    NT_EXPECT(componentId<Velocity>() != position);
    const ComponentInfo& info = componentInfo(position);
    NT_EXPECT_EQ(info.size, static_cast<u32>(sizeof(Position)));
    NT_EXPECT(info.trivial);
    NT_EXPECT(info.reflection != nullptr);
    NT_EXPECT_EQ(componentInfo(componentId<Frozen>()).size, 0u); // tags take no storage
    NT_EXPECT(!componentInfo(componentId<Name>()).trivial);
    NT_EXPECT(componentInfo(componentId<Velocity>()).reflection == nullptr);
    NT_EXPECT_EQ(findComponent(info.name), position);
}

NT_TEST(Ecs, ChunkStorageAndRemoval) {
    World world;
    Array<Entity> entities;
    for (u32 i = 0; i < 5000; ++i) {
        entities.push(world.create(Position{{static_cast<f32>(i), 0, 0}}, Velocity{{0, static_cast<f32>(i), 0}}));
    }
    // Columns are contiguous within a chunk (structure of arrays).
    const Position* first = world.get<Position>(entities[0]);
    const Position* second = world.get<Position>(entities[1]);
    NT_EXPECT_EQ(reinterpret_cast<const u8*>(second) - reinterpret_cast<const u8*>(first), static_cast<isize>(sizeof(Position)));
    u32 chunks = 0;
    for (const nt::ecs::detail::Archetype* archetype : world.archetypes()) chunks += archetype->chunks.size();
    NT_EXPECT(chunks > 1);

    // Remove every third entity; the rest keep their values (rows are moved to stay packed).
    for (u32 i = 0; i < 5000; i += 3) world.destroy(entities[i]);
    bool intact = true;
    for (u32 i = 0; i < 5000; ++i) {
        if (i % 3 == 0) {
            intact = intact && !world.alive(entities[i]);
        } else {
            intact = intact && world.get<Position>(entities[i])->value.x == static_cast<f32>(i) &&
                     world.get<Velocity>(entities[i])->value.y == static_cast<f32>(i);
        }
    }
    NT_EXPECT(intact);
    NT_EXPECT_EQ(world.entityCount(), 5000u - 1667u);
}

NT_TEST(Ecs, AddRemoveAndArchetypeGraph) {
    World world;
    const Entity e = world.create(Position{{1, 2, 3}});
    world.add(e, Name{String("probe")});
    world.add<Frozen>(e);
    NT_EXPECT(world.has<Position>(e) && world.has<Name>(e) && world.has<Frozen>(e));
    NT_EXPECT(world.get<Name>(e)->text == "probe");
    world.remove<Position>(e);
    NT_EXPECT(!world.has<Position>(e));
    NT_EXPECT(world.get<Name>(e)->text == "probe"); // moved intact
    world.add(e, Health{42});
    world.add(e, Health{43}); // present: assigned
    NT_EXPECT_EQ(world.get<Health>(e)->value, 43);
    NT_EXPECT(world.get<Velocity>(e) == nullptr);
    NT_EXPECT(!world.removeComponent(e, componentId<Velocity>()));

    // Moving back and forth reuses the cached archetypes.
    const u32 archetypes = world.archetypes().size();
    for (int i = 0; i < 100; ++i) {
        world.add(e, Velocity{});
        world.remove<Velocity>(e);
    }
    NT_EXPECT_EQ(world.archetypes().size(), archetypes + 1);
    NT_EXPECT_EQ(world.componentsOf(e).size(), 3u); // Health, Name, Frozen
}

// --- Queries -----------------------------------------------------------------------------------

NT_TEST(Ecs, Queries) {
    World world;
    for (u32 i = 0; i < 10; ++i) world.create(Position{}, Velocity{{1, 0, 0}});
    for (u32 i = 0; i < 5; ++i) world.create(Position{}, Velocity{{1, 0, 0}}, Frozen{});
    for (u32 i = 0; i < 3; ++i) world.create(Position{}, Health{});
    const Entity prefab = world.create(Position{}, Velocity{}, Prefab{});

    NT_EXPECT_EQ(world.query(QueryDesc().read<Position>()).count(), 18u); // prefab skipped
    NT_EXPECT_EQ(world.query(QueryDesc().read<Position>().includePrefabs()).count(), 19u);
    NT_EXPECT_EQ(world.query(QueryDesc().read<Velocity>().without<Frozen>()).count(), 10u);
    NT_EXPECT_EQ(world.query(QueryDesc().read<Velocity>().with<Frozen>()).count(), 5u);

    Query moving = world.query(QueryDesc().write<Position>().read<Velocity>().without<Frozen>());
    moving.each<Position, const Velocity>([](Position& p, const Velocity& v) { p.value += v.value; });
    u32 moved = 0;
    world.each<const Position>([&](Entity, const Position& p) { moved += p.value.x == 1.0f ? 1 : 0; });
    NT_EXPECT_EQ(moved, 10u);
    NT_EXPECT_EQ(world.get<Position>(prefab)->value.x, 0.0f);

    // Optional terms: present on some chunks only.
    u32 withHealth = 0, withoutHealth = 0;
    world.query(QueryDesc().read<Position>().optional<Health>()).eachChunk([&](ChunkView& chunk) {
        (chunk.tryRead<Health>() ? withHealth : withoutHealth) += chunk.count();
    });
    NT_EXPECT_EQ(withHealth, 3u);
    NT_EXPECT_EQ(withoutHealth, 15u);

    // New archetypes created after the query are picked up.
    Query all = world.query(QueryDesc().read<Position>());
    world.create(Position{}, Name{});
    NT_EXPECT_EQ(all.count(), 19u);
}

NT_TEST(Ecs, ChangeDetection) {
    World world;
    Entity entities[4];
    for (Entity& e : entities) e = world.create(Position{}, Health{});
    Query changed = world.query(QueryDesc().read<Position>().changed<Position>());
    Query added = world.query(QueryDesc().read<Health>().added<Health>());
    auto countRows = [](Query& query) {
        u32 rows = 0;
        query.each<>([&](Entity) { ++rows; });
        return rows;
    };
    NT_EXPECT_EQ(countRows(changed), 4u); // new components count as changed
    NT_EXPECT_EQ(countRows(changed), 0u);
    NT_EXPECT_EQ(countRows(added), 4u);
    NT_EXPECT_EQ(countRows(added), 0u);

    world.getMut<Position>(entities[2])->value.x = 5;
    NT_EXPECT_EQ(countRows(changed), 1u);
    world.get<Position>(entities[1]); // reading is not a change
    NT_EXPECT_EQ(countRows(changed), 0u);

    world.each<Position>([](Position& p) { p.value.y = 1; }); // writing access marks every row
    NT_EXPECT_EQ(countRows(changed), 4u);

    world.remove<Health>(entities[0]);
    world.add(entities[0], Health{});
    NT_EXPECT_EQ(countRows(added), 1u);
    NT_EXPECT(world.addedTick(entities[0], componentId<Health>()) > world.addedTick(entities[1], componentId<Health>()));
}

// --- Commands, resources, events -----------------------------------------------------------------

NT_TEST(Ecs, CommandBuffers) {
    World world;
    for (i32 i = 0; i < 100; ++i) world.create(Health{i});
    CommandBuffer commands(world);
    Query health = world.query(QueryDesc().read<Health>());
    health.each<const Health>([&](Entity e, const Health& h) {
        if (h.value < 50) {
            commands.destroy(e);
        } else if (h.value % 10 == 0) {
            const Entity spawned = commands.create();
            commands.add(spawned, Name{String("spawned")});
            commands.add(e, Frozen{});
        }
    });
    NT_EXPECT_EQ(world.entityCount(), 100u); // nothing happens until applied
    NT_EXPECT_EQ(commands.size(), 50u + 5u * 3u);
    world.apply(commands);
    NT_EXPECT(commands.empty());
    NT_EXPECT_EQ(world.entityCount(), 50u + 5u);
    NT_EXPECT_EQ(world.query(QueryDesc().read<Name>()).count(), 5u);
    NT_EXPECT_EQ(world.query(QueryDesc().with<Frozen>()).count(), 5u);

    // Recording from several threads at once.
    jobs::JobSystemDesc desc;
    desc.workerThreads = 3;
    jobs::initialize(desc);
    CommandBuffer parallelCommands(world);
    world.query(QueryDesc().read<Health>()).parallelEach<const Health>([&](Entity e, const Health&) {
        parallelCommands.add(e, Velocity{{1, 1, 1}});
    });
    world.apply(parallelCommands);
    jobs::shutdown();
    NT_EXPECT_EQ(world.query(QueryDesc().read<Velocity>()).count(), 50u);

    // Unapplied commands release reserved entities and stored values.
    {
        CommandBuffer discarded(world);
        const Entity reserved = discarded.create();
        discarded.add(reserved, Name{String("never")});
        NT_EXPECT(world.alive(reserved));
        discarded.clear();
        NT_EXPECT(!world.alive(reserved));
    }
}

NT_TEST(Ecs, Resources) {
    World world;
    NT_EXPECT(!world.hasResource<Gravity>());
    world.setResource(Gravity{1.62f});
    NT_EXPECT_NEAR(world.resource<Gravity>()->strength, 1.62, 1e-6);
    world.setResource(Gravity{24.79f}); // replaced
    NT_EXPECT_NEAR(world.resource<Gravity>()->strength, 24.79, 1e-5);
    world.setResource(Name{String("level one")}); // non-trivial resources are destroyed properly
    NT_EXPECT(world.resource<Name>()->text == "level one");
    world.removeResource<Gravity>();
    NT_EXPECT(world.resource<Gravity>() == nullptr);
    NT_EXPECT_EQ(world.resourceTypes().size(), 1u);
}

NT_TEST(Ecs, Events) {
    World world;
    EventCursor<Hit> reader;
    world.send(Hit{Entity::null(), 5});
    world.send(Hit{Entity::null(), 7});
    i32 total = 0;
    NT_EXPECT_EQ(world.read(reader, [&](const Hit& hit) { total += hit.damage; }), 2u);
    NT_EXPECT_EQ(total, 12);
    NT_EXPECT_EQ(world.read(reader, [&](const Hit&) {}), 0u); // each event once per cursor

    world.update();
    EventCursor<Hit> late;
    NT_EXPECT_EQ(world.read(late, [&](const Hit&) {}), 2u); // still there one update later
    world.send(Hit{Entity::null(), 1});
    world.update();
    EventCursor<Hit> later;
    NT_EXPECT_EQ(world.read(later, [&](const Hit&) {}), 1u); // the first two have expired
    NT_EXPECT_EQ(world.read(reader, [&](const Hit&) {}), 1u);
}

// --- Systems -----------------------------------------------------------------------------------

namespace {
struct ScheduleLog {
    Atomic<u32> sequence{0};
    u32 start[4] = {};
    u32 end[4] = {};
};
template <u32 Index>
void loggedSystem(SystemContext& context) {
    ScheduleLog& log = *static_cast<ScheduleLog*>(context.user);
    log.start[Index] = log.sequence.fetchAdd(1);
    if constexpr (Index == 0) {
        context.query.each<Position, const Velocity>([](Position& p, const Velocity& v) { p.value += v.value; });
    } else if constexpr (Index == 1) {
        context.query.each<Health>([&](Entity e, Health& h) {
            if (--h.value <= 0) context.commands.destroy(e);
        });
    } else if constexpr (Index == 2) {
        context.query.each<const Position>([](const Position&) {});
    } else {
        context.query.each<Position>([](Position& p) { p.value.y = 2; });
    }
    log.end[Index] = log.sequence.fetchAdd(1);
}
} // namespace

NT_TEST(Ecs, SystemsAndScheduling) {
    World world;
    for (u32 i = 0; i < 1000; ++i) world.create(Position{}, Velocity{{1, 0, 0}}, Health{static_cast<i32>(i % 3 + 1)});
    ScheduleLog log;
    Schedule schedule;
    schedule.add(SystemDesc{"move", &loggedSystem<0>, &log}.query(QueryDesc().write<Position>().read<Velocity>()));
    schedule.add(SystemDesc{"age", &loggedSystem<1>, &log}.query(QueryDesc().write<Health>()));
    schedule.add(SystemDesc{"observe", &loggedSystem<2>, &log}.query(QueryDesc().read<Position>()));
    schedule.add(SystemDesc{"lift", &loggedSystem<3>, &log}.query(QueryDesc().write<Position>()));
    NT_EXPECT(systemsConflict(schedule.system(0), schedule.system(2))); // write / read
    NT_EXPECT(systemsConflict(schedule.system(2), schedule.system(3))); // read / write
    NT_EXPECT(!systemsConflict(schedule.system(0), schedule.system(1))); // different components
    NT_EXPECT(!systemsConflict(schedule.system(1), schedule.system(2)));

    jobs::JobSystemDesc desc;
    desc.workerThreads = 3;
    jobs::initialize(desc);
    for (u32 frame = 0; frame < 3; ++frame) {
        schedule.run(world, 1.0 / 60.0);
        world.update();
        // Conflicting systems keep their order: move -> observe -> lift.
        NT_EXPECT(log.end[0] < log.start[2]);
        NT_EXPECT(log.end[2] < log.start[3]);
    }
    jobs::shutdown();
    // Health counted down 1, 2 or 3; all reached zero within 3 frames and were destroyed.
    NT_EXPECT_EQ(world.entityCount(), 0u);

    // Without the job system the schedule runs in order.
    World second;
    second.create(Position{}, Velocity{{2, 0, 0}}, Health{10});
    schedule.run(second); // rebinds to the other world
    u32 rows = 0;
    second.each<const Position>([&](const Position& p) { rows += (p.value.x == 2.0f && p.value.y == 2.0f) ? 1 : 0; });
    NT_EXPECT_EQ(rows, 1u);
}

// --- Hierarchy and transforms ------------------------------------------------------------------

NT_TEST(Ecs, Hierarchy) {
    World world;
    const Entity root = world.create();
    const Entity a = world.create();
    const Entity b = world.create();
    const Entity c = world.create();
    NT_EXPECT(setParent(world, a, root));
    NT_EXPECT(setParent(world, b, root));
    NT_EXPECT(setParent(world, c, a));
    NT_EXPECT(parentOf(world, c) == a);
    NT_EXPECT_EQ(childrenOf(world, root).size(), 2u);
    NT_EXPECT(childrenOf(world, root)[0] == a && childrenOf(world, root)[1] == b);
    NT_EXPECT(isDescendant(world, c, root));
    NT_EXPECT(!setParent(world, root, c)); // would be a cycle
    NT_EXPECT(!setParent(world, a, a));

    NT_EXPECT(setParent(world, c, {}) && parentOf(world, c).isNull() && childrenOf(world, a).empty()); // free
    NT_EXPECT(setParent(world, c, a));
    NT_EXPECT(setParent(world, c, b)); // reparent
    NT_EXPECT(childrenOf(world, a).empty());
    NT_EXPECT(!world.has<Children>(a));
    NT_EXPECT(childrenOf(world, b)[0] == c);

    world.destroy(b); // c becomes a root
    NT_EXPECT(world.alive(c));
    NT_EXPECT(parentOf(world, c).isNull());
    NT_EXPECT_EQ(childrenOf(world, root).size(), 1u);

    setParent(world, c, a);
    world.destroyRecursive(root); // root, a and c
    NT_EXPECT(!world.alive(root) && !world.alive(a) && !world.alive(c));
    NT_EXPECT_EQ(world.entityCount(), 0u);
}

NT_TEST(Ecs, TransformPropagation) {
    for (int pass = 0; pass < 2; ++pass) {
        const bool parallel = pass == 1;
        if (parallel) {
            jobs::JobSystemDesc desc;
            desc.workerThreads = 3;
            jobs::initialize(desc);
        }
        World world;
        Transform rootTransform;
        rootTransform.translation = {10, 0, 0};
        rootTransform.rotation = Quat::fromAxisAngle({0, 1, 0}, kHalfPi); // -Z turns to -X
        const Entity root = world.create(LocalTransform{rootTransform});
        const Entity child = world.create(LocalTransform{Transform::fromTranslation({0, 0, -1})});
        Transform scaled;
        scaled.translation = {0, 2, 0};
        scaled.scale = {2, 1, 1};
        const Entity grandchild = world.create(LocalTransform{scaled});
        const Entity bare = world.create(); // no LocalTransform: passes its parent's through
        const Entity underBare = world.create(LocalTransform{Transform::fromTranslation({1, 0, 0})});
        setParent(world, child, root);
        setParent(world, grandchild, child);
        setParent(world, bare, root);
        setParent(world, underBare, bare);
        // Many independent roots, for the parallel pass.
        for (u32 i = 0; i < 2000; ++i) world.create(LocalTransform{Transform::fromTranslation({static_cast<f32>(i), 0, 0})});

        propagateTransforms(world, parallel);
        NT_EXPECT(near(world.get<WorldTransform>(root)->matrix.translation(), {10, 0, 0}));
        NT_EXPECT(near(world.get<WorldTransform>(child)->matrix.translation(), {9, 0, 0}));
        NT_EXPECT(near(world.get<WorldTransform>(grandchild)->matrix.translation(), {9, 2, 0}));
        // The grandchild's local X (scaled by 2) points along world -Z after the root's turn.
        NT_EXPECT(near(world.get<WorldTransform>(grandchild)->matrix.transformVector({1, 0, 0}), {0, 0, -2}));
        NT_EXPECT(near(world.get<WorldTransform>(underBare)->matrix.translation(), {10, 0, -1}));
        u32 rootsRight = 0;
        world.query(QueryDesc().read<WorldTransform>().without<Parent>()).each<const WorldTransform, const LocalTransform>(
            [&](const WorldTransform& w, const LocalTransform& l) { rootsRight += near(w.matrix.translation(), l.value.translation) ? 1 : 0; });
        NT_EXPECT_EQ(rootsRight, 2001u);

        world.getMut<LocalTransform>(root)->value.translation = {0, 0, 0};
        propagateTransforms(world, parallel);
        NT_EXPECT(near(world.get<WorldTransform>(child)->matrix.translation(), {-1, 0, 0}));
        if (parallel) jobs::shutdown();
    }
}

// --- Prefabs and multiple worlds -----------------------------------------------------------------

NT_TEST(Ecs, PrefabsAndInstancing) {
    World world;
    const Entity prefab = world.create(Prefab{}, Health{50}, Name{String("goblin")}, LocalTransform{});
    const Entity weapon = world.create(Prefab{}, Name{String("club")});
    setParent(world, weapon, prefab);
    NT_EXPECT_EQ(world.query(QueryDesc().read<Name>()).count(), 0u); // prefabs are skipped

    const Entity first = world.instantiate(prefab);
    const Entity second = world.instantiate(prefab);
    NT_EXPECT(!world.has<Prefab>(first));
    NT_EXPECT_EQ(world.get<Health>(first)->value, 50);
    NT_EXPECT(world.get<Name>(first)->text == "goblin");
    NT_EXPECT_EQ(childrenOf(world, first).size(), 1u);
    const Entity firstWeapon = childrenOf(world, first)[0];
    NT_EXPECT(firstWeapon != weapon);
    NT_EXPECT(world.get<Name>(firstWeapon)->text == "club");
    NT_EXPECT(parentOf(world, firstWeapon) == first);
    world.getMut<Health>(first)->value = 1; // instances are independent copies
    NT_EXPECT_EQ(world.get<Health>(second)->value, 50);
    NT_EXPECT_EQ(world.get<Health>(prefab)->value, 50);
    NT_EXPECT_EQ(world.query(QueryDesc().read<Name>()).count(), 4u);

    // Prefabs can live in their own world.
    World library;
    const Entity tree = library.create(Name{String("oak")}, Health{1000});
    World level;
    const Entity planted = level.instantiate(library, tree);
    NT_EXPECT(level.get<Name>(planted)->text == "oak");
    NT_EXPECT_EQ(library.entityCount(), 1u);
    NT_EXPECT_EQ(level.entityCount(), 1u);

    // Through a command buffer: the root id is usable before the copy exists.
    CommandBuffer commands(world);
    const Entity later = commands.instantiate(prefab);
    commands.add(later, Frozen{});
    world.apply(commands);
    NT_EXPECT(world.has<Frozen>(later) && world.get<Name>(later)->text == "goblin");
    NT_EXPECT_EQ(childrenOf(world, later).size(), 1u);
}

NT_TEST(Ecs, MultipleWorlds) {
    World a;
    World b;
    for (int i = 0; i < 10; ++i) a.create(Health{1});
    for (int i = 0; i < 3; ++i) b.create(Health{2}, Frozen{});
    a.setResource(Gravity{1});
    NT_EXPECT_EQ(a.entityCount(), 10u);
    NT_EXPECT_EQ(b.entityCount(), 3u);
    NT_EXPECT(!b.hasResource<Gravity>());
    i32 sumA = 0, sumB = 0;
    a.each<const Health>([&](const Health& h) { sumA += h.value; });
    b.each<const Health>([&](const Health& h) { sumB += h.value; });
    NT_EXPECT_EQ(sumA, 10);
    NT_EXPECT_EQ(sumB, 6);
    a.clear();
    NT_EXPECT_EQ(a.entityCount(), 0u);
    NT_EXPECT_EQ(b.entityCount(), 3u);
}

// --- Serialization -----------------------------------------------------------------------------

namespace {
void saveInventory(BinaryWriter& writer, const Inventory& inventory) {
    writer.writeVarU64(inventory.items.size());
    for (u32 item : inventory.items) writer.writeVarU64(item);
}
bool loadInventory(BinaryReader& reader, Inventory& inventory) {
    const u64 count = reader.readVarU64();
    for (u64 i = 0; i < count && !reader.failed(); ++i) inventory.items.push(static_cast<u32>(reader.readVarU64()));
    return !reader.failed();
}
} // namespace

NT_TEST(Ecs, WorldSerialization) {
    setComponentSerialization<Inventory>(&saveInventory, &loadInventory);
    World original;
    Transform pose;
    pose.translation = {1, 2, 3};
    pose.rotation = Quat::fromAxisAngle({0, 0, 1}, 0.5f);
    const Entity hero = original.create(Name{String("hero")}, Health{77}, Membership{Team::Blue, 3}, LocalTransform{pose});
    const Entity sword = original.create(Name{String("sword")}, Position{{0, 1, 0}}, Velocity{{9, 9, 9}});
    const Entity shield = original.create(Name{String("shield")});
    setParent(original, sword, hero);
    setParent(original, shield, hero);
    Inventory inventory;
    inventory.items.push(4);
    inventory.items.push(8);
    inventory.items.push(15);
    original.add(hero, inventory);
    original.create(Prefab{}, Name{String("template")});
    original.setResource(Gravity{3.7f});
    propagateTransforms(original, false); // WorldTransform is derived: not saved

    Array<u8> bytes;
    saveWorld(original, bytes);
    NT_EXPECT(bytes.size() > 0);

    World loaded;
    loaded.create(Health{1}); // existing entities stay
    NT_REQUIRE(loadWorld(loaded, Span<const u8>(bytes.data(), bytes.size())));
    NT_EXPECT_EQ(loaded.entityCount(), 5u);
    NT_EXPECT_NEAR(loaded.resource<Gravity>()->strength, 3.7, 1e-6);

    Entity loadedHero = Entity::null();
    loaded.each<const Name>([&](Entity e, const Name& n) { if (n.text == "hero") loadedHero = e; });
    NT_REQUIRE(!loadedHero.isNull());
    NT_EXPECT_EQ(loaded.get<Health>(loadedHero)->value, 77);
    NT_EXPECT(loaded.get<Membership>(loadedHero)->team == Team::Blue);
    NT_EXPECT_EQ(loaded.get<Membership>(loadedHero)->rank, 3u);
    NT_EXPECT(near(loaded.get<LocalTransform>(loadedHero)->value.translation, {1, 2, 3}));
    NT_EXPECT_NEAR(loaded.get<LocalTransform>(loadedHero)->value.rotation.z, pose.rotation.z, 1e-6);
    NT_EXPECT(!loaded.has<WorldTransform>(loadedHero));
    NT_REQUIRE(loaded.get<Inventory>(loadedHero) != nullptr);
    NT_EXPECT_EQ(loaded.get<Inventory>(loadedHero)->items.size(), 3u);
    NT_EXPECT_EQ(loaded.get<Inventory>(loadedHero)->items[2], 15u);
    // The hierarchy is remapped, siblings in order.
    const Span<const Entity> children = childrenOf(loaded, loadedHero);
    NT_REQUIRE(children.size() == 2);
    NT_EXPECT(loaded.get<Name>(children[0])->text == "sword");
    NT_EXPECT(loaded.get<Name>(children[1])->text == "shield");
    NT_EXPECT(parentOf(loaded, children[0]) == loadedHero);
    NT_EXPECT(near(loaded.get<Position>(children[0])->value, {0, 1, 0}));
    NT_EXPECT(!loaded.has<Velocity>(children[0])); // not reflected: not saved
    NT_EXPECT_EQ(loaded.query(QueryDesc().with<Prefab>().includePrefabs()).count(), 1u);

    NT_EXPECT(!loadWorld(loaded, Span<const u8>(bytes.data(), 3))); // truncated
}

NT_TEST(Ecs, SerializationSchemaEvolution) {
    World original;
    original.create(SettingsV1{-5, 2.5f, String("dropped")});
    Array<u8> bytes;
    saveWorld(original, bytes);
    // Pretend the type was changed and renamed: edit the saved type name from V1 to V2.
    const StringView v1 = componentInfo(componentId<SettingsV1>()).name;
    const StringView v2 = componentInfo(componentId<SettingsV2>()).name;
    NT_REQUIRE(v1.size() == v2.size());
    bool renamed = false;
    for (u32 i = 0; i + v1.size() <= bytes.size() && !renamed; ++i) {
        if (StringView(reinterpret_cast<const char*>(bytes.data() + i), v1.size()) == v1) {
            __builtin_memcpy(bytes.data() + i, v2.data(), v2.size());
            renamed = true;
        }
    }
    NT_REQUIRE(renamed);
    World loaded;
    NT_REQUIRE(loadWorld(loaded, Span<const u8>(bytes.data(), bytes.size())));
    u32 found = 0;
    loaded.each<const SettingsV2>([&](const SettingsV2& s) {
        ++found;
        NT_EXPECT_EQ(s.a, -5);           // matched by name; i32 widened to i64
        NT_EXPECT_EQ(s.b, 2.5f);
        NT_EXPECT_EQ(s.d, 7);            // new field keeps its default
    });
    NT_EXPECT_EQ(found, 1u); // the removed field c was skipped
}

// --- Stress: random operations against a simple model --------------------------------------------

NT_TEST(Ecs, RandomOperationsMatchModel) {
    World world;
    struct Model {
        Entity entity;
        bool hasHealth, hasName, hasFrozen;
        i32 health;
    };
    Array<Model> model;
    Random rng(12345);
    for (u32 step = 0; step < 20000; ++step) {
        const u32 op = rng.nextBelow(6);
        if (op == 0 || model.empty()) {
            model.push(Model{world.create(Health{static_cast<i32>(step)}), true, false, false, static_cast<i32>(step)});
            continue;
        }
        const u32 i = rng.nextBelow(model.size());
        Model& m = model[i];
        switch (op) {
        case 1:
            world.destroy(m.entity);
            model[i] = model.back();
            model.pop();
            break;
        case 2:
            world.add(m.entity, Name{String("n")});
            m.hasName = true;
            break;
        case 3:
            world.remove<Health>(m.entity);
            m.hasHealth = false;
            break;
        case 4:
            m.health = static_cast<i32>(rng.nextBelow(1000));
            world.add(m.entity, Health{m.health});
            m.hasHealth = true;
            break;
        default:
            if (m.hasFrozen) world.remove<Frozen>(m.entity);
            else world.add<Frozen>(m.entity);
            m.hasFrozen = !m.hasFrozen;
            break;
        }
    }
    bool consistent = world.entityCount() == model.size();
    for (const Model& m : model) {
        consistent = consistent && world.alive(m.entity) && world.has<Health>(m.entity) == m.hasHealth &&
                     world.has<Name>(m.entity) == m.hasName && world.has<Frozen>(m.entity) == m.hasFrozen &&
                     (!m.hasHealth || world.get<Health>(m.entity)->value == m.health);
    }
    NT_EXPECT(consistent);
    u32 counted = 0;
    world.query(QueryDesc().read<Health>()).each<>([&](Entity) { ++counted; });
    u32 expected = 0;
    for (const Model& m : model) expected += m.hasHealth ? 1 : 0;
    NT_EXPECT_EQ(counted, expected);
}

NT_TEST(Serialization, DamagedWorldFiles) {
    World world;
    const Entity parent = world.create();
    for (u32 i = 0; i < 5; ++i) setParent(world, world.create(), parent);
    Array<u8> bytes;
    saveWorld(world, bytes);
    test::fuzz(bytes.span(), [](Span<const u8> damaged) {
        World loaded;
        loadWorld(loaded, damaged);
    });
}
