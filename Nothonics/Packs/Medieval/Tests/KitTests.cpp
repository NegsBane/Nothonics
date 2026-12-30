#include <Nothonics/Packs/Medieval/Kit.h>

#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::medieval;
using namespace nt::runtime;

namespace {
Vec3 placeOf(const ecs::World& world, Entity entity) { return world.get<WorldTransform>(entity)->matrix.toMat4().columns[3].xyz(); }
} // namespace

// The fire of a brazier is where the brazier is: moved, knocked over, and until it is smashed.
NT_TEST(MedievalKit, FireGoesAlong) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    MedievalKit kit;
    NT_REQUIRE(kit.make(engine));
    ecs::World& world = engine.world();
    world.create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{physics::Shape::makeBox({20, 0.5f, 20}), {}, {}, false});
    const auto run = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) engine.update(1.0 / 60.0);
    };
    const Kind kinds[] = {Kind::Brazier, Kind::Torch};
    for (const Kind kind : kinds) {
        const Entity thing = kit.place(kind, {1, 0.01f, 2}, 0.5f), fire = world.get<Smashable>(thing)->light;
        engine.assets().finishLoading(), kit.update();
        // A test page for the Web has no files beside it, so the models of the pack Models never arrive there
        if (kit.waiting()) NT_SKIP("the models are not here");
        world.getMut<Breakable>(thing)->desc.toughness = 1e9f; // only by blows
        run(30);
        NT_REQUIRE(!fire.isNull() && world.has<EffectPlayer>(fire) && world.has<LightSource>(fire) && world.has<AudioSource>(fire));
        const Vec3 before = inverse(world.get<LocalTransform>(thing)->value).transformPoint(placeOf(world, fire));
        NT_EXPECT(kind == Kind::Torch || before.y > 0.65f); // in the bowl
        const physics::BodyId body = engine.destructibleOf(thing)->group(0).body;
        const Vec3 was = placeOf(world, fire);
        engine.physics().setVelocity(body, {1.8f, 0.5f, 0});
        run(120);
        NT_EXPECT(distance(placeOf(world, fire), was) > 0.3f);
        const Vec3 after = inverse(world.get<LocalTransform>(thing)->value).transformPoint(placeOf(world, fire));
        NT_EXPECT_NEAR(distance(before, after), 0.0f, 0.03f);
        NT_EXPECT(world.get<EffectPlayer>(fire)->playing);
        engine.smashing().strike(thing, {.at = engine.smashing().middleOf(thing), .ruins = true});
        run(2);
        NT_EXPECT(!world.get<EffectPlayer>(fire)->playing);
        world.destroyRecursive(thing);
        NT_EXPECT(!world.alive(fire));
        run(2);
    }
}
