#include <Nothonics/Math/Projection.h>
#include <Nothonics/Render/Camera.h>

namespace nt::render {

void Camera::lookAt(Vec3 target, Vec3 up) {
    const Vec3 direction = target - position;
    if (lengthSquared(direction) > 1e-12f) rotation = Quat::lookRotation(normalize(direction), up);
}

Mat4 Camera::view() const {
    const Mat3 r = rotation.toMat3();
    const Mat3 inverseRotation = transpose(r);
    return Mat4::fromMat3(inverseRotation, inverseRotation * -position);
}

Mat4 Camera::projectionMatrix(f32 aspect) const {
    if (projection == Projection::Orthographic) {
        const f32 h = orthoHeight * 0.5f;
        const f32 w = h * aspect;
        return orthographicReversedZ(-w, w, -h, h, nearPlane, effectiveFar());
    }
    return farPlane > 0.0f ? perspectiveReversedZ(fovY, aspect, nearPlane, farPlane) : perspectiveInfiniteReversedZ(fovY, aspect, nearPlane);
}

f32 halton(u32 index, u32 base) {
    f32 result = 0.0f;
    f32 fraction = 1.0f / static_cast<f32>(base);
    while (index > 0) {
        result += fraction * static_cast<f32>(index % base);
        index /= base;
        fraction /= static_cast<f32>(base);
    }
    return result;
}

ViewMatrices makeViewMatrices(const Camera& camera, u32 width, u32 height, u64 frameIndex, bool jitter, const ViewMatrices* previous) {
    ViewMatrices m;
    const f32 aspect = height ? static_cast<f32>(width) / static_cast<f32>(height) : 1.0f;
    m.view = camera.view();
    m.projection = camera.projectionMatrix(aspect);
    m.jitteredProjection = m.projection;
    if (jitter && width && height) {
        const u32 index = static_cast<u32>(frameIndex % 8) + 1;
        m.jitter = Vec2{halton(index, 2) - 0.5f, halton(index, 3) - 0.5f};
        // Everything moves by -jitter pixels (one is 2 / size) at any depth: w is -z in perspective, and 1 without.
        const Vec2 offset{m.jitter.x * 2.0f / static_cast<f32>(width), m.jitter.y * 2.0f / static_cast<f32>(height)};
        if (camera.projection == Projection::Orthographic) {
            m.jitteredProjection.columns[3].x -= offset.x;
            m.jitteredProjection.columns[3].y -= offset.y;
        } else {
            m.jitteredProjection.columns[2].x += offset.x;
            m.jitteredProjection.columns[2].y += offset.y;
        }
    }
    m.viewProjection = m.projection * m.view;
    m.jitteredViewProjection = m.jitteredProjection * m.view;
    m.inverseViewProjection = inverse(m.jitteredViewProjection);
    m.previousViewProjection = previous ? previous->viewProjection : m.viewProjection;
    m.position = camera.position;
    m.frustum = Frustum::fromMatrix(m.viewProjection);
    m.nearPlane = camera.nearPlane;
    m.farPlane = camera.effectiveFar();
    return m;
}

} // namespace nt::render
