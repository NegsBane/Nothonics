#pragma once

#include <Nothonics/Math/Matrix.h>

// Camera and projection matrices for a right-handed view space (camera looking down -Z, +Y up).
//
// Projections produce clip space with depth in [0, 1] and +Y up (the WebGPU / Direct3D
// convention). They use reversed Z: the near plane maps to depth 1 and the far plane to 0, which
// spreads floating-point depth precision evenly; clear depth to 0 and test with "greater".
// The Vulkan backend flips Y with a negative viewport height.
namespace nt {

// fovY is the full vertical field of view in radians; aspect is width / height.
Mat4 perspectiveReversedZ(f32 fovY, f32 aspect, f32 nearPlane, f32 farPlane);

// The limit of perspectiveReversedZ as the far plane goes to infinity: no far clipping, and
// distant geometry still gets depth values above zero.
Mat4 perspectiveInfiniteReversedZ(f32 fovY, f32 aspect, f32 nearPlane);

Mat4 orthographicReversedZ(f32 left, f32 right, f32 bottom, f32 top, f32 nearPlane, f32 farPlane);

// View matrix for a camera at `eye` looking at `target`.
Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up = {0, 1, 0});

} // namespace nt
