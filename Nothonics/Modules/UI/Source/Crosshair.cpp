#include <Nothonics/UI/Crosshair.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::ui {

void Crosshair::draw(DrawList& list, Vec2 center, f32 scale) const {
    // Whole pixels: lines are sharp and the same on all sides
    const f32 thick = max(floor(width * scale + 0.5f), 1.0f), half = thick * 0.5f, from = floor((gap + spread) * scale + 0.5f) + half, to = from + floor(length * scale + 0.5f);
    const f32 rim = edge > 0.0f ? max(floor(edge * scale + 0.5f), 1.0f) : 0.0f;
    const Vec2 middle = Vec2{floor(center.x), floor(center.y)} + Vec2{half - floor(half)};
    // First all edges, so that none lies on a line
    for (u32 pass = rim > 0.0f ? 0 : 1; pass < 2; ++pass) {
        const Vec2 more{pass ? 0.0f : rim};
        const Color shown = pass ? color : edgeColor;
        if (length > 0.0f) {
            const Rect lines[] = {{{-to, -half}, {-from, half}}, {{from, -half}, {to, half}}, {{-half, -to}, {half, -from}}, {{-half, from}, {half, to}}};
            for (const Rect& line : lines) list.fill({middle + line.min - more, middle + line.max + more}, shown);
        }
        if (dot > 0.0f) list.circle(middle, dot * scale + more.x, shown);
    }
}

} // namespace nt::ui
