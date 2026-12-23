#include <Nothonics/UI/Label.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::ui {

f32 drawLabel(DrawList& list, const FontFamily& family, Vec2 at, f32 size, StringView text, Color color, TextAlign align) {
    TextStyle style;
    style.family = &family;
    style.size = max(size, 9.0f);
    TextLayout layout;
    layout.build(style, text);
    const Vec2 extent = layout.size();
    const f32 edge = max(style.size * 0.05f, 1.0f);
    at.x -= align == TextAlign::Center ? extent.x * 0.5f : align == TextAlign::Right ? extent.x : 0.0f;
    at.y -= extent.y * 0.5f;
    list.text(at + Vec2{edge}, layout, Color::hex(0x000000).faded(0.6f * static_cast<f32>(color.a) / 255.0f));
    list.text(at, layout, color);
    return extent.x;
}

void drawHearts(DrawList& list, Vec2 first, u32 left, u32 all, f32 scale) {
    for (u32 i = 0; i < all; ++i) {
        const Vec2 at = first + Vec2{48.0f * static_cast<f32>(i), 0} * scale;
        const Color color = i < left ? Color::hex(0xE4483A) : Color::hex(0x55333A);
        constexpr f32 kSides[] = {-7.5f, 7.5f};
        for (const f32 side : kSides) list.circle(at + Vec2{side, -4.0f} * scale, 9.5f * scale, color);
        for (u32 k = 0; k < 9; ++k) list.circle(at + Vec2{0, 1.0f + 1.6f * static_cast<f32>(k)} * scale, (13.0f - 1.4f * static_cast<f32>(k)) * scale, color);
    }
}

} // namespace nt::ui
