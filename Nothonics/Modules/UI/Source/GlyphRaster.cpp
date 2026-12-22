#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/GlyphRaster.h>

namespace nt::ui {

namespace {

constexpr u32 kMaxSize = 2048; // of a picture, in pixels
constexpr f32 kFlatness = 0.03f; // pixels between a curve and the lines that replace it

struct Line {
    Vec2 from, to;
};

// The lines of the outline in pixels of the picture, y down.
bool prepare(const GlyphOutline& outline, f32 scale, f32 offset, f32 margin, GlyphBitmap& out, Array<Line>& lines) {
    out.width = out.height = 0;
    out.left = out.top = 0;
    out.pixels.clear();
    if (outline.segments.empty() || !(scale > 0.0f)) return false;
    const f32 left = floor(outline.min.x * scale + offset - margin), right = ceil(outline.max.x * scale + offset + margin);
    const f32 top = floor(-outline.max.y * scale - margin), bottom = ceil(-outline.min.y * scale + margin);
    if (!(right - left >= 1.0f && right - left <= static_cast<f32>(kMaxSize) && bottom - top >= 1.0f && bottom - top <= static_cast<f32>(kMaxSize))) return false;
    if (!(abs(left) < 1e6f && abs(top) < 1e6f)) return false;
    out.left = static_cast<i32>(left);
    out.top = static_cast<i32>(top);
    out.width = static_cast<u32>(right - left);
    out.height = static_cast<u32>(bottom - top);
    out.pixels.resize(out.width * out.height);
    const auto place = [&](Vec2 p) { return Vec2{p.x * scale + offset - left, -p.y * scale - top}; };
    for (const GlyphOutline::Segment& s : outline.segments) {
        const Vec2 a = place(s.from), b = place(s.control), c = place(s.to);
        if (s.line) {
            lines.push({a, c});
            continue;
        }
        const f32 bend = length(a - b * 2.0f + c);
        const u32 steps = clamp(static_cast<u32>(ceil(sqrt(bend / (4.0f * kFlatness)))), 1u, 64u);
        Vec2 from = a;
        for (u32 i = 1; i <= steps; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(steps);
            const Vec2 to = i == steps ? c : a * ((1 - t) * (1 - t)) + b * (2 * t * (1 - t)) + c * (t * t);
            lines.push({from, to});
            from = to;
        }
    }
    return true;
}

// Adds a line's effect on the coverage: `cells` holds the change from one pixel to the next along each row.
void accumulate(Line line, f32* cells, u32 width, u32 height) {
    if (line.from.y == line.to.y) return;
    const f32 direction = line.from.y < line.to.y ? 1.0f : -1.0f;
    if (direction < 0.0f) swap(line.from, line.to);
    const f32 slope = (line.to.x - line.from.x) / (line.to.y - line.from.y);
    const u32 stride = width + 2, first = static_cast<u32>(max(line.from.y, 0.0f)), last = min(static_cast<u32>(ceil(line.to.y)), height);
    const f32 limit = static_cast<f32>(width);
    for (u32 row = first; row < last; ++row) {
        const f32 y0 = max(line.from.y, static_cast<f32>(row)), y1 = min(line.to.y, static_cast<f32>(row + 1));
        if (y1 <= y0) continue;
        const f32 amount = (y1 - y0) * direction;
        f32 x0 = clamp(line.from.x + (y0 - line.from.y) * slope, 0.0f, limit), x1 = clamp(line.from.x + (y1 - line.from.y) * slope, 0.0f, limit);
        if (x0 > x1) swap(x0, x1);
        f32* cell = cells + row * stride;
        const u32 begin = static_cast<u32>(x0), end = static_cast<u32>(ceil(x1));
        if (end <= begin + 1) { // within one pixel
            const f32 covered = static_cast<f32>(begin) + 1.0f - (x0 + x1) * 0.5f;
            cell[begin] += amount * covered;
            cell[begin + 1] += amount * (1.0f - covered);
            continue;
        }
        const f32 perPixel = 1.0f / (x1 - x0);
        f32 previous = 0.0f; // covered area so far, in the pixel to the left
        for (u32 x = begin; x < end; ++x) {
            const f32 from = max(x0, static_cast<f32>(x)), to = min(x1, static_cast<f32>(x + 1));
            // How much of the pixel lies to the right of the line
            const f32 passed = (to - from) * perPixel, before = (from - x0) * perPixel;
            const f32 area = before + passed * (static_cast<f32>(x + 1) - (from + to) * 0.5f);
            cell[x] += amount * (area - previous);
            previous = area;
        }
        cell[end] += amount * (1.0f - previous);
    }
}

f32 distanceSquared(Vec2 p, const Line& line) {
    const Vec2 along = line.to - line.from, to = p - line.from;
    const f32 size = dot(along, along);
    const f32 t = size > 0.0f ? clamp(dot(to, along) / size, 0.0f, 1.0f) : 0.0f;
    const Vec2 off = to - along * t;
    return dot(off, off);
}

// Distances up to `reach` from the lines, in every pixel's middle.
void distances(const GlyphBitmap& picture, const Array<Line>& lines, f32 reach, Array<f32>& out) {
    out.resize(picture.width * picture.height);
    for (f32& d : out) d = reach * reach;
    for (const Line& line : lines) {
        const f32 left = min(line.from.x, line.to.x) - reach, right = max(line.from.x, line.to.x) + reach;
        const f32 top = min(line.from.y, line.to.y) - reach, bottom = max(line.from.y, line.to.y) + reach;
        const u32 x0 = static_cast<u32>(max(left, 0.0f)), x1 = min(static_cast<u32>(max(right, 0.0f)) + 1, picture.width);
        const u32 y0 = static_cast<u32>(max(top, 0.0f)), y1 = min(static_cast<u32>(max(bottom, 0.0f)) + 1, picture.height);
        for (u32 y = y0; y < y1; ++y) {
            for (u32 x = x0; x < x1; ++x) {
                f32& nearest = out[y * picture.width + x];
                nearest = min(nearest, distanceSquared({static_cast<f32>(x) + 0.5f, static_cast<f32>(y) + 0.5f}, line));
            }
        }
    }
    for (f32& d : out) d = sqrt(d);
}

// Whether each pixel's middle is inside the contours (nonzero winding).
void insides(const GlyphBitmap& picture, const Array<Line>& lines, Array<i32>& winding) {
    winding.resize(picture.width * picture.height);
    for (i32& w : winding) w = 0;
    for (const Line& line : lines) {
        const bool down = line.from.y < line.to.y;
        const Vec2 a = down ? line.from : line.to, b = down ? line.to : line.from;
        const u32 y0 = static_cast<u32>(max(ceil(a.y - 0.5f), 0.0f)), y1 = min(static_cast<u32>(max(ceil(b.y - 0.5f), 0.0f)), picture.height);
        for (u32 y = y0; y < y1; ++y) {
            const f32 x = a.x + (static_cast<f32>(y) + 0.5f - a.y) * (b.x - a.x) / (b.y - a.y);
            for (u32 at = static_cast<u32>(max(ceil(x - 0.5f), 0.0f)); at < picture.width; ++at) winding[y * picture.width + at] += down ? 1 : -1;
        }
    }
}

u8 toByte(f32 value) { return static_cast<u8>(clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); }

} // namespace

void rasterizeGlyph(const GlyphOutline& outline, f32 pixelsPerEm, f32 offset, GlyphBitmap& out) {
    Array<Line> lines;
    if (!prepare(outline, pixelsPerEm, offset, outline.strokeRadius > 0.0f ? 0.5f : 0.0f, out, lines)) return;
    if (outline.strokeRadius > 0.0f) {
        const f32 radius = outline.strokeRadius * pixelsPerEm;
        Array<f32> distance;
        distances(out, lines, radius + 1.0f, distance);
        // Strokes thinner than a pixel cover only a part of it
        const f32 most = min(radius * 2.0f, 1.0f);
        for (u32 i = 0; i < out.pixels.size(); ++i) out.pixels[i] = toByte(min(radius + 0.5f - distance[i], most));
        return;
    }
    Array<f32> cells;
    const u32 stride = out.width + 2;
    cells.resize(stride * out.height);
    zeroMemory(cells.data(), cells.size() * sizeof(f32));
    for (const Line& line : lines) accumulate(line, cells.data(), out.width, out.height);
    for (u32 y = 0; y < out.height; ++y) {
        f32 sum = 0.0f;
        for (u32 x = 0; x < out.width; ++x) {
            sum += cells[y * stride + x];
            out.pixels[y * out.width + x] = toByte(abs(sum));
        }
    }
}

void rasterizeGlyphDistance(const GlyphOutline& outline, f32 pixelsPerEm, f32 range, GlyphBitmap& out) {
    Array<Line> lines;
    if (!prepare(outline, pixelsPerEm, 0.0f, range, out, lines)) return;
    Array<f32> distance;
    if (outline.strokeRadius > 0.0f) {
        const f32 radius = outline.strokeRadius * pixelsPerEm;
        distances(out, lines, radius + range, distance);
        for (u32 i = 0; i < out.pixels.size(); ++i) out.pixels[i] = toByte(0.5f + 0.5f * (radius - distance[i]) / range);
        return;
    }
    distances(out, lines, range, distance);
    Array<i32> winding;
    insides(out, lines, winding);
    for (u32 i = 0; i < out.pixels.size(); ++i) out.pixels[i] = toByte(0.5f + 0.5f * (winding[i] != 0 ? distance[i] : -distance[i]) / range);
}

} // namespace nt::ui
