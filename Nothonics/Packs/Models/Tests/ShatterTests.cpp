#include "../Source/Shatter.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs;
using namespace nt::runtime;

// Water is told by its material or its name, and the straw that things lie on by its name: a seat of straw is a seat.
NT_TEST(Models, WhatFillsAThingIsToldByNameOrMaterial) {
    using models::Filling;
    using models::fillingOf;
    const StringView water[] = {"Water"}, pond[] = {"Works_Water", "Water@main"}, glaze[] = {"Glaze@main"}, mixed[] = {"Water", "Clay"}, straw[] = {"Straw"}, oak[] = {"WoodOak"};
    NT_EXPECT(fillingOf("water18", water) == Filling::Liquid && fillingOf("pool", pond) == Filling::Liquid && fillingOf("liquid2", glaze) == Filling::Liquid);
    NT_EXPECT(fillingOf("pot", mixed) == Filling::None && fillingOf("pot", glaze) == Filling::None && fillingOf("stave1", oak) == Filling::None && fillingOf("lid", {}) == Filling::None);
    NT_EXPECT(fillingOf("straw18", straw) == Filling::Straw && fillingOf("hay", oak) == Filling::Straw && fillingOf("seat", straw) == Filling::None);
}

#if defined(NT_PACK_FOLDER) // there are no files on the Web
// What a thing is filled with is no piece of it, in every model that breaks: nothing of a barrel's shape is left of the water.
NT_TEST(Models, FillingsAreNoPieces) {
    const auto file = [](StringView path, Array<u8>& out) { return platform::readFile(String::format(NT_PACK_FOLDER "/Models/Breakables/%s", String(path).cStr()).cStr(), out) == platform::FileError::None; };
    u32 wet = 0, bedded = 0;
    for (u32 kind = 0; kind < models::kinds(); ++kind) {
        if (!models::kindName(kind).startsWith("Breakables/")) continue;
        for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
            const String name = String::format("%s_%u", String(models::kindName(kind).substr(11)).cStr(), version);
            geometry::ModelData data, pieces;
            const bool shards = models::hasExtra(kind, version, models::Shards);
            NT_REQUIRE(geometry::loadModel(String::format("%s.glb", name.cStr()).view(), file, data));
            NT_REQUIRE(!shards || geometry::loadModel(String::format("%s_shards.glb", name.cStr()).view(), file, pieces));
            models::BreakableShape shape;
            NT_REQUIRE(models::shatter(data, shards ? &pieces : nullptr, shape));
            u32 solid = 0, liquids = 0, beds = 0;
            for (const geometry::NodeInfo& node : (shards ? pieces : data).nodes) {
                if (node.mesh < 0) continue;
                const StringView called = node.name.view();
                const bool water = called.startsWith("water") || called.startsWith("liquid"), straw = called.startsWith("straw") || called.startsWith("hay");
                liquids += water, beds += straw, solid += !water && !straw;
            }
            const u32 made = shape.model.data().pieces().size();
            const bool good = (shards || made == solid) && shape.holds == (liquids + beds > 0) && (liquids > 0) == (shape.liquid.min.x <= shape.liquid.max.x) && (beds > 0) == (shape.straw.min.x <= shape.straw.max.x);
            if (!good) NT_LOG_ERROR("Models", "%s: %u pieces of %u parts, %u of water and %u of straw", name.cStr(), made, solid, liquids, beds);
            NT_EXPECT(good);
            wet += liquids > 0, bedded += beds > 0;
            // Where it is: inside the thing, and what lies on straw is known
            const Aabb all = shape.model.data().bounds();
            if (liquids) NT_EXPECT(shape.liquid.min.y > all.min.y && shape.liquid.max.y < all.max.y && shape.liquid.max.x - shape.liquid.min.x > 0.3f);
            for (const u32 piece : shape.rests) NT_EXPECT(piece < made && shape.model.data().pieces()[piece].volume < 0.02f);
        }
    }
    NT_EXPECT(wet >= 1 && bedded >= 3);
}

// A barrel of water and a barrel of apples on straw: with the first stave that comes off, the apples fall, each for itself.
NT_TEST(Models, WhatLiesOnStrawFalls) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        const u32 kind = models::findKind("Breakables/Barrel");
        NT_REQUIRE(kind != models::kNoKind && models::versionsOf(kind) >= 3);
        physics::DestructibleDesc how;
        how.density = 600.0f, how.anchors = Aabb{{-9, -0.2f, -9}, {9, 0.03f, 9}}; // they stand
        const Entity water = library.placeBreakable(kind, 5, Transform::fromTranslation({0, 0, 0}), how, {.version = 2}), apples = library.placeBreakable(kind, 5, Transform::fromTranslation({4, 0, 0}), how, {.version = 3});
        const auto run = [&](u32 frames) {
            for (u32 i = 0; i < frames; ++i) engine.assets().finishLoading(), library.update({}), engine.update(1.0 / 60.0);
        };
        run(3);
        NT_REQUIRE(library.waiting() == 0 && engine.destructibleOf(water) && engine.destructibleOf(apples));
        run(30);
        NT_EXPECT(engine.destructibleOf(water)->groupCount() == 1 && engine.destructibleOf(apples)->groupCount() == 1); // nothing falls by itself
        const u32 staves = engine.destructibleOf(apples)->data().pieces().size();
        const Entity both[] = {water, apples};
        for (const Entity barrel : both) {
            physics::StrikeDesc blow;
            blow.point = Vec3{barrel == water ? 0.0f : 4.0f, 0.5f, 0.4f}, blow.impulse = {0, 0, -40}, blow.radius = 0.2f, blow.pieces = 2;
            engine.destructibleOf(barrel)->strike(blow);
        }
        run(3);
        // Two staves, and every apple
        const physics::Destructible& left = *engine.destructibleOf(apples);
        u32 alone = 0, largest = 0;
        for (u32 g = 0; g < left.groupCount(); ++g) alone += left.group(g).pieces.size() == 1, largest = max(largest, left.group(g).pieces.size());
        NT_EXPECT(alone >= 6 && largest + alone == staves && largest > staves / 2);
        NT_EXPECT(engine.destructibleOf(water)->groupCount() >= 2 && engine.destructibleOf(water)->groupCount() <= 4);
        library.clear();
    }
    engine.shutdown();
}

// Every version of everything that breaks is one thing until then, and falls apart when it is let go.
NT_TEST(Models, WhatBreaksHoldsTogether) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        struct Thing {
            Entity entity;
            u32 kind, version;
        };
        physics::DestructibleDesc how;
        how.density = 600.0f;
        Array<Thing> things;
        for (u32 kind = 0; kind < models::kinds(); ++kind) {
            if (!models::kindName(kind).startsWith("Breakables/")) continue;
            for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
                things.push({library.placeBreakable(kind, 5, Transform::fromTranslation({static_cast<f32>(things.size()) * 4.0f, 0, 0}), how, {.version = version}), kind, version});
            }
        }
        NT_EXPECT(things.size() > 50 && library.waiting() == 0);
        library.update({});
        NT_EXPECT_EQ(library.waiting(), things.size());
        engine.assets().finishLoading(), library.update({}), engine.update(1.0 / 60.0);
        NT_EXPECT_EQ(library.waiting(), 0u);
        for (const Thing& thing : things) {
            const Breakable* const breakable = engine.world().get<Breakable>(thing.entity);
            const physics::Destructible* const whole = engine.destructibleOf(thing.entity);
            const Aabb should = models::boundsOf(thing.kind, thing.version);
            const auto name = String::format("%s_%u", String(models::kindName(thing.kind)).cStr(), thing.version);
            if (!breakable || !whole) {
                NT_LOG_ERROR("Models", "%s does not break", name.cStr());
                NT_EXPECT(breakable && whole);
                continue;
            }
            const Aabb is = breakable->model->data().bounds();
            const u32 pieces = breakable->model->data().pieces().size();
            const bool good = whole->groupCount() == 1 && pieces >= 4 && pieces < 90 && distance(is.min, should.min) < 0.03f && distance(is.max, should.max) < 0.03f;
            if (!good) NT_LOG_ERROR("Models", "%s: %u pieces in %u groups, %.2f x %.2f x %.2f m", name.cStr(), pieces, whole->groupCount(), static_cast<f64>(is.size().x), static_cast<f64>(is.size().y), static_cast<f64>(is.size().z));
            NT_EXPECT(good);
        }
        library.clear();
    }
    engine.shutdown();
}

// Every chest has a lid that goes up, in its own time or at once, and it still breaks then.
NT_TEST(Models, ChestsOpenTheirLids) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        const u32 kind = models::findKind("Breakables/Chest"), crate = models::findKind("Breakables/Crate");
        NT_REQUIRE(kind != models::kNoKind && models::versionsOf(kind) >= 3);
        physics::DestructibleDesc how;
        how.density = 600.0f, how.anchors = Aabb{{-9, -0.2f, -9}, {9, 0.03f, 9}}; // it stands
        Array<Entity> chests;
        for (u32 version = 1; version <= models::versionsOf(kind); ++version) chests.push(library.placeBreakable(kind, 5, Transform::fromTranslation({static_cast<f32>(version) * 4.0f, 0, 0}), how, {.version = version}));
        const Entity early = library.placeBreakable(kind, 7, Transform::fromTranslation({0, 0, 6}), how), box = library.placeBreakable(crate, 7, Transform::fromTranslation({0, 0, 12}), how);
        NT_EXPECT(library.open(early, 0.5f) && library.opened(early)); // before it is there: it comes open
        const auto run = [&](u32 frames) {
            for (u32 i = 0; i < frames; ++i) engine.assets().finishLoading(), library.update({}), engine.update(1.0 / 60.0);
        };
        run(3);
        NT_REQUIRE(library.waiting() == 0);
        NT_EXPECT(!library.open(box) && !library.opened(box) && !library.open(Entity{})); // a crate has no lid to lift
        const auto high = [&](Entity chest) { return engine.world().get<Breakable>(chest)->model->data().bounds().max.y; };
        const auto parts = [&](Entity chest) { return engine.world().get<Breakable>(chest)->model->data().pieces().size(); };
        NT_EXPECT(high(early) > 0.85f && engine.destructibleOf(early) && engine.destructibleOf(early)->data().bounds().max.y > 0.85f);
        for (const Entity chest : chests) {
            const f32 shut = high(chest);
            const u32 before = parts(chest);
            NT_EXPECT(shut < 0.8f && !library.opened(chest));
            NT_EXPECT(library.open(chest, 0.5f) && library.opened(chest) && !library.open(chest, 0.5f));
            // At once it is the thing that breaks with its lid up, and has nothing in it. The lid takes its time
            NT_EXPECT(high(chest) > shut + 0.25f && parts(chest) + 1 == before && library.lifted(chest) == 0.0f);
            run(15);
            NT_EXPECT(library.lifted(chest) > 0.3f && library.lifted(chest) < 0.95f);
            run(20);
            // Open: the lid stands up behind it, and all of it still holds together
            const physics::Destructible* const whole = engine.destructibleOf(chest);
            NT_REQUIRE(whole != nullptr);
            NT_EXPECT(library.lifted(chest) == 1.0f && library.opened(chest));
            NT_EXPECT(whole->intact() && whole->groupCount() == 1 && whole->data().bounds().max.y == high(chest));
            NT_EXPECT(engine.world().get<Breakable>(chest)->model->data().bounds().min.z > -0.55f); // and not far behind it: it stands at a wall
        }
        // An open one is smashed like any other, and one that is in pieces does not open
        engine.destructibleOf(chests[0])->shatter();
        run(2);
        NT_EXPECT(engine.destructibleOf(chests[0])->groupCount() > 3);
        const Entity late = library.placeBreakable(kind, 9, Transform::fromTranslation({0, 0, 18}), how);
        run(3);
        engine.destructibleOf(late)->shatter();
        run(2);
        NT_EXPECT(!library.open(late) && !library.opened(late));
        // At once
        const Entity now = library.placeBreakable(kind, 11, Transform::fromTranslation({0, 0, 24}), how);
        run(3);
        NT_EXPECT(library.open(now, 0.0f) && high(now) > 0.85f && library.lifted(now) == 1.0f);
        library.clear();
    }
    engine.shutdown();
}
#endif
