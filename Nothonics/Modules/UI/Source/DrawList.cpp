#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::ui {

namespace {

enum Kind : u32 { kShape, kLine, kGlyph, kDistance, kImage }; // as in UI.slang

u32 pack(Color c) { return static_cast<u32>(c.r) | static_cast<u32>(c.g) << 8 | static_cast<u32>(c.b) << 16 | static_cast<u32>(c.a) << 24; }
Vec4 toVec4(const Rect& r) { return {r.min.x, r.min.y, r.max.x, r.max.y}; }

} // namespace

Color Color::fromLinear(LinearColor c) {
    const auto channel = [](f32 value) { return static_cast<u8>(clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return {channel(linearToSrgb(max(c.r, 0.0f))), channel(linearToSrgb(max(c.g, 0.0f))), channel(linearToSrgb(max(c.b, 0.0f))), channel(c.a)};
}

void DrawList::begin(GlyphAtlas* atlas, const Rect& clip) {
    m_atlas = atlas;
    m_quads.clear();
    m_commands.clear();
    m_clips.clear();
    m_clips.push(clip);
}

void DrawList::append(const DrawList& other) {
    const u32 first = m_quads.size();
    m_quads.reserve(first + other.m_quads.size());
    for (const Quad& q : other.m_quads) m_quads.push(q);
    for (Command c : other.m_commands) {
        c.first += first;
        m_commands.push(c);
    }
}

void DrawList::add(const Quad& quad, const Rect& bounds, ImageId image) {
    const Rect& clip = m_clips.back();
    if (!bounds.overlaps(clip)) return;
    // Quads that need no image fit in with any
    Command* last = m_commands.empty() ? nullptr : &m_commands.back();
    if (last && last->clip == clip && (image == 0 || last->image == 0 || last->image == image)) {
        if (image != 0) last->image = image;
        ++last->count;
    } else {
        m_commands.push({m_quads.size(), 1, clip, image});
    }
    m_quads.push(quad);
}

void DrawList::box(const Rect& rect, const BoxStyle& style) {
    if (rect.empty()) return;
    const Color bottom = style.gradient ? style.fillBottom : style.fill;
    add({toVec4(rect), {}, {style.radius, style.borderWidth, style.softness, 0.0f}, {pack(style.fill), pack(bottom), pack(style.border), kShape}},
        rect.grown(style.softness + 1.0f), 0);
}

void DrawList::shadow(const Rect& rect, f32 size, Color color, f32 radius) {
    const f32 soft = size * 0.5f;
    box(rect.grown(soft), {.fill = color, .radius = radius + soft, .softness = soft});
}

void DrawList::line(Vec2 from, Vec2 to, Color color, f32 width) {
    const Rect bounds{{min(from.x, to.x), min(from.y, to.y)}, {max(from.x, to.x), max(from.y, to.y)}};
    add({{from.x, from.y, to.x, to.y}, {}, {width * 0.5f, 0, 0, 0}, {pack(color), 0, 0, kLine}}, bounds.grown(width * 0.5f + 1.0f), 0);
}

void DrawList::lines(Span<const Vec2> points, Color color, f32 width, bool closed) {
    for (usize i = 1; i < points.size(); ++i) line(points[i - 1], points[i], color, width);
    if (closed && points.size() > 2) line(points.back(), points.front(), color, width);
}

void DrawList::image(ImageId image, const Rect& rect, const Rect& uv, Color tint, f32 radius) {
    if (rect.empty() || image == 0) return;
    add({toVec4(rect), toVec4(uv), {radius, 0, 0, 0}, {pack(tint), 0, 0, kImage}}, rect.grown(1.0f), image);
}

void DrawList::nineSlice(ImageId id, const Rect& rect, Vec2 imageSize, Vec4 border, f32 scale, Color tint) {
    if (!(imageSize.x > 0.0f && imageSize.y > 0.0f)) return;
    // Corners shrink if the box is too small for them
    const f32 fit = min(scale, min(rect.width() / max(border.x + border.z, 1e-3f), rect.height() / max(border.y + border.w, 1e-3f)));
    const f32 xs[] = {rect.min.x, floor(rect.min.x + border.x * fit + 0.5f), floor(rect.max.x - border.z * fit + 0.5f), rect.max.x};
    const f32 ys[] = {rect.min.y, floor(rect.min.y + border.y * fit + 0.5f), floor(rect.max.y - border.w * fit + 0.5f), rect.max.y};
    const f32 us[] = {0.0f, border.x / imageSize.x, 1.0f - border.z / imageSize.x, 1.0f}, vs[] = {0.0f, border.y / imageSize.y, 1.0f - border.w / imageSize.y, 1.0f};
    for (u32 y = 0; y < 3; ++y) {
        for (u32 x = 0; x < 3; ++x) {
            const Rect part{{xs[x], ys[y]}, {xs[x + 1], ys[y + 1]}};
            if (part.empty()) continue;
            add({toVec4(part), {us[x], vs[y], us[x + 1], vs[y + 1]}, {}, {pack(tint), 0, 0, kImage}}, part, id);
        }
    }
}

void DrawList::text(Vec2 position, const TextLayout& layout, Color color) {
    if (!m_atlas || !layout.style().family) return;
    const f32 size = layout.style().size;
    const bool large = size > GlyphAtlas::kLargest;
    const Rect& clip = m_clips.back();
    for (const TextLayout::Line& line : layout.lines()) {
        const f32 top = position.y + line.top;
        if (top > clip.max.y) break;
        if (top + layout.lineHeight() * 1.5f < clip.min.y) continue;
        const f32 baseline = floor(top + layout.ascent() + 0.5f);
        for (u32 g = 0; g < line.glyphCount; ++g) {
            const TextLayout::Glyph& glyph = layout.glyphs()[line.firstGlyph + g];
            const Font& font = *layout.style().family->fonts[glyph.font];
            const f32 x = position.x + glyph.x, y = glyph.y != 0.0f ? floor(baseline - glyph.y + 0.5f) : baseline;
            if (large) {
                const GlyphAtlas::Glyph found = m_atlas->find(font, glyph.glyph, size, 0, true);
                if (found.width == 0) continue;
                const f32 scale = size / GlyphAtlas::kDistanceSize;
                const Rect rect = Rect::at(Vec2{x, baseline - glyph.y} + Vec2{static_cast<f32>(found.left), static_cast<f32>(found.top)} * scale,
                                           Vec2{static_cast<f32>(found.width), static_cast<f32>(found.height)} * scale);
                const f32 u = static_cast<f32>(found.x), v = static_cast<f32>(found.y);
                add({toVec4(rect), {u, v, u + static_cast<f32>(found.width), v + static_cast<f32>(found.height)}, {0, 0, 0, 2.0f * GlyphAtlas::kDistanceRange * scale},
                     {pack(color), 0, 0, kDistance}}, rect, 0);
                continue;
            }
            const f32 steps = floor(x * static_cast<f32>(GlyphAtlas::kFractions) + 0.5f), whole = floor(steps / static_cast<f32>(GlyphAtlas::kFractions));
            const u32 fraction = static_cast<u32>(steps - whole * static_cast<f32>(GlyphAtlas::kFractions));
            const GlyphAtlas::Glyph found = m_atlas->find(font, glyph.glyph, size, fraction, false);
            if (found.width == 0) continue;
            const Rect rect = Rect::at({whole + static_cast<f32>(found.left), y + static_cast<f32>(found.top)},
                                       {static_cast<f32>(found.width), static_cast<f32>(found.height)});
            const f32 u = static_cast<f32>(found.x), v = static_cast<f32>(found.y);
            add({toVec4(rect), {u, v, u + static_cast<f32>(found.width), v + static_cast<f32>(found.height)}, {}, {pack(color), 0, 0, kGlyph}}, rect, 0);
        }
    }
}

void DrawList::text(Vec2 position, const TextStyle& style, StringView text, Color color) {
    m_layout.build(style, text);
    this->text(position, m_layout, color);
}

void DrawList::pushClip(const Rect& rect) {
    Rect clip = rect.intersected(m_clips.back());
    // On whole pixels, as the GPU cuts
    clip = {{floor(clip.min.x + 0.5f), floor(clip.min.y + 0.5f)}, {floor(clip.max.x + 0.5f), floor(clip.max.y + 0.5f)}};
    if (clip.empty()) clip.max = clip.min;
    m_clips.push(clip);
}

void DrawList::popClip() {
    if (m_clips.size() > 1) m_clips.pop();
}

} // namespace nt::ui
