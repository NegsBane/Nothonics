#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs;
using namespace nt::runtime;

NT_TEST(Models, KindsAreFoundByName) {
    const u32 oak = models::findKind("Trees/Oak");
    NT_REQUIRE(oak != models::kNoKind);
    NT_EXPECT(models::findKind("Oak") == oak && models::kindName(oak) == "Trees/Oak" && models::versionsOf(oak) >= 3);
    NT_EXPECT(models::hasExtra(oak, 1, models::Far) && !models::hasExtra(oak, 1, models::Inside) && !models::hasExtra(oak, 99, models::Far));
    NT_EXPECT(models::boundsOf(oak, 1).max.y > 6.0f);
    NT_EXPECT(models::kindName(models::findKind("Table")) == "Breakables/Table"); // what rooms ask for
    NT_EXPECT_EQ(models::findKind("Unicycle"), models::kNoKind);
    // Chance takes each version, and the same luck the same one
    u32 seen = 0;
    for (u32 luck = 0; luck < 64; ++luck) seen |= 1u << models::versionBy(oak, luck);
    NT_EXPECT_EQ(seen, ((1u << models::versionsOf(oak)) - 1u) << 1);
    NT_EXPECT_EQ(models::versionBy(oak, 7), models::versionBy(oak, 7));
}

#if defined(NT_PACK_FOLDER) // there are no files on the Web
NT_TEST(Models, PlacesThingsAndRooms) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        const auto settle = [&](Vec3 seen) {
            for (u32 i = 0; i < 6; ++i) library.update(seen), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
        };
        const Entity house = library.place("Buildings/House", 3, Transform::fromTranslation({60, 0, 0}), {.version = 1});
        const Entity fire = library.place("Works/Campfire", 1, {});
        NT_REQUIRE(!house.isNull() && !fire.isNull());
        settle({});
        NT_EXPECT_EQ(library.waiting(), 0u);
        ecs::World& world = engine.world();
        NT_EXPECT(!findByName(world, house, "leaf1").isNull() && findByName(world, house, "floor0").isNull());
        u32 lights = 0;
        for (const Entity child : ecs::childrenOf(world, fire)) lights += world.has<LightSource>(child);
        NT_EXPECT_EQ(lights, 1u);
        NT_EXPECT(world.has<Collider>(house)); // its walls and floors
        // Rooms and furniture for whoever comes near, and not longer
        const u32 before = library.placed();
        settle({60, 0, 5});
        NT_EXPECT(!findByName(world, house, "floor0").isNull());
        NT_EXPECT(library.placed() > before + 3);
        settle({});
        NT_EXPECT(findByName(world, house, "floor0").isNull());
        // Trees in the distance are simpler ones, until somebody comes
        const Entity tree = library.place("Trees/Oak", 1, Transform::fromTranslation({200, 0, 0}));
        const auto shown = [&] { const ModelAsset* const m = world.get<ModelAsset>(tree); return m && m->model.path().find("_far") != StringView::kNotFound; };
        settle({});
        NT_EXPECT(shown());
        for (u32 i = 0; i < 4; ++i) settle({200, 0, 10});
        NT_EXPECT(world.has<ModelAsset>(tree) && !shown());
        library.clear();
        NT_EXPECT(!world.alive(house) && !world.alive(fire));
    }
    engine.shutdown();
}
#endif
