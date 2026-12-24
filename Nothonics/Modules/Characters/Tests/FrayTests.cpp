// Fights of many, those who are led, looks from words, and riding, without a GPU.

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Characters/Leader.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Math/Scalar.h>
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
    u32 hits = 0, fallen = 0;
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
    f32 worth(const Strike& strike) override { return ++hits, 0.3f * strike.worth; }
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
