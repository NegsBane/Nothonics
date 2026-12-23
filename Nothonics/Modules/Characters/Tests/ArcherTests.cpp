// Sculptures tied to a skeleton, and people with bow and arrow, without a GPU.

#include <Nothonics/Characters/Archer.h>
#include <Nothonics/Characters/Cape.h>
#include <Nothonics/Characters/Figure.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;

namespace {
constexpr f32 kDt = 1.0f / 60.0f;
constexpr Vec3 kLimb[] = {{0, 0.1f, 0.01f}, {0, 0.32f, 0.03f}, {0, 0.55f, 0.08f}, {0, 0.8f, 0.17f}};

f32 stringLength(Span<const Transform> local) {
    return length(local[kStringUp].translation - local[kStringMiddle].translation) + length(local[kStringDown].translation - local[kStringMiddle].translation);
}

struct Range {
    Engine engine;
    PersonKit kit;
    Person person;
    ArcherGear gear;
    Archer archer;
    Arrows arrows;
    ecs::Entity wall;
    bool ready = false;
    Range() {
        ready = static_cast<bool>(engine.initialize(nullptr));
        if (!ready) return;
        engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{physics::Shape::makeBox({60, 0.5f, 60}), {}, {}, false});
        wall = engine.world().create(LocalTransform{Transform::fromTranslation({0, 2, -20.5f})}, Collider{physics::Shape::makeBox({5, 2, 0.5f}), {}, {}, false});
        kit.make(engine, {});
        person.create(engine, kit, {0, 0, 0}, 0.0f);
        gear.skeleton = makeBowSkeleton(kLimb);
        archer.create(engine, person, gear, {});
        arrows.create(engine, gear);
    }
    ~Range() {
        arrows.clear();
        archer.destroy();
        person.destroy();
        engine.shutdown();
    }
    // One frame: true when an arrow leaves
    bool frame(const Archer::Orders& orders, FunctionRef<ArrowEnd(const ArrowHit&)> hit) {
        Archer::Shot shot;
        const bool shoots = archer.update(orders, kDt, &shot);
        if (shoots) arrows.shoot(shot, person);
        arrows.update(kDt, hit);
        engine.update(kDt);
        return shoots;
    }
};
} // namespace

NT_TEST(Figure, RulesAreReadAndMistakesNamed) {
    Array<FigurePart> parts;
    String error;
    NT_REQUIRE(parseFigureParts("# a figure\r\nface  head  head,neck 0.5\n\ncoat limb chest,shoulder.l # and more\nrest piece\n", parts, &error));
    NT_REQUIRE(parts.size() == 3u);
    NT_EXPECT(parts[0].kind == FigurePart::Kind::Head && parts[0].joints == (jointBit(kHead) | jointBit(kNeck)) && parts[0].coarse == 0.5f);
    NT_EXPECT(parts[1].kind == FigurePart::Kind::Limb && parts[1].joints == (jointBit(kChest) | jointBit(kShoulderL)) && parts[1].coarse == 1.0f);
    NT_EXPECT(parts[2].joints == 0u);
    NT_EXPECT(findFigurePart(parts.span(), "coat_left") == &parts[1]);
    NT_EXPECT(findFigurePart(parts.span(), "boot") == nullptr);
    const char* const wrong[] = {"coat", "coat cloth", "coat limb elbow", "coat limb chest much", "coat limb chest -1"};
    for (const char* const text : wrong) {
        error = {};
        NT_EXPECT(!parseFigureParts(text, parts, &error) && !error.empty());
    }
}

NT_TEST(Figure, PartsFollowTheirJoints) {
    const animation::Skeleton skeleton = makeHumanSkeleton();
    // A ball at a hand and one at the head
    const Vec3 hand = inverse(skeleton.inverseBind[kWristL]).transformPoint({0, -0.05f, 0}), head = inverse(skeleton.inverseBind[kHead]).transformPoint({0, 0.1f, 0});
    geometry::ModelData model;
    const Vec3 places[] = {hand, head};
    const char* const names[] = {"glove", "cap"};
    for (u32 i = 0; i < 2; ++i) {
        model.meshes.push(geometry::makeUvSphere(0.04f, 12, 8).toMesh());
        geometry::NodeInfo& node = model.nodes.emplace();
        node.name = names[i], node.mesh = static_cast<i32>(i), node.local = Mat4::translation(places[i]);
        model.roots.push(static_cast<i32>(i));
    }
    Array<FigurePart> parts;
    NT_REQUIRE(parseFigureParts("glove limb wrist.l\ncap head head", parts));
    geometry::ModelData figure;
    String error;
    NT_REQUIRE(bindFigure(model, parts.span(), figure, &error));
    NT_REQUIRE(figure.meshes.size() == 1u && figure.skins.size() == 1u && figure.materials.size() == 2u);
    NT_EXPECT(figure.materials[0].name == "glove" && figure.materials[1].name == "cap");
    NT_EXPECT_EQ(figure.skins[0].joints.size(), static_cast<u32>(kJointCount));
    const geometry::Mesh& mesh = figure.meshes[0];
    NT_EXPECT(mesh.validate() && mesh.uvs.size() == mesh.positions.size());
    for (u32 i = 0; i < mesh.positions.size(); ++i) {
        const u32 wanted = length(mesh.positions[i] - hand) < 0.1f ? kWristL : kHead;
        NT_EXPECT(mesh.joints[i].index[0] == wanted && mesh.weights[i].x > 0.99f);
    }
    // A part that nobody speaks of is a mistake
    parts.pop();
    NT_EXPECT(!bindFigure(model, parts.span(), figure, &error) && !error.empty());
}

NT_TEST(Archer, TheStringKeepsItsLength) {
    const animation::Skeleton skeleton = makeBowSkeleton(kLimb);
    NT_REQUIRE(skeleton.rest.size() == kBowJointCount);
    Array<Transform> local = skeleton.rest;
    const f32 whole = length(skeleton.rest[kStringUp].translation - skeleton.rest[kStringDown].translation);
    f32 before = 10.0f;
    for (f32 back = 0.2f; back < 0.7f; back += 0.1f) {
        bendBow(skeleton, {0, 0, back}, local.span());
        NT_EXPECT_NEAR(stringLength(local.span()), whole, 1e-3f);
        // The tips come closer to each other
        const f32 tips = length(local[kStringUp].translation - local[kStringDown].translation);
        NT_EXPECT(tips < before);
        before = tips;
    }
}

NT_TEST(Archer, ArrowsComeDownWhereTheyShould) {
    const Vec3 from{1, 1.5f, 2}, places[] = {{1, 1.5f, -18}, {30, 4, 20}, {-25, -3, -40}};
    for (const Vec3 to : places) {
        Vec3 way;
        NT_REQUIRE(Arrows::aimAt(from, to, 48.0f, way));
        NT_EXPECT_NEAR(length(way), 1.0f, 1e-4f);
        // When it is as far as that, how high is it?
        const Vec3 flat{to.x - from.x, 0, to.z - from.z};
        const f32 time = length(flat) / (48.0f * length(Vec3{way.x, 0, way.z}));
        NT_EXPECT_NEAR(from.y + 48.0f * way.y * time - 0.5f * 9.81f * time * time, to.y, 0.02f);
    }
    Vec3 way;
    NT_EXPECT(!Arrows::aimAt(from, {900, 0, 0}, 48.0f, way));
}

NT_TEST(Archer, TakesDrawsShootsAndHits) {
    Range range;
    NT_REQUIRE(range.ready);
    const Vec3 mark{0.5f, 1.6f, -20};
    u32 hits = 0, shots = 0;
    Vec3 at{};
    const auto hit = [&](const ArrowHit& met) {
        ++hits, at = met.at;
        NT_EXPECT(met.entity == range.wall);
        return ArrowEnd::Sticks;
    };
    // Nothing is on the string at first, so letting go right away shoots nothing
    for (u32 i = 0; i < 4; ++i) shots += range.frame({.draw = true, .target = mark}, hit);
    shots += range.frame({.target = mark}, hit);
    NT_EXPECT_EQ(shots, 0u);
    for (u32 i = 0; i < 240; ++i) shots += range.frame({.draw = true, .target = mark}, hit);
    NT_EXPECT_EQ(shots, 0u);
    NT_EXPECT(range.archer.ready() && range.archer.drawn() > 0.99f && range.archer.raised() > 0.95f);
    for (u32 i = 0; i < 90; ++i) shots += range.frame({.target = mark}, hit);
    NT_EXPECT_EQ(shots, 1u);
    NT_EXPECT_EQ(hits, 1u);
    NT_EXPECT_EQ(range.arrows.flying(), 0u);
    NT_EXPECT(length(at - mark) < 0.15f);
    // Letting the string down shoots nothing
    for (u32 i = 0; i < 240; ++i) shots += range.frame({.draw = true, .target = mark}, hit);
    shots += range.frame({.draw = true, .rest = true, .target = mark}, hit);
    for (u32 i = 0; i < 60; ++i) shots += range.frame({.target = mark}, hit);
    NT_EXPECT_EQ(shots, 1u);
    NT_EXPECT(range.archer.drawn() < 0.01f);
}

NT_TEST(Archer, ArrowsGoWithWhatTheyAreIn) {
    Range range;
    NT_REQUIRE(range.ready);
    range.engine.update(kDt);
    ecs::Entity arrow = range.arrows.shoot({{0, 1.5f, -2}, {0, 0, -48.0f}, {}, 1.0f}, range.person);
    for (u32 i = 0; i < 60; ++i) range.arrows.update(kDt, [](const ArrowHit&) { return ArrowEnd::Sticks; }), range.engine.update(kDt);
    NT_REQUIRE(range.engine.world().alive(arrow));
    range.engine.world().destroyRecursive(range.wall);
    NT_EXPECT(!range.engine.world().alive(arrow));
    range.arrows.update(kDt, [](const ArrowHit&) { return ArrowEnd::Sticks; });
    // The oldest go when there are too many
    for (u32 i = 0; i < Arrows::kMost + 5; ++i) arrow = range.arrows.shoot({{0, 5, 0}, {0, 40.0f, 1.0f}, {}, 1.0f}, range.person);
    NT_EXPECT(range.arrows.flying() == Arrows::kMost && range.engine.world().alive(arrow));
}

namespace {
f32 angleBetween(Vec3 a, Vec3 b) { return acos(clamp(dot(normalize(a), normalize(b)), -1.0f, 1.0f)); }

// What an arm does, in one frame
struct Arm {
    f32 clear;  // of the trunk, meters; less than 0: inside
    f32 bend;   // of the elbow: 0 straight
    f32 wrist;  // how far the hand is turned from the forearm
    f32 height; // of the elbow above the shoulder
    f32 hold;   // from the fingers to the end of the arrow
    Vec3 elbow;
};
Arm armOf(Range& range, u32 shoulder) {
    const Span<const Transform> joints = range.person.joints();
    const Vec3 a = joints[shoulder].translation, b = joints[shoulder + 1].translation, c = joints[shoulder + 2].translation, down = joints[shoulder + 2].rotation.rotate({0, -1, 0}), fingers = c + down * 0.095f;
    Array<physics::RoundedCone> limbs;
    limbsOf(range.person.look(), joints, limbs);
    // Hips, belly, and chest
    const u32 trunk[] = {0, 1, 8, 9, 17};
    f32 deepest = 0.0f;
    constexpr f32 kReach = 0.2f;
    const auto probe = [&](Vec3 p, f32 radius) {
        for (const u32 i : trunk) {
            Vec3 q = p;
            if (physics::pushOut(limbs[i], kReach, q)) deepest = max(deepest, length(q - p) + radius);
        }
    };
    for (u32 i = 0; i <= 10; ++i) {
        const f32 t = static_cast<f32>(i) / 10.0f;
        if (t > 0.55f) probe(lerp(a, b, t), 0.045f);
        probe(lerp(b, c, t), 0.04f);
    }
    probe(fingers, 0.035f);
    const Transform arrow = joints[kHips] * range.engine.world().get<JointAttachment>(range.archer.arrow)->offset;
    return {kReach - deepest, angleBetween(b - a, c - b), angleBetween(c - b, down), b.y - a.y, length(arrow.transformPoint({0, 0, 0.5f * range.gear.arrowLength}) - fingers), b};
}
} // namespace

NT_TEST(Archer, TheArmsStayOutOfTheBody) {
    for (u32 hand = 0; hand < 2; ++hand) {
        Range range;
        NT_REQUIRE(range.ready);
        range.archer.create(range.engine, range.person, range.gear, hand ? Archer::Settings{.bowInRightHand = true, .quiver = {-0.17f, 0.42f, 0.17f}, .into = {0.25f, -0.95f, 0.1f}} : Archer::Settings{});
        const u32 string = hand ? kShoulderL : kShoulderR, bow = hand ? kShoulderR : kShoulderL;
        const auto sticks = [](const ArrowHit&) { return ArrowEnd::Sticks; };
        const char* const names[] = {"takes", "holds", "raises", "draws", "holds drawn", "after"};
        struct { f32 clear = 1.0f, bow = 1.0f, least = 10.0f, most = 0.0f, wrist = 0.0f, bowWrist = 0.0f, low = 10.0f, high = -10.0f, hold = 0.0f, jump = 0.0f; } seen[6];
        Arm before{}, otherBefore{};
        f32 bent = 0.0f;
        for (u32 i = 0; i < 620; ++i) {
            // Takes an arrow, waits, raises the bow, draws, holds, shoots, and takes the next one
            const Vec3 target{4.0f, 2.0f, -18.0f};
            const bool aims = i > 150 && i < 390, draws = i >= 250 && i < 390;
            range.frame({.aim = aims || i == 0, .draw = draws, .target = target}, sticks);
            if (range.archer.raised() > 0.3f) range.person.turn(atan2(-target.x, -target.z) + range.archer.stance(), 9.0f, kDt);
            if (i < 2) continue;
            const Arm arm = armOf(range, string), other = armOf(range, bow);
            const u32 part = i < 55 ? 0 : i <= 150 ? 1 : i < 250 ? 2 : i < 320 ? 3 : i < 390 ? 4 : 5;
            auto& s = seen[part];
            s.clear = min(s.clear, arm.clear), s.bow = min(s.bow, other.clear), s.least = min(s.least, arm.bend), s.most = max(s.most, arm.bend), s.wrist = max(s.wrist, arm.wrist), s.bowWrist = max(s.bowWrist, other.wrist);
            if (part != 2 || i > 200) s.low = min(s.low, arm.height), s.high = max(s.high, arm.height);
            if (range.archer.ready()) s.hold = max(s.hold, arm.hold);
            if (i > 2) s.jump = max(s.jump, max(length(arm.elbow - before.elbow), length(other.elbow - otherBefore.elbow)));
            // The farther it is drawn, the more the elbow bends
            if (part == 3 && range.archer.drawn() > 0.1f) {
                NT_EXPECT(arm.bend > bent - 0.03f);
                bent = max(bent, arm.bend);
            }
            before = arm, otherBefore = other;
        }
        for (u32 i = 0; i < 6; ++i) {
            const auto& s = seen[i];
            NT_LOG_INFO("Archer", "%s: clear %.3f, bow's arm %.3f, bent %.2f to %.2f, wrists %.2f and %.2f, elbow %.2f to %.2f, off the string %.3f, jumps %.3f", names[i], s.clear, s.bow, s.least, s.most, s.wrist, s.bowWrist, s.low, s.high, s.hold, s.jump);
            // At first the arm hangs down, close to the hip
            NT_EXPECT(s.clear > (i == 0 ? -0.01f : 0.01f) && s.bow > 0.01f);
            NT_EXPECT(s.wrist < 1.0f && s.bowWrist < 1.0f);
            NT_EXPECT(s.hold < 0.01f);
            NT_EXPECT(s.jump < 0.15f);
            NT_EXPECT(s.most < 2.6f);
        }
        NT_EXPECT(seen[1].least > 0.5f && seen[2].least > 0.3f && seen[3].least > 0.3f);
        // The elbow is up all the time that they aim
        NT_EXPECT(seen[2].low > 0.05f && seen[3].low > 0.05f && seen[4].low > 0.05f);
    }
}
