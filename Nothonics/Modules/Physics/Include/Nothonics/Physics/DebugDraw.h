#pragma once

#include <Nothonics/Physics/Shape.h>

// Physics as lines. The module draws nothing itself: pass a DebugDrawer that forwards the lines, for
// example to render::DebugDraw.
namespace nt::physics {

class DebugDrawer {
public:
    virtual ~DebugDrawer() = default;
    // color: linear RGBA.
    virtual void line(Vec3 a, Vec3 b, Vec4 color) = 0;
};

struct DebugDrawOptions {
    bool shapes = true;     // colored by state: static gray, kinematic blue, awake green, asleep dark, trigger yellow
    bool bounds = false;
    bool contacts = true;   // points, with normals as long as their impulses
    bool joints = true;     // anchors, main axes and what keeps them together
    bool centers = false;   // centers of mass and their axes
    bool velocities = false;
    f32 impulseScale = 0.1f; // meters per newton second
    // Heightfields and meshes are only drawn near this point.
    Vec3 viewer{};
    f32 detailDistance = 30.0f;
};

// The outline of a shape. Meshes and heightfields: the triangles inside `detail`.
void drawShape(DebugDrawer& drawer, const Shape& shape, const Pose& pose, Vec4 color, const Aabb& detail = {Vec3{-kMaxF32}, Vec3{kMaxF32}});

} // namespace nt::physics
