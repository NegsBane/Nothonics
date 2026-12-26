// Fights of many, those who are led, looks from words, and riding, without a GPU.

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Characters/Leader.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Breakable.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;
using physics::Shape;

namespace {
struct Field final : FrayRules {
    Engine engine;
    PersonKit person;
    CreatureKit wolf;
    Fray fray;
    Leader leader;
    u32 hits = 0, fallen = 0, parries = 0;
    f32 harm = 0.3f; // of a blow: the part of all health
    bool ready = false;

    Field() {
        ready = static_cast<bool>(engine.initialize(nullptr));
        if (!ready) return;
        engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{Shape::makeBox({60, 0.5f, 60}), {}, {}, false});
        makeFolk(engine, {}, person);
        makeCreature(engine, {}, wolf);
        fray.create(engine, *this, 3);
        leader.create(engine, fray);
    }
    ~Field() { fray.clear(), engine.shutdown(); }
    f32 worth(const Strike& strike) override { return ++hits, harm * strike.worth; }
    void stopped(const Strike&, bool parried) override { parries += parried; }
    void falls(FrayMember&, const Strike&) override { ++fallen; }
    Arms sword() const {
        Arms arms;
        arms.reach = 0.95f;
        return arms;
    }
    void run(f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds * 60.0f); ++i) {
            leader.update(1.0f / 60.0f), fray.update(1.0f / 60.0f);
            leader.step(1.0f / 60.0f), fray.step(1.0f / 60.0f);
            engine.update(1.0 / 60.0);
            fray.late();
        }
    }
};
} // namespace

NT_TEST(Fray, TwoSidesFightUntilOneHasFallen) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter friends[2];
    Creature wolves[3];
    for (u32 i = 0; i < 2; ++i) friends[i].create(field.engine, field.person, field.sword(), {static_cast<f32>(i) * 1.5f, 0.05f, 3}, 0.0f), field.fray.add(friends[i], 0);
    for (u32 i = 0; i < 3; ++i) wolves[i].create(field.engine, field.wolf, {static_cast<f32>(i) * 1.6f - 1.0f, 0.05f, -3}, kPi), field.fray.add(wolves[i], 1);
    field.run(40.0f);
    NT_EXPECT(field.hits > 3);
    NT_EXPECT(field.fallen >= 2);
    for (Fighter& f : friends) f.destroy();
    for (Creature& w : wolves) w.destroy();
}

NT_TEST(Fray, FriendsFollowWhoeverIsLed) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter friends[3];
    u32 ids[3];
    for (u32 i = 0; i < 3; ++i) friends[i].create(field.engine, field.person, field.sword(), {static_cast<f32>(i) * 1.5f, 0.05f, 0}, 0.0f), ids[i] = field.fray.add(friends[i], 0);
    for (u32 i = 1; i < 3; ++i) field.fray.find(ids[i])->leader = ids[0], field.fray.find(ids[i])->place = i - 1;
    field.leader.lead(ids[0]);
    field.leader.wish.move = {0, 1};
    field.run(4.0f);
    field.leader.wish.move = {};
    field.run(3.0f);
    const Vec3 at = friends[0].person.feet();
    NT_EXPECT(length(at) > 6.0f);
    for (u32 i = 1; i < 3; ++i) NT_EXPECT(distance(friends[i].person.feet(), at) < 6.0f);
    field.leader.leadNext(ids);
    NT_EXPECT_EQ(field.leader.led(), ids[1]);
    NT_EXPECT_EQ(field.fray.find(ids[0])->leader, ids[1]);
    for (Fighter& f : friends) f.destroy();
}

// Whoever strikes at a box right before them hits it, however long the weapon is.
NT_TEST(Fray, BlowsAtThingsLand) {
    const f32 reaches[] = {0.4f, 0.95f, 1.5f}, gaps[] = {0.45f, 0.8f, 1.1f};
    for (const f32 reach : reaches) {
        for (const f32 gap : gaps) {
            Field field;
            NT_REQUIRE(field.ready);
            geometry::FractureSettings pieces;
            pieces.pieces = 24;
            BreakableModel model;
            NT_REQUIRE(model.build(nullptr, geometry::makeCube(Vec3{0.9f}).toMesh(), pieces, {}));
            Breakable breakable;
            breakable.model = &model;
            breakable.desc.toughness = 1e9f; // only by blows
            const Entity box = field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 0.45f, -0.45f - gap})}, breakable, Smashable{.blows = 9});
            Arms arms = field.sword();
            arms.reach = reach;
            Fighter fighter;
            fighter.create(field.engine, field.person, arms, {0, 0.05f, 0}, 0.0f);
            field.leader.lead(field.fray.add(fighter, 0));
            field.run(0.3f);
            for (u32 i = 0; i < 4; ++i) field.leader.wish.attack = true, field.run(1.5f);
            if (!NT_EXPECT(field.engine.world().get<Smashable>(box)->taken >= 3)) NT_LOG_ERROR("CharactersTests", "reach %.2f from %.2f m: %u of 4 blows", static_cast<f64>(reach), static_cast<f64>(gap), field.engine.world().get<Smashable>(box)->taken);
            fighter.destroy();
        }
    }
}

NT_TEST(Mount, CarriesAPersonAndLetsThemOff) {
    Field field;
    NT_REQUIRE(field.ready);
    Creature animal;
    animal.create(field.engine, field.wolf, {0, 0.05f, 0}, 0.0f, 1.6f);
    Mount mount;
    mount.create(animal);
    Person rider;
    rider.create(field.engine, field.person, {1.2f, 0.05f, 0}, 0.0f);
    NT_EXPECT(mount.reachable(rider));
    mount.getOn(rider);
    for (u32 i = 0; i < 180; ++i) mount.ride({0, 0, -5}, false, false, 1.0f / 60.0f), animal.update(1.0f / 60.0f), field.engine.update(1.0 / 60.0);
    NT_EXPECT(animal.feet().z < -5.0f);
    NT_EXPECT(rider.sits());
    mount.getOff();
    NT_EXPECT(!rider.sits() && distance(rider.feet(), animal.feet()) < 3.0f);
    rider.destroy(), animal.destroy();
}

NT_TEST(Folk, WordsMakeALook) {
    JsonDocument json;
    NT_REQUIRE(json.parse("{\"female\":true,\"garment\":\"robe\",\"ears\":\"long\",\"skin\":\"#112233\",\"headgear\":\"greatHelm\",\"unknown\":3}"));
    FolkLook look;
    readFolk(json.root(), look);
    NT_EXPECT(look.female && look.garment == FolkLook::Garment::Robe && look.ears == FolkLook::Ears::Long && look.headgear == FolkLook::Headgear::GreatHelm);
    NT_EXPECT_EQ(look.skin, 0x112233u);
}

// Each plan with each form grows a body with a sound mesh, also those that leave parts out
NT_TEST(Creature, EveryShapeGrows) {
    using Look = CreatureLook;
    const auto grows = [](Look::Plan plan, Look::Form form) {
        Look look;
        look.plan = plan, look.form = form, look.detail = 3.0f;
        CreatureKit kit;
        makeCreatureMesh(look, kit);
        bool sound = !kit.mesh.indices.empty() && kit.mesh.joints.size() == kit.mesh.positions.size();
        for (const u32 i : kit.mesh.indices) sound &= i < kit.mesh.positions.size();
        return sound;
    };
    for (u32 plan = 0; plan <= static_cast<u32>(Look::Plan::Spook); ++plan) NT_EXPECT(grows(static_cast<Look::Plan>(plan), Look::Form::Usual));
    for (u32 form = static_cast<u32>(Look::Form::Umbrella); form <= static_cast<u32>(Look::Form::Cloth); ++form) NT_EXPECT(grows(Look::Plan::Spook, static_cast<Look::Form>(form)));
    for (u32 form = static_cast<u32>(Look::Form::Wisp); form <= static_cast<u32>(Look::Form::Cloud); ++form) NT_EXPECT(grows(Look::Plan::Floater, static_cast<Look::Form>(form)));
}

// --- How a fight flows --------------------------------------------------------------------------------------------------------------

namespace {
// Somebody who is led, and one who stands before them and does nothing
struct Duel {
    Field field;
    Fighter hero, foe;
    u32 heroId = 0, foeId = 0;
    explicit Duel(f32 apart, f32 harm = 0.0f) {
        if (!field.ready) return;
        field.harm = harm;
        hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f);
        foe.create(field.engine, field.person, field.sword(), {0, 0.05f, -apart}, kPi);
        heroId = field.fray.add(hero, 0), foeId = field.fray.add(foe, 1);
        field.fray.frozen = true;
        field.leader.lead(heroId);
        field.run(0.3f);
    }
    ~Duel() { hero.destroy(), foe.destroy(); }
    f32 apart() const { return distance(hero.person.feet(), foe.person.feet()); }
};
} // namespace

// Three blows in a row, each from where the one before has ended, all land within two seconds
NT_TEST(Fray, AChainOfThreeBlowsLands) {
    Duel duel(1.5f);
    NT_REQUIRE(duel.field.ready);
    for (u32 i = 0; i < 8; ++i) duel.field.leader.wish.attack = true, duel.field.run(0.25f);
    NT_EXPECT(duel.field.hits >= 3);
    NT_EXPECT(duel.hero.attacks() >= 3u);
}

// What is asked for a moment too early is not lost: the next blow, a dodge out of a blow, a blow after being hit
NT_TEST(Fray, WhatIsAskedTooEarlyIsDoneAsSoonAsItCan) {
    Duel duel(4.0f);
    NT_REQUIRE(duel.field.ready);
    Leader::Wish& wish = duel.field.leader.wish;
    wish.attack = true, duel.field.run(0.05f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Attack && duel.hero.attack() == Attack::Slash);
    wish.attack = true; // while the arm still goes back
    duel.field.run(0.6f);
    NT_EXPECT_EQ(duel.hero.attacks(), 2u);
    NT_EXPECT(duel.hero.attack() == Attack::Backhand);
    duel.field.run(0.15f);
    NT_EXPECT(duel.hero.striking());
    wish.dodge = true; // the blade is on its way: not yet
    duel.field.run(0.05f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Attack);
    duel.field.run(0.25f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Dodge);
    duel.field.run(1.2f);
    duel.hero.hurt(BodyPart::Chest, 0.0f, duel.hero.chest(), {0, 0, 1});
    duel.field.run(0.1f);
    wish.attack = true; // still bent over the blow
    duel.field.run(0.05f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Hurt);
    duel.field.run(0.3f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Attack);
    // But not for long: a second later nobody means it any more
    duel.field.run(2.0f);
    duel.hero.hurt(BodyPart::Chest, 0.0f, duel.hero.chest(), {0, 0, 3});
    wish.attack = true;
    duel.field.run(1.0f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Ready);
}

// A blow at somebody who stands a little too far takes a longer step, and lands. Nobody is run over
NT_TEST(Fray, ALongStepClosesTheGap) {
    const f32 gaps[] = {1.2f, 1.9f, 2.5f};
    for (const f32 apart : gaps) {
        Duel duel(apart);
        NT_REQUIRE(duel.field.ready);
        duel.field.leader.wish.attack = true;
        duel.field.run(1.2f);
        if (!NT_EXPECT_EQ(duel.field.hits, 1u)) NT_LOG_ERROR("CharactersTests", "from %.1f m: %u hits, now %.2f m apart", static_cast<f64>(apart), duel.field.hits, static_cast<f64>(duel.apart()));
        NT_EXPECT(duel.apart() > 0.9f);
    }
    // Out of all reach it stays the short step that it was
    Duel duel(5.5f);
    NT_REQUIRE(duel.field.ready);
    duel.field.leader.wish.attack = true;
    duel.field.run(1.2f);
    NT_EXPECT_EQ(duel.field.hits, 0u);
    NT_EXPECT(duel.apart() > 4.6f);
}

// The guard, raised while the arm still goes back, takes the blow back
NT_TEST(Fray, TheGuardTakesBackABlow) {
    Duel duel(4.0f);
    NT_REQUIRE(duel.field.ready);
    Leader::Wish& wish = duel.field.leader.wish;
    wish.attack = true, duel.field.run(0.1f);
    const f32 left = duel.hero.stamina;
    wish.block = true, duel.field.run(0.1f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Ready && duel.hero.blocks());
    NT_EXPECT(duel.hero.stamina > left);
    // Whoever holds the guard up can still strike from behind it, and it is too late once the blade is on its way
    wish.attack = true, duel.field.run(0.2f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Attack);
    wish.block = false, duel.field.run(1.5f);
    wish.attack = true, duel.field.run(0.4f);
    wish.block = true, duel.field.run(0.05f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Attack);
}

// A blade that bites holds for a moment; a heavy blow drives them farther back than a light one, and they reel
NT_TEST(Fray, BlowsCarryWeight) {
    f32 driven[2] = {};
    for (u32 heavy = 0; heavy < 2; ++heavy) {
        Duel duel(1.5f, 0.1f);
        NT_REQUIRE(duel.field.ready);
        const Vec3 stood = duel.foe.person.feet();
        (heavy ? duel.field.leader.wish.heavy : duel.field.leader.wish.attack) = true;
        bool held = false, reeled = false;
        for (u32 i = 0; i < 100; ++i) duel.field.run(1.0f / 60.0f), held |= duel.hero.stopped() && duel.foe.stopped(), reeled |= duel.foe.reels();
        NT_EXPECT_EQ(duel.field.hits, 1u);
        NT_EXPECT(held);
        NT_EXPECT_EQ(reeled, heavy == 1);
        driven[heavy] = stood.z - duel.foe.person.feet().z;
    }
    NT_EXPECT(driven[0] > 0.12f && driven[0] < 0.5f);
    NT_EXPECT(driven[1] > driven[0] * 1.6f && driven[1] < 1.2f);
}

// A guard that comes up at the last moment throws the blade aside: whoever struck stands open
NT_TEST(Fray, AParryOpensThem) {
    Duel duel(1.4f);
    NT_REQUIRE(duel.field.ready);
    duel.field.leader.wish.block = true;
    duel.field.run(0.1f);
    NT_EXPECT(duel.hero.parries());
    Strike blow;
    blow.by = duel.foeId, blow.to = duel.heroId, blow.at = duel.hero.chest(), blow.push = {0, 0, 1};
    duel.field.fray.strike(blow);
    NT_EXPECT_EQ(duel.field.parries, 1u);
    NT_EXPECT_EQ(duel.field.hits, 0u);
    NT_EXPECT(duel.foe.open() && duel.foe.stopped() && duel.hero.stopped());
}

// Three around one who only stands there: their blows come one after the other, some are only made as if, and after their
// blows they are out of reach again for a while
NT_TEST(Fray, FoesTakeTurnsAndDoNotStrikeLikeClockwork) {
    Field field;
    NT_REQUIRE(field.ready);
    field.harm = 0.0f;
    Fighter hero, foes[3];
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f);
    field.leader.lead(field.fray.add(hero, 0));
    FrayMember* minds[3];
    for (u32 i = 0; i < 3; ++i) {
        foes[i].create(field.engine, field.person, field.sword(), {static_cast<f32>(i) * 2.0f - 2.0f, 0.05f, -4.0f}, kPi);
        minds[i] = field.fray.find(field.fray.add(foes[i], 1));
        minds[i]->skill = 0.7f;
    }
    u32 seen[3] = {}, blows = 0, together = 0, takenBack = 0, away = 0;
    bool struck[3] = {}, ready[3] = {true, true, true};
    f32 since = 9.0f, farthest[3] = {};
    for (u32 frame = 0; frame < 60 * 45; ++frame) {
        for (u32 i = 0; i < 3; ++i) ready[i] = foes[i].act() == Fighter::Act::Ready;
        field.run(1.0f / 60.0f);
        since += 1.0f / 60.0f;
        for (u32 i = 0; i < 3; ++i) {
            const f32 far = distance(foes[i].person.feet(), hero.person.feet());
            if (foes[i].attacks() != seen[i]) {
                if (seen[i] && !struck[i]) ++takenBack;
                if (farthest[i] > 2.6f) ++away;
                seen[i] = foes[i].attacks(), struck[i] = false, farthest[i] = 0.0f, ++blows;
                // The first of a row of blows waits for its turn; the ones that follow go on
                if (ready[i]) together += since < field.fray.between - 0.03f, since = 0.0f;
            }
            struck[i] |= foes[i].striking();
            farthest[i] = max(farthest[i], far);
        }
    }
    NT_EXPECT(blows > 20);
    NT_EXPECT_EQ(together, 0u);
    NT_EXPECT(takenBack >= 2);
    NT_EXPECT(away >= 3);
    NT_EXPECT(field.hits > 5);
    hero.destroy();
    for (Fighter& f : foes) f.destroy();
}

// A blow that the one who is led lands takes the camera along for a moment, and it comes back
NT_TEST(Leader, TheCameraFeelsABlow) {
    Duel duel(1.5f);
    NT_REQUIRE(duel.field.ready);
    Leader& leader = duel.field.leader;
    leader.shake.distance = {}, leader.shake.angles = {}; // only the kick is left
    leader.wish.attack = true;
    f32 most = 0.0f, last = 0.0f;
    for (u32 i = 0; i < 120; ++i) {
        duel.field.run(1.0f / 60.0f);
        const Vec3 seen = leader.follow(1.0f / 60.0f).translation;
        last = dot(seen - leader.camera.pose().transform().translation, Vec3{0, 0, -1}); // the foe stands that way
        most = max(most, last);
    }
    NT_EXPECT_EQ(duel.field.hits, 1u);
    NT_EXPECT(most > 0.03f && most < 0.3f);
    NT_EXPECT(abs(last) < 0.005f);
}
