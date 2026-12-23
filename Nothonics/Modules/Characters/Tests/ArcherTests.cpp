// Sculptures tied to a skeleton, and people with bow and arrow, without a GPU.

#include <Nothonics/Characters/Archer.h>
#include <Nothonics/Characters/Figure.h>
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
