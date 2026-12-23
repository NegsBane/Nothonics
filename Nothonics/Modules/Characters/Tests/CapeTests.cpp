// Cloth on somebody's shoulders, without a GPU.

#include <Nothonics/Characters/Cape.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;

namespace {
constexpr u32 kLastRow = (Cape::kRows - 1) * Cape::kColumns;

struct Wearer {
    Engine engine;
    PersonKit kit;
    Person person;
    Cape cape;
    bool ready = false;
    explicit Wearer(const CapeCut& cut) {
        ready = static_cast<bool>(engine.initialize(nullptr));
        if (!ready) return;
        engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{physics::Shape::makeBox({40, 0.5f, 40}), {}, {}, false});
        kit.make(engine, {});
        person.create(engine, kit, {0, 0, 5}, 0.0f);
        cape.create(engine, person, cut, 0, 0);
    }
    ~Wearer() {
        cape.destroy();
        person.destroy();
        engine.shutdown();
    }
    void go(f32 seconds, Vec3 velocity) {
        for (u32 i = 0; i < static_cast<u32>(seconds * 60.0f); ++i) person.walk(velocity, 1.0f / 60.0f), engine.update(1.0 / 60.0);
    }
    Vec3 hem() const {
        Vec3 sum{};
        for (u32 c = 0; c < Cape::kColumns; ++c) sum += cape.cloth.positions()[kLastRow + c];
        return sum / static_cast<f32>(Cape::kColumns);
    }
    // How deep the cloth is in the body at most
    f32 deepest() const {
        Array<physics::RoundedCone> limbs;
        limbsOf(person.look(), person.joints(), limbs);
        const Transform place = person.shownPlace();
        f32 most = 0.0f;
        for (physics::RoundedCone& limb : limbs) {
            limb.a = place.transformPoint(limb.a), limb.b = place.transformPoint(limb.b);
            for (u32 i = Cape::kColumns; i < cape.cloth.particleCount(); ++i) {
                Vec3 p = cape.cloth.positions()[i];
                const Vec3 before = p;
                if (physics::pushOut(limb, 0.0f, p)) most = max(most, length(p - before));
            }
        }
        return most;
    }
};
} // namespace

NT_TEST(Cape, HangsStirsAndTrailsBehind) {
    Wearer w(CapeCut{});
    NT_REQUIRE(w.ready);
    w.go(2.0f, {});
    // Behind the back, nearly down to the ankles
    const Vec3 rests = w.hem();
    NT_EXPECT(rests.z > 5.05f && rests.z < 5.6f);
    NT_EXPECT(rests.y > 0.1f && rests.y < 0.5f);
    NT_EXPECT(w.deepest() < 0.03f);
    // The air moves it very slightly.
    f32 least = 1e3f, most = 0.0f, sum = 0.0f;
    for (u32 i = 0; i < 10; ++i) {
        w.go(0.3f, {});
        const f32 off = length(w.hem() - rests);
        least = min(least, off), most = max(most, off);
        for (const Vec3 v : w.cape.cloth.velocities()) sum += length(v) / (10.0f * static_cast<f32>(w.cape.cloth.particleCount()));
    }
    NT_EXPECT(most > 0.0005f && most < 0.12f);
    NT_EXPECT(sum > 0.0002f && sum < 0.1f);
    // It flies behind who runs, and comes to rest again.
    w.go(1.5f, {0, 0, -5.5f});
    const Vec3 feet = w.person.feet();
    NT_EXPECT(w.hem().z - feet.z > rests.z - 5.0f + 0.2f);
    NT_EXPECT(w.hem().y > rests.y + 0.08f);
    w.go(3.5f, {});
    NT_EXPECT_NEAR(w.hem().z - w.person.feet().z, rests.z - 5.0f, 0.2f);
    NT_EXPECT(w.deepest() < 0.03f);
}

NT_TEST(Cape, ComesAlongWhereverTheyGo) {
    Wearer w(CapeCut{.length = 1.6f, .hem = 2.3f}); // lies on the ground
    NT_REQUIRE(w.ready);
    w.go(1.0f, {});
    for (const Vec3 p : w.cape.cloth.positions()) NT_EXPECT(p.y > -0.01f);
    const Vec3 before = w.hem() - w.person.feet();
    w.person.teleport({-20, 0, -20}, kPi);
    w.go(0.1f, {});
    const Vec3 after = w.hem() - w.person.feet();
    NT_EXPECT_NEAR(after.z, -before.z, 0.1f);
    NT_EXPECT_NEAR(after.y, before.y, 0.1f);
    // Around in place, with the arms in the way
    for (u32 i = 0; i < 120; ++i) w.person.turn(w.person.yaw + 1.0f, 9.0f, 1.0f / 60.0f), w.go(1.0f / 60.0f, {});
    for (const Vec3 p : w.cape.cloth.positions()) NT_EXPECT(length(p - w.person.feet()) < 3.0f);
    const ecs::Entity cloth = w.cape.entity;
    w.cape.destroy();
    NT_EXPECT(!w.cape.exists() && !w.engine.world().alive(cloth));
}

NT_TEST(Cape, TheCutLaidFlat) {
    const CapeCut cut{.length = 1.0f, .hem = 1.8f};
    for (u32 i = 0; i <= 10; ++i) {
        for (u32 k = 0; k <= 10; ++k) {
            const Vec2 at{static_cast<f32>(i) / 10.0f, static_cast<f32>(k) / 10.0f}, picture = cut.picture(at.x, at.y), back = cut.cloth(picture);
            NT_EXPECT(picture.x > -1e-3f && picture.x < 1.001f && picture.y > -1e-3f && picture.y < 1.001f);
            NT_EXPECT_NEAR(back.x, at.x, 1e-3f);
            NT_EXPECT_NEAR(back.y, at.y, 1e-3f);
        }
    }
}
