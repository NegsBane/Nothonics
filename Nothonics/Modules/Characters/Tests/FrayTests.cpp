// Fights of many, those who are led, looks from words, and riding, without a GPU.

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Characters/Leader.h>
#include <Nothonics/Characters/Towed.h>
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
    u32 shafts = 0, shots = 0;
    Vec3 shotTo{}; // which way whoever let the last one go looked
    void shoots(FrayMember& by, FrayMember*) override { ++shots, shotTo = by.facing(); }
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
    f32 worth(const Strike& strike) override { return ++hits, shafts += strike.shaft, harm * strike.worth; }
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

// Companions who come when there is a fight find room: behind the eye where there is some, never in a wall, on somebody,
// beside an enemy, behind a wall or where the game says no; and where there is no room at all, that is said
NT_TEST(Fray, CompanionsFindRoomBesideThem) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter hero, foe, friends[3];
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f);
    foe.create(field.engine, field.person, field.sword(), {0, 0.05f, -3.0f}, kPi);
    const u32 led = field.fray.add(hero, 0);
    field.fray.add(foe, 1);
    field.fray.frozen = true;
    field.run(0.2f);
    const FrayMember& near = *field.fray.find(led);
    const Vec3 eye{0, 1.6f, 3.4f}, ahead{0, 0, -1};
    const auto anywhere = [](Vec3) { return true; };
    // On open ground they come behind the eye, each on a place of their own
    Vec3 places[3];
    for (u32 i = 0; i < 3; ++i) {
        bool unseen = false;
        NT_REQUIRE(field.fray.roomNear(near, i, eye, ahead, anywhere, places[i], unseen));
        NT_EXPECT(unseen && places[i].z > eye.z + 0.5f && abs(places[i].y) < 0.05f);
        friends[i].create(field.engine, field.person, field.sword(), places[i] + Vec3{0, 0.05f, 0}, 0.0f), field.fray.add(friends[i], 0);
        field.run(0.05f);
        for (u32 k = 0; k < i; ++k) NT_EXPECT(distance(places[i], places[k]) > 0.8f);
    }
    for (Fighter& f : friends) field.fray.remove(field.fray.memberOf(f.person.entity)->id), f.destroy();
    // A wall behind them: now they come beside, in the picture, not in the wall and not beyond it
    field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 1.5f, 2.0f})}, Collider{Shape::makeBox({8, 1.5f, 0.3f}), {}, {}, false});
    field.run(0.1f);
    for (u32 i = 0; i < 3; ++i) {
        Vec3 at;
        bool unseen = true;
        NT_REQUIRE(field.fray.roomNear(near, i, eye, ahead, anywhere, at, unseen));
        NT_EXPECT(!unseen && at.z < 1.3f && distance(at, hero.person.feet()) > 1.0f && distance(at, hero.person.feet()) < 4.0f);
        NT_EXPECT(distance(at, foe.person.feet()) > 2.2f); // not into the arms of the enemy
    }
    // Where the game says no (water, say, on their left), nobody comes
    {
        Vec3 at;
        bool unseen;
        NT_REQUIRE(field.fray.roomNear(near, 0, eye, ahead, [](Vec3 place) { return place.x > 0.2f; }, at, unseen));
        NT_EXPECT(at.x > 0.2f);
    }
    // No room on somebody, in a wall, or in the air
    Vec3 at = hero.person.feet() + Vec3{0.3f, 0, 0};
    NT_EXPECT(!field.fray.roomAt(near, at));
    at = {1.0f, 0, 2.0f};
    NT_EXPECT(!field.fray.roomAt(near, at));
    at = {100.0f, 0, 0};
    NT_EXPECT(!field.fray.roomAt(near, at));
    at = {1.6f, 0.4f, 0.3f};
    NT_EXPECT(field.fray.roomAt(near, at) && abs(at.y) < 0.02f);
    // Walled in all around: there is none
    field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 1.5f, -1.2f})}, Collider{Shape::makeBox({8, 1.5f, 0.3f}), {}, {}, false});
    field.engine.world().create(LocalTransform{Transform::fromTranslation({1.2f, 1.5f, 0})}, Collider{Shape::makeBox({0.3f, 1.5f, 8}), {}, {}, false});
    field.engine.world().create(LocalTransform{Transform::fromTranslation({-1.2f, 1.5f, 0})}, Collider{Shape::makeBox({0.3f, 1.5f, 8}), {}, {}, false});
    field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 1.5f, 1.2f})}, Collider{Shape::makeBox({8, 1.5f, 0.3f}), {}, {}, false});
    field.run(0.1f);
    bool unseen;
    NT_EXPECT(!field.fray.roomNear(near, 0, eye, ahead, anywhere, at, unseen));
    hero.destroy(), foe.destroy();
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
    NT_EXPECT(ecs::parentOf(field.engine.world(), rider.entity).isNull()); // and goes no way that the horse goes
    NT_EXPECT(!rider.sits() && distance(rider.feet(), animal.feet()) < 3.0f);
    rider.destroy(), animal.destroy();
}

// A wagon behind a horse that turns: it follows its own way, cuts the corner, and leans on a slope
NT_TEST(Towed, FollowsAroundABend) {
    const auto level = [](Vec3 at) { return Vec3{at.x, 0, at.z}; };
    Towed wagon;
    Transform at = wagon.follow({0, 0, 0}, {0, 0, 1}, level);
    NT_EXPECT(distance(at.translation, Vec3{0, 0, -wagon.reach}) < 0.01f && at.rotation.rotate({0, 0, 1}).z > 0.99f);
    Vec3 horse{};
    for (u32 i = 0; i < 100; ++i) horse.z += 0.1f, at = wagon.follow(horse, {0, 0, 1}, level);
    NT_EXPECT_NEAR(wagon.rolled(), 10.0f, 0.1f);
    f32 widest = 0.0f;
    for (u32 i = 0; i < 100; ++i) horse.x += 0.1f, at = wagon.follow(horse, {1, 0, 0}, level), widest = max(widest, at.translation.z);
    NT_EXPECT(widest < horse.z + 0.01f && at.rotation.rotate({0, 0, 1}).x > 0.99f); // never farther out than the horse went
    NT_EXPECT_NEAR(distance(at.translation, horse), wagon.reach, 0.01f);
    at = wagon.follow(horse + Vec3{100, 0, 0}, {0, 0, -1}, level); // whistled for: behind it at once
    NT_EXPECT(distance(at.translation, horse + Vec3{100, 0, wagon.reach}) < 0.01f);
    at = wagon.follow(horse + Vec3{100, 0, 0}, {0, 0, -1}, [](Vec3 p) { return Vec3{p.x, -0.3f * p.z, p.z}; });
    NT_EXPECT(at.rotation.rotate({0, 0, 1}).y > 0.2f);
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

// One blow at a beast that stands so far away and so far aside of where the player looks, and steps aside meanwhile: how many land
namespace {
Arms armed(f32 from, f32 reach, f32 pace, bool pole) { // as the medieval pack arms them
    Arms arms;
    arms.from = from, arms.reach = reach, arms.thick = pole ? 0.035f : 0.055f, arms.pace = pace;
    if (pole) arms.second = -0.42f, arms.point = 0.7f, arms.twoHanded = arms.thrusts = true;
    return arms;
}
u32 blowsThatLand(const char* name, const Arms& arms, f32 slips, f32 size = 1.0f) {
    constexpr f32 kApart[] = {0.9f, 1.2f, 1.6f, 2.0f, 2.5f}, kAside[] = {-0.7f, 0.0f, 0.4f};
    Field field;
    if (!field.ready) return 0;
    field.harm = 0.0f;
    u32 landed = 0;
    String table;
    for (const f32 apart : kApart) {
        for (const f32 aside : kAside) {
            Fighter hero;
            Creature wolf;
            hero.create(field.engine, field.person, arms, {0, 0.05f, 0}, 0.0f);
            wolf.create(field.engine, field.wolf, {apart * sin(aside), 0.05f, -apart * cos(aside)}, kPi, size);
            const u32 led = field.fray.add(hero, 0);
            field.fray.add(wolf, 1);
            field.fray.frozen = true, field.hits = field.shafts = 0;
            field.leader.lead(led);
            field.run(0.2f);
            field.leader.wish.attack = true;
            for (u32 i = 0; i < 48; ++i) {
                field.run(1.0f / 60.0f);
                if (i < 18) wolf.push({clamp(slips - wolf.velocity().x, 0.0f, 0.4f), 0, 0});
            }
            table += field.shafts ? " s" : field.hits ? " x" : " .", landed += field.hits > 0;
            field.leader.leave(), field.fray.clear(), hero.destroy(), wolf.destroy();
        }
        table += "  ";
    }
    NT_LOG_INFO("CharactersTests", "%s, %.1f m/s aside, size %.1f:%s (%u of 15)", name, static_cast<f64>(slips), static_cast<f64>(size), table.cStr(), landed);
    return landed;
}
} // namespace
NT_TEST(Leader, EveryWeaponHitsNearAndFar) {
    for (u32 slips = 0; slips < 2; ++slips) {
        const f32 aside = 1.5f * static_cast<f32>(slips);
        NT_EXPECT(blowsThatLand("sword", Field().sword(), aside) >= 14);
        NT_EXPECT(blowsThatLand("pole", armed(0.25f, 1.1f, 0.95f, true), aside) >= 14);
        NT_EXPECT(blowsThatLand("dagger", armed(0.06f, 0.32f, 1.4f, false), aside) >= 12); // up to two meters away
    }
}

// What runs past, and what is small, is hit as well: the blade alone went by them. But not whoever stands behind a wall,
// behind one's back or out of reach
NT_TEST(Leader, ABlowForgivesALittle) {
    const Arms arms[] = {Field().sword(), armed(0.25f, 1.1f, 0.95f, true), armed(0.06f, 0.32f, 1.4f, false)};
    constexpr const char* kNames[] = {"sword", "pole", "dagger"};
    for (u32 i = 0; i < 3; ++i) {
        NT_EXPECT(blowsThatLand(kNames[i], arms[i], 3.5f) >= 12);
        NT_EXPECT(blowsThatLand(kNames[i], arms[i], 2.0f, 0.45f) >= 12);
    }
    constexpr Vec3 kNot[] = {{0, 0.05f, -1.6f}, {0, 0.05f, 1.5f}, {0, 0.05f, -4.2f}};
    for (u32 i = 0; i < 3; ++i) {
        Field field;
        NT_REQUIRE(field.ready);
        if (!i) field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 1, -0.95f})}, Collider{Shape::makeBox({2, 1, 0.05f}), {}, {}, false});
        Fighter hero;
        Creature wolf;
        hero.create(field.engine, field.person, arms[0], {0, 0.05f, 0}, 0.0f);
        wolf.create(field.engine, field.wolf, kNot[i], kPi);
        const u32 led = field.fray.add(hero, 0);
        field.fray.add(wolf, 1);
        field.fray.frozen = true;
        field.leader.lead(led);
        field.run(0.2f);
        field.leader.wish.attack = true;
        field.run(0.9f);
        NT_EXPECT_EQ(field.hits, 0u);
        hero.destroy(), wolf.destroy();
    }
}

// The point of a pole does all of it, and its shaft half, to whoever has come too near for the point
NT_TEST(Leader, APoleStrikesNearWithItsShaft) {
    for (u32 far = 0; far < 2; ++far) {
        Field field;
        NT_REQUIRE(field.ready);
        Fighter hero;
        Creature wolf;
        hero.create(field.engine, field.person, armed(0.25f, 1.1f, 0.95f, true), {0, 0.05f, 0}, 0.0f);
        wolf.create(field.engine, field.wolf, {0, 0.05f, far ? -2.0f : -0.9f}, kPi);
        const u32 led = field.fray.add(hero, 0), beast = field.fray.add(wolf, 1);
        field.fray.frozen = true;
        field.leader.lead(led);
        field.run(0.2f);
        field.leader.wish.attack = true;
        field.run(0.9f);
        NT_EXPECT_EQ(field.hits, 1u);
        NT_EXPECT_NEAR(field.fray.find(beast)->health, far ? 0.7f : 0.85f, 0.001f);
        hero.destroy(), wolf.destroy();
    }
}

// Whoever looks back at the camera, and walks toward it, turns around first and shoots then: ahead, and not over the shoulder
NT_TEST(Leader, TurnsAroundBeforeTheShot) {
    for (u32 walks = 0; walks < 2; ++walks) {
        for (u32 spell = 0; spell < 2; ++spell) {
            Field field;
            NT_REQUIRE(field.ready);
            Arms bow;
            bow.bow = true;
            Fighter hero;
            hero.create(field.engine, field.person, bow, {0, 0.05f, 0}, 0.0f);
            field.leader.lead(field.fray.add(hero, 0));
            field.run(0.1f);
            field.leader.wish.move = {0, -1}; // toward the camera
            field.run(0.8f);
            NT_EXPECT(dot(hero.facing(), field.leader.camera.ahead()) < -0.8f);
            if (!walks) field.leader.wish.move = {}, field.run(0.3f);
            (spell ? field.leader.wish.cast : field.leader.wish.attack) = true;
            field.run(1.0f / 60.0f);
            NT_EXPECT(hero.act() == Fighter::Act::Cast);
            f32 seconds = 0.0f;
            for (; field.shots == 0 && seconds < 1.5f; seconds += 1.0f / 60.0f) field.run(1.0f / 60.0f);
            NT_EXPECT_EQ(field.shots, 1u);
            NT_EXPECT(seconds < 0.8f);
            NT_EXPECT(dot(field.shotTo, field.leader.camera.ahead()) > 0.9f);
            hero.destroy();
        }
    }
}

// With a bow a blow is an arrow, and only an arrow, whatever spell is ready. The spell has a key of its own
NT_TEST(Leader, ABowShootsAndTheSpellKeyCasts) {
    Duel duel(6.0f);
    NT_REQUIRE(duel.field.ready);
    Arms bow;
    bow.bow = true;
    duel.hero.equip(bow);
    Leader::Wish& wish = duel.field.leader.wish;
    wish.attack = true, duel.field.run(0.1f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Cast && duel.hero.looses());
    duel.field.run(2.0f);
    wish.cast = true, duel.field.run(0.1f);
    NT_EXPECT(duel.hero.act() == Fighter::Act::Cast && !duel.hero.looses());
    duel.field.run(2.0f);
    wish.attack = wish.cast = true, duel.field.run(0.1f); // both at once: the spell, which was asked for by name
    NT_EXPECT(duel.hero.act() == Fighter::Act::Cast && !duel.hero.looses());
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
    for (u32 frame = 0; frame < 60 * 90; ++frame) {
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
    NT_LOG_INFO("CharactersTests", "%u blows, %u taken back, %u from out of reach, %u hits", blows, takenBack, away, field.hits);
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

// Under a ceiling the camera shakes downwards as it likes, and upwards only as far as there is room: nobody looks through it
NT_TEST(Leader, AShakenCameraStaysBelowTheCeiling) {
    Duel duel(1.5f);
    NT_REQUIRE(duel.field.ready);
    Leader& leader = duel.field.leader;
    for (u32 i = 0; i < 30; ++i) duel.field.run(1.0f / 60.0f), leader.follow(1.0f / 60.0f);
    const Vec3 rest = leader.camera.pose().position;
    const f32 ceiling = rest.y + leader.camera.radius + 0.03f;
    duel.field.engine.world().create(LocalTransform{Transform::fromTranslation({rest.x, ceiling + 0.5f, rest.z})}, Collider{Shape::makeBox({3, 0.5f, 3}), {}, {}, false});
    duel.field.run(2.0f / 60.0f);
    leader.shake.distance = {0, 0.6f, 0}, leader.shake.angles = {};
    leader.shake.add(1.0f);
    f32 highest = rest.y, lowest = rest.y;
    for (u32 i = 0; i < 40; ++i) {
        duel.field.run(1.0f / 60.0f);
        const Vec3 seen = leader.follow(1.0f / 60.0f).translation;
        highest = max(highest, seen.y), lowest = min(lowest, seen.y);
    }
    NT_EXPECT(distance(leader.camera.pose().position, rest) < 0.01f); // the ceiling alone does not move it
    NT_EXPECT(lowest < rest.y - 0.15f);
    NT_EXPECT(highest < ceiling - 0.8f * leader.camera.radius);
}

// Whatever the mouse reports and however long a frame takes, the view turns only as the player turns it: never more
// than a hand can in one frame, never by itself, and all of what a hand does, at once
NT_TEST(Leader, NoFrameTurnsTheViewFurtherThanAHand) {
    Duel duel(6.0f);
    NT_REQUIRE(duel.field.ready);
    Field& field = duel.field;
    Leader& leader = field.leader;
    leader.shake.scale = 0.0f, leader.kick = 0.0f; // blows shake it on purpose
    Fighter friends[2];
    u32 ids[3] = {duel.heroId, 0, 0};
    for (u32 i = 0; i < 2; ++i) {
        friends[i].create(field.engine, field.person, field.sword(), {1.5f + static_cast<f32>(i), 0.05f, 1.0f}, 1.0f + static_cast<f32>(i));
        ids[i + 1] = field.fray.add(friends[i], 0);
        field.fray.find(ids[i + 1])->leader = duel.heroId;
    }
    u32 luck = 12345;
    const auto random = [&luck]() { return luck = luck * 1664525u + 1013904223u, static_cast<f32>(luck >> 8) / 16777216.0f; };
    Vec3 before = leader.follow(1.0f / 60.0f).rotation.rotate({0, 0, -1});
    f32 most = 0.0f, yaw = leader.camera.angles.yaw, wrong = 0.0f;
    u32 jumps = 0;
    for (u32 frame = 0; frame < 3000; ++frame) {
        // Mostly a hand: slow, with a fast turn now and then. Sometimes a frame hangs, and sometimes the device reports a jump
        const bool hangs = frame % 157 == 156, jump = frame % 211 == 210, flick = frame % 90 < 6;
        const f32 dt = hangs ? 0.2f + 1.5f * random() : 1.0f / 60.0f;
        Vec2 look{(random() - 0.5f) * (flick ? 1.6f : 0.08f), (random() - 0.5f) * 0.03f};
        if (jump) look.x = random() < 0.5f ? 4.0f : -2.6f, ++jumps;
        leader.wish.look = look;
        leader.wish.move = {random() - 0.5f, random() - 0.5f};
        if (frame % 401 == 400) leader.lead(ids[(frame / 401) % 3]); // the player becomes another one
        const f32 asked = jump ? clamp(look.x, -leader.mostTurn, leader.mostTurn) : look.x;
        leader.update(dt), field.fray.update(dt);
        for (f32 stepped = 0.0f; stepped < min(dt, 0.1f); stepped += 1.0f / 60.0f) leader.step(1.0f / 60.0f), field.fray.step(1.0f / 60.0f);
        field.engine.update(static_cast<f64>(dt));
        field.fray.late();
        const Vec3 now = leader.follow(dt).rotation.rotate({0, 0, -1});
        most = max(most, acos(clamp(dot(now, before), -1.0f, 1.0f)));
        before = now;
        // A hand's turn is all there at once: nothing is left out or added, and nothing else turns the view
        yaw = wrapAngle(yaw + asked);
        if (!jump) wrong = max(wrong, abs(wrapAngle(leader.camera.angles.yaw - yaw)));
        yaw = leader.camera.angles.yaw;
    }
    NT_LOG_INFO("CharactersTests", "The view turned %.2f rad at most in a frame, with %u jumps of the device; %.5f rad beside the hand", static_cast<f64>(most), jumps, static_cast<f64>(wrong));
    NT_EXPECT(jumps > 10);
    NT_EXPECT(most <= leader.mostTurn + 0.01f);
    NT_EXPECT(wrong < 1e-4f);
    for (Fighter& f : friends) f.destroy();
}

// Somebody else is led, or the one who is led was made anew: the view goes on looking where the player looked
NT_TEST(Leader, TheViewStaysWhenAnotherOneIsLed) {
    Duel duel(6.0f);
    NT_REQUIRE(duel.field.ready);
    Field& field = duel.field;
    Leader& leader = field.leader;
    Fighter other, again;
    other.create(field.engine, field.person, field.sword(), {2.0f, 0.05f, 1.0f}, -2.0f); // faces another way
    const u32 otherId = field.fray.add(other, 0);
    leader.wish.look = {1.3f, 0.2f};
    field.run(1.0f / 60.0f);
    leader.wish.look = {};
    const f32 yaw = leader.camera.angles.yaw, pitch = leader.camera.angles.pitch;
    NT_EXPECT_NEAR(yaw, 1.3f, 1e-4f);
    leader.lead(otherId);
    NT_EXPECT_EQ(leader.led(), otherId);
    for (u32 i = 0; i < 40; ++i) field.run(1.0f / 60.0f), leader.follow(1.0f / 60.0f);
    NT_EXPECT_NEAR(leader.camera.angles.yaw, yaw, 1e-4f);
    // Gone and made anew, as when they put on other clothes
    field.fray.remove(otherId), other.destroy();
    again.create(field.engine, field.person, field.sword(), {2.0f, 0.05f, 1.0f}, 0.4f);
    const u32 againId = field.fray.add(again, 0);
    leader.lead(againId);
    NT_EXPECT_EQ(leader.led(), againId);
    for (u32 i = 0; i < 10; ++i) field.run(1.0f / 60.0f), leader.follow(1.0f / 60.0f);
    NT_EXPECT_NEAR(leader.camera.angles.yaw, yaw, 1e-4f);
    NT_EXPECT_NEAR(leader.camera.angles.pitch, pitch, 1e-4f);
    // Only after leave() does it look the way the first one faces
    leader.leave();
    other.create(field.engine, field.person, field.sword(), {-2.0f, 0.05f, 1.0f}, -1.0f);
    leader.lead(field.fray.add(other, 0));
    NT_EXPECT_NEAR(leader.camera.angles.yaw, -1.0f, 1e-4f);
    other.destroy(), again.destroy();
}

// Whoever falls lies on the ground, not half a meter above it, and stands on it again when they are helped up
NT_TEST(Fray, TheFallenLieOnTheGround) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter hero, guard;
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 6}, 0.0f), guard.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f);
    field.leader.lead(field.fray.add(hero, 0));
    const u32 id = field.fray.add(guard, 0);
    field.run(0.5f);
    field.fray.wound(id, 0.0f);
    field.run(2.0f);
    NT_EXPECT(field.fray.find(id)->down);
    NT_EXPECT_NEAR(guard.person.feet().y, 0.0f, 0.03f);
    field.fray.heal(id, 0.3f);
    field.run(1.0f);
    NT_EXPECT(!field.fray.find(id)->down && abs(guard.person.feet().y) < 0.06f);
    hero.destroy(), guard.destroy();
}

// --- Hunters, errands and the end of the world --------------------------------------------------------------------------------------

// Whoever hunts comes from far away, without having seen anybody, and nobody is in a fight until they are there. An ordinary
// foe stays where it is
NT_TEST(Fray, HuntersComeFromFarAwayAndOthersDoNot) {
    Field field;
    NT_REQUIRE(field.ready);
    field.harm = 0.0f;
    Fighter hero, raider, idler;
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 20}, 0.0f);
    raider.create(field.engine, field.person, field.sword(), {0, 0.05f, -30}, 0.0f); // looks the other way
    idler.create(field.engine, field.person, field.sword(), {12, 0.05f, -30}, 0.0f);
    raider.speeds.runCost = 0.0f; // it has a long way to run
    field.leader.lead(field.fray.add(hero, 0));
    const u32 hunts = field.fray.add(raider, 1), stays = field.fray.add(idler, 1);
    field.fray.find(hunts)->hunts = true;
    field.run(3.0f);
    NT_EXPECT(raider.person.feet().z > -26.0f);
    NT_EXPECT(!field.fray.fighting(0) && !field.fray.find(hunts)->awake);
    field.run(14.0f);
    NT_EXPECT(distance(raider.person.feet(), hero.person.feet()) < 4.0f);
    NT_EXPECT(field.fray.fighting(0) && field.hits > 0);
    NT_EXPECT(distance(idler.person.feet(), {12, 0, -30}) < 1.0f && !field.fray.find(stays)->awake);
    // They are gone from its sight, far away: it is no fight any more, but it comes after them
    hero.person.teleport({-40, 0.05f, -45}, 0.0f);
    field.run(1.5f);
    NT_EXPECT(!field.fray.fighting(0));
    field.run(24.0f);
    NT_EXPECT(distance(raider.person.feet(), hero.person.feet()) < 4.0f);
    hero.destroy(), raider.destroy(), idler.destroy();
}

// Those who are ahead wait for the others by walking: they arrive together
NT_TEST(Fray, HuntersComeAsABand) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter hero, band[4];
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 45}, 0.0f);
    field.leader.lead(field.fray.add(hero, 0));
    for (u32 i = 0; i < 4; ++i) {
        band[i].create(field.engine, field.person, field.sword(), {static_cast<f32>(i) * 1.2f, 0.05f, i ? -30.0f : -50.0f}, 0.0f);
        field.fray.find(field.fray.add(band[i], 1))->hunts = true;
    }
    const auto off = [&](u32 i) { return distance(band[i].person.feet(), hero.person.feet()); };
    NT_EXPECT(off(0) - off(1) > 18.0f);
    for (u32 i = 0; i < 40 && off(1) > 16.0f; ++i) field.run(1.0f);
    NT_EXPECT(off(1) < 17.0f);
    NT_EXPECT(off(0) - off(1) < 10.0f);
    hero.destroy();
    for (Fighter& f : band) f.destroy();
}

// Where there is no way, whoever is on it stands still instead of running at the wall
NT_TEST(Fray, NobodyRunsWhereThereIsNoWay) {
    struct Closed final : FrayRules {
        f32 worth(const Strike&) override { return 0.0f; }
        void falls(FrayMember&, const Strike&) override {}
        bool sees(Vec3, Vec3) const override { return false; }
        Vec3 way(const FrayMember&, Vec3 from, Vec3) override { return from; }
    };
    Field field;
    NT_REQUIRE(field.ready);
    Closed rules;
    Fray fray;
    fray.create(field.engine, rules, 5);
    Fighter hero, raider;
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 9}, 0.0f), raider.create(field.engine, field.person, field.sword(), {0, 0.05f, -9}, kPi);
    fray.find(fray.add(hero, 0))->led = true;
    fray.find(fray.add(raider, 1))->hunts = true;
    for (u32 i = 0; i < 180; ++i) fray.update(1.0f / 60.0f), fray.step(1.0f / 60.0f), field.engine.update(1.0 / 60.0), fray.late();
    NT_EXPECT(distance(raider.person.feet(), {0, 0, -9}) < 0.3f);
    fray.clear(), hero.destroy(), raider.destroy();
}

// Somebody with an errand walks there by themselves, and goes back when they were pushed away
NT_TEST(Fray, WorkersWalkToTheirPlaceAndComeBackToIt) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter hero, worker;
    hero.create(field.engine, field.person, field.sword(), {15, 0.05f, 15}, 0.0f), worker.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f);
    field.leader.lead(field.fray.add(hero, 0));
    field.fray.befriend(0, 2);
    FrayMember& who = *field.fray.find(field.fray.add(worker, 2));
    who.peaceful = true, who.post = {-12, 0, 4}, who.goes = true;
    who.work.clip = String("TreeChopping_Loop"), who.work.at = {-13.5f, 0, 4};
    field.run(1.5f);
    NT_EXPECT(who.goes && worker.person.feet().x < -1.0f);
    field.run(8.0f);
    NT_EXPECT(!who.goes && distance(worker.person.feet(), who.post) < 0.8f);
    worker.person.teleport({-6, 0.05f, 4}, 0.0f);
    field.run(6.0f);
    NT_EXPECT(distance(worker.person.feet(), who.post) < 0.8f);
    hero.destroy(), worker.destroy();
}

// The end of the world is said once for each push, after a moment, and not to somebody who slides along it
NT_TEST(Leader, PushesAtTheEndOfTheWorldAreToldOnce) {
    constexpr u32 kUnseen = 4;
    Field field;
    NT_REQUIRE(field.ready);
    Fighter hero;
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f);
    field.leader.lead(field.fray.add(hero, 0));
    Collider wall{Shape::makeBox({20, 5, 0.3f}), {}, {}, false};
    wall.filter.layers = kUnseen;
    field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 4, -4})}, wall);
    u32 told = 0;
    Vec3 beyond;
    const auto go = [&](Vec2 way, f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds * 60.0f); ++i) {
            field.leader.wish.move = way;
            field.run(1.0f / 60.0f + 1e-4f);
            told += field.leader.pushes(kUnseen, 1.0f / 60.0f, beyond);
        }
    };
    go({0, 1}, 0.4f);
    NT_EXPECT_EQ(told, 0u); // on the way there
    go({0, 1}, 4.0f);
    NT_EXPECT_EQ(told, 1u);
    NT_EXPECT(beyond.z < -4.0f);
    go({0, 0}, 1.0f), go({0, 1}, 1.0f);
    NT_EXPECT_EQ(told, 2u);
    go({0, 0}, 1.0f), go({0.9f, 0.4f}, 2.0f); // along it
    NT_EXPECT_EQ(told, 2u);
    go({0, -1}, 1.0f);
    NT_EXPECT_EQ(told, 2u);
    hero.destroy();
}

// Whoever holds a post fights those who come near it, and is not lured away from it. Held by a snare, nobody hops
NT_TEST(Fray, GuardsHoldTheirPosts) {
    Field field;
    NT_REQUIRE(field.ready);
    field.harm = 0.0f;
    Fighter guard, bait;
    guard.create(field.engine, field.person, field.sword(), {0, 0.05f, 0}, 0.0f), bait.create(field.engine, field.person, field.sword(), {0, 0.05f, -7}, kPi);
    FrayMember& who = *field.fray.find(field.fray.add(guard, 0));
    who.holds = 8.0f;
    FrayMember& foe = *field.fray.find(field.fray.add(bait, 1));
    foe.led = true;
    field.run(4.0f);
    NT_EXPECT(who.awake && distance(guard.person.feet(), bait.person.feet()) < 3.0f);
    bait.person.teleport({0, 0.05f, -16}, kPi); // away from the post, and still in sight
    field.run(9.0f);
    NT_EXPECT(distance(guard.person.feet(), {0, 0, 0}) < 2.5f);
    // Caught: it wants to go on, but does not jump for it
    foe.led = false, foe.hunts = true, foe.swift = 0.05f;
    bait.speeds.walk = bait.speeds.run = bait.speeds.sprint = 0.07f;
    f32 highest = 0.0f;
    for (u32 i = 0; i < 180; ++i) field.run(1.0f / 60.0f + 1e-4f), highest = max(highest, bait.person.feet().y);
    NT_EXPECT(highest < 0.1f);
    guard.destroy(), bait.destroy();
}

// An order to go somewhere comes first while there is no way to those it sees
NT_TEST(Fray, WhoeverSeesFoesBehindBarsGoesWhereTheyAreSent) {
    struct Barred final : FrayRules {
        f32 worth(const Strike&) override { return 0.0f; }
        void falls(FrayMember&, const Strike&) override {}
        bool sees(Vec3, Vec3) const override { return true; }
        Vec3 way(const FrayMember&, Vec3 from, Vec3 to) override { return to.z > 0.0f ? from : to; } // nobody gets to the south
    };
    Field field;
    NT_REQUIRE(field.ready);
    Barred rules;
    Fray fray;
    fray.create(field.engine, rules, 5);
    Fighter hero, raider;
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 4}, 0.0f), raider.create(field.engine, field.person, field.sword(), {0, 0.05f, -4}, kPi);
    fray.find(fray.add(hero, 0))->led = true;
    FrayMember& who = *fray.find(fray.add(raider, 1));
    const auto run = [&](f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds * 60.0f); ++i) fray.update(1.0f / 60.0f), fray.step(1.0f / 60.0f), field.engine.update(1.0 / 60.0), fray.late();
    };
    run(2.0f);
    NT_EXPECT(who.awake && distance(raider.person.feet(), {0, 0, -4}) < 0.6f);
    who.post = {6, 0, -2}, who.goes = true;
    run(6.0f);
    NT_EXPECT(!who.goes && distance(raider.person.feet(), who.post) < 0.8f);
    fray.clear(), hero.destroy(), raider.destroy();
}

// Somebody who keeps the leader company stays beside them, where one sees them, also when they run
// Something is built where they stand, beside a wall: they step aside on their own side of it
NT_TEST(Fray, WhoeverStandsWhereSomethingIsBuiltStepsAside) {
    Field field;
    NT_REQUIRE(field.ready);
    field.engine.world().create(LocalTransform{Transform::fromTranslation({0, 1.5f, -1.0f})}, Collider{Shape::makeBox({9, 1.5f, 0.15f}), {}, {}, false});
    Fighter people[2];
    for (u32 i = 0; i < 2; ++i) people[i].create(field.engine, field.person, field.sword(), {static_cast<f32>(i) * 5.0f, 0.02f, 0}, 0.0f);
    const FrayMember& builder = *field.fray.find(field.fray.add(people[0], 0));
    const FrayMember& other = *field.fray.find(field.fray.add(people[1], 0));
    field.run(0.2f);
    const Vec3 stays = other.feet();
    field.fray.makeWay({0, 0, 0.6f}, {1.5f, 1.5f});
    NT_EXPECT(builder.feet().z > -0.8f && (abs(builder.feet().x) > 1.5f || builder.feet().z > 2.1f));
    NT_EXPECT(distance(other.feet(), stays) < 0.01f);
}

// With a sword in the hand a spell is for the foe at the middle of the picture all the same
NT_TEST(Leader, SeeksSomebodyForASpell) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter caster, foe;
    caster.create(field.engine, field.person, field.sword(), {0, 0.02f, 0}, 0.0f), foe.create(field.engine, field.person, field.sword(), {0.6f, 0.02f, -12.0f}, 0.0f);
    field.leader.lead(field.fray.add(caster, 0));
    const u32 enemy = field.fray.add(foe, 1);
    field.fray.frozen = true;
    field.leader.camera.angles.yaw = 0.0f;
    field.run(0.5f);
    NT_EXPECT(field.leader.meant() == nullptr && field.leader.sought() == field.fray.find(enemy));
    field.leader.camera.angles.yaw = kPi;
    field.run(0.5f);
    for (u32 i = 0; i < 90; ++i) field.leader.follow(1.0f / 60.0f); // the camera goes around them
    NT_EXPECT(field.leader.sought() == nullptr);
}

NT_TEST(Fray, CompanyWalksBesideTheLeader) {
    Field field;
    NT_REQUIRE(field.ready);
    Fighter hero, friends[2];
    hero.create(field.engine, field.person, field.sword(), {0, 0.05f, 40}, 0.0f);
    const u32 led = field.fray.add(hero, 0);
    for (u32 i = 0; i < 2; ++i) {
        friends[i].create(field.engine, field.person, field.sword(), {static_cast<f32>(i), 0.05f, 43}, 0.0f);
        FrayMember& who = *field.fray.find(field.fray.add(friends[i], 0));
        who.leader = led, who.place = i, who.beside = true;
    }
    field.leader.lead(led);
    field.leader.wish.move = {0, 1};
    field.run(5.0f);
    const Vec3 at = hero.person.feet();
    NT_EXPECT(at.z < 25.0f);
    for (const Fighter& f : friends) {
        const Vec3 off = f.person.feet() - at;
        NT_EXPECT(abs(off.x) > 1.0f && abs(off.x) < 2.8f && off.z < 1.5f && off.z > -2.0f);
    }
    NT_EXPECT((friends[0].person.feet().x - at.x) * (friends[1].person.feet().x - at.x) < 0.0f); // one on each side
    hero.destroy();
    for (Fighter& f : friends) f.destroy();
}
