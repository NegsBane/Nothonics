#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Platform/FileSystem.h>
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

// Under the sky smoke rises; under a ceiling it is gone below it, or is not there at all.
NT_TEST(Models, SmokeKnowsWhatIsOverIt) {
    using models::Smoke;
    using models::smokeUnder;
    NT_EXPECT(smokeUnder(0.0f, 0.7f) == Smoke::Plume && smokeUnder(0.0f, 9.1f) == Smoke::Plume);
    NT_EXPECT(smokeUnder(3.18f, 1.4f) == Smoke::Wisp && smokeUnder(4.0f, 0.7f) == Smoke::Wisp && smokeUnder(2.4f, 0.9f) == Smoke::Wisp); // a hearth, a campfire in a dungeon, a cauldron in a room
    NT_EXPECT(smokeUnder(3.18f, 2.6f) == Smoke::None && smokeUnder(3.18f, 2.95f) == Smoke::None && smokeUnder(2.4f, 1.4f) == Smoke::None); // the pipe of a stove, the hood of a forge
    NT_EXPECT(smokeUnder(3.18f, 3.18f - models::kWispRoom) == Smoke::Wisp);
}

#if defined(NT_PACK_FOLDER) // there are no files on the Web
// A fire under a roof makes no smoke that could rise through a floor: a hearth has a wisp in its hood, and what it burns
// leaves by the chimney on the roof. Under the sky fires keep their plumes.
NT_TEST(Models, FiresUnderARoofDoNotSmokeThroughIt) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        const auto settle = [&](Vec3 seen) {
            for (u32 i = 0; i < 6; ++i) library.update(seen), engine.assets().finishLoading(), engine.update(1.0 / 60.0);
        };
        const auto lit = [&](u32 plumes, u32 wisps, u32 open, u32 roofed) {
            const models::ModelLibrary::Lit& is = library.lit();
            return is.plumes == plumes && is.wisps == wisps && is.open == open && is.roofed == roofed;
        };
        library.place("Works/Campfire", 1, Transform::fromTranslation({0, 0, 300}));
        settle({});
        NT_EXPECT(lit(1, 0, 1, 0)); // under the sky: its own smoke, and the fire as it is in the open
        library.place("Works/Campfire", 1, Transform::fromTranslation({4, 0, 300}), {.ceiling = 4.0f});
        settle({});
        NT_EXPECT(lit(1, 1, 1, 1)); // in a dungeon
        library.place("Furniture/Hearth", 1, Transform::fromTranslation({8, 0, 300}), {.ceiling = 3.18f});
        settle({});
        NT_EXPECT(lit(1, 2, 1, 2)); // in a house of cells: a wisp in its hood
        library.place("Furniture/Stove", 1, Transform::fromTranslation({12, 0, 300}), {.ceiling = 3.18f});
        settle({});
        NT_EXPECT(lit(1, 2, 1, 2)); // its pipe goes through the ceiling: nothing
        library.place("Buildings/Chimney", 1, Transform::fromTranslation({16, 5, 300}));
        settle({});
        NT_EXPECT(lit(2, 2, 1, 2));
        // A whole house: smoke over its chimney from afar, and with its rooms a fire in the hearth, and nothing more
        const Entity house = library.place("Buildings/House", 3, Transform::fromTranslation({60, 0, 0}), {.version = 1});
        settle({});
        NT_EXPECT(lit(3, 2, 1, 2));
        settle({60, 0, 5});
        NT_EXPECT(!findByName(engine.world(), house, "floor0").isNull() && lit(3, 2, 1, 3));
        library.clear();
    }
    engine.shutdown();
}

// Every building with a fire in its rooms has a chimney, with the place where the smoke comes out over all of its floors;
// only temples burn theirs on an altar.
NT_TEST(Models, HousesWithAHearthHaveAChimneyOverTheirRoofs) {
    static constexpr const char* const kKinds[] = {"Buildings/House", "Buildings/Shop", "Buildings/Tavern", "Buildings/Smithy", "Buildings/TowerHouse", "Landmarks/TowerFar", "Works/Wagon"};
    const auto file = [](StringView path, Array<u8>& out) { return platform::readFile(String::format(NT_PACK_FOLDER "/Models/%s", String(path).cStr()).cStr(), out) == platform::FileError::None; };
    u32 hearths = 0;
    for (const char* const name : kKinds) {
        const u32 kind = models::findKind(name);
        NT_REQUIRE(kind != models::kNoKind);
        for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
            if (!models::hasExtra(kind, version, models::Inside)) continue;
            geometry::ModelData outside, inside;
            NT_REQUIRE(geometry::loadModel(String::format("%s_%u.glb", name, version).view(), file, outside) && geometry::loadModel(String::format("%s_%u_inside.glb", name, version).view(), file, inside));
            f32 fires = 0.0f, highest = 0.0f, smoke = -1.0f; // highest: where somebody stands or something is put
            for (u32 n = 0; n < inside.nodes.size(); ++n) {
                const StringView called = inside.nodes[n].name.view();
                const f32 y = inside.worldMatrix(static_cast<i32>(n)).columns[3].y;
                if (called.startsWith("fire") || called.startsWith("put_Stove")) fires += 1.0f;
                if (called.startsWith("put_") || called.startsWith("ladder")) highest = max(highest, y);
                NT_EXPECT(!called.startsWith("smoke")); // none in a room
            }
            for (u32 n = 0; n < outside.nodes.size(); ++n) {
                if (outside.nodes[n].name.view().startsWith("smoke")) smoke = outside.worldMatrix(static_cast<i32>(n)).columns[3].y;
                else if (outside.nodes[n].name.view().startsWith("fire")) fires += 1.0f; // a forge under its roof
            }
            if (fires == 0.0f) continue;
            ++hearths;
            const bool good = smoke > highest + 2.0f && smoke > models::boundsOf(kind, version).max.y - 3.0f;
            if (!good) NT_LOG_ERROR("Models", "%s_%u: smoke at %.1f m, its highest floor at %.1f, its top at %.1f", name, version, static_cast<f64>(smoke), static_cast<f64>(highest), static_cast<f64>(models::boundsOf(kind, version).max.y));
            NT_EXPECT(good);
        }
    }
    NT_EXPECT(hearths >= 15);
}

// What blooms has a second picture for the winter, laid out as the first: a color for all of it made its lavender bright purple.
// A picture that is missing would leave flowers in the snow, and nothing else would say so
NT_TEST(Models, FlowersHaveAPictureForTheWinter) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        for (const char* const name : models::ModelLibrary::kWintered) {
            const auto file = engine.assets().load<RenderMaterial>(String::format("Materials/%s.material", name).view());
            const auto winter = engine.assets().load<RenderMaterial>(String::format("Materials/%sWinter.material", name).view());
            engine.assets().finishLoading();
            NT_EXPECT(file.get() && winter.get());
        }
        library.clear();
    }
    engine.shutdown();
}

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
