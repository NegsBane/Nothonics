#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Curves.h>
#include <Nothonics/Math/Distributions.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Packing.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

// --- Half floats ---------------------------------------------------------------------------------

NT_TEST(Half, KnownValues) {
    NT_EXPECT_EQ(floatToHalf(1.0f), 0x3C00u);
    NT_EXPECT_EQ(floatToHalf(-2.0f), 0xC000u);
    NT_EXPECT_EQ(floatToHalf(0.0f), 0x0000u);
    NT_EXPECT_EQ(floatToHalf(-0.0f), 0x8000u);
    NT_EXPECT_EQ(floatToHalf(65504.0f), 0x7BFFu);        // largest finite half
    NT_EXPECT_EQ(floatToHalf(65519.0f), 0x7BFFu);        // rounds down to it
    NT_EXPECT_EQ(floatToHalf(65520.0f), 0x7C00u);        // rounds up to infinity
    NT_EXPECT_EQ(floatToHalf(0.1f), 0x2E66u);
    NT_EXPECT_EQ(floatToHalf(0x1p-24f), 0x0001u);        // smallest subnormal
    NT_EXPECT_EQ(floatToHalf(0x1p-25f), 0x0000u);        // tie rounds to even (zero)
    NT_EXPECT_EQ(floatToHalf(0x1.8p-24f), 0x0002u);      // tie rounds to even (two)
    NT_EXPECT_EQ(floatToHalf(0x1p-14f), 0x0400u);        // smallest normal
    NT_EXPECT_EQ(floatToHalf(1.0f + 0x1p-11f), 0x3C00u); // tie to even mantissa
    NT_EXPECT_EQ(floatToHalf(1.0f + 0x3p-11f), 0x3C02u);
    NT_EXPECT_EQ(floatToHalf(1e10f), 0x7C00u);
    NT_EXPECT_EQ(floatToHalf(-1e10f), 0xFC00u);
    NT_EXPECT_EQ(halfToFloat(0x3555), 0.333251953125f);
    NT_EXPECT_EQ(halfToFloat(0x0001), 0x1p-24f);
    NT_EXPECT_EQ(halfToFloat(0x7BFF), 65504.0f);
    volatile f32 zero = 0.0f;
    NT_EXPECT_EQ(floatToHalf(zero / zero) & 0x7E00u, 0x7E00u); // NaN stays a (quiet) NaN
    NT_EXPECT(isNan(halfToFloat(0x7E00)));
    NT_EXPECT(isInfinite(halfToFloat(0x7C00)));
    NT_EXPECT_EQ(static_cast<f32>(Half(1.5f)), 1.5f);
}

NT_TEST(Half, ExhaustiveRoundTrip) {
    // Every half value converts to float and back unchanged (NaNs stay NaN).
    for (u32 bits = 0; bits <= 0xFFFF; ++bits) {
        const u16 h = static_cast<u16>(bits);
        const f32 f = halfToFloat(h);
        const bool nan = (h & 0x7C00) == 0x7C00 && (h & 0x03FF) != 0;
        if (nan) {
            NT_EXPECT(isNan(f));
        } else if (!NT_EXPECT_EQ(floatToHalf(f), h)) {
            return;
        }
    }
}

NT_TEST(Half, RoundsToNearest) {
    // Midpoints between consecutive halves round to the one with an even mantissa; points just
    // off a midpoint round to the nearer neighbour.
    for (u32 bits = 0; bits < 0x7BFF; ++bits) {
        const f32 lo = halfToFloat(static_cast<u16>(bits));
        const f32 hi = halfToFloat(static_cast<u16>(bits + 1));
        const f32 mid = lo + (hi - lo) * 0.5f;
        const u16 expected = static_cast<u16>((bits & 1) == 0 ? bits : bits + 1);
        if (!NT_EXPECT_EQ(floatToHalf(mid), expected)) {
            return;
        }
        NT_EXPECT_EQ(floatToHalf(bitCast<f32>(bitCast<u32>(mid) - 1)), bits);
        NT_EXPECT_EQ(floatToHalf(bitCast<f32>(bitCast<u32>(mid) + 1)), bits + 1);
    }
}

NT_TEST(Half, BulkMatchesScalar) {
    Random rng(21);
    f32 source[67];
    u16 halves[67];
    f32 back[67];
    for (f32& v : source) {
        v = rng.nextFloat(-70000.0f, 70000.0f) * (rng.nextBool() ? 1.0f : 1e-6f);
    }
    floatToHalf(source, halves, 67);
    halfToFloat(halves, back, 67);
    for (u32 i = 0; i < 67; ++i) {
        NT_EXPECT_EQ(halves[i], floatToHalf(source[i]));
        NT_EXPECT_EQ(bitCast<u32>(back[i]), bitCast<u32>(halfToFloat(halves[i])));
    }
}

// --- Packing -------------------------------------------------------------------------------------

NT_TEST(Packing, NormalizedIntegers) {
    NT_EXPECT_EQ(packUnorm4x8({1.0f, 0.0f, 0.5f, 2.0f}), 0xFF8000FFu);
    NT_EXPECT_EQ(packSnorm4x8({-1.0f, 1.0f, 0.0f, -2.0f}), 0x81007F81u);
    const Vec4 u = unpackUnorm4x8(0xFF8000FFu);
    NT_EXPECT_EQ(u.x, 1.0f);
    NT_EXPECT_NEAR(u.z, 128.0 / 255.0, 1e-7);
    const Vec4 s = unpackSnorm4x8(0x81007F81u);
    NT_EXPECT_EQ(s.x, -1.0f);
    NT_EXPECT_EQ(s.y, 1.0f);
    NT_EXPECT_EQ(unpackSnorm4x8(0x80u).x, -1.0f); // -128 clamps to -1

    Random rng(22);
    for (int i = 0; i < 1000; ++i) {
        const Vec2 v{rng.nextFloat(-1, 1), rng.nextFloat(-1, 1)};
        const Vec2 snorm = unpackSnorm2x16(packSnorm2x16(v));
        NT_EXPECT(abs(snorm.x - v.x) <= 0.5f / 32767.0f + 1e-7f);
        const Vec2 unorm = unpackUnorm2x16(packUnorm2x16(v * 0.5f + Vec2{0.5f}));
        NT_EXPECT(abs(unorm.y - (v.y * 0.5f + 0.5f)) <= 0.5f / 65535.0f + 1e-7f);
        const Vec2 half = unpackHalf2x16(packHalf2x16(v));
        NT_EXPECT(abs(half.x - v.x) <= 0x1p-11f);
        const Vec4 c{rng.nextFloat(), rng.nextFloat(), rng.nextFloat(), 1.0f};
        const Vec4 c10 = unpackUnorm1010102(packUnorm1010102(c));
        NT_EXPECT(abs(c10.x - c.x) <= 0.5f / 1023.0f + 1e-7f);
        NT_EXPECT_EQ(c10.w, 1.0f);
    }
}

NT_TEST(Packing, OctahedralNormals) {
    Random rng(23);
    f32 worst16 = 0.0f;
    f32 worst32 = 0.0f;
    for (int i = 0; i < 20000; ++i) {
        const Vec3 n = uniformOnSphere(rng);
        const Vec3 exact = decodeOctahedral(encodeOctahedral(n));
        NT_EXPECT(length(exact - n) < 1e-5f);
        const Vec3 n16 = unpackOctahedral16(packOctahedral16(n));
        const Vec3 n32 = unpackOctahedral32(packOctahedral32(n));
        NT_EXPECT_NEAR(length(n16), 1.0, 1e-5);
        worst16 = max(worst16, length(cross(n, n16))); // sine of the angular error
        worst32 = max(worst32, length(cross(n, n32)));
    }
    NT_EXPECT(worst16 < sin(1.5f * kDegreesToRadians));
    NT_EXPECT(worst32 < sin(0.01f * kDegreesToRadians));
    // The axes and the octahedron's folded corners survive exactly.
    NT_EXPECT(unpackOctahedral32(packOctahedral32({0, 0, -1})) == (Vec3{0, 0, -1}));
    NT_EXPECT(unpackOctahedral32(packOctahedral32({0, 1, 0})) == (Vec3{0, 1, 0}));
}

// --- Color ---------------------------------------------------------------------------------------

NT_TEST(Color, Hsv) {
    const auto near = [](Vec3 a, Vec3 b) { return length(a - b) < 1e-5f; };
    NT_EXPECT(near(hsvToRgb({0, 1, 1}), {1, 0, 0}));
    NT_EXPECT(near(hsvToRgb({120, 1, 1}), {0, 1, 0}));
    NT_EXPECT(near(hsvToRgb({240, 1, 1}), {0, 0, 1}));
    NT_EXPECT(near(hsvToRgb({60, 1, 1}), {1, 1, 0}));
    NT_EXPECT(near(hsvToRgb({-60, 1, 1}), {1, 0, 1})); // hue wraps
    NT_EXPECT(near(hsvToRgb({200, 0, 0.5f}), {0.5f, 0.5f, 0.5f}));
    NT_EXPECT(near(rgbToHsv({1, 0.5f, 0}), {30, 1, 1}));
    NT_EXPECT(near(rgbToHsv({0.2f, 0.2f, 0.2f}), {0, 0, 0.2f}));
    Random rng(24);
    for (int i = 0; i < 1000; ++i) {
        const Vec3 rgb{rng.nextFloat(), rng.nextFloat(), rng.nextFloat()};
        NT_EXPECT(near(hsvToRgb(rgbToHsv(rgb)), rgb));
    }
    const LinearColor orange = colorFromHex(0xFF8000);
    NT_EXPECT_EQ(orange.r, 1.0f);
    NT_EXPECT_NEAR(orange.g, srgbToLinear(128.0f / 255.0f), 1e-7);
    NT_EXPECT_EQ(orange.b, 0.0f);
    NT_EXPECT_NEAR(colorFromHexAlpha(0x00000080).a, 128.0 / 255.0, 1e-7);
    NT_EXPECT_NEAR(luminance(LinearColor{1, 1, 1, 1}), 1.0, 1e-6);
    NT_EXPECT_NEAR(colorFromHsv(0, 1, 1).r, 1.0, 1e-6);
}

// --- Noise ---------------------------------------------------------------------------------------

NT_TEST(Noise, DeterministicAndSeeded) {
    const Noise a(1234);
    const Noise b(1234);
    const Noise c(999);
    u32 differences = 0;
    for (int i = 0; i < 100; ++i) {
        const Vec3 p{i * 0.37f, i * 0.11f - 3.0f, i * 0.53f + 7.0f};
        NT_EXPECT_EQ(a.perlin(p), b.perlin(p));
        NT_EXPECT_EQ(a.simplex(p), b.simplex(p));
        NT_EXPECT_EQ(a.worley(p).f1, b.worley(p).f1);
        differences += a.simplex(p) != c.simplex(p) ? 1u : 0u;
    }
    NT_EXPECT(differences > 90);
    // Gradient noise is zero on the integer lattice.
    NT_EXPECT_EQ(a.perlin(Vec3{3, -4, 5}), 0.0f);
    NT_EXPECT_EQ(a.perlin(Vec2{-7, 2}), 0.0f);
}

NT_TEST(Noise, RangeAndContinuity) {
    const Noise noise(42);
    Random rng(25);
    f32 extremes[4] = {};
    f32 worstStep[4] = {};
    for (int i = 0; i < 200000; ++i) {
        const Vec3 p{rng.nextFloat(-100, 100), rng.nextFloat(-100, 100), rng.nextFloat(-100, 100)};
        const Vec3 q = p + Vec3{1e-3f, -1e-3f, 1e-3f};
        const f32 values[4] = {noise.perlin(p.xy()), noise.perlin(p), noise.simplex(p.xy()), noise.simplex(p)};
        const f32 nearby[4] = {noise.perlin(q.xy()), noise.perlin(q), noise.simplex(q.xy()), noise.simplex(q)};
        for (u32 k = 0; k < 4; ++k) {
            extremes[k] = max(extremes[k], abs(values[k]));
            worstStep[k] = max(worstStep[k], abs(values[k] - nearby[k]));
        }
    }
    for (u32 k = 0; k < 4; ++k) {
        NT_EXPECT(extremes[k] <= 1.0f); // within [-1, 1]...
        NT_EXPECT(extremes[k] > 0.6f);  // ...and using most of it
        NT_EXPECT(worstStep[k] < 0.02f); // continuous: a tiny move gives a tiny change
    }
}

NT_TEST(Noise, Worley) {
    const Noise noise(7);
    Random rng(26);
    for (int i = 0; i < 10000; ++i) {
        const Vec3 p{rng.nextFloat(-50, 50), rng.nextFloat(-50, 50), rng.nextFloat(-50, 50)};
        const WorleyResult r3 = noise.worley(p);
        const WorleyResult r2 = noise.worley(p.xy());
        NT_EXPECT(r3.f1 >= 0.0f && r3.f1 <= r3.f2 && r3.f1 < 1.8f);
        NT_EXPECT(r2.f1 >= 0.0f && r2.f1 <= r2.f2 && r2.f1 < 1.5f);
    }
}

NT_TEST(Noise, Fractals) {
    const Noise noise(3);
    const auto simplex = [&](Vec2 p) { return noise.simplex(p); };
    const FractalSettings settings{6, 0.05f, 2.0f, 0.5f};
    Random rng(27);
    for (int i = 0; i < 2000; ++i) {
        const Vec2 p{rng.nextFloat(-500, 500), rng.nextFloat(-500, 500)};
        const f32 f = fbm(p, settings, simplex);
        const f32 r = ridged(p, settings, simplex);
        const f32 t = turbulence(p, settings, simplex);
        NT_EXPECT(f >= -1.0f && f <= 1.0f);
        NT_EXPECT(r >= 0.0f && r <= 1.0f);
        NT_EXPECT(t >= 0.0f && t <= 1.0f);
    }
    // One octave of fBm is the noise itself at the base frequency.
    const FractalSettings one{1, 0.5f, 2.0f, 0.5f};
    NT_EXPECT_EQ(fbm(Vec2{3.3f, 1.7f}, one, simplex), noise.simplex(Vec2{1.65f, 0.85f}));
}

// --- Curves --------------------------------------------------------------------------------------

NT_TEST(Curves, BezierAndHermite) {
    const Vec2 p0{0, 0}, p1{1, 2}, p2{3, 2}, p3{4, 0};
    NT_EXPECT(bezierCubic(p0, p1, p2, p3, 0.0f) == p0);
    NT_EXPECT(bezierCubic(p0, p1, p2, p3, 1.0f) == p3);
    NT_EXPECT(length(bezierCubic(p0, p1, p2, p3, 0.5f) - Vec2{2.0f, 1.5f}) < 1e-6f);
    NT_EXPECT(length(bezierCubicDerivative(p0, p1, p2, p3, 0.0f) - (p1 - p0) * 3.0f) < 1e-6f);
    NT_EXPECT_NEAR(bezierQuadratic(0.0f, 1.0f, 0.0f, 0.5f), 0.5, 1e-7);

    // Derivatives match finite differences.
    for (int i = 1; i < 10; ++i) {
        const f32 t = i * 0.1f;
        const f32 h = 1e-3f;
        const Vec2 numeric = (bezierCubic(p0, p1, p2, p3, t + h) - bezierCubic(p0, p1, p2, p3, t - h)) / (2.0f * h);
        NT_EXPECT(length(numeric - bezierCubicDerivative(p0, p1, p2, p3, t)) < 2e-2f);
        const Vec2 numeric2 = (bezierCubicDerivative(p0, p1, p2, p3, t + h) - bezierCubicDerivative(p0, p1, p2, p3, t - h)) / (2.0f * h);
        NT_EXPECT(length(numeric2 - bezierCubicSecondDerivative(p0, p1, p2, p3, t)) < 5e-2f);
        const f32 hermiteNumeric = (hermite(0.0f, 1.0f, 2.0f, -1.0f, t + h) - hermite(0.0f, 1.0f, 2.0f, -1.0f, t - h)) / (2.0f * h);
        NT_EXPECT_NEAR(hermiteNumeric, hermiteDerivative(0.0f, 1.0f, 2.0f, -1.0f, t), 1e-2);
    }

    // Splitting gives two curves that trace the original halves.
    Vec2 left[4], right[4];
    bezierCubicSplit(p0, p1, p2, p3, 0.3f, left, right);
    NT_EXPECT(length(bezierCubic(left[0], left[1], left[2], left[3], 0.5f) - bezierCubic(p0, p1, p2, p3, 0.15f)) < 1e-5f);
    NT_EXPECT(length(bezierCubic(right[0], right[1], right[2], right[3], 0.5f) - bezierCubic(p0, p1, p2, p3, 0.65f)) < 1e-5f);

    NT_EXPECT_EQ(hermite(1.0f, 5.0f, 3.0f, 7.0f, 0.0f), 1.0f);
    NT_EXPECT_EQ(hermite(1.0f, 5.0f, 3.0f, 7.0f, 1.0f), 3.0f);
    NT_EXPECT_EQ(hermiteDerivative(1.0f, 5.0f, 3.0f, 7.0f, 0.0f), 5.0f);
    NT_EXPECT_EQ(hermiteDerivative(1.0f, 5.0f, 3.0f, 7.0f, 1.0f), 7.0f);
}

NT_TEST(Curves, CatmullRom) {
    const Vec3 p0{0, 0, 0}, p1{1, 0, 0}, p2{1, 1, 0}, p3{5, 1, 0};
    NT_EXPECT(length(catmullRom(p0, p1, p2, p3, 0.0f) - p1) < 1e-6f);
    NT_EXPECT(length(catmullRom(p0, p1, p2, p3, 1.0f) - p2) < 1e-6f);
    NT_EXPECT(length(catmullRomDerivative(p0, p1, p2, p3, 0.0f) - (p2 - p0) * 0.5f) < 1e-6f);
    NT_EXPECT(length(catmullRomCentripetal(p0, p1, p2, p3, 0.0f) - p1) < 1e-5f);
    NT_EXPECT(length(catmullRomCentripetal(p0, p1, p2, p3, 1.0f) - p2) < 1e-5f);
    // alpha = 0 is the uniform curve.
    for (int i = 0; i <= 10; ++i) {
        const f32 t = i * 0.1f;
        NT_EXPECT(length(catmullRomCentripetal(p0, p1, p2, p3, t, 0.0f) - catmullRom(p0, p1, p2, p3, t)) < 1e-5f);
    }
    NT_EXPECT_NEAR(catmullRom(0.0f, 1.0f, 2.0f, 3.0f, 0.5f), 1.5, 1e-6); // evenly spaced: linear
}

// --- Distributions -------------------------------------------------------------------------------

NT_TEST(Distributions, ShapesAndMoments) {
    Random rng(28);
    constexpr int kSamples = 100000;
    f64 cosineZ = 0.0, uniformZ = 0.0, normalSum = 0.0, normalSquares = 0.0, exponentialSum = 0.0;
    const Vec3 a{0, 0, 0}, b{2, 0, 0}, c{0, 3, 0};
    const Triangle triangle{a, b, c};
    for (int i = 0; i < kSamples; ++i) {
        NT_EXPECT_NEAR(length(uniformOnCircle(rng)), 1.0, 1e-6);
        NT_EXPECT(lengthSquared(uniformInDisk(rng)) <= 1.0f);
        NT_EXPECT_NEAR(length(uniformOnSphere(rng)), 1.0, 1e-5);
        NT_EXPECT(lengthSquared(uniformInSphere(rng)) <= 1.0f);
        const Vec3 h = uniformOnHemisphere(rng, {0, 0, 1});
        NT_EXPECT(h.z >= 0.0f);
        uniformZ += h.z;
        const Vec3 cosine = cosineHemisphere(rng, {0, 0, 1});
        NT_EXPECT(cosine.z >= 0.0f);
        cosineZ += cosine.z;
        const Vec3 cone = uniformInCone(rng, normalize(Vec3{1, 1, 0}), 0.2f);
        NT_EXPECT(dot(cone, normalize(Vec3{1, 1, 0})) >= cos(0.2f) - 1e-5f);
        const Vec3 bary = triangle.barycentric(uniformInTriangle(rng, a, b, c));
        NT_EXPECT(bary.x >= -1e-5f && bary.y >= -1e-5f && bary.z >= -1e-5f);
        const f32 n = normalDistribution(rng, 2.0f, 3.0f);
        normalSum += n;
        normalSquares += static_cast<f64>(n) * n;
        exponentialSum += exponentialDistribution(rng, 4.0f);
    }
    // Expected values: E[z] = 1/2 (uniform hemisphere), 2/3 (cosine-weighted); normal mean 2 and
    // variance 9; exponential mean 1/4.
    NT_EXPECT_NEAR(uniformZ / kSamples, 0.5, 0.01);
    NT_EXPECT_NEAR(cosineZ / kSamples, 2.0 / 3.0, 0.01);
    const f64 mean = normalSum / kSamples;
    NT_EXPECT_NEAR(mean, 2.0, 0.05);
    NT_EXPECT_NEAR(normalSquares / kSamples - mean * mean, 9.0, 0.2);
    NT_EXPECT_NEAR(exponentialSum / kSamples, 0.25, 0.005);
}
