#include <Game/OrbitCamera.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;

void OrbitCamera::orbit(f32 yawBy, f32 pitchBy) {
    yaw = modulo(yaw + yawBy, 2.0f * kPi); // turns on and on
    pitch = clamp(pitch + pitchBy, -kSteepest, kSteepest);
}

void OrbitCamera::zoom(f32 notches) { distance = clamp(distance * pow(0.875f, notches), nearest, farthest); }

void OrbitCamera::pan(Vec2 by) {
    const Quat turned = rotation();
    const f32 high = 2.0f * distance * tan(fovY * 0.5f); // of the view, where the target is
    target += (turned.rotate({1, 0, 0}) * -by.x + turned.rotate({0, 1, 0}) * by.y) * high;
}

f32 OrbitCamera::distanceFor(const Aabb& box, f32 fieldOfViewY, f32 aspect, f32 height) {
    // From this height, all the way around: every corner of the box is in the view from each of these places, so the model
    // does not leave the picture while it turns. (The ball around the box would do for every height, but leaves a tower or a
    // fence small in the picture.) A tenth of the view stays free around it.
    const f32 tanY = tan(clamp(fieldOfViewY, 0.05f, 3.0f) * 0.5f) / 1.1f, tanX = tanY * max(aspect, 0.05f);
    const Vec3 half = max(box.halfExtents(), Vec3{0.0005f});
    OrbitCamera from;
    from.pitch = height;
    f32 distance = 0.0f;
    constexpr u32 kPlaces = 24;
    for (u32 place = 0; place < kPlaces; ++place) {
        from.yaw = kTwoPi * static_cast<f32>(place) / static_cast<f32>(kPlaces);
        const Quat turned = from.rotation();
        const Vec3 right = turned.rotate({1, 0, 0}), up = turned.rotate({0, 1, 0}), back = turned.rotate({0, 0, 1});
        for (u32 corner = 0; corner < 8; ++corner) {
            const Vec3 at{(corner & 1) ? half.x : -half.x, (corner & 2) ? half.y : -half.y, (corner & 4) ? half.z : -half.z};
            // How far behind the middle the camera must be for this corner: it is `towards` closer to it than the middle
            const f32 towards = dot(at, back);
            distance = max(distance, towards + max(abs(dot(at, right)) / tanX, abs(dot(at, up)) / tanY));
        }
    }
    return distance;
}

void OrbitCamera::frame(const Aabb& box, f32 fieldOfViewY, f32 aspect) {
    const Aabb whole = box.isEmpty() ? Aabb::fromCenterExtents({0, 0.5f, 0}, Vec3{0.5f}) : box;
    const f32 radius = max(length(whole.halfExtents()), 0.005f);
    fovY = fieldOfViewY;
    target = whole.center();
    distance = distanceFor(whole, fieldOfViewY, aspect, pitch);
    nearest = radius * 0.04f, farthest = distance * 6.0f;
}

Vec3 OrbitCamera::position() const { return target + Vec3{sin(yaw) * cos(pitch), sin(pitch), cos(yaw) * cos(pitch)} * distance; }

Quat OrbitCamera::rotation() const { return Quat::fromAxisAngle({0, 1, 0}, yaw) * Quat::fromAxisAngle({1, 0, 0}, -pitch); }

f32 OrbitCamera::nearPlane() const { return clamp(distance * 0.04f, 0.0005f, 0.1f); }

} // namespace sandbox
