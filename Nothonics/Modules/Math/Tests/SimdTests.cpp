#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Simd.h>
#include <Nothonics/Math/WideMath.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

// Every operation runs through the native backend (nt::simd) and the scalar reference
// (nt::simdscalar) on the same inputs; the results must agree bit for bit, except fused
// multiply-add and horizontal sums, whose rounding may differ.
namespace {

constexpr u32 kFloatResults = 19;
constexpr u32 kIntResults = 13;
constexpr u32 kMaskResults = 14;

struct Inputs {
    f32 a[4], b[4], c[4];
    i32 ia[4], ib[4];
};

struct Results {
    f32 f[kFloatResults][4];
    i32 i[kIntResults][4];
    u32 masks[kMaskResults];
    f32 madd[4];
    f32 dot;
    f32 sum;
};

template <typename F4, typename I4>
Results compute(const Inputs& in) {
    const F4 a = F4::loadUnaligned(in.a);
    const F4 b = F4::loadUnaligned(in.b);
    const F4 c = F4::loadUnaligned(in.c);
    const I4 ia = I4::set(in.ia[0], in.ia[1], in.ia[2], in.ia[3]);
    const I4 ib = I4::set(in.ib[0], in.ib[1], in.ib[2], in.ib[3]);

    const F4 floats[kFloatResults] = {a + b,
                                      a - b,
                                      a * b,
                                      a / b,
                                      -a,
                                      min(a, b),
                                      max(a, b),
                                      abs(a),
                                      sqrt(abs(a)),
                                      floor(a),
                                      ceil(a),
                                      roundEven(a),
                                      select(cmpLt(a, b), a, b),
                                      shuffle<3, 2, 1, 0>(a),
                                      shuffle<0, 0, 2, 2>(b),
                                      convertToFloat(ia),
                                      bitcastToFloat(bitcastToInt(a)),
                                      F4::splat(in.c[1]) * c,
                                      F4::set(in.a[3], in.b[2], in.c[1], 1.5f) + F4::zero()};
    const I4 ints[kIntResults] = {ia + ib,
                                  ia - ib,
                                  ia * ib,
                                  ia & ib,
                                  ia | ib,
                                  ia ^ ib,
                                  min(ia, ib),
                                  max(ia, ib),
                                  shiftLeft<3>(ia),
                                  shiftRightArithmetic<2>(ia),
                                  shiftRightLogical<2>(ia),
                                  convertToInt(a),
                                  select(cmpLt(ia, ib), ia, ib)};

    Results r{};
    for (u32 k = 0; k < kFloatResults; ++k) {
        floats[k].storeUnaligned(r.f[k]);
    }
    for (u32 k = 0; k < kIntResults; ++k) {
        for (u32 lane = 0; lane < 4; ++lane) {
            r.i[k][lane] = ints[k].get(lane);
        }
    }
    const u32 masks[kMaskResults] = {bitmask(cmpEq(a, b)),
                                     bitmask(cmpLt(a, b)),
                                     bitmask(cmpLe(a, b)),
                                     bitmask(cmpGt(a, b)),
                                     bitmask(cmpGe(a, b)),
                                     bitmask(cmpLt(a, b) & cmpLe(a, c)),
                                     bitmask(cmpLt(a, b) | cmpEq(a, c)),
                                     bitmask(~cmpLt(a, b)),
                                     any(cmpGt(a, b)) ? 1u : 0u,
                                     all(cmpGt(a, b)) ? 1u : 0u,
                                     bitmask(cmpEq(ia, ib)),
                                     bitmask(cmpLt(ia, ib)),
                                     bitmask(cmpGt(ia, ib)),
                                     all(cmpLe(ia, ia)) ? 1u : 0u};
    for (u32 k = 0; k < kMaskResults; ++k) {
        r.masks[k] = masks[k];
    }
    madd(a, b, c).storeUnaligned(r.madd);
    r.dot = dot(a, b);
    r.sum = sum(a);
    return r;
}

Inputs randomInputs(Random& rng) {
    Inputs in{};
    for (u32 lane = 0; lane < 4; ++lane) {
        in.a[lane] = rng.nextFloat(-100.0f, 100.0f);
        in.b[lane] = rng.nextFloat(-100.0f, 100.0f);
        in.c[lane] = rng.nextFloat(-100.0f, 100.0f);
        in.ia[lane] = static_cast<i32>(rng.nextU32());
        in.ib[lane] = static_cast<i32>(rng.nextU32());
    }
    // Exercise equal lanes, exact halves (roundEven ties) and small ints.
    in.b[1] = in.a[1];
    in.a[2] = 2.5f;
    in.c[0] = in.a[0];
    in.ib[3] = in.ia[3];
    in.ia[0] = rng.nextInt(-1000, 1000);
    return in;
}

} // namespace

NT_TEST(Simd, NativeMatchesScalar4) {
    Random rng(42);
    for (int round = 0; round < 500; ++round) {
        const Inputs in = randomInputs(rng);
        const Results native = compute<simd::f32x4, simd::i32x4>(in);
        const Results reference = compute<simdscalar::f32x4, simdscalar::i32x4>(in);
        for (u32 k = 0; k < kFloatResults; ++k) {
            for (u32 lane = 0; lane < 4; ++lane) {
                if (!NT_EXPECT_EQ(bitCast<u32>(native.f[k][lane]), bitCast<u32>(reference.f[k][lane]))) {
                    return;
                }
            }
        }
        for (u32 k = 0; k < kIntResults; ++k) {
            for (u32 lane = 0; lane < 4; ++lane) {
                if (!NT_EXPECT_EQ(native.i[k][lane], reference.i[k][lane])) {
                    return;
                }
            }
        }
        for (u32 k = 0; k < kMaskResults; ++k) {
            if (!NT_EXPECT_EQ(native.masks[k], reference.masks[k])) {
                return;
            }
        }
        for (u32 lane = 0; lane < 4; ++lane) {
            NT_EXPECT_NEAR(native.madd[lane], reference.madd[lane], 4e-3);
        }
        NT_EXPECT_NEAR(native.dot, reference.dot, 5e-2);
        NT_EXPECT_NEAR(native.sum, reference.sum, 1e-3);
    }
}

NT_TEST(Simd, ScalarReferenceValues) {
    using namespace nt::simdscalar;
    const f32x4 a = f32x4::set(1.0f, -2.0f, 2.5f, 3.5f);
    const f32x4 b = f32x4::set(4.0f, -2.0f, 0.5f, -1.0f);
    NT_EXPECT_EQ((a + b).get(0), 5.0f);
    NT_EXPECT_EQ(roundEven(a).get(2), 2.0f);
    NT_EXPECT_EQ(roundEven(a).get(3), 4.0f);
    NT_EXPECT_EQ(bitmask(cmpEq(a, b)), 0x2u);
    NT_EXPECT_EQ(bitmask(cmpGt(a, b)), 0xCu);
    NT_EXPECT_EQ((shuffle<3, 2, 1, 0>(a).get(0)), 3.5f);
    NT_EXPECT_EQ(dot(a, b), 4.0f + 4.0f + 1.25f - 3.5f);
    NT_EXPECT_EQ(shiftRightArithmetic<1>(i32x4::splat(-4)).get(0), -2);
    NT_EXPECT_EQ(shiftRightLogical<28>(i32x4::splat(-1)).get(0), 15);
    NT_EXPECT_EQ(convertToInt(f32x4::splat(-2.7f)).get(0), -2);
}

NT_TEST(Simd, NativeMatchesScalar8) {
    Random rng(7);
    for (int round = 0; round < 200; ++round) {
        f32 a[8], b[8], c[8];
        for (u32 i = 0; i < 8; ++i) {
            a[i] = rng.nextFloat(-50.0f, 50.0f);
            b[i] = rng.nextFloat(-50.0f, 50.0f);
            c[i] = rng.nextFloat(-50.0f, 50.0f);
        }
        b[5] = a[5];

        const auto run = [&](auto tag, f32 (&out)[10][8], u32 (&masks)[4], f32& total) {
            using F8 = decltype(tag);
            const F8 va = F8::loadUnaligned(a);
            const F8 vb = F8::loadUnaligned(b);
            const F8 vc = F8::loadUnaligned(c);
            const F8 results[10] = {va + vb,     va - vb,     va * vb,         va / vb,     min(va, vb),
                                    max(va, vb), sqrt(abs(va)), floor(va),     ceil(va),    select(cmpLt(va, vb), va, vc)};
            for (u32 k = 0; k < 10; ++k) {
                results[k].storeUnaligned(out[k]);
            }
            masks[0] = bitmask(cmpLt(va, vb));
            masks[1] = bitmask(cmpEq(va, vb) | cmpGt(va, vc));
            masks[2] = any(cmpGe(va, vb)) ? 1u : 0u;
            masks[3] = all(cmpLe(va, va)) ? 1u : 0u;
            total = sum(va);
        };

        f32 native[10][8], reference[10][8];
        u32 nativeMasks[4], referenceMasks[4];
        f32 nativeSum, referenceSum;
        run(simd::f32x8{}, native, nativeMasks, nativeSum);
        run(simdscalar::f32x8{}, reference, referenceMasks, referenceSum);
        for (u32 k = 0; k < 10; ++k) {
            for (u32 i = 0; i < 8; ++i) {
                if (!NT_EXPECT_EQ(bitCast<u32>(native[k][i]), bitCast<u32>(reference[k][i]))) {
                    return;
                }
            }
        }
        for (u32 k = 0; k < 4; ++k) {
            NT_EXPECT_EQ(nativeMasks[k], referenceMasks[k]);
        }
        NT_EXPECT_NEAR(nativeSum, referenceSum, 1e-3);
    }
}

// --- Wide (SoA) math -----------------------------------------------------------------------------

template <typename F>
static void checkWideMath(test::Context& ntTestContext, Random& rng) {
    constexpr u32 kLanes = kWideLanes<F>;
    Vec3 as[kLanes], bs[kLanes];
    for (u32 i = 0; i < kLanes; ++i) {
        as[i] = {rng.nextFloat(-5, 5), rng.nextFloat(-5, 5), rng.nextFloat(-5, 5)};
        bs[i] = {rng.nextFloat(-5, 5), rng.nextFloat(-5, 5), rng.nextFloat(-5, 5)};
    }
    const Vec3Wide<F> a = Vec3Wide<F>::gather(as);
    const Vec3Wide<F> b = Vec3Wide<F>::gather(bs);
    const F d = dot(a, b);
    const Vec3Wide<F> c = cross(a, b);
    const Vec3Wide<F> n = normalize(a);
    const Vec3Wide<F> l = lerp(a, b, F::splat(0.25f));

    Mat3x4 m = Mat3x4::fromMat3(Mat3::rotationAxisAngle(normalize(Vec3{1, 2, 3}), 0.7f) * 1.5f, {1, -2, 3});
    const Vec3Wide<F> tp = transformPoint(m, a);
    const Vec3Wide<F> tv = transformVector(m, a);

    for (u32 i = 0; i < kLanes; ++i) {
        NT_EXPECT_NEAR(d.get(i), dot(as[i], bs[i]), 1e-4);
        NT_EXPECT_NEAR(length(c.lane(i) - cross(as[i], bs[i])), 0.0, 1e-4);
        NT_EXPECT_NEAR(length(n.lane(i) - normalize(as[i])), 0.0, 1e-6);
        NT_EXPECT_NEAR(length(l.lane(i) - lerp(as[i], bs[i], 0.25f)), 0.0, 1e-5);
        NT_EXPECT_NEAR(length(tp.lane(i) - m.transformPoint(as[i])), 0.0, 1e-4);
        NT_EXPECT_NEAR(length(tv.lane(i) - m.transformVector(as[i])), 0.0, 1e-4);
    }

    // One ray against a batch of spheres agrees with the scalar raycast.
    const Ray ray{{0, 0, 10}, normalize(Vec3{rng.nextFloat(-0.3f, 0.3f), rng.nextFloat(-0.3f, 0.3f), -1})};
    Vec3 centers[kLanes];
    f32 radii[kLanes];
    for (u32 i = 0; i < kLanes; ++i) {
        centers[i] = {rng.nextFloat(-3, 3), rng.nextFloat(-3, 3), rng.nextFloat(-12, 12)};
        radii[i] = rng.nextFloat(0.2f, 2.0f);
    }
    F t;
    const auto hits = intersectRaySpheres(ray.origin, ray.direction, Vec3Wide<F>::gather(centers), F::loadUnaligned(radii), t);
    const u32 hitBits = bitmask(hits);
    for (u32 i = 0; i < kLanes; ++i) {
        f32 expected = 0.0f;
        const bool expectedHit = raycast(ray, Sphere{centers[i], radii[i]}, expected);
        NT_EXPECT_EQ(((hitBits >> i) & 1u) != 0, expectedHit);
        if (expectedHit) {
            NT_EXPECT_NEAR(t.get(i), expected, 1e-4);
        }
    }

    const u32 inside = bitmask(pointsInBox(a, Vec3{-2.0f}, Vec3{3.0f}));
    for (u32 i = 0; i < kLanes; ++i) {
        const bool expected = Aabb{Vec3{-2.0f}, Vec3{3.0f}}.contains(as[i]);
        NT_EXPECT_EQ(((inside >> i) & 1u) != 0, expected);
    }
}

NT_TEST(WideMath, MatchesScalar) {
    Random rng(99);
    for (int round = 0; round < 100; ++round) {
        checkWideMath<simd::f32x4>(ntTestContext, rng);
        checkWideMath<simd::f32x8>(ntTestContext, rng);
    }
    const Vec3x4 zero = normalize(Vec3x4::zero());
    NT_EXPECT_EQ(zero.lane(2).x, 0.0f);
}
