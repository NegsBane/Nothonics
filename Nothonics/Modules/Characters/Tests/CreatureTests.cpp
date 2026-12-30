// How animals and monsters attack, without a GPU.

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;
using physics::Shape;

namespace {
using Look = CreatureLook;
using Act = Creature::Act;

struct Body {
    const char* name;
    Look::Plan plan;
    Look::Head head = Look::Head::Wolf;
    Look::Tail tail = Look::Tail::Bushy;
    Look::Form form = Look::Form::Usual;
    bool flies = false;
    f32 size = 1.0f;
};
// One of every plan, and of those whose head, tail or form makes them attack in another way
constexpr Body kBodies[] = {
    {"wolf", Look::Plan::Beast},
    {"bear", Look::Plan::Beast, Look::Head::Bear, Look::Tail::Stub},
    {"lion", Look::Plan::Beast, Look::Head::Lion, Look::Tail::Tuft},
    {"horse", Look::Plan::Beast, Look::Head::Horse},
    {"boar", Look::Plan::Beast, Look::Head::Boar, Look::Tail::Stub},
    {"lizard with a sting", Look::Plan::Beast, Look::Head::Lizard, Look::Tail::Sting},
    {"dragon", Look::Plan::Beast, Look::Head::Lizard, Look::Tail::Spiked, Look::Form::Usual, false, 3.0f},
    {"rat", Look::Plan::Beast, Look::Head::Rat, Look::Tail::Thin, Look::Form::Usual, false, 0.5f},
    {"spider", Look::Plan::Spider},
    {"scorpion", Look::Plan::Scorpion},
    {"crab", Look::Plan::Crab},
    {"ant", Look::Plan::Insect, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Ant},
    {"mantis", Look::Plan::Insect, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Mantis},
    {"beetle", Look::Plan::Insect, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Beetle},
    {"hornet", Look::Plan::Insect, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Hornet},
    {"centipede", Look::Plan::Centipede},
    {"serpent", Look::Plan::Serpent},
    {"worm", Look::Plan::Worm},
    {"slug", Look::Plan::Slug},
    {"kraken", Look::Plan::Kraken, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Usual, false, 2.5f},
    {"jelly", Look::Plan::Jelly},
    {"bloom", Look::Plan::Bloom},
    {"bird in the air", Look::Plan::Bird, Look::Head::Eagle, Look::Tail::Feathers, Look::Form::Usual, true},
    {"bird on the ground", Look::Plan::Bird, Look::Head::Eagle, Look::Tail::Feathers},
    {"bat", Look::Plan::Bird, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Bat, true},
    {"mound", Look::Plan::Mound},
    {"tree", Look::Plan::Tree, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Usual, false, 1.6f},
    {"wisp", Look::Plan::Floater, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Wisp},
    {"wave", Look::Plan::Floater, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Wave},
    {"rats", Look::Plan::Swarm, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Rat},
    {"bats", Look::Plan::Swarm, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Bat},
    {"shark", Look::Plan::Fish, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Shark},
    {"whale", Look::Plan::Fish, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Whale},
    {"spook", Look::Plan::Spook, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Umbrella},
    {"head that flies", Look::Plan::Spook, Look::Head::Wolf, Look::Tail::Bushy, Look::Form::Head},
};
constexpr f32 kStep = 1.0f / 60.0f;
constexpr const char* kActs[] = {"ready", "bite", "claw", "slam", "sting", "breath", "cast", "charge"};
} // namespace

// Whatever a body attacks with (jaws, a paw, the front legs, the end of a tail, an arm, all of a swarm) is drawn back first,
// is much nearer to what stands before it when the blow counts, and is back where it was afterwards.
NT_TEST(Creature, EveryAttackReachesOutAndComesBack) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{Shape::makeBox({60, 0.5f, 60}), {}, {}, false});
    u32 plans = 0;
    for (const Body& body : kBodies) {
        Look look;
        look.plan = body.plan, look.head = body.head, look.tail = body.tail, look.form = body.form, look.flies = body.flies, look.detail = 3.0f;
        CreatureKit kit;
        makeCreatureMesh(look, kit);
        Creature creature;
        creature.create(engine, kit, {0, 0.05f, 0}, 0.0f, body.size);
        plans |= 1u << static_cast<u32>(body.plan);
        const auto run = [&](f32 seconds) {
            for (u32 i = 0; i < static_cast<u32>(seconds / kStep); ++i) creature.update(kStep), engine.update(static_cast<f64>(kStep));
        };
        run(0.5f);
        // Somebody of a man's height at most, right where it reaches
        const Vec3 target = creature.feet() + creature.facing() * (creature.reach() + 0.3f) + Vec3{0, min(0.5f * creature.height(), 1.0f), 0};
        // What it likes best, what it does now and then, and what it does from afar
        const Act acts[] = {creature.favorite(0), creature.favorite(2), creature.kit().rig.necks.empty() ? Act::Cast : Act::Breath};
        for (u32 a = 0; a < 3; ++a) {
            if (a == 1 && acts[1] == acts[0]) continue;
            // Left and right take turns: the third blow comes from the side of the first
            f32 rest[3] = {}, strike[3] = {}, farthest[3] = {}, took[3] = {}, landed[3] = {};
            bool struck[3] = {};
            f32 lowest = 9.0f;
            Vec3 where{};
            for (u32 blow = 0; blow < 3; ++blow) {
                NT_EXPECT(creature.act(acts[a]));
                const f32 expected = creature.untilStrike();
                farthest[blow] = 0.0f;
                for (u32 i = 0; i < 600 && creature.busy(); ++i) {
                    run(kStep);
                    took[blow] += kStep;
                    const f32 far = distance(creature.striker(), target);
                    if (!struck[blow]) farthest[blow] = max(farthest[blow], far);
                    lowest = min(lowest, creature.striker().y);
                    if (!struck[blow] && creature.untilStrike() <= 0.0f) where = creature.striker();
                    if (!struck[blow] && creature.strikes()) struck[blow] = true, strike[blow] = far, landed[blow] = took[blow], NT_EXPECT(abs(took[blow] - expected) < 2.5f * kStep);
                }
                NT_EXPECT(!creature.busy());
                run(0.6f);
                rest[blow] = distance(creature.striker(), target);
            }
            const f32 measure = creature.reach();
            const f32 gained = rest[0] - strike[2], drawn = farthest[2] - rest[0], off = abs(rest[2] - rest[0]);
            NT_LOG_INFO("CharactersTests", "%-20s %-7s rest %.2f strike %.2f (nearer by %.2f, %.0f%% of reach) drawn back %.2f, back within %.2f, lands after %.2f s of %.2f, at %.2f %.2f %.2f, lowest %.2f, aim %.2f %.2f",
                       
                        body.name, kActs[static_cast<u32>(acts[a])], static_cast<f64>(rest[0]), static_cast<f64>(strike[2]), static_cast<f64>(gained), static_cast<f64>(100.0f * gained / measure), static_cast<f64>(drawn),
                        static_cast<f64>(off), static_cast<f64>(landed[2]), static_cast<f64>(took[2]), static_cast<f64>(where.x), static_cast<f64>(where.y), static_cast<f64>(where.z), static_cast<f64>(lowest), static_cast<f64>(target.y), static_cast<f64>(target.z));
            if (!NT_EXPECT(lowest > -0.06f * measure - 0.02f)) NT_LOG_ERROR("CharactersTests", "%s: %s goes %.2f m into the ground", body.name, kActs[static_cast<u32>(acts[a])], static_cast<f64>(-lowest));
            const bool afar = a == 2;
            if (!NT_EXPECT(struck[0] && struck[1] && struck[2])) NT_LOG_ERROR("CharactersTests", "%s: %s never lands", body.name, kActs[static_cast<u32>(acts[a])]);
            if (!NT_EXPECT(gained > (afar ? 0.04f : 0.2f) * measure)) NT_LOG_ERROR("CharactersTests", "%s: %s comes only %.2f m nearer", body.name, kActs[static_cast<u32>(acts[a])], static_cast<f64>(gained));
            if (!NT_EXPECT(off < 0.2f * measure + 0.03f)) NT_LOG_ERROR("CharactersTests", "%s: after %s it is %.2f m from where it was", body.name, kActs[static_cast<u32>(acts[a])], static_cast<f64>(off));
        }
        creature.destroy();
        engine.update(static_cast<f64>(kStep));
    }
    NT_EXPECT_EQ(plans, (1u << (static_cast<u32>(Look::Plan::Spook) + 1)) - 1u); // none left out
    engine.shutdown();
}

// What is large takes longer than what is small, for the same blow.
NT_TEST(Creature, LargeOnesAreSlower) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    Look look;
    look.detail = 3.0f;
    CreatureKit kit;
    makeCreatureMesh(look, kit);
    Creature small, large;
    small.create(engine, kit, {0, 0.05f, 0}, 0.0f, 0.5f), large.create(engine, kit, {5, 0.05f, 0}, 0.0f, 3.0f);
    NT_EXPECT(small.act(Act::Bite) && large.act(Act::Bite));
    NT_EXPECT(large.untilStrike() > 1.4f * small.untilStrike());
    NT_EXPECT(small.untilStrike() > 0.25f && large.untilStrike() < 0.9f);
    small.destroy(), large.destroy();
    engine.shutdown();
}

// A model can say where its joints lie. Everything that is measured from them follows, and a bird whose folded wings are a shape of their own has two joints more for them.
NT_TEST(Creature, AModelHasBonesOfItsOwn) {
    Look look;
    look.plan = Look::Plan::Bird, look.head = Look::Head::Eagle, look.tail = Look::Tail::Feathers;
    CreatureKit usual, own;
    makeCreatureRig(look, usual);
    const u32 count = usual.skeleton.jointCount();
    Array<Vec3> places;
    for (u32 i = 0; i < count + 2; ++i) places.push(Vec3{0.01f * static_cast<f32>(i), 0.3f + 0.02f * static_cast<f32>(i), -0.015f * static_cast<f32>(i)});
    look.places = places.data(), look.placeCount = places.size(), look.tucks = true;
    makeCreatureRig(look, own);
    NT_REQUIRE(own.skeleton.jointCount() == count + 2);
    for (u32 i = 0; i < count + 2; ++i) {
        const i32 parent = own.skeleton.parents[i];
        NT_EXPECT(distance(own.skeleton.rest[i].translation, parent < 0 ? places[i] : places[i] - places[static_cast<u32>(parent)]) < 1e-5f);
    }
    for (const CreatureRig::Leg& leg : own.rig.legs) NT_EXPECT(distance(leg.stands, places[leg.foot]) < 1e-5f);
    NT_EXPECT(usual.rig.wings[0].tucked < 0 && own.rig.wings[0].tucked == static_cast<i32>(count) && own.rig.wings[1].tucked == static_cast<i32>(count + 1));
}
