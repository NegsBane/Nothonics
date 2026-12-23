#pragma once

#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Render/Camera.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::editor {

enum class ViewKind : u8 { Perspective, Top, Front, Right };

// A look at the scene in a part of the window, and how the mouse moves it.
struct Viewport {
    ViewKind kind = ViewKind::Perspective;
    Vec3 focus{0, 0, 0};    // what it turns around, and the middle of the picture
    f32 distance = 14.0f;   // of the eye from there
    f32 yaw = 0.7f, pitch = -0.45f; // radians
    f32 height = 20.0f;     // that a flat view shows, in meters
    f32 speed = 8.0f;       // of flying, in meters per second
    ui::Rect rect;          // pixels
    f32 scale = 1.0f;       // of the user interface

    render::Camera camera() const;
    Ray ray(Vec2 pixel) const;
    // False: behind the eye
    bool project(Vec3 point, Vec2& pixel) const;
    f32 unitsPerPixel(Vec3 at) const;

    // By a movement of the mouse, in pixels. Flat views do not turn.
    void orbit(Vec2 moved); // around the focus
    void look(Vec2 moved);  // around the eye
    void pan(Vec2 moved);   // what is at the focus stays under the mouse
    void zoom(f32 steps);   // up: nearer
    void fly(Vec3 direction, f32 seconds); // x to the right, y up, -z ahead
    void show(const Aabb& box); // all of it
};

} // namespace nt::editor
