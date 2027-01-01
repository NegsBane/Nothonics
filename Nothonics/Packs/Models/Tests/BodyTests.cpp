#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Characters/Cape.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Test/Test.h>

#include "../Source/People/Shape.h"

#if !defined(__wasm__)

using namespace nt;
using namespace nt::characters;
using namespace nt::packs;
using namespace nt::runtime;
using models::shape::Body;

namespace {

constexpr const char* kSpecies[] = {"human", "elf", "dwarf", "halfling", "orc", "gnome", "cinderscale", "fenhorn"};
constexpr const char* kSexes[] = {"female", "male"};

struct Shop {
    Engine engine;
    models::Wardrobe wardrobe;
    bool open = false;
    Shop() {
        open = static_cast<bool>(engine.initialize(nullptr));
        if (!open) return;
        wardrobe.create(engine);
        for (u32 i = 0; i < 8 && !wardrobe.catalog(); ++i) engine.assets().finishLoading(), engine.update(1.0 / 60.0);
        open = wardrobe.catalog() != nullptr;
    }
    ~Shop() { engine.shutdown(); }
    void wait() {
        for (u32 i = 0; i < 40 && wardrobe.waiting() > 0; ++i) engine.assets().finishLoading(), wardrobe.update(), engine.update(1.0 / 60.0);
    }
    custom::Traits traits(const char* json) {
        custom::Config config;
        config.parse(json, *wardrobe.catalog());
        return custom::Traits(*wardrobe.catalog(), config);
    }
    void dress(PersonKit& kit, const char* json, const FolkLook& look = bare()) { wardrobe.dress(look, 5, kit, json), wait(); }
    static FolkLook bare() {
        FolkLook look;
        look.garment = FolkLook::Garment::None, look.footwear = FolkLook::Footwear::Bare, look.fists = false, look.undressed = true;
        return look;
    }
};

// Where the mesh is in a pose
void posed(const PersonKit& kit, Span<const Transform> model, Array<Vec3>& out) {
    Array<Mat4> joints;
    joints.resize(kit.skeleton.jointCount());
    animation::skinningMatrices(kit.skeleton, model, joints.span());
    out.clear();
    for (u32 i = 0; i < kit.mesh.positions.size(); ++i) {
        Vec3 p{};
        for (u32 k = 0; k < 4; ++k) p += joints[kit.mesh.joints[i].index[k]].transformPoint(kit.mesh.positions[i]) * kit.mesh.weights[i][k];
        out.push(p);
    }
}
void atRest(const PersonKit& kit, Array<Vec3>& out) {
    Array<Transform> model;
    model.resize(kit.skeleton.jointCount());
    animation::localToModel(kit.skeleton, kit.skeleton.rest.span(), model.span());
    posed(kit, model.span(), out);
}

// Sliders of the body at their ends, all at once
String extreme(const custom::Catalog& catalog, const char* species, const char* sex, u32 seed) {
    Pcg32 random(seed * 7919 + 13);
    const custom::Sheet* const sheet = catalog.sheet(Name(species), Name(sex));
    String json = String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"seed\": %u, \"set\": {\"hair.style\": \"none\"", species, sex, seed);
    for (const custom::Feature& feature : sheet->features) {
        if (feature.kind != custom::Kind::Slider || !feature.available || (!feature.id.view().startsWith("body.") && !feature.id.view().startsWith("general."))) continue;
        const f32 roll = random.nextFloat();
        json.appendFormat(", \"%s\": %.3f", String(feature.id.view()).cStr(), roll < 0.42f ? feature.min : roll < 0.84f ? feature.max : feature.number);
    }
    json.append("}}");
    return json;
}

} // namespace

// Whatever is set, somebody is exactly as tall as they were asked to be
NT_TEST(Body, PeopleAreAsTallAsTheyAreAsked) {
    Shop shop;
    NT_REQUIRE(shop.open);
    f32 worst = 0.0f;
    for (const char* const species : kSpecies) {
        for (const char* const sex : kSexes) {
            for (u32 seed = 0; seed < 24; ++seed) {
                const custom::Traits traits = shop.traits(extreme(*shop.wardrobe.catalog(), species, sex, seed).cStr());
                PersonKit kit;
                models::shape::bones(traits, Shop::bare(), kit);
                f32 top = 0.22f * kit.built.head;
                for (i32 j = kHead; j >= 0; j = kit.skeleton.parents[static_cast<u32>(j)]) top += kit.skeleton.rest[static_cast<u32>(j)].translation.y;
                worst = max(worst, abs(top * kit.size * 100.0f - traits.number("body.height")));
                const Lengths lengths = lengthsOf(kit.skeleton);
                const bool hocks = traits.is("species.legs", "animal"); // their ankle is a heel, high above the ground
                NT_EXPECT(!lengths.usual && (hocks ? lengths.ankle > 0.14f : abs(lengths.ankle - kAnkleHeight * kit.built.foot) < 1e-4f) && lengths.thigh > 0.15f && lengths.arm() > 0.25f);
            }
        }
    }
    NT_EXPECT(worst < 0.01f); // centimeters
    // The modeled heads end there too, bald as they are
    for (const char* const species : kSpecies) {
        for (const char* const sex : kSexes) {
            PersonKit kit;
            shop.dress(kit, String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"seed\": 2, \"set\": {\"hair.style\": \"none\", \"species.horns\": \"none\"}}", species, sex).cStr());
            Array<Vec3> points;
            atRest(kit, points);
            f32 top = 0.0f, low = 1.0f;
            for (const Vec3 p : points) {
                if (abs(p.x) < 0.05f) top = max(top, p.y);
                low = min(low, p.y);
            }
            NT_LOG_INFO("Body", "%s %s: the head ends at %.3f, the soles are at %.3f", species, sex, top, low);
            NT_EXPECT(abs(low) < 0.012f && !points.empty());
            if (StringView(species) != "cinderscale") NT_EXPECT(abs(top - kHumanHeight) < 0.03f); // that one has a crest
        }
    }
}

// All sliders at their ends at once: nobody falls apart, and nothing that lies on the skin sinks into it
NT_TEST(Body, NoBodyBreaks) {
    Shop shop;
    NT_REQUIRE(shop.open);
    u32 tested = 0, sunk = 0;
    f32 longest = 0.0f, seconds = 0.0f, most = 0.0f;
    for (const char* const species : kSpecies) {
        for (const char* const sex : kSexes) {
            PersonKit usual;
            shop.dress(usual, String::format("{\"species\": \"human\", \"sex\": \"%s\", \"seed\": 1, \"set\": {\"hair.style\": \"none\"}}", sex).cStr());
            NT_REQUIRE(!usual.mesh.positions.empty());
            for (u32 seed = 0; seed < 4; ++seed) {
                PersonKit kit;
                const String config = extreme(*shop.wardrobe.catalog(), species, sex, seed);
                shop.dress(kit, config.cStr());
                String problem;
                NT_EXPECT(kit.mesh.validate(&problem) && !kit.mesh.positions.empty());
                Array<Vec3> points;
                atRest(kit, points);
                for (const Vec3 p : points) NT_REQUIRE(p.x > -2.6f && p.x < 2.6f && p.y > -0.08f && p.y < 3.2f && p.z > -1.2f && p.z < 2.4f); // some have wings, horns and a tail
                for (const Vec3 n : kit.mesh.normals) NT_REQUIRE(abs(length(n) - 1.0f) < 0.01f);
                for (u32 i = 0; i + 2 < kit.mesh.indices.size(); i += 3) longest = max(longest, length(kit.mesh.positions[kit.mesh.indices[i]] - kit.mesh.positions[kit.mesh.indices[i + 1]]));
                // A shirt a centimeter above the skin of the modeled body stays above it
                const custom::Traits traits = shop.traits(config.cStr());
                const Stopwatch watch;
                const Body body(traits);
                const f32 took = static_cast<f32>(watch.elapsed().seconds());
                seconds += took, most = max(most, took);
                Pcg32 random(seed + 77);
                for (u32 i = 0; i < 1500; ++i) {
                    // Around the trunk and the limbs, as the modeled body is there
                    const f32 way = random.nextFloat() * kTwoPi, along = random.nextFloat();
                    const u32 which = i % 5;
                    const u32 joint = which == 0 ? kSpine : which == 1 ? kShoulderL : which == 2 ? kShoulderR : which == 3 ? kThighL : kThighR;
                    Vec3 on, out;
                    if (which == 0) out = normalize(Vec3{sin(way), 0, cos(way)}), on = Vec3{sin(way) * 0.15f, 0.95f + 0.42f * along, cos(way) * 0.105f};
                    else {
                        const Transform& at = Body::modeledJoint(joint);
                        out = at.rotation.rotate({sin(way), 0, cos(way)}), on = at.transformPoint(Vec3{sin(way) * 0.045f, which < 3 ? -0.06f - 0.4f * along : -0.1f - 0.6f * along, cos(way) * 0.045f});
                    }
                    const Vec3 skin = body.at(on, joint), cloth = body.at(on + out * 0.01f, joint);
                    ++tested, sunk += length(cloth - skin) < 0.003f || dot(cloth - skin, out) < 0.002f;
                }
            }
        }
    }
    NT_LOG_INFO("Body", "%u of %u points of cloth sank; the longest edge is %.3f m; a body is worked out in %.3f ms", sunk, tested, longest, static_cast<f64>(seconds) * 1000.0 / 64.0);
    NT_EXPECT(sunk * 200 < tested);
    NT_EXPECT(longest < 0.35f);
}

// A slider is dragged: the same person again and again
NT_TEST(Body, DressingIsQuick) {
    Shop shop;
    NT_REQUIRE(shop.open);
    FolkLook look;
    look.garment = FolkLook::Garment::Armor, look.legPlates = FolkLook::LegPlates::Greaves, look.handwear = FolkLook::Handwear::Gauntlets, look.footwear = FolkLook::Footwear::Sabatons;
    look.wears.chest = Name("FullPlate"), look.wears.back = Name("Backpack");
    PersonKit kit;
    shop.dress(kit, "{\"species\": \"orc\", \"sex\": \"male\"}", look);
    const u32 revision = kit.revision;
    f64 took = 0.0;
    u32 frames = 0, held = 0;
    for (u32 i = 0; i < 20; ++i) {
        shop.wardrobe.dress(look, 5, kit, String::format("{\"species\": \"orc\", \"sex\": \"male\", \"set\": {\"body.muscle\": %.2f}}", static_cast<f64>(i) * 0.05).view());
        // A little in each frame; until all is done they stay as they are
        const u32 before = kit.mesh.vertexCount();
        for (u32 k = 0; k < 40 && shop.wardrobe.waiting() > 0; ++k, ++frames) {
            const Stopwatch watch;
            shop.wardrobe.update();
            const f64 one = watch.elapsed().milliseconds();
            took += one, held += one > 10.0 ? 1u : 0u;
            NT_EXPECT(kit.mesh.vertexCount() == before && kit.skeleton.jointCount() > 0);
        }
    }
    NT_LOG_INFO("Body", "Somebody in full plate, %u vertices, is dressed in %.2f ms, over %.1f frames; %u of them took longer than 10 ms", kit.mesh.vertexCount(), took / 20.0, static_cast<f64>(frames) / 20.0, held);
    NT_EXPECT(kit.revision == revision + 20 && kit.mesh.vertexCount() > 10000);
}

// Feet stand on the ground and stay where they stand, whatever the legs are like
NT_TEST(Body, FeetStandOnTheGround) {
    Shop shop;
    NT_REQUIRE(shop.open);
    shop.wait();
    const MotionSet* const motions = shop.wardrobe.motions();
    NT_REQUIRE(motions != nullptr);
    constexpr f32 kDt = 1.0f / 60.0f;
    for (u32 kind = 0; kind < 2 * 8 + 2; ++kind) {
        const char* const species = kSpecies[kind < 16 ? kind / 2 : kind % 2 ? 7 : 6];
        const char* const sex = kSexes[kind % 2];
        const bool animal = kind >= 16;
        const String config = animal ? String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"set\": {\"species.legs\": \"animal\"}}", species, sex) : kind < 16 ? String::format("{\"species\": \"%s\", \"sex\": \"%s\"}", species, sex) : String();
        PersonKit kit;
        shop.dress(kit, config.cStr());
        const Lengths lengths = lengthsOf(kit.skeleton);
        // Which points are soles
        Array<Vec3> rest;
        atRest(kit, rest);
        for (u32 gait = 0; gait < 3; ++gait) {
            const f32 speed = gait == 0 ? 0.0f : gait == 1 ? 1.4f : 4.2f;
            Walker walker;
            walker.use(*motions), walker.use(lengths, clamp(sqrt(lengths.legs() * kit.size), 0.6f, 1.1f)), walker.reset({}, 0.0f);
            animation::Pose pose;
            Array<Transform> model;
            model.resize(kit.skeleton.jointCount());
            Vec3 at{};
            Array<Vec3> points;
            f32 lowest = 1.0f, deepest = 1.0f, slid = 0.0f;
            Vec3 before[2] = {};
            bool stood[2] = {};
            for (u32 frame = 0; frame < 240; ++frame) {
                at += Vec3{0, 0, -speed / kit.size * kDt};
                walker.update(kDt, at, 0.0f, {0, 0, -speed / kit.size}, [](Vec3) { return 0.0f; });
                walker.pose(kit.skeleton, pose, model.span());
                if (frame < 60) continue;
                // The ball of each foot
                f32 low = 1.0f;
                for (u32 side = 0; side < 2; ++side) {
                    const Vec3 ball = at + model[side ? kAnkleR : kAnkleL].transformPoint({0, -lengths.ankle, -lengths.ball});
                    const bool stands = ball.y < 0.006f && stood[side];
                    if (stands && frame > 60) slid = max(slid, length(Vec3{ball.x - before[side].x, 0, ball.z - before[side].z}) / kDt);
                    before[side] = ball, stood[side] = ball.y < 0.006f, low = min(low, ball.y);
                }
                lowest = min(lowest, low);
                if (frame % 12 == 0) {
                    posed(kit, model.span(), points);
                    f32 sole = 1.0f;
                    for (const Vec3 p : points) sole = min(sole, p.y);
                    deepest = min(deepest, sole);
                }
            }
            NT_LOG_INFO("Body", "%s %s%s at %.1f m/s: balls of the feet down to %.3f, the mesh to %.3f, a standing foot moves %.2f m/s", species, sex, animal ? " on toes" : "", speed, lowest, deepest, slid);
            NT_EXPECT(lowest > -0.03f && lowest < 0.03f && deepest > -0.05f);
            NT_EXPECT(slid < max(0.35f * speed / kit.size, 0.05f));
        }
    }
}

// A robe hangs around the legs of somebody who stands, and lies on the lap of somebody who sits
NT_TEST(Body, LongClothesLieOnTheLap) {
    Shop shop;
    NT_REQUIRE(shop.open);
    for (const char* const species : kSpecies) {
        FolkLook look;
        look.garment = FolkLook::Garment::Robe, look.female = true;
        PersonKit kit;
        shop.dress(kit, String::format("{\"species\": \"%s\", \"sex\": \"female\", \"seed\": 3}", species).cStr(), look);
        const u32 front = kit.skeleton.find(Name("skirt0_0")), beside = kit.skeleton.find(Name("skirt1_0"));
        NT_REQUIRE(front != animation::kNoJoint && beside != animation::kNoJoint);
        for (const geometry::JointIndices& joints : kit.mesh.joints) {
            for (u32 k = 0; k < 4; ++k) NT_REQUIRE(joints.index[k] < kit.skeleton.jointCount());
        }
        Person person;
        person.create(shop.engine, kit, {}, 0.0f, kit.size);
        const ecs::Entity bench = shop.engine.world().create(LocalTransform{});
        person.sitIn(bench, {0, 0.6f, 0}, 0.0f);
        person.rower.grips.feet = kit.skeleton.rest[kHips].translation + Vec3{0, -0.42f, -0.5f} * lengthsOf(kit.skeleton).legs();
        for (u32 i = 0; i < 120; ++i) shop.engine.update(1.0 / 60.0);
        const Span<const Transform> model = person.joints();
        const f32 lap = min(model[kHips].translation.y, model[kKneeR].translation.y);
        NT_EXPECT(model[front + 1].translation.y > lap - 0.02f && model[beside + 1].translation.y > lap - 0.02f); // over the thighs
        NT_EXPECT(model[front + 1].translation.z < model[kHips].translation.z - 0.1f);
        for (u32 j = front; j < kit.skeleton.jointCount(); ++j) NT_EXPECT(length(model[j].translation - model[kHips].translation) < 1.3f);
        person.destroy();
    }
}

// The sliders of somebody who sits are moved
NT_TEST(Body, WhoeverGrowsStaysOnTheSeat) {
    Shop shop;
    NT_REQUIRE(shop.open);
    PersonKit kit;
    shop.dress(kit, "{\"species\": \"human\", \"sex\": \"male\", \"seed\": 3}");
    Person person;
    person.create(shop.engine, kit, {}, 0.0f, kit.size);
    const ecs::Entity bench = shop.engine.world().create(LocalTransform{});
    person.sitIn(bench, {0, 0.6f, 0}, 0.0f);
    const auto hips = [&] {
        for (u32 i = 0; i < 10; ++i) shop.engine.update(1.0 / 60.0);
        return person.shownPlace().transformPoint(person.joints()[kHips].translation).y;
    };
    const f32 before = hips(), size = kit.size;
    shop.dress(kit, "{\"species\": \"human\", \"sex\": \"male\", \"seed\": 3, \"set\": {\"body.height\": 1, \"body.legLength\": -1}}");
    const f32 after = hips();
    NT_EXPECT(kit.size < size * 0.95f);
    NT_EXPECT_NEAR(before, 0.6f, 0.04f);
    NT_EXPECT_NEAR(after, before, 0.03f);
    person.destroy();
}

// Halflings are humans, only smaller
NT_TEST(Body, HalflingsAreSmallHumans) {
    Shop shop;
    NT_REQUIRE(shop.open);
    for (const char* const sex : kSexes) {
        const Body human(shop.traits(String::format("{\"species\": \"human\", \"sex\": \"%s\", \"seed\": 3}", sex).cStr())), halfling(shop.traits(String::format("{\"species\": \"halfling\", \"sex\": \"%s\", \"seed\": 3}", sex).cStr()));
        NT_EXPECT(human.built == halfling.built && halfling.size < human.size * 0.7f);
    }
}

// What the skirt of a robe costs in each frame of somebody who is near
NT_TEST(Body, SkirtsAreCheap) {
    Shop shop;
    NT_REQUIRE(shop.open);
    FolkLook look;
    look.garment = FolkLook::Garment::Robe;
    PersonKit kit;
    shop.dress(kit, "{\"species\": \"human\", \"sex\": \"male\", \"seed\": 3}", look);
    Array<Transform> model;
    model.resize(kit.skeleton.jointCount());
    animation::Pose pose = kit.skeleton.restPose();
    animation::localToModel(kit.skeleton, pose.joints.span(), model.span());
    Array<physics::RoundedCone> limbs;
    limbsOf(kit.look, kit.built, model.span(), limbs);
    Sway sway;
    sway.setup(kit.skeleton, kit.chains.span(), limbs.span(), legsAmong(kit.look));
    const Stopwatch watch;
    for (u32 i = 0; i < 600; ++i) {
        const Transform place = Transform::fromTranslation({0, 0, -0.025f * static_cast<f32>(i)});
        sway.update(1.0f / 60.0f, kit.skeleton, {place, {}, limbs.span(), true}, pose.joints.span(), model.span());
    }
    const f64 took = watch.elapsed().milliseconds() / 600.0;
    NT_LOG_INFO("Body", "A robe with %u joints that swing takes %.3f ms in each frame", kit.skeleton.jointCount() - kJointCount, took);
    NT_EXPECT(took < 1.0);
}

#endif
