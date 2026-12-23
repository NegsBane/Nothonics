#include <Nothonics/Editor/Viewport.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

static constexpr f32 kFlatDistance = 5000.0f; // of the eye, for flat views
static constexpr f32 kSteepest = 1.55f;

render::Camera Viewport::camera() const {
    render::Camera c;
    if (kind == ViewKind::Perspective) {
        c.rotation = normalize(Quat::fromAxisAngle({0, 1, 0}, yaw) * Quat::fromAxisAngle({1, 0, 0}, pitch));
        c.position = focus - c.forward() * distance;
        c.nearPlane = clamp(distance * 0.01f, 0.01f, 0.2f);
        return c;
    }
    if (kind == ViewKind::Top) c.rotation = Quat::fromAxisAngle({1, 0, 0}, -kPi * 0.5f);
    else if (kind == ViewKind::Right) c.rotation = Quat::fromAxisAngle({0, 1, 0}, kPi * 0.5f);
    c.projection = render::Projection::Orthographic;
    c.orthoHeight = height;
    c.position = focus - c.forward() * kFlatDistance;
    c.nearPlane = 1.0f;
    c.farPlane = kFlatDistance * 2.0f;
    return c;
}

Ray Viewport::ray(Vec2 pixel) const {
    const render::Camera c = camera();
    const Vec2 size = rect.size(), at = pixel - rect.center();
    const f32 x = at.x / max(size.y, 1.0f) * 2.0f, y = -at.y / max(size.y, 1.0f) * 2.0f; // -1 to 1 from bottom to top
    if (c.projection == render::Projection::Orthographic) {
        return {c.position + (c.right() * x + c.up() * y) * (height * 0.5f), c.forward()};
    }
    const f32 half = tan(c.fovY * 0.5f);
    return {c.position, normalize(c.forward() + c.right() * (x * half) + c.up() * (y * half))};
}

bool Viewport::project(Vec3 point, Vec2& pixel) const {
    const render::Camera c = camera();
    const Vec3 local = conjugate(c.rotation).rotate(point - c.position);
    f32 half = height * 0.5f;
    if (c.projection == render::Projection::Perspective) {
        if (local.z > -c.nearPlane) return false;
        half = tan(c.fovY * 0.5f) * -local.z;
    }
    const f32 pixels = rect.height() * 0.5f / half;
    pixel = rect.center() + Vec2{local.x, -local.y} * pixels;
    return true;
}

f32 Viewport::unitsPerPixel(Vec3 at) const {
    const f32 pixels = max(rect.height(), 1.0f);
    if (kind != ViewKind::Perspective) return height / pixels;
    const render::Camera c = camera();
    return 2.0f * tan(c.fovY * 0.5f) * max(dot(at - c.position, c.forward()), c.nearPlane) / pixels;
}

void Viewport::orbit(Vec2 moved) {
    if (kind != ViewKind::Perspective) return pan(moved);
    yaw -= moved.x * 0.006f / scale;
    pitch = clamp(pitch - moved.y * 0.006f / scale, -kSteepest, kSteepest);
}

void Viewport::look(Vec2 moved) {
    if (kind != ViewKind::Perspective) return pan(moved);
    const Vec3 eye = camera().position;
    yaw -= moved.x * 0.0035f / scale;
    pitch = clamp(pitch - moved.y * 0.0035f / scale, -kSteepest, kSteepest);
    focus = eye + camera().forward() * distance;
}

void Viewport::pan(Vec2 moved) {
    const render::Camera c = camera();
    focus += (c.right() * -moved.x + c.up() * moved.y) * unitsPerPixel(focus);
}

void Viewport::zoom(f32 steps) {
    const f32 factor = pow(0.85f, steps);
    height = clamp(height * factor, 0.02f, 5000.0f);
    distance = clamp(distance * factor, 0.05f, 5000.0f);
}

void Viewport::fly(Vec3 direction, f32 seconds) {
    const render::Camera c = camera();
    focus += (c.right() * direction.x + Vec3{0, 1, 0} * direction.y - c.forward() * direction.z) * (speed * seconds);
}

void Viewport::show(const Aabb& box) {
    const Vec3 size = box.max - box.min;
    const f32 radius = max(length(size) * 0.5f, 0.25f);
    focus = (box.min + box.max) * 0.5f;
    distance = clamp(radius / sin(camera().fovY * 0.5f) * 1.1f, 0.5f, 5000.0f);
    const f32 wide = kind == ViewKind::Right ? size.z : size.x, high = kind == ViewKind::Top ? size.z : size.y;
    const f32 aspect = rect.empty() ? 1.0f : rect.width() / rect.height();
    height = clamp(max(high, wide / aspect) * 1.25f, 0.5f, 5000.0f);
}

} // namespace nt::editor
