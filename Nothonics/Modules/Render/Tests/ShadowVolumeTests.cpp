#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/ShadowVolume.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::render;

namespace {

void boxCorners(Vec3 lo, Vec3 hi, Vec3 out[8]) {
    for (u32 c = 0; c < 8; ++c) out[c] = Vec3{(c & 1) ? hi.x : lo.x, (c & 2) ? hi.y : lo.y, (c & 4) ? hi.z : lo.z};
}

// A piece of what a camera sees, looking along z.
void sliceCorners(f32 from, f32 to, f32 halfWidth, f32 halfHeight, Vec3 out[8]) {
    for (u32 c = 0; c < 8; ++c) {
        const f32 z = (c & 4) ? to : from;
        out[c] = Vec3{((c & 1) ? halfWidth : -halfWidth) * z, ((c & 2) ? halfHeight : -halfHeight) * z, z};
    }
}

// Whether the way from a point away from the light meets the box.
bool shadows(Vec3 point, Vec3 towardsLight, Vec3 lo, Vec3 hi) {
    f32 enter = 0.0f, leave = 1e30f;
    for (u32 i = 0; i < 3; ++i) {
        const f32 d = -towardsLight[i];
        if (abs(d) < 1e-9f) {
            if (point[i] < lo[i] || point[i] > hi[i]) return false;
            continue;
        }
        f32 a = (lo[i] - point[i]) / d, b = (hi[i] - point[i]) / d;
        if (a > b) swap(a, b);
        enter = max(enter, a), leave = min(leave, b);
    }
    return enter <= leave;
}

} // namespace

NT_TEST(ShadowVolume, KeepsWhatStandsInTheLight) {
    Vec3 corners[8];
    boxCorners({-1, -1, -1}, {1, 1, 1}, corners);
    const ShadowVolume above = shadowVolume(corners, {0, 1, 0});
    NT_EXPECT(above.mayCast({0, 0, 0}, 0.1f));     // in it
    NT_EXPECT(above.mayCast({0, 50, 0}, 0.1f));    // over it
    NT_EXPECT(!above.mayCast({0, -5, 0}, 0.1f));   // under it
    NT_EXPECT(!above.mayCast({3, 0, 0}, 0.1f));    // beside it
    NT_EXPECT(!above.mayCast({3, 50, 0}, 0.1f));   // beside what is over it
    NT_EXPECT(above.mayCast({1.05f, 4, 0}, 0.1f)); // reaches in
    NT_EXPECT(shadowVolume(corners, {0, 1, 0}, 2.5f).mayCast({3, 50, 0}, 0.1f)); // the margin

    const ShadowVolume slanted = shadowVolume(corners, normalize(Vec3{1, 1, 0}));
    NT_EXPECT(slanted.mayCast({5, 5, 0}, 0.1f));
    NT_EXPECT(!slanted.mayCast({5, 0, 0}, 0.1f));
    NT_EXPECT(!slanted.mayCast({-5, -5, 0}, 0.1f));
    NT_EXPECT(!slanted.mayCast({5, 5, 3}, 0.1f));
}

// For points, the volume is exactly what throws a shadow on the box.
NT_TEST(ShadowVolume, IsAsTightAsItCanBe) {
    Pcg32 random(7);
    const Vec3 lo{-2, -1, -3}, hi{4, 2, 1};
    Vec3 corners[8];
    boxCorners(lo, hi, corners);
    u32 inside = 0, outside = 0;
    for (u32 light = 0; light < 40; ++light) {
        const Vec3 towards = normalize(Vec3{random.nextFloat() * 2 - 1, random.nextFloat() * 2 - 1, random.nextFloat() * 2 - 1} + Vec3{0, 0.001f, 0});
        const ShadowVolume volume = shadowVolume(corners, towards);
        for (u32 i = 0; i < 500; ++i) {
            const Vec3 point{random.nextFloat() * 20 - 10, random.nextFloat() * 20 - 10, random.nextFloat() * 20 - 10};
            const bool wide = shadows(point, towards, lo - Vec3{0.02f}, hi + Vec3{0.02f}), narrow = shadows(point, towards, lo + Vec3{0.02f}, hi - Vec3{0.02f});
            inside += narrow, outside += !wide;
            if (narrow) NT_EXPECT(volume.mayCast(point, 0.0f));
            if (!wide) NT_EXPECT(!volume.mayCast(point, 0.0f));
        }
    }
    NT_EXPECT(inside > 500 && outside > 5000);
}

// The parts of a camera's picture that the cascades of the sun serve.
NT_TEST(ShadowVolume, HoldsAPieceOfAPicture) {
    Pcg32 random(11);
    Vec3 corners[8];
    sliceCorners(13.0f, 35.0f, 1.03f, 0.58f, corners);
    for (u32 light = 0; light < 60; ++light) {
        const Vec3 towards = normalize(Vec3{random.nextFloat() * 2 - 1, random.nextFloat() * 1.2f - 0.2f, random.nextFloat() * 2 - 1} + Vec3{0, 0.001f, 0});
        const ShadowVolume volume = shadowVolume(corners, towards);
        u32 planes = 0;
        for (const Vec4& p : volume.planes) planes += p.x != 0.0f || p.y != 0.0f || p.z != 0.0f;
        NT_EXPECT(planes >= 4);
        for (u32 i = 0; i < 300; ++i) {
            // Somewhere in the piece, and some way towards the light.
            const f32 u = random.nextFloat(), v = random.nextFloat(), w = random.nextFloat();
            Vec3 point{};
            for (u32 c = 0; c < 8; ++c) point += corners[c] * (((c & 1) ? u : 1 - u) * ((c & 2) ? v : 1 - v) * ((c & 4) ? w : 1 - w));
            NT_EXPECT(volume.mayCast(point + towards * (random.nextFloat() * 300.0f), 0.01f));
            NT_EXPECT(!volume.mayCast(point - towards * (200.0f + random.nextFloat() * 300.0f), 0.01f)); // behind it, seen from the light
        }
        // Far to the side of all of it: across the light, away from the middle.
        const Vec3 side = normalize(cross(towards, Vec3{0.3f, 0.2f, 0.9f}));
        NT_EXPECT(!volume.mayCast(Vec3{0, 0, 24} + side * 200.0f, 5.0f));
        NT_EXPECT(!volume.mayCast(Vec3{0, 0, 24} - side * 200.0f + towards * 100.0f, 5.0f));
    }
}
