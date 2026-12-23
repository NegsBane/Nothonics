#include <Nothonics/Editor/Gizmo.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using Part = Gizmo::Part;
using ui::Color;

static constexpr Color kColors[3] = {Color::hex(0xE8505B), Color::hex(0x6CC24A), Color::hex(0x4A8CF0)};
static constexpr Color kHot = Color::hex(0xFFD75E);
static constexpr u32 kRingPoints = 64;

static Vec3 unit(u32 axis) { return {axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f}; }
static bool isAxis(Part part) { return part >= Part::X && part <= Part::Z; }
static u32 axisOf(Part part) { return isAxis(part) ? static_cast<u32>(part) - 1 : static_cast<u32>(part) - 4; } // of a plane: its normal
static f32 snapped(f32 value, f32 step) { return step > 0.0f ? floor(value / step + 0.5f) * step : value; }

static f32 distanceTo(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 along = b - a;
    const f32 whole = dot(along, along);
    const f32 t = whole > 0.0f ? clamp(dot(p - a, along) / whole, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + along * t));
}
static bool inQuad(Vec2 p, const Vec2 (&corners)[4]) {
    u32 left = 0, right = 0;
    for (u32 i = 0; i < 4; ++i) {
        const Vec2 a = corners[i], b = corners[(i + 1) & 3];
        const f32 side = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        side < 0.0f ? ++left : ++right;
    }
    return left == 0 || right == 0;
}

Transform GizmoChange::apply(const Transform& start) const {
    const Vec3 from = conjugate(pivot.rotation).rotate(start.translation - pivot.translation) * scale;
    Transform result = start;
    result.translation = pivot.translation + move + turn.rotate(pivot.rotation.rotate(from));
    result.rotation = normalize(turn * start.rotation);
    if (scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f) {
        const Quat between = conjugate(pivot.rotation) * start.rotation;
        for (u32 axis = 0; axis < 3; ++axis) {
            const Vec3 along = between.rotate(unit(axis)), scaled = along * scale;
            const f32 factor = length(scaled);
            result.scale[axis] *= dot(scaled, along) < 0.0f ? -factor : factor;
        }
    }
    return result;
}

// --- Its lines on the screen --------------------------------------------------------------------------------------------

namespace {
struct Lines {
    const Viewport& view;
    const Transform& pivot;
    f32 size;
    Vec2 center;
    bool seen;

    Lines(const Viewport& v, const Transform& p) : view(v), pivot(p), size(Gizmo::kSize * v.scale * v.unitsPerPixel(p.translation)) { seen = v.project(p.translation, center); }

    // The ends of an axis. False: it points at the eye
    bool axis(u32 number, Vec2& from, Vec2& to) const {
        const Vec3 along = pivot.rotation.rotate(unit(number)) * size;
        return view.project(pivot.translation + along * 0.14f, from) && view.project(pivot.translation + along, to) && length(to - from) > 14.0f * view.scale;
    }
    bool plane(u32 normal, Vec2 (&corners)[4]) const {
        const Vec3 a = pivot.rotation.rotate(unit((normal + 1) % 3)) * size, b = pivot.rotation.rotate(unit((normal + 2) % 3)) * size;
        const f32 at[4][2] = {{0.28f, 0.28f}, {0.48f, 0.28f}, {0.48f, 0.48f}, {0.28f, 0.48f}};
        for (u32 i = 0; i < 4; ++i) {
            if (!view.project(pivot.translation + a * at[i][0] + b * at[i][1], corners[i])) return false;
        }
        const f32 area = abs((corners[2].x - corners[0].x) * (corners[3].y - corners[1].y) - (corners[2].y - corners[0].y) * (corners[3].x - corners[1].x)) * 0.5f;
        return area > 40.0f * view.scale * view.scale;
    }
    // Its half in front, as lines
    template <typename F>
    void ring(u32 normal, F&& line) const {
        const Vec3 a = pivot.rotation.rotate(unit((normal + 1) % 3)), b = pivot.rotation.rotate(unit((normal + 2) % 3));
        const Vec3 ahead = view.ray(center).direction;
        Vec2 last;
        bool lastIn = false;
        for (u32 i = 0; i <= kRingPoints; ++i) {
            const f32 angle = static_cast<f32>(i) * kTwoPi / static_cast<f32>(kRingPoints);
            const Vec3 out = a * cos(angle) + b * sin(angle);
            Vec2 at;
            const bool in = dot(out, ahead) < 0.05f && view.project(pivot.translation + out * size, at);
            if (in && lastIn) line(last, at);
            last = at;
            lastIn = in;
        }
    }
};
} // namespace

Part Gizmo::partAt(const Viewport& view, Vec2 mouse, GizmoMode mode, const Transform& pivot) const {
    const Lines lines(view, pivot);
    if (mode == GizmoMode::Select || !lines.seen || !view.rect.contains(mouse)) return Part::None;
    const f32 near = 7.0f * view.scale;
    if (mode != GizmoMode::Rotate && length(mouse - lines.center) < 9.0f * view.scale) return Part::All;
    Part best = Part::None;
    f32 bestDistance = near;
    for (u32 axis = 0; axis < 3; ++axis) {
        const Part part = static_cast<Part>(axis + 1);
        const auto closer = [&](Vec2 a, Vec2 b) {
            const f32 d = distanceTo(mouse, a, b);
            if (d >= bestDistance) return;
            bestDistance = d;
            best = part;
        };
        if (mode == GizmoMode::Rotate) {
            lines.ring(axis, closer);
        } else {
            Vec2 from, to;
            if (lines.axis(axis, from, to)) closer(from, to);
        }
    }
    if (best != Part::None) return best;
    if (mode == GizmoMode::Rotate) return abs(length(mouse - lines.center) - kSize * 1.18f * view.scale) < near ? Part::All : Part::None;
    if (mode == GizmoMode::Move) {
        for (u32 normal = 0; normal < 3; ++normal) {
            Vec2 corners[4];
            if (lines.plane(normal, corners) && inQuad(mouse, corners)) return static_cast<Part>(normal + 4);
        }
    }
    return Part::None;
}

bool Gizmo::grab(Vec2 mouse, Vec3& point) const {
    const Ray ray = m_view.ray(mouse);
    const Vec3 center = m_pivot.translation;
    if (isAxis(m_part) && m_mode != GizmoMode::Rotate) {
        // The point of the axis that is nearest to the ray
        const Vec3 axis = m_pivot.rotation.rotate(unit(axisOf(m_part))), between = ray.origin - center;
        const f32 both = dot(axis, ray.direction), across = 1.0f - both * both;
        if (across < 1e-5f) return false;
        const f32 along = (dot(between, axis) - both * dot(between, ray.direction)) / across;
        if (!(abs(along) < 1e6f)) return false;
        point = center + axis * along;
        return true;
    }
    const Vec3 normal = m_part == Part::All ? m_view.camera().forward() : m_pivot.rotation.rotate(unit(axisOf(m_part)));
    const f32 toward = dot(ray.direction, normal);
    if (abs(toward) < 1e-4f) return false;
    const f32 t = dot(center - ray.origin, normal) / toward;
    if (t < 0.0f || t > 1e6f) return false;
    point = ray.at(t);
    return true;
}

bool Gizmo::begin(const Viewport& view, Vec2 mouse, GizmoMode mode, const Transform& pivot) {
    m_part = partAt(view, mouse, mode, pivot);
    if (m_part == Part::None) return false;
    m_mode = mode;
    m_view = view;
    m_pivot = pivot;
    m_mouse = mouse;
    m_size = Lines(view, pivot).size;
    m_edgeOn = mode == GizmoMode::Rotate && isAxis(m_part) && abs(dot(pivot.rotation.rotate(unit(axisOf(m_part))), view.ray(mouse).direction)) < 0.2f;
    if (!grab(mouse, m_start) && !m_edgeOn) m_part = Part::None;
    return m_part != Part::None;
}

GizmoChange Gizmo::drag(Vec2 mouse, const GizmoSnap& snap) const {
    GizmoChange change;
    change.pivot = m_pivot;
    if (m_part == Part::None) return change;
    const Quat frame = m_pivot.rotation;
    if (m_mode == GizmoMode::Rotate) {
        const Vec3 axis = m_part == Part::All ? -m_view.camera().forward() : frame.rotate(unit(axisOf(m_part)));
        f32 angle = 0.0f;
        if (m_edgeOn) {
            // Along the ring, as it is seen: once over its width is half a turn
            Vec3 across = cross(axis, m_view.camera().forward());
            const f32 much = length(across);
            if (much > 1e-4f) across = across / much;
            const Vec3 moved = m_view.camera().right() * (mouse.x - m_mouse.x) - m_view.camera().up() * (mouse.y - m_mouse.y);
            angle = -dot(moved, across) / (kSize * m_view.scale);
        } else if (Vec3 now; grab(mouse, now)) {
            const Vec3 a = m_start - m_pivot.translation, b = now - m_pivot.translation;
            angle = atan2(dot(cross(a, b), axis), dot(a, b));
        }
        if (snap.on) angle = snapped(angle, snap.rotate * kDegreesToRadians);
        change.turn = Quat::fromAxisAngle(axis, angle);
        return change;
    }
    if (m_mode == GizmoMode::Scale) {
        if (m_part == Part::All) {
            f32 factor = exp(((mouse.x - m_mouse.x) - (mouse.y - m_mouse.y)) * 0.006f / m_view.scale);
            if (snap.on) factor = max(snapped(factor, snap.scale), snap.scale);
            change.scale = {factor, factor, factor};
        } else if (Vec3 now; grab(mouse, now)) {
            const u32 axis = axisOf(m_part);
            const Vec3 along = frame.rotate(unit(axis));
            const f32 from = dot(m_start - m_pivot.translation, along), to = dot(now - m_pivot.translation, along);
            f32 factor = 1.0f + (to - from) / max(from, m_size * 0.2f);
            if (snap.on) factor = snapped(factor, snap.scale);
            change.scale[axis] = max(factor, 0.001f);
        }
        return change;
    }
    if (Vec3 now; grab(mouse, now)) {
        Vec3 moved = conjugate(frame).rotate(now - m_start);
        if (snap.on && m_part != Part::All) moved = {snapped(moved.x, snap.move), snapped(moved.y, snap.move), snapped(moved.z, snap.move)};
        change.move = frame.rotate(moved);
        if (snap.on && m_part == Part::All) change.move = {snapped(change.move.x, snap.move), snapped(change.move.y, snap.move), snapped(change.move.z, snap.move)};
    }
    return change;
}

void Gizmo::draw(ui::DrawList& list, const Viewport& view, Vec2 mouse, GizmoMode mode, const Transform& pivot) const {
    const Lines lines(view, pivot);
    if (mode == GizmoMode::Select || !lines.seen) return;
    const Part hot = held() ? m_part : partAt(view, mouse, mode, pivot);
    const f32 s = view.scale;
    list.pushClip(view.rect);
    const auto colorOf = [&](Part part, u32 axis) { return hot == part ? kHot : held() ? kColors[axis].faded(0.45f) : kColors[axis]; };
    if (mode == GizmoMode::Rotate) {
        for (u32 axis = 0; axis < 3; ++axis) {
            const Color color = colorOf(static_cast<Part>(axis + 1), axis);
            lines.ring(axis, [&](Vec2 a, Vec2 b) { list.line(a, b, color, 2.5f * s); });
        }
        const f32 radius = kSize * 1.18f * s;
        list.frame({lines.center - Vec2{radius}, lines.center + Vec2{radius}}, hot == Part::All ? kHot : Color::hex(0xC9CEDB, 150), 1.5f * s, radius);
        list.popClip();
        return;
    }
    if (mode == GizmoMode::Move) {
        for (u32 normal = 0; normal < 3; ++normal) {
            Vec2 corners[4];
            if (!lines.plane(normal, corners)) continue;
            const Part part = static_cast<Part>(normal + 4);
            const Color color = colorOf(part, normal);
            list.lines(corners, color, 1.5f * s, true);
            const Vec2 middle[] = {(corners[0] + corners[3]) * 0.5f, (corners[1] + corners[2]) * 0.5f};
            list.line(middle[0], middle[1], color.faded(hot == part ? 0.6f : 0.3f), length(corners[3] - corners[0]) * 0.9f);
        }
    }
    for (u32 axis = 0; axis < 3; ++axis) {
        Vec2 from, to;
        if (!lines.axis(axis, from, to)) continue;
        const Color color = colorOf(static_cast<Part>(axis + 1), axis);
        list.line(from, to, color, 2.5f * s);
        if (mode == GizmoMode::Scale) {
            list.fill({to - Vec2{5.0f * s}, to + Vec2{5.0f * s}}, color, 1.5f * s);
            continue;
        }
        const Vec2 along = normalize(to - from);
        for (u32 i = 0; i < 6; ++i) { // the tip
            const f32 at = static_cast<f32>(i) * 2.0f * s;
            list.line(to + along * at, to + along * (at + 2.5f * s), color, (11.0f - static_cast<f32>(i) * 1.8f) * s);
        }
    }
    const Color middle = hot == Part::All ? kHot : Color::hex(0xE6E8EE);
    if (mode == GizmoMode::Scale) list.fill({lines.center - Vec2{6.0f * s}, lines.center + Vec2{6.0f * s}}, middle, 1.5f * s);
    else list.circle(lines.center, 5.0f * s, middle);
    list.popClip();
}

} // namespace nt::editor
