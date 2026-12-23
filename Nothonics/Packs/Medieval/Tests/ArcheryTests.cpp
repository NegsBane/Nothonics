#include <Nothonics/Packs/Medieval/Archery.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::medieval;

NT_TEST(Archery, TheBowIsTiedToItsSkeleton) {
    animation::Skeleton skeleton;
    geometry::Mesh bow;
    RangerBow::model(skeleton, bow);
    NT_EXPECT_EQ(skeleton.rest.size(), static_cast<u32>(characters::kBowJointCount));
    NT_REQUIRE(bow.validate() && bow.joints.size() == bow.positions.size() && bow.weights.size() == bow.positions.size());
    Aabb box = Aabb::empty();
    for (const Vec3 p : bow.positions) box.expand(p);
    NT_EXPECT(box.max.y - box.min.y > 1.3f && box.max.y - box.min.y < 2.1f);
    for (u32 i = 0; i < bow.positions.size(); ++i) {
        const Vec4 w = bow.weights[i];
        NT_EXPECT_NEAR(w.x + w.y + w.z + w.w, 1.0f, 1e-3f);
        for (const u16 joint : bow.joints[i].index) NT_EXPECT(joint < characters::kBowJointCount);
    }
}

NT_TEST(Archery, ArrowsAreAsLongAsAsked) {
    const geometry::Mesh arrow = RangerBow::makeArrow(0.76f), many = RangerBow::makeQuiverful(0.7f, 9);
    NT_EXPECT(arrow.validate() && many.validate());
    Aabb box = Aabb::empty();
    for (const Vec3 p : arrow.positions) box.expand(p);
    NT_EXPECT_NEAR(box.max.z - box.min.z, 0.76f, 0.04f);
    NT_EXPECT(many.triangleCount() > arrow.triangleCount() * 4);
}

NT_TEST(Archery, TheMiddleCountsMost) {
    const Transform round{{3, 1.25f, -8}, Quat::fromAxisAngle({0, 1, 0}, 0.7f), Vec3{1.0f}};
    const auto at = [&](f32 out, f32 front) { return round.transformPoint({out, 0, front}); };
    const f32 face = StrawTarget::kDepth * 0.5f;
    u32 before = StrawTarget::kRings + 1;
    for (u32 ring = 0; ring < StrawTarget::kRings; ++ring) {
        const u32 points = StrawTarget::score(round, at(StrawTarget::kRadius * (static_cast<f32>(ring) + 0.5f) / static_cast<f32>(StrawTarget::kRings), face));
        NT_EXPECT_EQ(points, before - 1);
        before = points;
    }
    NT_EXPECT_EQ(StrawTarget::score(round, at(StrawTarget::kRadius * 1.1f, face)), 0u);
    NT_EXPECT_EQ(StrawTarget::score(round, at(0.0f, -face)), 0u);
}
