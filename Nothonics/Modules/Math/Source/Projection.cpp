#include <Nothonics/Math/Projection.h>

namespace nt {

Mat4 perspectiveReversedZ(f32 fovY, f32 aspect, f32 nearPlane, f32 farPlane) {
    const f32 f = 1.0f / tan(fovY * 0.5f);
    const f32 range = farPlane - nearPlane;
    Mat4 m = Mat4::fromColumns({}, {}, {}, {});
    m(0, 0) = f / aspect;
    m(1, 1) = f;
    m(2, 2) = nearPlane / range;            // z = -near -> depth 1, z = -far -> depth 0
    m(2, 3) = farPlane * nearPlane / range;
    m(3, 2) = -1.0f;                        // w = -z
    return m;
}

Mat4 perspectiveInfiniteReversedZ(f32 fovY, f32 aspect, f32 nearPlane) {
    const f32 f = 1.0f / tan(fovY * 0.5f);
    Mat4 m = Mat4::fromColumns({}, {}, {}, {});
    m(0, 0) = f / aspect;
    m(1, 1) = f;
    m(2, 3) = nearPlane; // depth = near / -z
    m(3, 2) = -1.0f;
    return m;
}

Mat4 orthographicReversedZ(f32 left, f32 right, f32 bottom, f32 top, f32 nearPlane, f32 farPlane) {
    Mat4 m;
    m(0, 0) = 2.0f / (right - left);
    m(1, 1) = 2.0f / (top - bottom);
    m(2, 2) = 1.0f / (farPlane - nearPlane);
    m(0, 3) = -(right + left) / (right - left);
    m(1, 3) = -(top + bottom) / (top - bottom);
    m(2, 3) = farPlane / (farPlane - nearPlane);
    return m;
}

Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 forward = normalize(target - eye);
    const Vec3 side = normalize(cross(forward, up));
    const Vec3 cameraUp = cross(side, forward);
    return Mat4::fromRows({side, -dot(side, eye)}, {cameraUp, -dot(cameraUp, eye)}, {-forward, dot(forward, eye)},
                          {0, 0, 0, 1});
}

} // namespace nt
