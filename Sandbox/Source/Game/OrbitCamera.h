#pragma once

#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Transform.h>

namespace sandbox {

// A camera that goes around what it looks at: for looking at a thing from all sides, from above and from below.
//
//   OrbitCamera camera;
//   camera.frame(bounds, fovY, aspect);     // all of it is in the picture, from wherever the camera stands
//   camera.orbit(-0.3f, 0.1f);  camera.zoom(2);  camera.pan({0.1f, 0});
//   eye = camera.transform();   lens.nearPlane = camera.nearPlane();
//
// It looks along its own -z, as the engine's cameras do. At yaw 0 it stands at +z of the thing, in front of a model's front.
struct OrbitCamera {
    static constexpr nt::f32 kSteepest = 1.553f; // 89 degrees: nearly straight down, or up from below

    nt::Vec3 target{};
    nt::f32 yaw = 0.6f;       // around the thing, radians: more goes to the right of it
    nt::f32 pitch = 0.35f;    // above the horizon; below it under 0
    nt::f32 distance = 5.0f;  // from the target
    nt::f32 nearest = 0.05f, farthest = 500.0f; // how close and how far it goes
    nt::f32 fovY = 0.7f;      // as given to frame(), for pan()

    void orbit(nt::f32 yawBy, nt::f32 pitchBy);
    void zoom(nt::f32 notches); // of a wheel; each comes an eighth closer
    // Moves what it looks at with the picture: `by` in heights of the view, x to the right and y down, as a mouse drags it.
    void pan(nt::Vec2 by);
    // The whole box in the picture, seen from the present height, from all the way around it.
    void frame(const nt::Aabb& box, nt::f32 fieldOfViewY, nt::f32 aspect);
    static nt::f32 distanceFor(const nt::Aabb& box, nt::f32 fieldOfViewY, nt::f32 aspect, nt::f32 height); // height: as pitch

    nt::Vec3 position() const;
    nt::Quat rotation() const;
    nt::Transform transform() const { return nt::Transform{position(), rotation(), nt::Vec3{1.0f}}; }
    nt::f32 nearPlane() const; // close enough for a ring, and not so close that a castle flickers
};

} // namespace sandbox
