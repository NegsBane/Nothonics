#pragma once

#include <Nothonics/Editor/Viewport.h>

namespace nt::editor {

enum class GizmoMode : u8 { Select, Move, Rotate, Scale };

struct GizmoSnap {
    bool on = false;
    f32 move = 0.5f;   // meters
    f32 rotate = 15.0f; // degrees
    f32 scale = 0.1f;
};

// What the bar at the top says, for the scene and all other editors
struct EditTools {
    GizmoMode mode = GizmoMode::Move;
    GizmoSnap snap;
    bool local = false; // along the axes of what is selected
    bool grid = true;
};

// What the user has done since the handle was taken
struct GizmoChange {
    Transform pivot;
    Vec3 move{};
    Quat turn{};         // around the pivot
    Vec3 scale{1, 1, 1}; // along its axes

    Transform apply(const Transform& start) const; // in the world
};

// Handles in the scene to move, turn and scale things with the mouse.
//
//   if (pressed && gizmo.begin(view, mouse, mode, pivot)) ...;    // took one
//   while held: GizmoChange change = gizmo.drag(mouse, snap);      // apply it to how things were at begin
class Gizmo {
public:
    enum class Part : u8 { None, X, Y, Z, YZ, ZX, XY, All };

    Part partAt(const Viewport& view, Vec2 mouse, GizmoMode mode, const Transform& pivot) const;
    bool begin(const Viewport& view, Vec2 mouse, GizmoMode mode, const Transform& pivot);
    GizmoChange drag(Vec2 mouse, const GizmoSnap& snap) const;
    void end() { m_part = Part::None; }
    bool held() const { return m_part != Part::None; }
    // The part under the mouse is brighter. While it is held, `pivot` is where things are now.
    void draw(ui::DrawList& list, const Viewport& view, Vec2 mouse, GizmoMode mode, const Transform& pivot) const;

    static constexpr f32 kSize = 95.0f; // of the axes, in units of the user interface

private:
    bool grab(Vec2 mouse, Vec3& point) const; // where the mouse is on the axis or plane

    Part m_part = Part::None;
    GizmoMode m_mode = GizmoMode::Move;
    Viewport m_view;
    Transform m_pivot;
    f32 m_size = 1.0f; // meters
    Vec2 m_mouse;      // at the start
    Vec3 m_start{};
    bool m_edgeOn = false; // the ring is seen from its side
};

} // namespace nt::editor
