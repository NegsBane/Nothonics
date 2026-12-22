#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

NT_TEST(Scalar, Basics) {
    NT_EXPECT_EQ(min(3, 5), 3);
    NT_EXPECT_EQ(max(3, 5), 5);
    NT_EXPECT_EQ(clamp(7, 0, 5), 5);
    NT_EXPECT_EQ(clamp(-2, 0, 5), 0);
    NT_EXPECT_NEAR(lerp(2.0f, 4.0f, 0.25f), 2.5f, 1e-6);
    NT_EXPECT_NEAR(sqrt(2.0), 1.4142135623730951, 1e-15);
    NT_EXPECT_EQ(floor(-1.5), -2.0);
    NT_EXPECT_EQ(ceil(1.25f), 2.0f);
}

NT_TEST(Scalar, ExpAndLog) {
    NT_EXPECT_NEAR(exp(1.0), 2.718281828459045, 1e-15);
    NT_EXPECT_NEAR(exp(-1.0), 0.36787944117144233, 1e-16);
    NT_EXPECT_NEAR(exp(10.0) / 22026.465794806718, 1.0, 1e-15);
    NT_EXPECT_NEAR(exp(-20.0) / 2.061153622438558e-09, 1.0, 1e-15);
    NT_EXPECT_EQ(exp(0.0), 1.0);
    NT_EXPECT_NEAR(ln(2.0), 0.6931471805599453, 1e-16);
    NT_EXPECT_NEAR(ln(10.0), 2.302585092994046, 1e-15);
    NT_EXPECT_NEAR(ln(1e-300), -690.7755278982137, 1e-12);
    NT_EXPECT_EQ(ln(1.0), 0.0);
    NT_EXPECT_EQ(log2(1024.0), 10.0);
    NT_EXPECT_EQ(log2(0.125), -3.0);
    for (int i = -80; i <= 80; ++i) {
        const f64 x = i * 0.37;
        NT_EXPECT_NEAR(ln(exp(x)), x, 1e-13);
    }
}

NT_TEST(Scalar, Pow) {
    NT_EXPECT_EQ(pow(2.0, 10.0), 1024.0);
    NT_EXPECT_EQ(pow(-2.0, 3.0), -8.0);
    NT_EXPECT_NEAR(pow(10.0, -3.0), 0.001, 1e-18);
    NT_EXPECT_NEAR(pow(2.0, 0.5), 1.4142135623730951, 1e-15);
    NT_EXPECT_NEAR(pow(pow(3.0, 2.5), 0.4), 3.0, 1e-14);
    NT_EXPECT_NEAR(pow(0.5, 2.4), 0.18946457081379978, 1e-15);
    NT_EXPECT(__builtin_isnan(pow(-2.0, 0.5)));
    NT_EXPECT_EQ(pow(0.0, 2.5), 0.0);
}

NT_TEST(Vector, Arithmetic) {
    constexpr Vec3 a{1, 2, 3};
    constexpr Vec3 b{4, 5, 6};
    static_assert((a + b == Vec3{5, 7, 9}));
    static_assert(dot(a, b) == 32.0f);
    static_assert((cross(Vec3{1, 0, 0}, Vec3{0, 1, 0}) == Vec3{0, 0, 1}));
    NT_EXPECT(((b - a) == Vec3{3, 3, 3}));
    NT_EXPECT(((a * 2.0f) == Vec3{2, 4, 6}));
    NT_EXPECT(((2.0f * Vec2{1, 2}) == Vec2{2, 4}));
}

NT_TEST(Vector, LengthAndNormalize) {
    NT_EXPECT_NEAR(length(Vec3{3, 4, 0}), 5.0, 1e-6);
    const Vec3 n = normalize(Vec3{0, 0, 10});
    NT_EXPECT_NEAR(n.z, 1.0, 1e-6);
    NT_EXPECT(normalize(Vec3{}) == Vec3{});
    NT_EXPECT((clamp(Vec3{5, -5, 0.5f}, Vec3{0}, Vec3{1})) == (Vec3{1, 0, 0.5f}));
}

NT_TEST(Color, SrgbRoundTrip) {
    NT_EXPECT_NEAR(srgbToLinear(0.0f), 0.0, 1e-7);
    NT_EXPECT_NEAR(srgbToLinear(1.0f), 1.0, 1e-6);
    NT_EXPECT_NEAR(srgbToLinear(0.5f), 0.21404, 1e-4);
    for (int i = 0; i <= 255; i += 15) {
        const f32 c = static_cast<f32>(i) / 255.0f;
        NT_EXPECT_NEAR(linearToSrgb(srgbToLinear(c)), c, 1e-5);
    }
}
