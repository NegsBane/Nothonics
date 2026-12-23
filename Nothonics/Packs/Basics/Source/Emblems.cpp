#include <Nothonics/Math/Scalar.h>

#include <Nothonics/Packs/Basics/Emblems.h>

namespace nt::packs::basics {

f32 toSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    return length(p - a - ab * saturate(dot(p - a, ab) / max(lengthSquared(ab), 1e-9f)));
}

f32 toOval(Vec2 p, Vec2 middle, Vec2 radii, f32 turned) {
    const Vec2 d = p - middle, q{d.x * cos(turned) + d.y * sin(turned), d.y * cos(turned) - d.x * sin(turned)};
    return (length(q / radii) - 1.0f) * min(radii.x, radii.y);
}

namespace {

// With a calm face
f32 sunAt(Vec2 p, f32 pixel) {
    const auto in = [&](f32 distance) { return saturate(0.5f - distance / pixel); };
    const f32 r = length(p), a = atan2(p.x, -p.y), t = saturate((r - 0.366f) / 0.634f), sector = kTwoPi / 16.0f;
    const f32 off = abs(modulo(a + 0.09f * sin(t * 6.0f) + sector * 0.5f, sector) - sector * 0.5f) * r;
    f32 painted = max(in(max(max(off - 0.08f * (1.0f - t), 0.4f - r), r - 1.0f)), in(r - 0.34f));
    painted *= 1.0f - in(abs(r - 0.283f) - 0.012f);
    const Vec2 f{abs(p.x), p.y};
    painted *= 1.0f - in(max(abs(length(f - Vec2{0.107f, -0.02f}) - 0.0585f) - 0.01f, -(f.y + 0.02f)));
    painted *= 1.0f - in(max(abs(length(f - Vec2{0.0f, 0.0585f}) - 0.0976f) - 0.01f, 0.0976f - f.y));
    return painted * (1.0f - in(toSegment(f, {0, -0.02f}, {0, 0.063f}) - 0.009f));
}

// A bird with its wings spread, seen from the front, that looks to the right
f32 toEagle(Vec2 p) {
    const Vec2 q{abs(p.x), p.y};
    f32 d = toOval(q, {0, 0}, {0.052f, 0.1f});
    d = min(d, toOval(p, {0.006f, -0.125f}, {0.03f, 0.036f}));
    d = min(d, toOval(p, {0.045f, -0.122f}, {0.03f, 0.011f}, 0.35f));
    for (u32 i = 0; i < 7; ++i) {
        const f32 t = static_cast<f32>(i) / 6.0f, a = nt::lerp(-1.15f, 0.95f, t), l = nt::lerp(0.2f, 0.11f, t * t);
        const Vec2 shoulder{0.045f + 0.09f * (1.0f - t), -0.055f + 0.02f * t};
        d = min(d, toOval(q, shoulder + Vec2{cos(a), sin(a) + 0.25f} * (l * 0.55f), {l * 0.62f, 0.0155f}, a + 0.12f));
    }
    d = min(d, toSegment(q, {0.03f, -0.05f}, {0.14f, -0.085f}) - 0.024f);
    for (u32 i = 0; i < 3; ++i) d = min(d, toOval(q, {0.022f * static_cast<f32>(i), 0.145f - 0.008f * static_cast<f32>(i)}, {0.0115f, 0.062f}, -0.22f * static_cast<f32>(i)));
    d = min(d, toSegment(q, {0.035f, 0.075f}, {0.075f, 0.12f}) - 0.01f);
    for (u32 i = 0; i < 3; ++i) {
        const f32 a = 0.2f + 0.75f * static_cast<f32>(i);
        d = min(d, toSegment(q, {0.075f, 0.12f}, Vec2{0.075f, 0.12f} + Vec2{cos(a), sin(a)} * 0.034f) - 0.0045f);
    }
    return d;
}

f32 starAt(Vec2 p, f32 pixel) {
    const f32 r = length(p), a = modulo(atan2(p.x, -p.y) + kPi / 5.0f, kTwoPi / 5.0f) - kPi / 5.0f;
    // The line from a point of it to the corner between two
    const Vec2 q{r * abs(sin(a)), r * cos(a)}, tip{0, 1}, corner{0.382f * sin(kPi / 5.0f), 0.382f * cos(kPi / 5.0f)}, way = normalize(corner - tip);
    return saturate(0.5f - ((q.x - tip.x) * -way.y + (q.y - tip.y) * way.x) / pixel);
}

// A skull above crossed bones
bool skullAt(Vec2 at) {
    const Vec2 p{at.x * 0.46f, -at.y * 0.46f + 0.02f}; // y up
    const auto ball = [&](Vec2 middle, Vec2 size) { return square((p.x - middle.x) / size.x) + square((p.y - middle.y) / size.y) < 1.0f; };
    const Vec2 q{abs(p.x), p.y};
    bool white = ball({0, 0.17f}, {0.18f, 0.18f}) || (q.x < 0.1f && p.y > -0.05f && p.y < 0.12f);
    if (length((Vec2{q.x - 0.072f, p.y - 0.14f}) * Vec2{1.0f, 1.12f}) < 0.05f) white = false;    // eyes
    if (p.y > 0.03f && p.y < 0.08f && q.x < (0.08f - p.y) * 0.5f) white = false;               // nose
    if (p.y < 0.008f && p.y > -0.05f && modulo(p.x + 0.0135f, 0.0385f) < 0.008f) white = false; // teeth
    const f32 a = 0.42f;
    const Vec2 from{q.x, p.y + 0.18f};
    const f32 up = p.y + 0.18f;
    if (abs(p.x * cos(a) - up * sin(a)) < 0.36f && abs(p.x * sin(a) + up * cos(a)) < 0.028f) white = true;
    if (abs(p.x * cos(a) + up * sin(a)) < 0.36f && abs(-p.x * sin(a) + up * cos(a)) < 0.028f) white = true;
    for (u32 k = 0; k < 4; ++k) { // two knobs at each end
        const f32 high = k < 2 ? 1.0f : -1.0f, side = k % 2 ? 1.0f : -1.0f;
        const Vec2 end = Vec2{cos(a) * 0.36f, high * sin(a) * 0.36f} + Vec2{-sin(a), high * cos(a)} * (side * 0.034f);
        if (length(from - end) < 0.039f) white = true;
    }
    return white;
}

f32 toAnchor(Vec2 p) {
    const Vec2 q{abs(p.x), p.y};
    f32 d = abs(length(p - Vec2{0, -0.8f}) - 0.13f) - 0.045f;
    d = min(d, toSegment(p, {0, -0.66f}, {0, 0.8f}) - 0.062f);
    d = min(d, toSegment(q, {0, -0.46f}, {0.42f, -0.46f}) - 0.052f);
    d = min(d, length(q - Vec2{0.44f, -0.46f}) - 0.078f);
    // The arms are a part of a ring, with a fluke at each end
    const Vec2 middle{0, 0.1f}, c = q - middle;
    const f32 a = atan2(c.x, c.y);
    d = min(d, a < 1.25f ? abs(length(c) - 0.72f) - 0.07f * (1.15f - 0.4f * a) : 1.0f);
    const Vec2 end = middle + Vec2{sin(1.25f), cos(1.25f)} * 0.72f, along{sin(1.25f + kHalfPi), cos(1.25f + kHalfPi)}, out{sin(1.25f), cos(1.25f)};
    const Vec2 f = q - end - along * 0.1f;
    const f32 back = -dot(f, along);
    return min(d, max(max(-back - 0.12f, back - 0.16f), abs(dot(f, out)) - 0.5f * (back + 0.12f)));
}

f32 compassAt(Vec2 p, f32 pixel) {
    const auto in = [&](f32 distance) { return saturate(0.5f - distance / pixel); };
    const f32 r = length(p);
    f32 painted = max(in(abs(r - 0.66f) - 0.018f), in(abs(r - 0.56f) - 0.009f));
    for (u32 k = 0; k < 2; ++k) { // the short points below, the long ones on top; each has a light and a dark side
        const f32 turned = k == 0 ? kPi / 4.0f : 0.0f, size = k == 0 ? 0.62f : 1.0f;
        const f32 a = modulo(atan2(p.x, -p.y) + turned + kPi / 4.0f, kHalfPi) - kPi / 4.0f;
        const Vec2 q{abs(r * sin(a)), r * cos(a)};
        const f32 inside = in((q.x + q.y * 0.2f - size * 0.2f) * 0.98f);
        painted = nt::lerp(painted, a > 0.0f ? 1.0f : 0.35f, inside);
    }
    return painted * (1.0f - in(abs(r - 0.055f) - 0.012f));
}

// Eight arms that curl
f32 toKraken(Vec2 p) {
    constexpr u32 kArms = 4, kSteps = 18;
    struct Arms {
        Vec2 at[kArms][kSteps + 1];
        Arms() {
            constexpr f32 kStart[] = {-0.35f, 0.25f, 0.8f, 1.35f}, kCurl[] = {-4.2f, -4.8f, 5.0f, 5.4f}, kSize[] = {1.3f, 1.25f, 1.25f, 1.15f}; // heading: 0 to the side, more is down
            for (u32 i = 0; i < kArms; ++i) {
                Vec2 q{0.1f + 0.02f * static_cast<f32>(kArms - i), 0.0f + 0.045f * static_cast<f32>(i)};
                f32 heading = kStart[i];
                at[i][0] = q;
                for (u32 k = 1; k <= kSteps; ++k) {
                    const f32 t = static_cast<f32>(k) / kSteps, step = kSize[i] / kSteps * (1.0f - 0.45f * t);
                    heading += kCurl[i] * 3.0f * t * t / kSteps;
                    q += Vec2{cos(heading), sin(heading)} * step;
                    at[i][k] = q;
                }
            }
        }
    };
    static const Arms kAll;
    const Vec2 q{abs(p.x), p.y};
    f32 d = toOval(q, {0, -0.42f}, {0.27f, 0.42f});
    d = min(d, toOval(q, {0, -0.05f}, {0.2f, 0.17f}));
    d = max(d, 0.05f - length(q - Vec2{0.115f, -0.1f})); // eyes
    for (u32 i = 0; i < kArms; ++i) {
        for (u32 k = 0; k < kSteps; ++k) d = min(d, toSegment(q, kAll.at[i][k], kAll.at[i][k + 1]) - nt::lerp(0.085f, 0.016f, static_cast<f32>(k) / kSteps));
    }
    return d;
}

} // namespace

f32 emblemAt(Emblem emblem, Vec2 at, f32 pixel) {
    if (emblem == Emblem::None || abs(at.x) > 1.05f || abs(at.y) > 1.05f) return 0.0f;
    pixel = max(pixel, 1e-5f);
    const auto in = [&](f32 distance) { return saturate(0.5f - distance / pixel); };
    switch (emblem) {
    case Emblem::Sun: return sunAt(at, pixel);
    case Emblem::Eagle: return in(toEagle(at * 0.22f) / 0.22f);
    case Emblem::Star: return starAt(at, pixel);
    case Emblem::Skull: {
        f32 sum = 0.0f;
        for (u32 i = 0; i < 9; ++i) sum += skullAt(at + Vec2{static_cast<f32>(i % 3) - 1.0f, static_cast<f32>(i / 3) - 1.0f} * (pixel / 3.0f)) ? 1.0f : 0.0f;
        return sum / 9.0f;
    }
    case Emblem::Anchor: return in(toAnchor(at));
    case Emblem::Compass: return compassAt(at, pixel);
    case Emblem::Kraken: return in(toKraken(at));
    case Emblem::None: break;
    }
    return 0.0f;
}

} // namespace nt::packs::basics
