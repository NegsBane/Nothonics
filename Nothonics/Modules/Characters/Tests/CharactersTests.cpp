// Fighters, bodies that fall, and guards, without a GPU.

#include <Nothonics/Characters/Guards.h>
#include <Nothonics/Characters/LimpBody.h>
#include <Nothonics/Characters/Melee.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;
using physics::Shape;

namespace {

struct Yard {
    Engine engine;
    PersonKit kit;
    bool ready = false;
    Yard() {
        ready = static_cast<bool>(engine.initialize(nullptr));
        if (!ready) return;
        engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{Shape::makeBox({40, 0.5f, 40}), {}, {}, false});
        kit.make(engine, {});
    }
    ~Yard() { engine.shutdown(); }
};

} // namespace

NT_TEST(LimpBody, FallsAndTheMeshFollows) {
    Yard yard;
    NT_REQUIRE(yard.ready);
    LimpBody body;
    body.create(yard.engine, yard.kit, {0, 1.0f, 0}, {}, {1.0f, 0, 0});
    NT_REQUIRE(body.exists());
    NT_EXPECT_NEAR(body.place().y, 1.95f, 0.15f);
    for (u32 i = 0; i < 240; ++i) body.step(), yard.engine.update(1.0 / 60.0);
    NT_EXPECT(body.place().y > 0.02f && body.place().y < 0.5f);
    const ecs::Entity mesh = body.entity;
    const Vec3 shown = yard.engine.world().get<LocalTransform>(mesh)->value.translation;
    NT_EXPECT(length(shown + Vec3{0, 0.96f, 0} - body.place()) < 0.1f);
    body.destroy();
    NT_EXPECT(!body.exists() && !yard.engine.world().alive(mesh));
}

NT_TEST(Melee, TheRulesOfABlow) {
    Yard yard;
    NT_REQUIRE(yard.ready);
    Fighter a, b;
    a.create(yard.engine, yard.kit, {}, 0, {0, 0, 1.0f}, 0.0f);
    b.create(yard.engine, yard.kit, {}, 0, {0, 0, -1.0f}, kPi);
    for (u32 i = 0; i < 5; ++i) yard.engine.update(1.0 / 60.0);
    a.update(0.016f, {.attack = true}, b.person.feet(), true);

    Contact contact;
    contact.kind = Contact::Kind::Body;
    contact.part = BodyPart::Head;
    contact.at = b.chest();
    contact.velocity = {0, 0, -9.0f};
    const f32 power = a.power();
    const Exchange hit = settle(a, b, contact);
    NT_EXPECT(hit.what == Exchange::What::Hit && hit.part == BodyPart::Head);
    NT_EXPECT_NEAR(hit.damage, power * partDamage(BodyPart::Head), 1e-3f);
    NT_EXPECT_NEAR(b.health, 100.0f - hit.damage, 1e-3f);
    NT_EXPECT_NEAR(yard.engine.world().get<Health>(b.person.entity)->now, b.health, 1e-3f); // for bars
    NT_EXPECT(hit.push.z < -0.9f);
    NT_EXPECT_NEAR(settle(a, b, contact, 0.5f).damage, hit.damage * 0.5f, 1e-3f);

    contact.kind = Contact::Kind::Shield;
    const f32 stamina = b.stamina, health = b.health;
    const Exchange block = settle(a, b, contact);
    NT_EXPECT(block.what == Exchange::What::Blocked || block.what == Exchange::What::GuardBroken);
    NT_EXPECT(b.stamina < stamina);
    NT_EXPECT_NEAR(b.health, health, 1e-4f);
    contact.kind = Contact::Kind::Blade;
    NT_EXPECT(settle(a, b, contact).what == Exchange::What::Clash);
    a.destroy(), b.destroy();
}

NT_TEST(Melee, TheComputerComesAndAttacks) {
    Yard yard;
    NT_REQUIRE(yard.ready);
    Fighter a, b;
    a.create(yard.engine, yard.kit, {}, 0, {0, 0, 4.0f}, 0.0f);
    b.create(yard.engine, yard.kit, {}, 0, {0, 0, -2.0f}, kPi);
    FighterMind mind(3);
    mind.skill = 0.8f, mind.radius = 20.0f;
    f32 nearest = 100.0f;
    for (u32 i = 0; i < 600; ++i) {
        const Command command = mind.think(a, b, 1.0f / 60.0f);
        a.update(1.0f / 60.0f, command, b.person.feet(), true);
        b.update(1.0f / 60.0f, {}, a.person.feet(), true);
        a.step(1.0f / 60.0f), b.step(1.0f / 60.0f);
        yard.engine.update(1.0 / 60.0);
        nearest = min(nearest, length(a.person.feet() - b.person.feet()));
    }
    NT_EXPECT(nearest < 2.0f);
    NT_EXPECT(a.attacks() >= 2u);
    NT_EXPECT_EQ(b.attacks(), 0u);
    a.destroy(), b.destroy();
}

NT_TEST(Guards, SeeChaseAndForget) {
    Yard yard;
    NT_REQUIRE(yard.ready);
    navigation::NavGeometry level;
    level.add(geometry::makeCube({40, 1, 40}).toMesh(), Mat4::translation({0, -0.5f, 0}));
    navigation::NavMesh mesh;
    NT_REQUIRE(navigation::NavMeshBuilder({.cellSize = 0.25f}, level).build(mesh));
    yard.engine.world().create(LocalTransform{}, NavSurface{&mesh});

    Guards guards;
    NT_REQUIRE(guards.start(yard.engine));
    const Vec3 way[] = {{0, 0, 0}, {0, 0, -8}}, other[] = {{12, 0, 0}, {12, 0, 6}};
    guards.add(yard.kit, way);
    guards.add(yard.kit, other);
    const auto run = [&](u32 steps, Vec3 thief) {
        for (u32 i = 0; i < steps; ++i) {
            guards.sought(thief);
            if (guards.step(1.0f / 60.0f)) return true;
            yard.engine.update(1.0 / 60.0);
        }
        return false;
    };
    const Vec3 hidden{-19, 0, 19}, seen{0, 0, -11};
    NT_EXPECT(!run(240, hidden));
    const Guards::Guard& first = *guards.guards()[0];
    NT_EXPECT(!first.sees && length(first.person.feet()) > 1.5f); // on the round
    guards.blind = true;
    NT_EXPECT(!run(60, seen));
    NT_EXPECT(!first.sees);
    guards.blind = false;
    NT_EXPECT(run(900, seen)); // caught
    guards.reset();
    NT_EXPECT(!run(30, hidden));
    NT_EXPECT(!first.sees && !first.suspects);
    guards.clear();
}
