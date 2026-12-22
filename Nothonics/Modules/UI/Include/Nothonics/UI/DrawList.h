#pragma once

#include <Nothonics/Math/Color.h>
#include <Nothonics/UI/GlyphAtlas.h>
#include <Nothonics/UI/Text.h>

// What to draw, in pixels from the top left, y down. No GPU involved: see UiRenderer.
namespace nt::ui {

// sRGB, as in a style sheet; the alpha is not premultiplied.
struct Color {
    u8 r = 255, g = 255, b = 255, a = 255;

    static constexpr Color hex(u32 rgb, u8 alpha = 255) { return {static_cast<u8>(rgb >> 16), static_cast<u8>(rgb >> 8), static_cast<u8>(rgb), alpha}; }
    static Color fromLinear(LinearColor c);
    LinearColor toLinear() const { return colorFromSrgb8(r, g, b, a); }
    constexpr Color faded(f32 alpha) const { return {r, g, b, static_cast<u8>(static_cast<f32>(a) * alpha + 0.5f)}; }
    constexpr bool operator==(const Color&) const = default;
};
constexpr Color mix(Color a, Color b, f32 t) {
    const auto channel = [t](u8 x, u8 y) { return static_cast<u8>(static_cast<f32>(x) + (static_cast<f32>(y) - static_cast<f32>(x)) * t + 0.5f); };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a)};
}

struct Rect {
    Vec2 min, max;

    static constexpr Rect at(Vec2 position, Vec2 size) { return {position, position + size}; }
    constexpr f32 width() const { return max.x - min.x; }
    constexpr f32 height() const { return max.y - min.y; }
    constexpr Vec2 size() const { return max - min; }
    constexpr Vec2 center() const { return (min + max) * 0.5f; }
    constexpr bool empty() const { return !(max.x > min.x && max.y > min.y); }
    constexpr bool contains(Vec2 p) const { return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y; }
    constexpr Rect grown(f32 by) const { return {min - Vec2{by}, max + Vec2{by}}; }
    constexpr Rect moved(Vec2 by) const { return {min + by, max + by}; }
    constexpr Rect intersected(const Rect& o) const {
        return {{nt::max(min.x, o.min.x), nt::max(min.y, o.min.y)}, {nt::min(max.x, o.max.x), nt::min(max.y, o.max.y)}};
    }
    constexpr bool overlaps(const Rect& o) const { return !intersected(o).empty(); }
    constexpr bool operator==(const Rect&) const = default;
};

// An image of the UiRenderer. 0: none.
using ImageId = u32;

struct BoxStyle {
    Color fill = {0, 0, 0, 0};
    Color fillBottom = {0, 0, 0, 0}; // with `gradient`
    bool gradient = false;
    Color border = {0, 0, 0, 0};
    f32 borderWidth = 0.0f; // inside the box
    f32 radius = 0.0f;      // of the corners
    f32 softness = 0.0f;    // half the width of a blurred edge, for shadows
};

class DrawList {
public:
    struct Quad { // as in UI.slang
        Vec4 rect, uv, shape;
        u32 colors[4];
    };
    struct Command {
        u32 first = 0, count = 0; // of the quads
        Rect clip;
        ImageId image = 0;
    };

    // Everything is cut off at `clip`.
    void begin(GlyphAtlas* atlas, const Rect& clip);
    // Puts the quads of another list with the same atlas on top.
    void append(const DrawList& other);

    void box(const Rect& rect, const BoxStyle& style);
    void fill(const Rect& rect, Color color, f32 radius = 0.0f) { box(rect, {.fill = color, .radius = radius}); }
    void frame(const Rect& rect, Color color, f32 width = 1.0f, f32 radius = 0.0f) { box(rect, {.border = color, .borderWidth = width, .radius = radius}); }
    // Under a box: darkness that extends `size` pixels beyond it.
    void shadow(const Rect& rect, f32 size, Color color, f32 radius = 0.0f);
    void circle(Vec2 center, f32 radius, Color color) { fill({center - Vec2{radius}, center + Vec2{radius}}, color, radius); }
    void line(Vec2 from, Vec2 to, Color color, f32 width = 1.0f);
    void lines(Span<const Vec2> points, Color color, f32 width = 1.0f, bool closed = false);
    // uv: top left and bottom right
    void image(ImageId image, const Rect& rect, const Rect& uv = {{0, 0}, {1, 1}}, Color tint = {}, f32 radius = 0.0f);
    // The corners keep their size and the edges stretch in one direction. `border` in pixels of the image (left, top,
    // right, bottom), which has the size `imageSize`; `scale` is that of the corners on the screen.
    void nineSlice(ImageId image, const Rect& rect, Vec2 imageSize, Vec4 border, f32 scale = 1.0f, Color tint = {});
    // The top left corner of the text's box.
    void text(Vec2 position, const TextLayout& layout, Color color);
    void text(Vec2 position, const TextStyle& style, StringView text, Color color);

    // Cuts off what is drawn until popClip, also at the clips before.
    void pushClip(const Rect& rect);
    void popClip();
    const Rect& clip() const { return m_clips.back(); }

    const Array<Quad>& quads() const { return m_quads; }
    const Array<Command>& commands() const { return m_commands; }

private:
    void add(const Quad& quad, const Rect& bounds, ImageId image);

    GlyphAtlas* m_atlas = nullptr;
    Array<Quad> m_quads;
    Array<Command> m_commands;
    Array<Rect> m_clips;
    TextLayout m_layout;
};

} // namespace nt::ui
