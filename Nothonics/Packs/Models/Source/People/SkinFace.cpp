#include "SkinPaint.h"

#include <Nothonics/Math/Scalar.h>

// The lines of a face, and what is put on it before a mirror. Everything is measured from the landmarks of the head (Marks), in
// meters as one sees the face from the front.
namespace nt::packs::models::skin {

namespace {

Vec3 linearOf(u32 color) { return colorFromHex(color).rgb(); }
Vec3 times(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
Vec3 blend(Vec3 a, Vec3 b, f32 t) { return a + (b - a) * t; }
constexpr f32 step(f32 edge, f32 v) { return v < edge ? 0.0f : 1.0f; }

template <u32 N>
f32 along(const f32 (&line)[N], f32 u) { // u: -1 to 1
    const f32 at = clamp((u * 0.5f + 0.5f) * static_cast<f32>(N - 1), 0.0f, static_cast<f32>(N) - 1.001f);
    const u32 i = static_cast<u32>(at);
    const f32 t = at - static_cast<f32>(i), b = line[i], c = line[i + 1], a = i ? line[i - 1] : 2.0f * b - c, d = i + 2 < N ? line[i + 2] : 2.0f * c - b;
    return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a))); // (as Shaper::edges has the lids)
}
template <u32 N>
f32 heightAt(const Vec3 (&line)[N], f32 x) {
    for (u32 i = 0; i + 1 < N; ++i) {
        if (x <= line[i + 1].x || i + 2 == N) return lerp(line[i].y, line[i + 1].y, saturate((x - line[i].x) / max(line[i + 1].x - line[i].x, 1e-5f)));
    }
    return line[0].y;
}

// A place on the face, on whichever side
struct FacePoint {
    f32 x, y, z;    // from the joint of the head; x: away from the middle
    f32 side;       // 1 right, -1 left
    f32 u, v;       // of the eye: across its opening from the inner corner (-1) to the outer one (1), and meters above its middle
    f32 up, low;    // the edges of its lids there
    f32 front;      // 0 behind the ears, 1 in the face

    FacePoint(const Point& q, const Marks& m) {
        const Vec3 p = q.p - kHeadJoint;
        x = abs(p.x), y = p.y, z = p.z, side = p.x < 0.0f ? -1.0f : 1.0f;
        // As the lids lie on the ball: farther out they turn away from who looks
        const f32 deep = max(m.eye.z - z, 0.002f), aside = x - m.eye.x;
        const f32 dx = (atan2(aside, deep) - m.out) * max(m.lid, sqrt(aside * aside + deep * deep)), dy = y - m.eye.y, c = 1.0f - 0.5f * m.tilt * m.tilt, s = m.tilt;
        u = (dx * c + dy * s) / m.half, v = dy * c - dx * s;
        up = along(m.up, clamp(u, -1.0f, 1.0f)), low = along(m.low, clamp(u, -1.0f, 1.0f));
        front = smoothstep(0.015f, -0.02f, z);
    }
};

struct Curve { // a line on the face, with x away from the middle
    Vec2 points[6];
    u32 count;
    f32 wide;
};
f32 distanceTo(const Curve& curve, Vec2 p, f32& at) {
    f32 best = 9.0f;
    at = 0.0f;
    for (u32 i = 0; i + 1 < curve.count; ++i) {
        const Vec2 a = curve.points[i], way = curve.points[i + 1] - a;
        const f32 t = saturate(dot(p - a, way) / max(dot(way, way), 1e-10f));
        if (const f32 d = length(p - a - way * t); d < best) best = d, at = (static_cast<f32>(i) + t) / static_cast<f32>(curve.count - 1);
    }
    return best;
}

} // namespace

void paintFaceLines(const Plan& plan, const Layout& part, Canvas& canvas) {
    if (plan.circles > 0.0f && part.sheet == Sheet::Head) {
        // Who did not sleep: blue and brown below the eye, most at its inner corner, and a little above it
        const Vec3 color = times(plan.tone, {0.50f, 0.36f, 0.44f});
        const f32 tall = 0.0125f, much = plan.circles;
        eachPoint(part, canvas.claims(), [](Region, Vec3 a, Vec3, Vec3) { return a.z < -0.02f && a.y > 1.62f; }, [&](const Point& q) {
            const FacePoint f(q, plan.face);
            const f32 below = f.low - f.v, inner = saturate(0.5f - 0.5f * f.u);
            const f32 wide = smoothstep(1.45f, 0.75f, abs(f.u + 0.12f));
            const f32 bag = smoothstep(-0.0005f, 0.0012f, below) * smoothstep(tall * (0.75f + 0.45f * inner), tall * 0.25f, below) * wide * (0.62f + 0.38f * inner);
            const f32 lid = smoothstep(0.0f, 0.001f, f.v - f.up) * smoothstep(0.0090f, 0.002f, f.v - f.up) * wide * 0.35f * (0.4f + inner);
            canvas.lay(q.at, color, max(bag, lid) * much * 0.85f * (0.93f + 0.07f * chance3(q.p * 260.0f, plan.seed + 217u)));
        });
    }
    const f32 much = plan.wrinkles;
    if (much <= 0.0f) return;
    const Marks& m = plan.face;
    const u32 seed = plan.seed;
    const Vec3 deep = times(plan.tone, {0.52f, 0.36f, 0.32f});
    if (part.sheet != Sheet::Head) {
        // Knuckles, the backs of the hands, elbows and knees
        eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
            const bool hand = q.region == Region::HandL || q.region == Region::HandR, trunk = q.region == Region::Trunk;
            if (!hand && !trunk) return;
            const f32 w = hand ? 0.9f : smoothstep(1.46f, 1.52f, q.p.y) * 0.9f + 0.35f * smoothstep(1.32f, 1.40f, q.p.y) * smoothstep(0.1f, -0.1f, q.n.z);
            if (w <= 0.02f) return;
            const f32 one = hand ? rough3(q.p * 130.0f, seed + 201u, 2) : rough3(Vec3{q.p.x * 22.0f, q.p.y * 95.0f, q.p.z * 22.0f}, seed + 203u, 2);
            const f32 line = smoothstep(0.35f, 0.9f, 1.0f - abs(one) * 6.0f) * w * much;
            canvas.lay(q.at, deep, line * 0.38f), canvas.rise(q.at, -line * 0.0005f);
        });
        return;
    }
    Array<Curve> lines;
    const f32 mouth = m.lips[6].x, my = m.lips[6].y, nose = m.noseTip.y, ey = m.eye.y, ex = m.eye.x, brow = m.brow[2].y;
    const auto add = [&]<u32 N>(f32 wide, const Vec2 (&points)[N]) {
        Curve& curve = lines.emplace();
        curve.count = 0, curve.wide = wide;
        for (const Vec2 p : points) curve.points[curve.count++] = p;
    };
    // Across the forehead, four of them, each broken a little
    for (u32 i = 0; i < 4; ++i) {
        const f32 h = brow + 0.0125f + 0.0088f * static_cast<f32>(i);
        add(0.00085f, {{0.0f, h}, {0.016f, h + 0.0014f}, {0.032f, h + 0.0022f}, {0.046f, h + 0.0004f}, {0.056f, h - 0.0036f}});
    }
    add(0.0010f, {{0.0045f, brow - 0.006f}, {0.0062f, brow + 0.002f}, {0.0052f, brow + 0.0105f}}); // of a frown
    // From the nose to the mouth, and down from its corners
    add(0.0013f, {{m.wing.x + 0.0030f, nose + 0.001f}, {m.wing.x + 0.0095f, nose - 0.0105f}, {max(mouth + 0.0055f, 0.0315f), my + 0.0055f}, {max(mouth + 0.0068f, 0.0325f), my - 0.0085f}});
    add(0.0011f, {{mouth + 0.0015f, my - 0.0015f}, {mouth + 0.0038f, my - 0.0085f}, {mouth + 0.0030f, my - 0.0185f}});
    add(0.0009f, {{0.0f, m.chin.y + 0.0125f}, {0.0085f, m.chin.y + 0.0118f}, {0.0150f, m.chin.y + 0.0085f}});
    // Below the eyes, and beside them
    add(0.0009f, {{ex - m.half * 0.80f, ey - 0.0072f}, {ex - m.half * 0.2f, ey - 0.0112f}, {ex + m.half * 0.55f, ey - 0.0100f}, {ex + m.half * 1.05f, ey - 0.0050f}});
    add(0.0007f, {{ex - m.half * 0.65f, ey - 0.0118f}, {ex - m.half * 0.05f, ey - 0.0165f}, {ex + m.half * 0.7f, ey - 0.0160f}});
    for (i32 i = -2; i <= 2; ++i) {
        const f32 t = static_cast<f32>(i), a = ex + m.half * 1.22f;
        add(0.00065f, {{a, ey + 0.0012f + t * 0.0022f}, {a + 0.0075f, ey + 0.0020f + t * 0.0052f}, {a + 0.0140f, ey + 0.0010f + t * 0.0088f}});
    }
    // Over the lip
    for (u32 i = 0; i < 4; ++i) {
        const f32 x = 0.0042f + 0.0052f * static_cast<f32>(i), top = heightAt(m.lipTop, x);
        add(0.00055f, {{x, top + 0.0012f}, {x + 0.0006f, top + 0.0062f}});
        add(0.00055f, {{x, heightAt(m.lipLow, x) - 0.0012f}, {x - 0.0003f, heightAt(m.lipLow, x) - 0.0055f}});
    }
    // Rings around the neck
    const u32 face = lines.size();
    add(0.0011f, {{0.0f, -0.040f}, {0.030f, -0.036f}, {0.055f, -0.026f}});
    add(0.0011f, {{0.0f, -0.058f}, {0.030f, -0.054f}, {0.055f, -0.046f}});
    eachPoint(part, canvas.claims(), [](Region, Vec3 a, Vec3, Vec3) { return a.z < 0.03f; }, [&](const Point& q) {
        const FacePoint f(q, m);
        // No hand draws a straight line, and no two sides are alike
        const f32 w1 = chance3(q.p * 90.0f, seed + 211u) * 0.0011f, w2 = chance3(q.p * 90.0f, seed + 213u) * 0.0011f;
        const Vec2 p{f.x + w1, f.y + w2};
        f32 line = 0.0f;
        for (u32 i = 0; i < lines.size(); ++i) {
            const Curve& curve = lines[i];
            if (abs(p.y - curve.points[0].y) > 0.045f) continue;
            f32 t = 0.0f;
            const f32 d = distanceTo(curve, p, t);
            if (d > 0.006f) continue;
            // The finest come last
            const f32 comes = i >= 5 && i <= 7 ? 0.0f : i < 4 ? 0.12f + 0.12f * static_cast<f32>(i % 3) : curve.wide < 0.0006f ? 0.5f : i >= face ? 0.35f : 0.18f;
            const f32 there = smoothstep(comes, comes + 0.45f, much), taper = 0.35f + 0.65f * sin(kPi * clamp(t, 0.08f, 0.92f)), wide = curve.wide * taper * (0.75f + 0.5f * much);
            line = max(line, (1.0f - smoothstep(wide * 0.5f, wide * 1.7f, d)) * there * taper);
        }
        line *= f.z < -0.02f || f.y < 0.0f ? 1.0f : smoothstep(0.03f, -0.02f, f.z);
        // Fine ones everywhere, crossing each other
        const f32 fine = smoothstep(0.55f, 0.95f, 1.0f - abs(rough3(Vec3{q.p.x * 60.0f, q.p.y * 110.0f, q.p.z * 60.0f}, seed + 217u, 2)) * 5.0f) * smoothstep(0.45f, 1.0f, much) * f.front * 0.45f;
        const f32 a = max(line, fine);
        canvas.lay(q.at, deep, a * (0.30f + 0.38f * much)), canvas.rise(q.at, -a * (0.0004f + 0.0011f * much));
    });
}

void paintMakeup(const Plan& plan, const Layout& part, Canvas& canvas) {
    const Makeup& k = plan.makeup;
    const Marks& m = plan.face;
    const bool any = k.foundation || k.blush || k.shadow || k.liner || k.mascara || k.lips || k.brows || k.gloss > 0.0f || k.lipTone != 0.0f;
    if (!any || part.sheet != Sheet::Head) return;
    const Vec3 tone = plan.tone, foundation = linearOf(k.foundationColor), blush = linearOf(k.blushColor), shadow = linearOf(k.shadowColor), shadow2 = linearOf(k.shadowColor2), liner = linearOf(k.linerColor), mascara = linearOf(k.mascaraColor), lips = linearOf(k.lipsColor), lips2 = linearOf(k.lipsColor2), brows = linearOf(k.browsColor);
    const f32 soft = 0.75f * 0.0011f * 512.0f / static_cast<f32>(canvas.size()), mouth = m.lips[6].x, brow = m.brow[2].y;
    const f32 room = max(brow - m.eye.y - 0.008f, 0.008f); // between lid and brow
    const u32 seed = plan.seed;
    eachPoint(part, canvas.claims(), [](Region, Vec3 a, Vec3, Vec3) { return a.z < 0.03f; }, [&](const Point& q) {
        const FacePoint f(q, m);
        const f32 above = f.v - f.up, below = f.low - f.v; // the upper lid, the lower one
        const f32 open = max(above, below);               // under 0: where the eye is
        const f32 grain = chance3(q.p * 650.0f, seed);

        if (k.foundation) {
            const f32 even = f.front * smoothstep(-0.030f, -0.005f, f.y);
            const f32 a = k.foundation == 1 ? 0.32f : k.foundation == 2 ? 0.55f : k.foundation == 3 ? 0.88f : k.foundation == 5 ? 0.92f : 0.45f;
            const f32 lip = smoothstep(0.0f, 0.002f, max(f.y - heightAt(m.lipTop, f.x), heightAt(m.lipLow, f.x) - f.y)) + step(mouth, f.x);
            Vec3 color = k.foundation == 5 ? blend(foundation, Vec3{0.90f, 0.84f, 0.80f}, 0.70f) : foundation;
            canvas.lay(q.at, color * 0.80f, a * even * k.foundationMuch * saturate(lip) * smoothstep(-0.0005f, 0.002f, open));
            canvas.rough(q.at, k.foundation == 5 ? -0.10f : 0.12f, a * even * k.foundationMuch);
            if (k.foundation == 4) { // darker below the cheekbones, at the temples and beside the nose; lighter on what stands out
                const auto spot = [&](f32 x, f32 y, f32 wx, f32 wy, f32 lean) { const f32 dx = (f.x - x) / wx, dy = (f.y - y - (f.x - x) * lean) / wy; return exp(-(dx * dx + dy * dy)); };
                const f32 dark = max(max(spot(0.052f, 0.056f, 0.018f, 0.0060f, 0.55f), 0.8f * spot(0.066f, 0.128f, 0.012f, 0.022f, 0.0f)), max(0.75f * spot(0.0098f, 0.096f, 0.0020f, 0.016f, 0.0f), 0.7f * spot(0.045f, 0.020f, 0.022f, 0.006f, 0.65f)));
                const f32 light = max(max(spot(0.045f, 0.077f, 0.013f, 0.0050f, 0.5f), 0.8f * spot(0.0f, 0.098f, 0.0026f, 0.018f, 0.0f)), max(0.6f * spot(0.0f, 0.150f, 0.018f, 0.010f, 0.0f), 0.6f * spot(0.0f, m.chin.y, 0.008f, 0.006f, 0.0f)));
                canvas.lay(q.at, times(tone, {0.52f, 0.36f, 0.30f}), saturate(dark) * 0.62f * k.foundationMuch * f.front), canvas.lay(q.at, blend(tone * 1.5f, Vec3{1, 1, 1}, 0.25f), light * 0.42f * k.foundationMuch * f.front), canvas.rough(q.at, -0.3f, light * k.foundationMuch);
            }
        }
        if (k.blush) {
            const f32 size = exp(0.6931f * k.blushSize * 0.75f);
            const auto spot = [&](f32 x, f32 y, f32 wx, f32 wy, f32 lean) { const f32 dx = (f.x - x) / (wx * size), dy = (f.y - y - (f.x - x) * lean) / (wy * size); return exp(-(dx * dx + dy * dy)); };
            const f32 nose = m.noseTip.y;
            f32 a = 0.0f;
            if (k.blush == 1) a = spot(0.041f, nose - 0.008f, 0.0125f, 0.0105f, 0.25f);
            else if (k.blush == 2) a = spot(0.054f, nose + 0.006f, 0.0175f, 0.0065f, 0.75f);
            else if (k.blush == 3) a = max(spot(0.052f, nose + 0.004f, 0.018f, 0.0100f, 0.85f), 0.85f * spot(0.064f, nose + 0.034f, 0.009f, 0.018f, 0.0f));
            else if (k.blush == 4) a = max(spot(0.0f, nose + 0.010f, 0.050f, 0.0072f, -0.10f), 0.6f * spot(0.0f, nose + 0.001f, 0.010f, 0.008f, 0.0f));
            else { // a round spot with an edge
                const f32 r = length(Vec2{f.x - 0.042f, f.y - nose + 0.008f}) / (0.0125f * size);
                a = 1.0f - smoothstep(0.86f, 1.02f, r);
            }
            canvas.lay(q.at, blush, saturate(a * 1.1f) * k.blushMuch * 0.85f * f.front * smoothstep(-0.0005f, 0.003f, open));
        }

        // Eyes
        const f32 near = smoothstep(1.95f, 1.55f, abs(f.u - 0.12f));
        if (k.shadow && near > 0.0f && f.front > 0.0f) {
            const f32 size = 1.0f + 0.45f * k.shadowSize, high = max(above, 0.0f) / (room * size), h = above < -0.0005f ? 9.0f : high; // 0 at the lashes, 1 at the brow
            const f32 out = saturate(f.u * 0.5f + 0.5f); // 0 at the nose, 1 at the outer corner
            const f32 ends = smoothstep(-1.45f, -0.95f, f.u) * smoothstep(1.62f, 1.05f, f.u);
            const f32 lid = smoothstep(0.52f, 0.36f, h) * ends;
            f32 one = 0.0f, two = 0.0f;
            switch (k.shadow) {
                case 1: one = smoothstep(0.85f, 0.10f, h) * ends * 0.75f; break;                               // natural
                case 2:                                                                                         // smoky, above and below
                    one = max(smoothstep(1.0f, 0.12f, h) * smoothstep(-1.5f, -0.8f, f.u) * smoothstep(1.75f, 1.05f, f.u), smoothstep(0.0055f * size, 0.0010f, below) * step(0.0f, below + 0.0006f) * smoothstep(-1.1f, -0.4f, f.u) * smoothstep(1.5f, 1.1f, f.u) * 0.85f);
                    two = 0.0f;
                    break;
                case 3:                                                                                         // cut crease: a light lid, and a hard dark edge over it
                    two = smoothstep(0.42f, 0.38f, h) * ends, one = smoothstep(0.38f, 0.43f, h) * smoothstep(0.95f, 0.45f, h) * ends * (0.35f + 0.65f * out);
                    break;
                case 4: {                                                                                       // drawn out to the temple
                    const f32 wing = f.v - 0.0035f * max(f.u - 0.6f, 0.0f) * 1.6f;
                    one = max(lid * (0.45f + 0.55f * out), smoothstep(0.0058f * size, 0.0028f, abs(wing - 0.0040f)) * smoothstep(0.45f, 0.95f, f.u) * smoothstep(1.90f, 1.30f, f.u));
                    break;
                }
                case 5: one = lid * smoothstep(0.10f, 0.55f, abs(out - 0.5f) * 2.0f) + smoothstep(0.80f, 0.45f, h) * smoothstep(0.32f, 0.48f, h) * ends * 0.6f, two = lid * smoothstep(0.55f, 0.15f, abs(out - 0.5f) * 2.0f); break; // halo
                case 6: one = lid * smoothstep(0.75f, 0.30f, out) + smoothstep(0.85f, 0.45f, h) * smoothstep(0.35f, 0.5f, h) * ends * 0.45f, two = lid * smoothstep(0.30f, 0.75f, out); break;                                            // two colors
                case 7: one = smoothstep(1.08f, 0.98f, h) * ends; break;                                        // up to the brow
                default: one = smoothstep(0.0085f * size, 0.0030f, below) * step(-0.0006f, below) * smoothstep(-1.25f, -0.7f, f.u) * smoothstep(1.5f, 1.05f, f.u); break; // below the eye
            }
            const f32 much = k.shadowMuch * near * f.front;
            canvas.lay(q.at, shadow, saturate(one) * much * 0.92f), canvas.lay(q.at, shadow2, saturate(two) * much * 0.92f);
            if (k.shadowShine > 0.0f) {
                const f32 a = saturate(one + two) * much * k.shadowShine;
                canvas.rough(q.at, -0.75f, a);
                canvas.lay(q.at, Vec3{1.0f, 0.97f, 0.92f}, smoothstep(0.45f, 0.75f, grain) * a * 0.75f); // glitter
            }
        }
        if ((k.liner || k.mascara) && near > 0.0f && f.front > 0.0f) {
            const f32 size = exp(0.6931f * k.linerSize * 0.8f);
            const auto upper = [&](f32 wide, f32 from) { const f32 t = saturate((f.u + 1.0f) * 0.5f), w = wide * (from + (1.0f - from) * t); return smoothstep(w + soft, w - soft * 0.3f, above) * step(-0.0018f, above) * smoothstep(-1.06f, -0.92f, f.u) * smoothstep(1.10f, 1.02f, f.u); };
            const auto lower = [&](f32 wide, f32 from) { return smoothstep(wide + soft, wide - soft * 0.3f, below) * step(-0.0018f, below) * smoothstep(from - 0.15f, from + 0.1f, f.u) * smoothstep(1.08f, 0.98f, f.u); };
            // A point drawn out from the outer corner: how far (in half eyes), how high it ends, how thick it begins
            const auto wing = [&](f32 far, f32 high, f32 thick) {
                const f32 t = (f.u - 0.80f) / far;
                if (t < 0.0f || t > 1.0f) return 0.0f;
                const f32 middle = 0.0008f + high * t * (0.55f + 0.45f * t), w = thick * (1.0f - t) + 0.0002f;
                return 1.0f - smoothstep(w, w + soft * 1.1f, abs(f.v - middle));
            };
            if (k.liner) {
                f32 a = 0.0f;
                switch (k.liner) {
                    case 1: a = upper(0.0008f * size, 0.5f); break;
                    case 2: a = upper(0.0021f * size, 0.5f); break;
                    case 3: a = max(upper(0.0013f * size, 0.3f), wing(0.62f * size, 0.0052f * size, 0.0015f * size)); break;
                    case 4: a = max(max(upper(0.0022f * size, 0.25f), wing(0.98f * size, 0.0088f * size, 0.0025f * size)), lower(0.0007f * size, 0.2f)); break;
                    case 5: a = max(upper(0.0012f * size, 0.6f), lower(0.0010f * size, -0.95f)); break;
                    case 6: { // kohl: dark all around, and it has run
                        const f32 ring = smoothstep(0.0048f * size, 0.0010f, max(open, 0.0f)) * step(-0.0018f, open) * smoothstep(1.28f, 1.05f, abs(f.u));
                        a = max(max(upper(0.0020f * size, 0.8f), lower(0.0019f * size, -1.0f)), ring * (0.72f + 0.35f * grain));
                        break;
                    }
                    default: // long lines past the outer corner, and a drop below the inner one
                        a = max(max(upper(0.0019f * size, 0.6f), lower(0.0014f * size, -1.0f)), wing(1.35f * size, 0.0010f, 0.0018f * size));
                        a = max(a, smoothstep(0.0012f * size + soft, 0.0008f * size, length(Vec2{(f.u + 1.08f + (f.v + 0.004f) * 40.0f) * m.half, 0.0f})) * step(-0.0085f * size, f.v) * step(f.v, -0.0008f));
                        break;
                }
                canvas.lay(q.at, liner, saturate(a) * k.linerMuch * f.front * 0.98f), canvas.rough(q.at, -0.2f, a * k.linerMuch * 0.5f);
            }
            if (k.mascara) {
                // Lashes laid onto the lid: rays that lean outwards
                const f32 reach = k.mascara == 1 ? 0.0022f : k.mascara == 3 ? 0.0038f : 0.0032f, count = k.mascara == 4 ? 5.0f : 8.5f;
                const f32 lean = f.u - above * 55.0f * (0.25f + 0.9f * saturate(f.u * 0.5f + 0.5f));
                const f32 beat = lean * count, luck = chance3(Vec3{floor(beat) + 0.5f, 3.5f, f.side}, seed), ray = abs(beat - floor(beat) - 0.5f) * 2.0f / count * m.half;
                const f32 t = above / (reach * (0.65f + 0.35f * luck) * (0.5f + 0.6f * smoothstep(-0.9f, 0.3f, f.u))), thin = (k.mascara == 4 ? 0.0011f : 0.0006f) * (1.0f - 0.75f * saturate(t));
                f32 a = step(-0.0012f, above) * step(t, 1.0f) * (1.0f - smoothstep(thin, thin + soft * 0.9f, ray)) * smoothstep(-1.02f, -0.8f, f.u) * smoothstep(1.2f, 1.08f, f.u);
                a = max(a, upper(0.0006f, 0.8f));
                if (k.mascara == 3) {
                    const f32 beat2 = f.u * 5.0f, ray2 = abs(beat2 - floor(beat2) - 0.5f) * 2.0f / 5.0f * m.half;
                    a = max(a, step(-0.0012f, below) * smoothstep(0.0030f, 0.0026f, below) * (1.0f - smoothstep(0.0004f, 0.0004f + soft, ray2)) * smoothstep(-0.8f, -0.5f, f.u) * step(f.u, 1.0f));
                }
                if (k.mascara == 5) { // it has run down the cheeks
                    for (u32 i = 0; i < 3; ++i) {
                        const f32 at = -0.42f + 0.45f * static_cast<f32>(i) + 0.12f * chance3(Vec3{static_cast<f32>(i) + 0.5f, 7.5f, f.side}, seed), long_ = 0.030f + 0.014f * chance3(Vec3{static_cast<f32>(i) + 0.5f, 9.5f, f.side}, seed);
                        const f32 down = below / long_, off = abs(f.u - at - 0.10f * chance3(Vec3{f.v * 160.0f, static_cast<f32>(i), 2.5f}, seed)) * m.half;
                        a = max(a, step(0.0f, down) * smoothstep(1.0f, 0.55f, down) * (1.0f - smoothstep(0.0007f, 0.0020f, off)) * 0.72f);
                    }
                    a = max(a, smoothstep(0.0040f, 0.0010f, below) * step(-0.001f, below) * smoothstep(1.1f, 0.8f, abs(f.u)) * 0.55f);
                }
                canvas.lay(q.at, mascara, saturate(a) * k.mascaraMuch * f.front);
            }
        }

        // Lips
        if ((k.lips || k.gloss > 0.0f || k.lipTone != 0.0f) && f.x < mouth * 1.2f && f.z < -0.05f) {
            const f32 line = heightAt(m.lips, f.x), top = heightAt(m.lipTop, f.x), low = heightAt(m.lipLow, f.x), corner_ = (mouth - f.x) * 0.9f;
            const auto within = [&](f32 more) { return smoothstep(-soft * 0.6f, soft * 0.6f, min(min(top + more - f.y, f.y - low + more), corner_ + more)); };
            const f32 inside = within(0.0f), t = f.y > line ? (f.y - line) / max(top - line, 1e-4f) : (line - f.y) / max(line - low, 1e-4f); // 0 where they meet, 1 at their edge
            if (k.lipTone != 0.0f) canvas.lay(q.at, k.lipTone > 0.0f ? times(tone, {0.92f, 0.30f, 0.32f}) : blend(tone, Vec3{0.75f, 0.60f, 0.55f}, 0.35f) * 0.95f, inside * abs(k.lipTone) * 0.78f);
            if (k.lips) {
                const f32 much = k.lipsMuch;
                f32 a = inside, b = 0.0f;
                Vec3 color = lips;
                switch (k.lips) {
                    case 1: a *= 0.62f; break;
                    case 2: a = within(0.0009f); break;
                    case 3: a = within(0.0004f); break;
                    case 4: b = inside * smoothstep(0.25f, 0.85f, max(t, f.x / mouth)); break; // darker to the edge
                    case 5: a = inside * smoothstep(0.62f, 0.38f, f.x / mouth) * smoothstep(1.05f, 0.75f, t); break;
                    case 6: a = smoothstep(0.0022f + soft, 0.0022f - soft, f.x) * inside, a = max(a, (1.0f - smoothstep(0.0021f, 0.0021f + soft, f.x)) * step(m.chin.y - 0.002f, f.y) * step(f.y, low)); break; // down over the lower lip
                    default: b = within(0.0014f) * (1.0f - within(-0.0006f)); break;            // with a line around them
                }
                canvas.lay(q.at, color, a * much * 0.94f), canvas.lay(q.at, lips2, b * much * 0.94f);
                canvas.rough(q.at, k.lips == 3 ? 0.35f : -0.25f, a * much);
                // Fine folds stay
                canvas.lay(q.at, color * 0.35f, inside * much * (1.0f - smoothstep(0.0003f, 0.0010f, abs(f.y - line))) * 0.8f);
            }
            if (k.gloss > 0.0f) {
                canvas.rough(q.at, -0.95f, inside * k.gloss);
                // A streak of light, for drawings
                const f32 streak = (1.0f - smoothstep(0.10f, 0.24f, abs(t - 0.52f))) * step(f.y, line) * smoothstep(0.62f, 0.35f, f.x / mouth) + 0.6f * (1.0f - smoothstep(0.08f, 0.2f, abs(t - 0.55f))) * step(line, f.y) * smoothstep(0.38f, 0.2f, f.x / mouth);
                canvas.lay(q.at, Vec3{1.0f, 0.95f, 0.94f}, streak * inside * k.gloss * 0.55f);
            }
        }

        // Brows
        if (k.brows && f.front > 0.0f) {
            const f32 first = m.brow[0].x, last = m.brow[4].x, t = (f.x - first) / max(last - first, 1e-4f);
            if (t > -0.15f && t < 1.25f) {
                const f32 middle = heightAt(m.brow, f.x) - (t > 1.0f ? (t - 1.0f) * 0.02f : 0.0f), at = clamp(t, 0.0f, 0.999f) * 4.0f;
                const u32 i = static_cast<u32>(at);
                const f32 half = lerp(m.browHalf[i], m.browHalf[i + 1], at - static_cast<f32>(i)) * 1.35f, off = f.y - middle;
                const f32 ends = smoothstep(-0.02f, 0.05f, t) * smoothstep(1.06f, 0.98f, t);
                f32 a = 0.0f;
                if (k.brows == 1) a = smoothstep(half * 1.25f, half * 0.55f, abs(off)) * ends * 0.85f;
                else if (k.brows == 2) { // a clean shape with a point
                    const f32 w = half * 1.15f * (t < 0.62f ? 1.0f : 1.0f - 0.9f * (t - 0.62f) / 0.50f);
                    a = smoothstep(w + soft * 0.8f, w - soft * 0.4f, abs(off - 0.0012f * smoothstep(0.35f, 0.62f, t) * smoothstep(1.0f, 0.62f, t))) * smoothstep(-0.03f, 0.0f, t) * smoothstep(1.14f, 1.08f, t);
                } else if (k.brows == 3) { // single hairs that stand up
                    const f32 beat = (f.x * 700.0f - off * 520.0f * (0.4f + t)), hair = abs(beat * 0.5f - floor(beat * 0.5f) - 0.5f);
                    a = smoothstep(half * 1.9f, half * 1.2f, abs(off)) * ends * smoothstep(0.34f, 0.16f, hair);
                } else if (k.brows == 4) a = smoothstep(half * 1.5f, half * 0.8f, abs(off)) * ends * 0.92f;
                else a = smoothstep(half * 1.2f, half * 0.6f, abs(off)) * ends * 0.70f;
                const Vec3 color = k.brows == 4 ? blend(tone * 1.15f, Vec3{0.86f, 0.74f, 0.52f}, 0.35f) : brows;
                canvas.lay(q.at, color, a * k.browsMuch * f.front);
                if (k.brows == 5) { // gems above the brow
                    for (u32 g = 0; g < 5; ++g) {
                        const f32 at_ = 0.10f + 0.20f * static_cast<f32>(g), gx = lerp(first, last, at_), size = 0.0013f + 0.0005f * (g == 2 ? 1.0f : 0.0f);
                        const Vec2 d{f.x - gx, f.y - heightAt(m.brow, gx) - half * 1.0f - 0.0034f};
                        const f32 r = length(d) / size;
                        if (r > 1.3f) continue;
                        const f32 in = 1.0f - smoothstep(0.80f, 1.10f, r), facet = d.x - d.y > 0.0f ? 0.55f : 1.0f;
                        canvas.lay(q.at, blend(brows, Vec3{0.75f, 0.88f, 1.0f}, 0.78f) * facet, in * k.browsMuch), canvas.lay(q.at, Vec3{1, 1, 1}, (1.0f - smoothstep(0.15f, 0.4f, length(d + Vec2{0.0003f, -0.0004f}) / size)) * k.browsMuch), canvas.rough(q.at, -1.0f, in), canvas.rise(q.at, saturate(1.0f - r * r) * 0.0010f);
                    }
                }
            }
        }
    });
}

} // namespace nt::packs::models::skin
