#include <Nothonics/Math/IntVector.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {
// A zero the compiler cannot see through, for producing NaN and infinity at run time.
f32 zeroForTest() {
    volatile f32 zero = 0.0f;
    return zero;
}
} // namespace

// Reference values computed to 17 significant digits with arbitrary-precision arithmetic.
NT_TEST(Trig, KnownValues) {
    NT_EXPECT_NEAR(sin(1.0), 0.8414709848078965, 2e-16);
    NT_EXPECT_NEAR(cos(1.0), 0.54030230586813977, 2e-16);
    NT_EXPECT_NEAR(sin(0.5), 0.47942553860420301, 1e-16);
    NT_EXPECT_NEAR(tan(1.0), 1.5574077246549023, 4e-16);
    NT_EXPECT_NEAR(sin(100.0), -0.50636564110975879, 2e-16);
    NT_EXPECT_NEAR(cos(100.0), 0.86231887228768389, 2e-16);
    NT_EXPECT_NEAR(sin(1e6), -0.34999350217129294, 1e-15);
    NT_EXPECT_NEAR(sin(kPiF64), 1.2246467991473532e-16, 1e-31);
    NT_EXPECT_EQ(sin(0.0), 0.0);
    NT_EXPECT_EQ(cos(0.0), 1.0);
    NT_EXPECT_NEAR(sin(-1.0), -0.8414709848078965, 2e-16);

    NT_EXPECT_NEAR(atan(1.0), 0.78539816339744831, 2e-16);
    NT_EXPECT_NEAR(atan(0.5), 0.46364760900080612, 1e-16);
    NT_EXPECT_NEAR(atan(-10.0), -1.4711276743037347, 3e-16);
    NT_EXPECT_NEAR(asin(0.5), 0.52359877559829887, 2e-16);
    NT_EXPECT_NEAR(acos(0.5), 1.0471975511965976, 3e-16);
    NT_EXPECT_NEAR(asin(1.0), kHalfPiF64, 3e-16);
    NT_EXPECT_NEAR(acos(-1.0), kPiF64, 5e-16);
    NT_EXPECT_NEAR(atan2(1.0, -1.0), 2.3561944901923448, 5e-16);
    NT_EXPECT_NEAR(atan2(-1.0, -1.0), -2.3561944901923448, 5e-16);
    NT_EXPECT_NEAR(atan2(0.0, -1.0), kPiF64, 5e-16);
    NT_EXPECT_NEAR(atan2(1.0, 0.0), kHalfPiF64, 3e-16);
    NT_EXPECT_EQ(atan2(0.0, 1.0), 0.0);
}

NT_TEST(Trig, Identities) {
    f64 worstPythagoras = 0.0;
    f64 worstDouble = 0.0;
    for (int i = -2000; i <= 2000; ++i) {
        const f64 x = i * 0.0137 + i * i * 1e-4;
        f64 s, c;
        sinCos(x, s, c);
        NT_EXPECT_EQ(s, sin(x));
        NT_EXPECT_EQ(c, cos(x));
        worstPythagoras = max(worstPythagoras, abs(s * s + c * c - 1.0));
        worstDouble = max(worstDouble, abs(sin(2.0 * x) - 2.0 * s * c));
    }
    NT_EXPECT(worstPythagoras < 4e-16);
    NT_EXPECT(worstDouble < 2e-15);
}

NT_TEST(Trig, InverseRoundTrips) {
    for (int i = -1000; i <= 1000; ++i) {
        const f64 x = i * (kHalfPiF64 / 1001.0);
        // Inverses amplify the rounding of their argument by their derivative, 1/cos(x) for
        // asin(sin(x)) and 1/sin(y) for acos(cos(y)): scale the tolerance to match.
        NT_EXPECT_NEAR(asin(sin(x)), x, 1e-15 + 2.3e-16 / abs(cos(x)));
        NT_EXPECT_NEAR(atan(tan(x)), x, 1e-15);
        const f64 y = (i + 1000) * (kPiF64 / 2001.0) + 0.0005;
        NT_EXPECT_NEAR(acos(cos(y)), y, 1e-15 + 2.3e-16 / abs(sin(y)));
    }
    // atan2 recovers the angle of a point in every quadrant.
    for (int i = -180; i < 180; ++i) {
        const f64 angle = i * kPiF64 / 180.0 + 0.001;
        NT_EXPECT_NEAR(atan2(3.0 * sin(angle), 3.0 * cos(angle)), angle, 2e-15);
    }
}

NT_TEST(Trig, FloatWrappersAndHelpers) {
    f32 s, c;
    sinCos(0.25f, s, c);
    NT_EXPECT_NEAR(s, 0.24740395925452294, 1e-7);
    NT_EXPECT_NEAR(c, 0.96891242171064473, 1e-7);
    NT_EXPECT_NEAR(wrapAngle(2.5f * kPi), 0.5f * kPi, 1e-5);
    NT_EXPECT_NEAR(wrapAngle(3.0f * kPi), -kPi, 1e-5); // the range is [-pi, pi)
    NT_EXPECT_NEAR(wrapAngle(-0.5f), -0.5f, 1e-7);
    NT_EXPECT_NEAR(modulo(-1.0f, 3.0f), 2.0f, 1e-7);
    NT_EXPECT_NEAR(fract(-1.25f), 0.75f, 1e-7);
    NT_EXPECT_EQ(roundEven(2.5f), 2.0f);
    NT_EXPECT_EQ(roundEven(3.5f), 4.0f);
    NT_EXPECT_EQ(trunc(-2.7f), -2.0f);
    NT_EXPECT_NEAR(smoothstep(0.0f, 1.0f, 0.5f), 0.5f, 1e-7);
    NT_EXPECT_EQ(saturate(1.5f), 1.0f);
    NT_EXPECT_NEAR(remap(5.0f, 0.0f, 10.0f, 100.0f, 200.0f), 150.0f, 1e-5);
    NT_EXPECT(isNan(0.0f / zeroForTest()));
    NT_EXPECT(isInfinite(1.0f / zeroForTest()));
    NT_EXPECT(isFinite(1.0f));
}

NT_TEST(IntVector, Basics) {
    const Vec3i a{1, -2, 3};
    const Vec3i b{4, 5, -6};
    NT_EXPECT(a + b == (Vec3i{5, 3, -3}));
    NT_EXPECT(min(a, b) == (Vec3i{1, -2, -6}));
    NT_EXPECT(max(a, b) == (Vec3i{4, 5, 3}));
    NT_EXPECT_EQ(dot(a, b), 4 - 10 - 18);
    NT_EXPECT_EQ(a[2], 3);
    NT_EXPECT_EQ(manhattanDistance(a, b), 3 + 7 + 9);
    NT_EXPECT(floorToInt(Vec3{-0.5f, 1.5f, 2.0f}) == (Vec3i{-1, 1, 2}));
    NT_EXPECT(a.toFloat() == (Vec3{1, -2, 3}));
    const Vec2u u{7, 9};
    NT_EXPECT(u * 2u == (Vec2u{14, 18}));
}
