#pragma once

// 3D cameras: a pose plus a projection, producing the matrices, frustum and per-frame jitter the
// renderer needs. Right-handed, +Y up, looking down -Z; reversed-Z depth (near = 1).

#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Quaternion.h>

namespace nt::render {

enum class Projection : u8 { Perspective, Orthographic };

struct Camera {
    Vec3 position{0, 0, 0};
    Quat rotation{};
    Projection projection = Projection::Perspective;
    f32 fovY = 1.0471976f; // 60 degrees
    f32 nearPlane = 0.1f;
    f32 farPlane = 0.0f;    // 0: infinite (perspective only)
    f32 orthoHeight = 10.0f; // orthographic: visible height in world units
    f32 exposureEv100 = 0.0f; // manual exposure (when auto exposure is off)

    // Points the camera at `target`.
    void lookAt(Vec3 target, Vec3 up = {0, 1, 0});
    Vec3 forward() const { return rotation.rotate({0, 0, -1}); }
    Vec3 right() const { return rotation.rotate({1, 0, 0}); }
    Vec3 up() const { return rotation.rotate({0, 1, 0}); }

    Mat4 view() const;
    Mat4 projectionMatrix(f32 aspect) const;
    // Depth range used for clustering and cascades (an infinite far plane counts as `fallbackFar`).
    f32 effectiveFar(f32 fallbackFar = 1000.0f) const { return farPlane > 0.0f ? farPlane : fallbackFar; }
};

// Everything shaders and culling need about one view of one frame.
struct ViewMatrices {
    Mat4 view;
    Mat4 projection;         // without jitter
    Mat4 jitteredProjection; // with the sub-pixel jitter of temporal anti-aliasing
    Mat4 viewProjection;     // unjittered (culling, motion vectors)
    Mat4 jitteredViewProjection;
    Mat4 inverseViewProjection; // of the jittered matrix (position reconstruction)
    Mat4 previousViewProjection; // last frame's unjittered matrix (motion vectors, reprojection)
    Vec2 jitter{};               // in pixels
    Vec3 position{};
    Frustum frustum;
    f32 nearPlane = 0.1f;
    f32 farPlane = 1000.0f;
};

// The n-th point (1-based) of the Halton sequence in `base`, in [0, 1).
f32 halton(u32 index, u32 base);

// Builds this frame's matrices; `frameIndex` picks the jitter (Halton 2,3; 8-frame cycle when
// jitter is on). `previous` carries last frame's view-projection for motion vectors.
ViewMatrices makeViewMatrices(const Camera& camera, u32 width, u32 height, u64 frameIndex, bool jitter, const ViewMatrices* previous);

} // namespace nt::render
