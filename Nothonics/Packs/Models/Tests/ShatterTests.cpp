#include <Nothonics/Core/Log.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs;
using namespace nt::runtime;

#if defined(NT_PACK_FOLDER) // there are no files on the Web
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
#endif
