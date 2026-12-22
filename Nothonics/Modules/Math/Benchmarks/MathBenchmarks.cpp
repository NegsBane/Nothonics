#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/WideMath.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using bench::doNotOptimize;

namespace {

constexpr u32 kBatch = 1024;

struct Data {
    Vec3 points[kBatch];
    f32 xs[kBatch], ys[kBatch], zs[kBatch];
    f32 floats[kBatch];
    u16 halves[kBatch];
    Aabb boxes[kBatch];
    Sphere spheres[kBatch];

    Data() {
        Random rng(1);
        for (u32 i = 0; i < kBatch; ++i) {
            points[i] = {rng.nextFloat(-10, 10), rng.nextFloat(-10, 10), rng.nextFloat(-10, 10)};
            xs[i] = points[i].x;
            ys[i] = points[i].y;
            zs[i] = points[i].z;
            floats[i] = rng.nextFloat(-1000, 1000);
            boxes[i] = Aabb::fromCenterExtents(points[i], Vec3{rng.nextFloat(0.1f, 2.0f)});
            spheres[i] = {points[i], rng.nextFloat(0.1f, 2.0f)};
        }
    }
};

const Data g_data;

const Data& data() { return g_data; }

} // namespace

NT_BENCHMARK(Scalar, SinCos) {
    f64 x = 0.1;
    f64 total = 0.0;
    while (state.keepRunning()) {
        f64 s, c;
        sinCos(x, s, c);
        total += s + c;
        x += 0.37;
    }
    doNotOptimize(total);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Scalar, Atan2) {
    f64 y = 0.3;
    f64 total = 0.0;
    while (state.keepRunning()) {
        total += atan2(y, 1.7 - y);
        y += 0.01;
    }
    doNotOptimize(total);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Matrix, Mat4Multiply) {
    Mat4 a = Mat4::fromMat3(Mat3::rotationY(0.01f), {0.1f, 0.2f, 0.3f});
    const Mat4 b = Mat4::fromMat3(Mat3::rotationX(0.02f), {0.3f, 0.2f, 0.1f});
    while (state.keepRunning()) {
        a = a * b;
        doNotOptimize(a);
    }
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Matrix, Mat4Inverse) {
    Mat4 m = Mat4::fromMat3(Mat3::rotationY(0.3f) * 1.5f, {1, 2, 3});
    while (state.keepRunning()) {
        m = inverse(m);
        doNotOptimize(m);
    }
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Matrix, TransformPoints) {
    const Data& d = data();
    const Mat3x4 m = Mat3x4::fromMat3(Mat3::rotationAxisAngle(normalize(Vec3{1, 2, 3}), 0.5f), {1, 2, 3});
    Vec3 out[kBatch];
    while (state.keepRunning()) {
        for (u32 i = 0; i < kBatch; ++i) {
            out[i] = m.transformPoint(d.points[i]);
        }
        doNotOptimize(out);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Matrix, TransformPointsWide8) {
    const Data& d = data();
    const Mat3x4 m = Mat3x4::fromMat3(Mat3::rotationAxisAngle(normalize(Vec3{1, 2, 3}), 0.5f), {1, 2, 3});
    alignas(32) f32 ox[kBatch], oy[kBatch], oz[kBatch];
    while (state.keepRunning()) {
        for (u32 i = 0; i < kBatch; i += 8) {
            const Vec3x8 p = Vec3x8::loadUnaligned(d.xs + i, d.ys + i, d.zs + i);
            transformPoint(m, p).storeUnaligned(ox + i, oy + i, oz + i);
        }
        doNotOptimize(ox);
        doNotOptimize(oy);
        doNotOptimize(oz);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Quaternion, RotateVector) {
    const Data& d = data();
    const Quat q = Quat::fromAxisAngle(normalize(Vec3{1, 2, 3}), 0.5f);
    Vec3 out[kBatch];
    while (state.keepRunning()) {
        for (u32 i = 0; i < kBatch; ++i) {
            out[i] = q.rotate(d.points[i]);
        }
        doNotOptimize(out);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Quaternion, Slerp) {
    const Quat a = Quat::fromAxisAngle({0, 1, 0}, 0.1f);
    const Quat b = Quat::fromAxisAngle(normalize(Vec3{1, 1, 0}), 2.0f);
    f32 t = 0.0f;
    while (state.keepRunning()) {
        const Quat q = slerp(a, b, t);
        doNotOptimize(q);
        t = t < 1.0f ? t + 0.001f : 0.0f;
    }
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Intersection, RayVsAabb) {
    const Data& d = data();
    const Ray ray{{0, 0, 30}, normalize(Vec3{0.1f, 0.05f, -1})};
    const Vec3 inverseDirection{1.0f / ray.direction.x, 1.0f / ray.direction.y, 1.0f / ray.direction.z};
    while (state.keepRunning()) {
        u32 hits = 0;
        for (u32 i = 0; i < kBatch; ++i) {
            f32 t;
            hits += raycastInverse(ray.origin, inverseDirection, d.boxes[i], kMaxF32, t) ? 1u : 0u;
        }
        doNotOptimize(hits);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Intersection, RayVsSpheres) {
    const Data& d = data();
    const Ray ray{{0, 0, 30}, normalize(Vec3{0.1f, 0.05f, -1})};
    while (state.keepRunning()) {
        u32 hits = 0;
        for (u32 i = 0; i < kBatch; ++i) {
            f32 t;
            hits += raycast(ray, d.spheres[i], t) ? 1u : 0u;
        }
        doNotOptimize(hits);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Intersection, RayVsSpheresWide8) {
    const Data& d = data();
    const Ray ray{{0, 0, 30}, normalize(Vec3{0.1f, 0.05f, -1})};
    f32 radii[kBatch];
    for (u32 i = 0; i < kBatch; ++i) {
        radii[i] = d.spheres[i].radius;
    }
    while (state.keepRunning()) {
        u32 hits = 0;
        for (u32 i = 0; i < kBatch; i += 8) {
            simd::f32x8 t;
            const auto mask = intersectRaySpheres(ray.origin, ray.direction, Vec3x8::loadUnaligned(d.xs + i, d.ys + i, d.zs + i),
                                                  simd::f32x8::loadUnaligned(radii + i), t);
            hits += static_cast<u32>(__builtin_popcount(bitmask(mask)));
        }
        doNotOptimize(hits);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Intersection, FrustumVsAabb) {
    const Data& d = data();
    Frustum frustum;
    frustum.planes[0] = {{1, 0, 0}, -5};
    frustum.planes[1] = {{-1, 0, 0}, -5};
    frustum.planes[2] = {{0, 1, 0}, -5};
    frustum.planes[3] = {{0, -1, 0}, -5};
    frustum.planes[4] = {{0, 0, 1}, -5};
    frustum.planes[5] = {{0, 0, -1}, -5};
    while (state.keepRunning()) {
        u32 visible = 0;
        for (u32 i = 0; i < kBatch; ++i) {
            visible += overlaps(frustum, d.boxes[i]) ? 1u : 0u;
        }
        doNotOptimize(visible);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Noise, Perlin3D) {
    const Noise noise(1);
    f32 total = 0.0f;
    Vec3 p{0.1f, 0.2f, 0.3f};
    while (state.keepRunning()) {
        total += noise.perlin(p);
        p.x += 0.173f;
    }
    doNotOptimize(total);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Noise, Simplex3D) {
    const Noise noise(1);
    f32 total = 0.0f;
    Vec3 p{0.1f, 0.2f, 0.3f};
    while (state.keepRunning()) {
        total += noise.simplex(p);
        p.x += 0.173f;
    }
    doNotOptimize(total);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Noise, Fbm2D6Octaves) {
    const Noise noise(1);
    const FractalSettings settings{6, 0.01f, 2.0f, 0.5f};
    f32 total = 0.0f;
    Vec2 p{0.1f, 0.2f};
    while (state.keepRunning()) {
        total += fbm(p, settings, [&](Vec2 q) { return noise.simplex(q); });
        p.x += 1.73f;
    }
    doNotOptimize(total);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Half, FloatToHalfBulk) {
    const Data& d = data();
    u16 out[kBatch];
    while (state.keepRunning()) {
        floatToHalf(d.floats, out, kBatch);
        doNotOptimize(out);
    }
    state.setItemsProcessed(kBatch);
}

NT_BENCHMARK(Half, FloatToHalfScalar) {
    const Data& d = data();
    u16 out[kBatch];
    while (state.keepRunning()) {
        for (u32 i = 0; i < kBatch; ++i) {
            out[i] = floatToHalf(d.floats[i]);
        }
        doNotOptimize(out);
    }
    state.setItemsProcessed(kBatch);
}
