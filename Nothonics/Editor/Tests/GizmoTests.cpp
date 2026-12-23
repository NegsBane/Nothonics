#include <Nothonics/Core/Random.h>
#include <Nothonics/Editor/Gizmo.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;

static Viewport viewOf(ViewKind kind = ViewKind::Perspective) {
    Viewport view;
    view.kind = kind;
    view.rect = {{200, 50}, {1000, 650}};
    return view;
}
static Vec2 onScreen(const Viewport& view, Vec3 point) {
    Vec2 pixel{-1e6f, -1e6f}; // behind the eye
    view.project(point, pixel);
    return pixel;
}

NT_TEST(Viewport, RaysAndPixels) {
    Pcg32 random(3);
    const ViewKind kinds[] = {ViewKind::Perspective, ViewKind::Top, ViewKind::Front, ViewKind::Right};
    for (const ViewKind kind : kinds) {
        Viewport view = viewOf(kind);
        view.focus = {3, 1, -2};
        for (u32 i = 0; i < 100; ++i) {
            const Vec3 point = view.focus + Vec3{random.nextFloat() - 0.5f, random.nextFloat() - 0.5f, random.nextFloat() - 0.5f} * 8.0f;
            const Ray ray = view.ray(onScreen(view, point));
            const Vec3 to = point - ray.origin;
            NT_EXPECT_NEAR(length(to - ray.direction * dot(to, ray.direction)), 0.0f, 0.01f);
            NT_EXPECT_NEAR(length(ray.direction), 1.0f, 1e-4f);
        }
        NT_EXPECT_NEAR(length(onScreen(view, view.focus) - view.rect.center()), 0.0f, 0.1f);
    }
    // The same as the picture that is drawn
    const Viewport view = viewOf();
    const render::ViewMatrices drawn = render::makeViewMatrices(view.camera(), 800, 600, 0, false, nullptr);
    const Vec4 clip = drawn.viewProjection * Vec4{1, 2, -1, 1};
    const Vec2 pixel = view.rect.min + Vec2{(clip.x / clip.w * 0.5f + 0.5f) * 800.0f, (0.5f - clip.y / clip.w * 0.5f) * 600.0f};
    NT_EXPECT_NEAR(length(onScreen(view, {1, 2, -1}) - pixel), 0.0f, 0.1f);
    // To the right in the views from above and ahead is +x, from the right -z
    NT_EXPECT(onScreen(viewOf(ViewKind::Top), {1, 0, 0}).x > 600 && onScreen(viewOf(ViewKind::Top), {0, 0, -1}).y < 350);
    NT_EXPECT(onScreen(viewOf(ViewKind::Front), {1, 0, 0}).x > 600 && onScreen(viewOf(ViewKind::Front), {0, 1, 0}).y < 350);
    NT_EXPECT(onScreen(viewOf(ViewKind::Right), {0, 0, -1}).x > 600 && onScreen(viewOf(ViewKind::Right), {0, 1, 0}).y < 350);
}

NT_TEST(Viewport, Movement) {
    Viewport view = viewOf();
    view.focus = {1, 2, 3};
    // Orbiting keeps what it turns around, looking keeps the eye, and panning what is under the mouse
    view.orbit({50, 20});
    NT_EXPECT_NEAR(length(onScreen(view, {1, 2, 3}) - view.rect.center()), 0.0f, 0.1f);
    const Vec3 eye = view.camera().position;
    view.look({-80, 30});
    NT_EXPECT_NEAR(distance(view.camera().position, eye), 0.0f, 1e-3f);
    const Vec3 held = view.focus;
    view.pan({40, -25});
    NT_EXPECT_NEAR(length(onScreen(view, held) - view.rect.center() - Vec2{40, -25}), 0.0f, 0.2f);
    const Vec3 before = view.camera().position, ahead = view.camera().forward();
    view.fly({0, 0, -1}, 0.5f);
    NT_EXPECT_NEAR(distance(view.camera().position, before + ahead * 4.0f), 0.0f, 1e-3f);
    // All of a box is seen
    const Aabb box{{10, 0, 0}, {14, 6, 3}};
    const ViewKind kinds[] = {ViewKind::Perspective, ViewKind::Top, ViewKind::Front, ViewKind::Right};
    for (const ViewKind kind : kinds) {
        view.kind = kind;
        view.show(box);
        for (u32 corner = 0; corner < 8; ++corner) {
            NT_EXPECT(view.rect.contains(onScreen(view, {corner & 1 ? 14.0f : 10.0f, corner & 2 ? 6.0f : 0.0f, corner & 4 ? 3.0f : 0.0f})));
        }
    }
}

NT_TEST(Gizmo, MovesUnderTheMouse) {
    const Viewport view = viewOf();
    Gizmo gizmo;
    const Transform pivot = Transform::fromTranslation({1, 0, 2});
    const f32 size = Gizmo::kSize * view.unitsPerPixel(pivot.translation);
    NT_EXPECT(!gizmo.begin(view, {210, 60}, GizmoMode::Move, pivot) && !gizmo.held());
    NT_EXPECT(!gizmo.begin(view, onScreen(view, pivot.translation + Vec3{size * 0.7f, 0, 0}), GizmoMode::Select, pivot));
    for (u32 axis = 0; axis < 3; ++axis) {
        Vec3 along{};
        along[axis] = 1.0f;
        NT_REQUIRE(gizmo.begin(view, onScreen(view, pivot.translation + along * (size * 0.7f)), GizmoMode::Move, pivot));
        const Vec2 end = onScreen(view, pivot.translation + along * (size * 0.7f + 2.2f));
        NT_EXPECT_NEAR(distance(gizmo.drag(end, {}).move, along * 2.2f), 0.0f, 0.01f);
        NT_EXPECT_NEAR(distance(gizmo.drag(end, {.on = true}).move, along * 2.0f), 0.0f, 1e-4f);
        gizmo.end();
        // On the plane across it
        Vec3 a{}, b{};
        a[(axis + 1) % 3] = 1.0f;
        b[(axis + 2) % 3] = 1.0f;
        const Vec3 handle = pivot.translation + (a + b) * (size * 0.38f);
        NT_REQUIRE(gizmo.begin(view, onScreen(view, handle), GizmoMode::Move, pivot));
        NT_EXPECT_NEAR(distance(gizmo.drag(onScreen(view, handle + a * 1.5f - b), {}).move, a * 1.5f - b), 0.0f, 0.01f);
        gizmo.end();
    }
    // Along its own axes
    Transform turned = pivot;
    turned.rotation = Quat::fromAxisAngle({0, 1, 0}, 0.5f);
    const Vec3 x = turned.rotation.rotate({1, 0, 0});
    NT_REQUIRE(gizmo.begin(view, onScreen(view, pivot.translation + x * (size * 0.8f)), GizmoMode::Move, turned));
    NT_EXPECT_NEAR(distance(gizmo.drag(onScreen(view, pivot.translation + x * (size * 0.8f + 1.0f)), {}).move, x), 0.0f, 0.01f);
}

NT_TEST(Gizmo, TurnsAndScales) {
    const Viewport view = viewOf();
    Gizmo gizmo;
    const Transform pivot = Transform::fromTranslation({0, 1, 0});
    const f32 size = Gizmo::kSize * view.unitsPerPixel(pivot.translation);
    // The ring around y, on its side that is toward the eye
    const Vec3 toEye = normalize(view.camera().position - pivot.translation);
    const f32 angle = atan2(toEye.x, toEye.z);
    const auto onRing = [&](f32 at) { return pivot.translation + Vec3{sin(at), 0, cos(at)} * size; };
    NT_REQUIRE(gizmo.begin(view, onScreen(view, onRing(angle + 0.2f)), GizmoMode::Rotate, pivot));
    const GizmoChange turn = gizmo.drag(onScreen(view, onRing(angle + 0.8f)), {});
    NT_EXPECT_NEAR(distance(turn.turn.rotate({0, 0, 1}), Vec3{sin(0.6f), 0, cos(0.6f)}), 0.0f, 0.01f);
    const GizmoChange step = gizmo.drag(onScreen(view, onRing(angle + 0.8f)), {.on = true});
    NT_EXPECT_NEAR(distance(step.turn.rotate({0, 0, 1}), Vec3{sin(30.0f * kDegreesToRadians), 0, cos(30.0f * kDegreesToRadians)}), 0.0f, 1e-3f);
    gizmo.end();
    // Things go around the pivot
    GizmoChange quarter;
    quarter.pivot = Transform::fromTranslation({5, 0, 0});
    quarter.turn = Quat::fromAxisAngle({0, 1, 0}, kPi * 0.5f);
    const Transform moved = quarter.apply(Transform::fromTranslation({6, 1, 0}));
    NT_EXPECT_NEAR(distance(moved.translation, Vec3{5, 1, -1}), 0.0f, 1e-5f);
    NT_EXPECT_NEAR(distance(moved.rotation.rotate({1, 0, 0}), Vec3{0, 0, -1}), 0.0f, 1e-5f);

    NT_REQUIRE(gizmo.begin(view, onScreen(view, pivot.translation + Vec3{0, size * 0.8f, 0}), GizmoMode::Scale, pivot));
    const GizmoChange scale = gizmo.drag(onScreen(view, pivot.translation + Vec3{0, size * 1.6f, 0}), {});
    NT_EXPECT_NEAR(distance(scale.scale, Vec3{1, 2, 1}), 0.0f, 0.01f);
    gizmo.end();
    // One that lies on its side gets longer in its own direction
    Transform lying = Transform::fromTranslation({0, 2, 0});
    lying.rotation = Quat::fromAxisAngle({0, 0, 1}, kPi * 0.5f);
    const Transform longer = scale.apply(lying);
    NT_EXPECT_NEAR(distance(longer.scale, Vec3{2, 1, 1}), 0.0f, 0.02f);
    NT_EXPECT_NEAR(longer.translation.y, 3.0f, 0.02f);
}
