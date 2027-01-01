#include <Nothonics/Packs/Medieval/Capes.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Emblems.h>

namespace nt::packs::medieval {

using namespace runtime;
using characters::CapeCut;

namespace {

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
Vec3 rgb(u32 hex) { return Vec3{static_cast<f32>(hex >> 16 & 255), static_cast<f32>(hex >> 8 & 255), static_cast<f32>(hex & 255)} / 255.0f; }

// Where the cloth ends at the bottom, 0 to 1 of the way down
f32 hemAt(const CapeStyle& style, f32 across, const Noise& noise) {
    const f32 x = abs(across * 2.0f - 1.0f);
    switch (style.hem) {
    case Hem::Straight: return 1.0f;
    case Hem::Round: return 1.0f - 0.16f * pow(x, 5.0f);
    case Hem::Scallops: return 0.94f + 0.06f * sqrt(max(0.0f, 1.0f - square(2.0f * fract(across * 9.0f) - 1.0f)));
    case Hem::Points: return 1.0f - 0.13f * abs(2.0f * fract(across * 7.0f) - 1.0f);
    case Hem::Tails: return 1.0f - 0.62f * max(0.0f, 1.0f - x * 3.4f) - 0.2f * square(x);
    case Hem::Tattered: {
        const f32 strips = noise.simplex(Vec2{across * 9.0f, 3.0f}), threads = noise.simplex(Vec2{across * 46.0f, 9.0f});
        return clamp(0.86f + 0.13f * strips + 0.045f * threads - 0.2f * square(max(strips - 0.35f, 0.0f)) - (fract(across * 6.3f + 0.4f * strips) < 0.05f ? 0.22f : 0.0f), 0.3f, 1.0f);
    }
    }
    return 1.0f;
}

struct Cloth {
    Vec2 at;       // meters: from the middle to the right, and down from the neck
    f32 across, down;
    f32 edge;      // meters to the edge; below 0: cut away
};

Vec3 colorAt(const CapeDesign& design, const CapeStyle& style, const Cloth& c, const Noise& noise, f32 pixel, const asset::Image* picture, Vec2 size) {
    const Vec3 ground = rgb(design.cloth), second = rgb(design.second);
    const auto over = [&](Vec3 below, Vec3 color, f32 distance) { return nt::lerp(below, color, saturate(0.5f - distance / pixel)); };
    const f32 l = style.cut.length;
    // An emblem in the middle of the back
    const f32 scale = clamp(l * 0.95f, 0.55f, 1.25f);
    const Vec2 e = (c.at - Vec2{0, l * 0.44f}) / scale;
    switch (design.motif) {
    case Motif::Plain: return ground;
    case Motif::Bordered: {
        // Two lines and small diamonds along the edge
        Vec3 color = over(ground, second, abs(c.edge - 0.085f) - 0.004f);
        const f32 along = c.down > 0.0f && c.across > 0.1f && c.across < 0.9f && c.edge < 0.1f ? c.at.x : c.at.y;
        const Vec2 d{(fract(along / 0.05f) - 0.5f) * 0.05f, c.edge - 0.065f};
        return over(color, second, (abs(d.x) + abs(d.y) - 0.012f) * 0.7f);
    }
    case Motif::Halves: {
        const bool right = c.at.x > 0.0f;
        const Vec3 b = right ? ground : second;
        const f32 r = length(e), angle = atan2(e.x, -e.y);
        const Vec3 color = nt::lerp(ground, second, saturate(0.5f + c.at.x / pixel));
        // A star of eight points in a ring, in the colors of the other side
        const f32 point = abs(modulo(angle, kPi / 4.0f) - kPi / 8.0f) / (kPi / 8.0f); // 1 at the points
        return over(over(color, b, r - 0.055f - 0.06f * square(point)), b, abs(r - 0.15f) - 0.012f);
    }
    case Motif::Sun: return nt::lerp(ground, second, basics::emblemAt(basics::Emblem::Sun, e / 0.205f, pixel / (scale * 0.205f)));
    case Motif::Eagle: return nt::lerp(ground, second, basics::emblemAt(basics::Emblem::Eagle, e / 0.255f, pixel / (scale * 0.255f)));
    case Motif::Stars: {
        const f32 t = c.down;
        Vec3 color = nt::lerp(ground, second, saturate(t * 1.1f - 0.1f + 0.12f * noise.simplex(c.at * 2.3f)));
        color += Vec3{0.16f, 0.1f, 0.24f} * square(saturate(0.5f + 0.7f * fbm(c.at * 3.0f + Vec2{7, 3}, {4, 1.0f, 2.0f, 0.5f}, [&](Vec2 p) { return noise.simplex(p); })));
        const Vec3 light{1.0f, 0.95f, 0.8f};
        for (u32 layer = 0; layer < 3; ++layer) {
            const f32 cell = layer == 0 ? 0.11f : layer == 1 ? 0.05f : 0.024f;
            const Vec2 q = c.at / cell + Vec2{static_cast<f32>(layer) * 7.3f, 1.9f};
            const Vec2 at{floor(q.x), floor(q.y)};
            const f32 h = fract(sin(at.x * 12.9898f + at.y * 78.233f + static_cast<f32>(layer)) * 43758.547f), k = fract(h * 91.7f), size_ = fract(h * 17.3f);
            if (h < (layer == 0 ? 0.45f : 0.55f)) continue;
            const Vec2 d = (q - at - Vec2{0.3f + 0.4f * k, 0.3f + 0.4f * size_}) * cell;
            const f32 r = (0.0016f + 0.0024f * size_) * (layer == 0 ? 2.2f : 1.0f);
            // Four points
            const f32 points = layer == 0 ? min(abs(d.x) * 5.0f + abs(d.y), abs(d.y) * 5.0f + abs(d.x)) - r * 3.2f : length(d) - r;
            color = over(color, light, points * (layer == 0 ? 0.3f : 1.0f));
        }
        const f32 moon = max(length(e) - 0.09f, 0.082f - length(e - Vec2{0.045f, -0.018f}));
        return over(color, light, moon);
    }
    case Motif::Flames: {
        const f32 x = c.at.x, up = 1.0f - c.down;
        const f32 sway = 0.05f * noise.simplex(Vec2{x * 5.0f, up * 4.0f});
        const f32 tall = 0.33f + 0.17f * noise.simplex(Vec2{(x + sway) * 6.0f, 1.0f}) + 0.13f * noise.simplex(Vec2{(x + sway) * 15.0f, up * 2.0f + 5.0f});
        const f32 heat = 1.0f - up / max(tall, 0.05f);
        const auto band = [&](Vec3 below, Vec3 color, f32 from) { return nt::lerp(below, color, saturate((heat - from) * 22.0f)); };
        Vec3 color = band(ground, {0.62f, 0.07f, 0.03f}, 0.0f);
        color = band(color, second, 0.22f);
        color = band(color, {0.98f, 0.72f, 0.16f}, 0.48f);
        return band(color, {1.0f, 0.93f, 0.6f}, 0.74f);
    }
    case Motif::Scales: {
        // Rows that lie over each other, larger towards the hem
        const f32 cell = 0.052f;
        Vec3 color = ground * 0.35f;
        const f32 row = c.at.y / (cell * 0.62f);
        for (i32 i = -1; i <= 1; ++i) { // the upper ones over the lower
            const f32 k = floor(row) - static_cast<f32>(i), odd = modulo(k, 2.0f) * 0.5f;
            const f32 col = floor(c.at.x / cell + odd);
            const Vec2 at{(col + 0.5f - odd) * cell, k * cell * 0.62f};
            const Vec2 d = (c.at - at) / cell;
            const f32 r = d.y < 0.0f ? abs(d.x) - 0.5f : length(Vec2{d.x, d.y * 0.62f}) - 0.5f;
            if (r > 0.0f || d.y < -0.3f) continue;
            const f32 t = saturate(0.35f + 0.5f * (d.y + 0.2f)), tone = 0.85f + 0.3f * fract(sin(col * 41.3f + k * 17.9f) * 4375.85f);
            color = nt::lerp(ground * 0.55f, second, t * t) * tone;
            color = nt::lerp(color, ground * 0.25f, saturate((r + 0.075f) * 16.0f));
            color += Vec3{0.12f} * saturate(1.0f - abs(d.x) * 14.0f) * t;
        }
        return color;
    }
    case Motif::Tartan: {
        const auto stripes = [&](f32 at) {
            const f32 t = fract(at / 0.17f);
            return Vec2{t < 0.34f ? 1.0f : 0.0f, abs(t - 0.67f) < 0.016f || abs(t - 0.17f) < 0.012f ? 1.0f : 0.0f};
        };
        const Vec2 a = stripes(c.at.x), b = stripes(c.at.y);
        const bool twill = fract((c.at.x + c.at.y) / 0.008f) < 0.5f;
        const Vec2 thread = twill ? a : b;
        Vec3 color = nt::lerp(ground, second, 0.35f * (a.x + b.x) + 0.3f * thread.x);
        return nt::lerp(color, {0.93f, 0.85f, 0.6f}, thread.y * 0.85f);
    }
    case Motif::Dusk: {
        const f32 x = c.at.x, y = c.down;
        const f32 clouds = fbm(Vec2{x * 1.6f, y * 7.0f}, {4, 1.0f, 2.0f, 0.5f}, [&](Vec2 p) { return noise.simplex(p); });
        Vec3 color = nt::lerp(ground, {0.72f, 0.28f, 0.36f}, saturate(y * 2.4f));
        color = nt::lerp(color, second, saturate((y - 0.3f) * 3.2f));
        color = nt::lerp(color, {1.0f, 0.78f, 0.5f}, 0.5f * saturate(clouds * 2.0f) * saturate(1.4f - y));
        const f32 sun = length(Vec2{x - 0.07f, c.at.y - l * 0.52f}) - 0.1f * scale;
        color = nt::lerp(color, {1.0f, 0.86f, 0.55f}, 0.6f * exp(-max(sun, 0.0f) * 9.0f));
        color = over(color, {1.0f, 0.95f, 0.78f}, sun);
        for (u32 i = 0; i < 4; ++i) {
            const f32 k = static_cast<f32>(i), f = 1.8f + 0.9f * k;
            const f32 ridge = 0.56f + 0.105f * k - (0.085f - 0.012f * k) * (1.0f - 2.0f * abs(noise.simplex(Vec2{x * f + k * 11.0f, k}))) - 0.018f * noise.simplex(Vec2{x * f * 5.0f, k + 20.0f});
            const Vec3 far{0.55f, 0.27f, 0.4f}, near{0.07f, 0.06f, 0.13f};
            color = over(color, nt::lerp(far, near, k / 3.0f), (ridge - y) * l);
        }
        for (u32 i = 0; i < 5; ++i) { // birds
            const f32 k = static_cast<f32>(i);
            const Vec2 q = (c.at - Vec2{-0.2f + 0.055f * k, l * (0.3f + 0.028f * modulo(k * 1.7f, 2.0f))}) / (0.022f - 0.002f * k);
            color = over(color, {0.12f, 0.08f, 0.16f}, (max(abs(q.y + 0.35f * sqrt(abs(q.x)) * (1.2f - abs(q.x))) - 0.09f, abs(q.x) - 1.0f)) * 0.02f);
        }
        return color;
    }
    case Motif::Picture: {
        if (!picture || picture->pixels.empty()) return ground;
        // As wide as the back, in the middle, over the ground
        const f32 wide = size.x * 0.62f, high = min(wide * static_cast<f32>(picture->height) / static_cast<f32>(picture->width), l * 0.72f);
        const f32 fits = high * static_cast<f32>(picture->width) / static_cast<f32>(picture->height);
        const Vec2 uv{c.at.x / min(wide, fits) + 0.5f, (c.at.y - l * 0.48f) / high + 0.5f};
        if (uv.x < 0.0f || uv.x >= 1.0f || uv.y < 0.0f || uv.y >= 1.0f) return ground;
        const f32 x = uv.x * static_cast<f32>(picture->width) - 0.5f, y = uv.y * static_cast<f32>(picture->height) - 0.5f;
        const auto pick = [&](f32 px, f32 py) {
            const u32 ix = static_cast<u32>(clamp(px, 0.0f, static_cast<f32>(picture->width - 1))), iy = static_cast<u32>(clamp(py, 0.0f, static_cast<f32>(picture->height - 1)));
            const u32 n = picture->channels;
            const Vec3 color = n < 3 ? Vec3{picture->sample(ix, iy, 0)} : Vec3{picture->sample(ix, iy, 0), picture->sample(ix, iy, 1), picture->sample(ix, iy, 2)};
            return nt::lerp(ground, color, n == 4 ? picture->sample(ix, iy, 3) : n == 2 ? picture->sample(ix, iy, 1) : 1.0f);
        };
        const f32 fx = floor(x), fy = floor(y);
        return nt::lerp(nt::lerp(pick(fx, fy), pick(fx + 1.0f, fy), x - fx), nt::lerp(pick(fx, fy + 1.0f), pick(fx + 1.0f, fy + 1.0f), x - fx), y - fy);
    }
    }
    return ground;
}

asset::Image paintSide(const CapeStyle& style, const CapeDesign& design, u32 height, const asset::Image* picture, bool lining) {
    const Vec2 size = style.cut.size();
    asset::Image image;
    image.height = max(height, 16u);
    image.width = clamp(static_cast<u32>(static_cast<f32>(image.height) * size.x / size.y + 0.5f), 16u, 2048u);
    image.pixels.resize(image.width * image.height * 4);
    const Noise noise(5);
    const f32 pixel = size.y / static_cast<f32>(image.height);
    // The neck, in the middle: where the emblem is measured from
    const Vec2 neck = style.cut.picture(0.5f, 0.0f) * size;
    const Vec2 side = (style.cut.picture(1.0f, 1.0f) - style.cut.picture(1.0f, 0.0f)) * size, way = normalize(side), corner = style.cut.picture(1.0f, 0.0f) * size;
    const Vec3 trim = rgb(design.trim), inner = rgb(design.lining);
    const auto row = [&](u32 y) {
        for (u32 x = 0; x < image.width; ++x) {
            const Vec2 at = Vec2{(static_cast<f32>(x) + 0.5f) / static_cast<f32>(image.width), (static_cast<f32>(y) + 0.5f) / static_cast<f32>(image.height)} * size;
            const Vec2 onCloth = style.cut.cloth(at / size);
            Cloth c;
            c.at = at - neck, c.across = onCloth.x, c.down = onCloth.y;
            // To the straight side: across the line from the neck to the hem
            const Vec2 q{abs(at.x - size.x * 0.5f) + size.x * 0.5f - corner.x, at.y - corner.y};
            const f32 toSide = -(q.x * way.y - q.y * way.x);
            constexpr f32 kStep = 0.004f;
            const f32 hem = hemAt(style, saturate(c.across), noise), slope = (hemAt(style, saturate(c.across + kStep), noise) - hem) * style.cut.length / (kStep * style.cut.hem);
            const f32 toHem = (hem - c.down) * style.cut.length / sqrt(1.0f + min(slope * slope, 9.0f));
            c.edge = min(toSide, toHem);
            f32 holes = 1.0f;
            if (style.hem == Hem::Tattered) holes = 0.42f - noise.simplex(at * 6.5f) + 0.55f * (1.0f - c.down) + 0.25f;
            Vec3 color = lining ? inner : colorAt(design, style, c, noise, pixel, picture, size);
            const bool frayed = style.hem == Hem::Tattered;
            if (design.trim && !frayed) {
                const f32 wide = lining ? 0.012f : 0.034f;
                const f32 cord = 0.82f + 0.18f * sin((c.at.x + c.at.y) / 0.009f * kTwoPi * 0.5f);
                color = nt::lerp(color, trim * cord, saturate((wide - c.edge) / pixel + 0.5f));
                color *= 1.0f - 0.45f * saturate(1.0f - abs(c.edge - wide) / (pixel + 0.002f)); // the seam
            }
            // Threads, and wear
            const f32 weave = 0.03f * sin(at.x / 0.0035f * kTwoPi) * (pixel < 0.0017f ? 1.0f : 0.0f) + 0.025f * noise.simplex(Vec2{at.x * 210.0f, at.y * 24.0f});
            const f32 wear = 0.05f * fbm(at * 5.0f, {3, 1.0f, 2.0f, 0.5f}, [&](Vec2 p) { return noise.simplex(p); });
            color *= 1.0f + weave + wear - (frayed ? 0.35f * saturate(1.0f - c.edge / 0.12f) : 0.0f);
            if (frayed) color *= 0.85f + 0.3f * saturate(holes);
            u8* const out = image.at(x, y);
            const f32 alpha = saturate(min(min(c.edge / pixel + 0.5f, holes * 8.0f), c.down < -0.02f ? 0.0f : 1.0f) + (c.down < 0.03f && toSide > 0.0f ? 1.0f : 0.0f));
            out[0] = static_cast<u8>(saturate(color.x) * 255.0f + 0.5f), out[1] = static_cast<u8>(saturate(color.y) * 255.0f + 0.5f), out[2] = static_cast<u8>(saturate(color.z) * 255.0f + 0.5f);
            out[3] = static_cast<u8>(alpha * 255.0f + 0.5f);
        }
    };
    jobs::parallelFor(image.height, 16, [&](u32 begin, u32 end) {
        for (u32 y = begin; y < end; ++y) row(y);
    });
    return image;
}

} // namespace

// --- What there is -------------------------------------------------------------------------------------------------------------------

Span<const CapeStyle> capeStyles() {
    static const CapeStyle kStyles[] = {
        {"Knight's cape", {.length = 1.22f, .hem = 1.55f}, Hem::Round, Collar::Rolled, true},
        {"Royal mantle", {.length = 1.62f, .hem = 2.3f, .from = -1.95f, .to = 1.95f, .weight = 0.7f, .stiffness = 1.6f}, Hem::Round, Collar::Fur, true},
        {"Hero's cape", {.length = 1.34f, .hem = 1.25f, .from = -1.6f, .to = 1.6f, .weight = 0.24f, .stiffness = 0.5f}, Hem::Straight, Collar::None, false},
        {"Traveler's cloak", {.length = 1.12f, .hem = 2.5f, .from = -2.5f, .to = 2.5f, .wide = 0.135f, .weight = 0.55f, .stiffness = 1.3f}, Hem::Straight, Collar::Rolled, true},
        {"Short cape", {.length = 0.72f, .hem = 1.5f, .from = -1.9f, .to = 1.9f, .weight = 0.35f}, Hem::Scallops, Collar::Rolled, false},
        {"Over one shoulder", {.length = 0.95f, .hem = 1.35f, .from = -2.55f, .to = 0.35f, .weight = 0.35f}, Hem::Points, Collar::Rolled, false},
        {"Swallowtail", {.length = 1.35f, .hem = 1.7f, .weight = 0.3f, .stiffness = 0.7f}, Hem::Tails, Collar::None, true},
        {"Wraith's rags", {.length = 1.4f, .hem = 1.75f, .weight = 0.2f, .stiffness = 0.35f}, Hem::Tattered, Collar::Fur, false},
    };
    return kStyles;
}

Span<const CapeDesign> capeDesigns() {
    static constexpr CapeDesign kDesigns[] = {
        {"Crimson", Motif::Bordered, 0x8F1620, 0xDDB048, 0xCF9F3C, 0x2B2422},
        {"Midnight", Motif::Plain, 0x1B2338, 0x1B2338, 0xA9B2C2, 0x64202A},
        {"The sun", Motif::Sun, 0x1F4E9C, 0xF2BE3A, 0xF2BE3A, 0xD9CDB0},
        {"The eagle", Motif::Eagle, 0xD9B23C, 0x17161B, 0x17161B, 0x8A1A1F},
        {"Black and white", Motif::Halves, 0x1A1B20, 0xE6E1D4, 0xA71D24, 0xA71D24},
        {"Starry night", Motif::Stars, 0x0E1433, 0x4A2A6E, 0xC9CFE0, 0x7C86B8},
        {"Flames", Motif::Flames, 0x17120F, 0xE8590C, 0, 0x7A1408},
        {"Dragon", Motif::Scales, 0x145A3C, 0x58C98A, 0x2B2F26, 0x1F1A14},
        {"Tartan", Motif::Tartan, 0x9C1F22, 0x173A2C, 0, 0x2B3A30},
        {"Mountains at dusk", Motif::Dusk, 0x2B2350, 0xF08A4B, 0x231B33, 0x3A2A52},
    };
    return kDesigns;
}

asset::Image paintCape(const CapeStyle& style, const CapeDesign& design, u32 size, const asset::Image* picture) { return paintSide(style, design, size, picture, false); }
asset::Image paintLining(const CapeStyle& style, const CapeDesign& design, u32 size) { return paintSide(style, design, size, nullptr, true); }

// --- Collars -------------------------------------------------------------------------------------------------------------------------

void buildCollar(Collar collar, Span<const Vec3> line, geometry::Mesh& mesh) {
    mesh.clear();
    if (collar == Collar::None || line.size() < 2) return;
    const bool fur = collar == Collar::Fur;
    const Noise noise(11);
    constexpr u32 kSides = 14;
    const u32 rings = static_cast<u32>(line.size()) * 3 - 2;
    const auto on = [&](f32 t) {
        const f32 x = saturate(t) * static_cast<f32>(line.size() - 1);
        const u32 i = min(static_cast<u32>(x), static_cast<u32>(line.size()) - 2);
        return nt::lerp(line[i], line[i + 1], x - static_cast<f32>(i)) + Vec3{0, fur ? 0.016f : 0.01f, 0};
    };
    struct Ring {
        Vec3 at, out, up, ahead;
        f32 radius;
    };
    const auto ring = [&](f32 t) {
        Ring r;
        r.at = on(t);
        r.ahead = normalize(on(t + 0.02f) - on(t - 0.02f));
        r.up = normalize(Vec3{0, 1, 0} - r.ahead * r.ahead.y);
        r.out = cross(r.up, r.ahead);
        const f32 end = saturate(min(t, 1.0f - t) * 9.0f + 0.12f);
        r.radius = (fur ? 0.05f : 0.026f) * sqrt(end) * (1.0f + 0.12f * noise.simplex(Vec2{t * (fur ? 7.0f : 16.0f), 0}));
        return r;
    };
    for (u32 i = 0; i < rings; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(rings - 1);
        const Ring r = ring(t);
        for (u32 k = 0; k < kSides; ++k) {
            const f32 a = static_cast<f32>(k) / kSides * kTwoPi;
            const f32 folds = fur ? 1.0f : 1.0f + 0.09f * sin(a * 3.0f + t * 34.0f);
            mesh.positions.push(r.at + (r.out * cos(a) + r.up * (sin(a) * (fur ? 0.72f : 0.95f))) * (r.radius * folds * (fur ? 0.8f : 1.0f)));
        }
    }
    for (u32 i = 0; i + 1 < rings; ++i) {
        for (u32 k = 0; k < kSides; ++k) {
            const u32 a = i * kSides + k, b = i * kSides + (k + 1) % kSides, c = a + kSides, d = b + kSides;
            mesh.indices.pushAll(a, c, b, b, c, d);
        }
    }
    if (fur) {
        SplitMix64 random(23);
        for (u32 i = 0; i < 1500; ++i) { // tufts
            const Ring r = ring(random.nextFloat());
            const f32 a = random.nextFloat() * kTwoPi;
            const Vec3 n = r.out * cos(a) + r.up * (sin(a) * 0.72f), root = r.at + n * (r.radius * 0.72f);
            const Vec3 lies = normalize(n + Vec3{0, -0.55f, 0} + r.ahead * (random.nextFloat() - 0.5f) * 0.9f + r.out * 0.2f);
            const Vec3 tip = root + lies * (0.022f + 0.02f * random.nextFloat()), side = normalize(cross(lies, n + Vec3{0.01f, 0.02f, 0.03f})) * 0.006f, thick = normalize(cross(side, lies)) * 0.004f;
            const u32 first = mesh.positions.size();
            mesh.positions.pushAll(root - side, root + side, root + thick, tip);
            mesh.indices.pushAll(first, first + 1, first + 3, first + 1, first + 2, first + 3, first + 2, first, first + 3);
        }
    }
    geometry::generateNormals(mesh);
}

void buildClasps(Span<const Vec3> line, bool chain, Span<const physics::RoundedCone> body, geometry::Mesh& mesh) {
    mesh.clear();
    if (line.size() < 2) return;
    const auto outward = [&](Vec3 p) {
        Vec3 best{0, 0.3f, -1}, moved = p;
        f32 most = 0.0f;
        for (const physics::RoundedCone& limb : body) {
            Vec3 q = p, n;
            if (physics::pushOut(limb, 0.03f, q, &n) && length(q - p) > most) most = length(q - p), best = n, moved = q;
        }
        return normalize(best + Vec3{0, 0, -0.6f});
    };
    const Vec3 ends[2] = {line[0], line[line.size() - 1]};
    for (const Vec3 end : ends) {
        const Vec3 n = outward(end), at = end + n * 0.016f + Vec3{0, 0.004f, 0};
        const Quat turned = Quat::fromTo({0, 1, 0}, n);
        geometry::EditableMesh disc = geometry::makeUvSphere(1.0f, 20, 10);
        disc.transform(Mat4::scale({0.027f, 0.009f, 0.027f}));
        mesh.append(disc.toMesh(), Mat4::translation(at) * turned.toMat4());
        mesh.append(geometry::makeTorus(0.027f, 0.0042f, 24, 8).toMesh(), Mat4::translation(at) * turned.toMat4());
        mesh.append(geometry::makeUvSphere(0.009f, 12, 8).toMesh(), Mat4::translation(at + n * 0.008f));
    }
    if (!chain) return;
    // Links that hang from one to the other over the chest, each turned against the last
    constexpr u32 kLinks = 34;
    Array<Vec3> places;
    for (u32 i = 0; i <= kLinks; ++i) {
        const f32 t = static_cast<f32>(i) / kLinks, hangs = 4.0f * t * (1.0f - t);
        Vec3 p = nt::lerp(ends[0], ends[1], t) + Vec3{0, -0.085f * hangs, -0.17f * sqrt(hangs)};
        for (u32 pass = 0; pass < 4; ++pass) {
            for (const physics::RoundedCone& limb : body) physics::pushOut(limb, 0.012f, p);
        }
        places.push(p);
    }
    for (u32 i = 0; i < kLinks; ++i) {
        const Vec3 d = places[i + 1] - places[i];
        geometry::EditableMesh link = geometry::makeTorus(0.0062f, 0.0019f, 10, 6);
        link.transform(Mat4::scale({1.0f, 1.0f, length(d) * 0.66f / 0.0081f}));
        const Quat along = Quat::fromTo({0, 0, 1}, normalize(d)) * about({0, 0, 1}, i % 2 ? 0.75f : -0.75f);
        mesh.append(link.toMesh(), Mat4::translation(nt::lerp(places[i], places[i + 1], 0.5f)) * along.toMat4());
    }
}

// --- On somebody ---------------------------------------------------------------------------------------------------------------------

void WornCape::putOn(Engine& engine, characters::Person& wearer, const CapeStyle& style, const CapeDesign& design, const asset::Image* picture) {
    takeOff();
    m_engine = &engine;
    m_style = style;
    if (engine.headless()) return cape.create(engine, wearer, style.cut, 0, 0);
    render::Scene& scene = engine.scene();
    render::MaterialDesc cloth;
    cloth.roughness = 0.88f;
    m_outside = scene.addMaterial(cloth), m_inside = scene.addMaterial(cloth);
    render::MaterialDesc wool, gold;
    wool.roughness = 0.95f;
    gold.baseColor = colorFromHex(0xD7A53F), gold.metallic = 1.0f, gold.roughness = 0.28f;
    m_wool = scene.addMaterial(wool), m_gold = scene.addMaterial(gold);
    paint(design, picture);
    cape.create(engine, wearer, style.cut, m_outside, m_inside);

    // The space of the chest, where the clasps are fixed
    Array<physics::RoundedCone> body;
    characters::limbsOf(wearer.look(), wearer.kit().built, wearer.joints(), body);
    const Transform unchest = inverse(wearer.joints()[characters::kChest]);
    for (physics::RoundedCone& c : body) c.a = unchest.transformPoint(c.a), c.b = unchest.transformPoint(c.b);
    geometry::Mesh meshes[2];
    buildCollar(style.collar, cape.fastened(), meshes[0]);
    buildClasps(cape.fastened(), style.chain, body.span(), meshes[1]);
    for (u32 i = 0; i < 2; ++i) {
        if (meshes[i].indices.empty()) continue;
        m_meshes[i] = scene.addMesh(meshes[i], i ? "Clasps" : "Collar");
        MeshRenderer shown;
        shown.mesh = m_meshes[i];
        shown.materials.push(i ? m_gold : m_wool);
        m_parts[i] = engine.world().create(LocalTransform{}, JointAttachment{characters::kChest, {}}, move(shown));
        ecs::setParent(engine.world(), m_parts[i], wearer.body);
    }
}

void WornCape::paint(const CapeDesign& design, const asset::Image* picture) {
    if (!m_engine || m_engine->headless()) return;
    render::Scene& scene = m_engine->scene();
    const render::TextureId old[2] = {m_pictures[0], m_pictures[1]};
    m_pictures[0] = scene.addTexture(paintCape(m_style, design, 768, picture), true, "Cape");
    m_pictures[1] = scene.addTexture(paintLining(m_style, design), true, "Lining");
    for (u32 i = 0; i < 2; ++i) {
        render::MaterialDesc desc;
        desc.baseColorTexture = m_pictures[i];
        desc.roughness = 0.88f;
        desc.alphaTest = true;
        scene.setMaterial(i ? m_inside : m_outside, desc);
    }
    render::MaterialDesc wool;
    wool.roughness = 0.95f;
    wool.baseColor = colorFromHex(m_style.collar == Collar::Fur ? (m_style.hem == Hem::Tattered ? 0x1C1A1D : 0xCFC4B2) : design.cloth);
    scene.setMaterial(m_wool, wool);
    for (const render::TextureId id : old) {
        if (id != render::kNoTexture) scene.removeTexture(id);
    }
}

void WornCape::takeOff() {
    if (!m_engine) return;
    cape.destroy();
    ecs::World& world = m_engine->world();
    for (ecs::Entity& part : m_parts) {
        if (world.alive(part)) world.destroy(part);
        part = {};
    }
    if (!m_engine->headless()) {
        // What was drawn with them is gone after the next frame.
        render::Scene* const scene = &m_engine->scene();
        m_engine->timers.after(0.25, [scene, outside = m_outside, inside = m_inside, wool = m_wool, gold = m_gold, picture = m_pictures[0], lining = m_pictures[1], collar = m_meshes[0], clasps = m_meshes[1]] {
            scene->removeMaterial(outside), scene->removeMaterial(inside), scene->removeMaterial(wool), scene->removeMaterial(gold);
            scene->removeTexture(picture), scene->removeTexture(lining);
            if (collar != render::kInvalidMesh) scene->meshes().remove(collar);
            if (clasps != render::kInvalidMesh) scene->meshes().remove(clasps);
        });
        m_meshes[0] = m_meshes[1] = render::kInvalidMesh;
        m_pictures[0] = m_pictures[1] = render::kNoTexture;
    }
    m_engine = nullptr;
}

} // namespace nt::packs::medieval
