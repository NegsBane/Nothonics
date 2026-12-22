#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Projection.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

Vec3 randomVec3(Random& rng, f32 range) {
    return {rng.nextFloat(-range, range), rng.nextFloat(-range, range), rng.nextFloat(-range, range)};
}
Vec3 randomUnit(Random& rng) {
    for (;;) {
        const Vec3 v = randomVec3(rng, 1.0f);
        const f32 l = lengthSquared(v);
        if (l > 0.01f && l <= 1.0f) {
            return v / sqrt(l);
        }
    }
}
Mat3 randomRotation(Random& rng) { return Quat::fromAxisAngle(randomUnit(rng), rng.nextFloat(-kPi, kPi)).toMat3(); }

// Reference OBB test: project all 8 corners of both boxes onto all 15 candidate axes.
bool obbOverlapBruteForce(const Obb& a, const Obb& b) {
    Vec3 cornersA[8], cornersB[8];
    for (u32 i = 0; i < 8; ++i) {
        const Vec3 s{(i & 1) ? 1.0f : -1.0f, (i & 2) ? 1.0f : -1.0f, (i & 4) ? 1.0f : -1.0f};
        cornersA[i] = a.toWorld(s * a.halfExtents);
        cornersB[i] = b.toWorld(s * b.halfExtents);
    }
    Vec3 axes[15];
    u32 count = 0;
    for (u32 i = 0; i < 3; ++i) {
        axes[count++] = a.axes.columns[i];
        axes[count++] = b.axes.columns[i];
    }
    for (u32 i = 0; i < 3; ++i) {
        for (u32 j = 0; j < 3; ++j) {
            axes[count++] = cross(a.axes.columns[i], b.axes.columns[j]);
        }
    }
    for (const Vec3& axis : axes) {
        if (lengthSquared(axis) < 1e-8f) {
            continue;
        }
        f32 minA = kMaxF32, maxA = -kMaxF32, minB = kMaxF32, maxB = -kMaxF32;
        for (u32 i = 0; i < 8; ++i) {
            minA = min(minA, dot(cornersA[i], axis));
            maxA = max(maxA, dot(cornersA[i], axis));
            minB = min(minB, dot(cornersB[i], axis));
            maxB = max(maxB, dot(cornersB[i], axis));
        }
        if (maxA < minB || maxB < minA) {
            return false;
        }
    }
    return true;
}

} // namespace

NT_TEST(Geometry, Primitives) {
    const Plane plane = Plane::fromPoints({0, 1, 0}, {1, 1, 0}, {0, 1, -1}); // counter-clockwise seen from +Y
    NT_EXPECT_NEAR(plane.normal.y, 1.0, 1e-6);
    NT_EXPECT_NEAR(plane.signedDistance({5, 3, 5}), 2.0, 1e-6);
    NT_EXPECT_NEAR(plane.project({5, 3, 5}).y, 1.0, 1e-6);

    Aabb box = Aabb::empty();
    NT_EXPECT(box.isEmpty());
    box.expand(Vec3{1, 2, 3});
    box.expand(Vec3{-1, 0, 5});
    NT_EXPECT(box.min == (Vec3{-1, 0, 3}) && box.max == (Vec3{1, 2, 5}));
    NT_EXPECT_NEAR(box.volume(), 8.0, 1e-6);
    NT_EXPECT_NEAR(box.surfaceArea(), 24.0, 1e-6);
    NT_EXPECT(box.contains(Vec3{0, 1, 4}) && !box.contains(Vec3{0, 3, 4}));

    const Triangle tri{{0, 0, 0}, {2, 0, 0}, {0, 2, 0}};
    NT_EXPECT_NEAR(tri.area(), 2.0, 1e-6);
    NT_EXPECT_NEAR(tri.normal().z, 1.0, 1e-6);
    const Vec3 bary = tri.barycentric({0.5f, 1.0f, 0.0f});
    NT_EXPECT_NEAR(bary.x, 0.25, 1e-6);
    NT_EXPECT_NEAR(bary.y, 0.25, 1e-6);
    NT_EXPECT_NEAR(bary.z, 0.5, 1e-6);

    Vec3 tangent, bitangent;
    Random rng(1);
    for (int i = 0; i < 100; ++i) {
        const Vec3 n = randomUnit(rng);
        orthonormalBasis(n, tangent, bitangent);
        NT_EXPECT_NEAR(length(tangent), 1.0, 1e-5);
        NT_EXPECT_NEAR(dot(tangent, n), 0.0, 1e-5);
        NT_EXPECT_NEAR(dot(bitangent, n), 0.0, 1e-5);
        NT_EXPECT(length(cross(tangent, bitangent) - n) < 1e-5f); // right-handed
    }
}

NT_TEST(Geometry, TransformedBoundsEncloseCorners) {
    Random rng(2);
    for (int i = 0; i < 100; ++i) {
        const Aabb box{randomVec3(rng, 2.0f) - Vec3{3.0f}, randomVec3(rng, 2.0f) + Vec3{3.0f}};
        const Mat3x4 m = Mat3x4::fromMat3(randomRotation(rng) * 1.3f, randomVec3(rng, 5.0f));
        const Aabb bounds = box.transformed(m);
        for (u32 c = 0; c < 8; ++c) {
            const Vec3 corner{(c & 1) ? box.max.x : box.min.x, (c & 2) ? box.max.y : box.min.y, (c & 4) ? box.max.z : box.min.z};
            NT_EXPECT(bounds.inflated(1e-4f).contains(m.transformPoint(corner)));
        }
        const Obb obb = Obb::fromAabb(box, Mat3x4::fromMat3(randomRotation(rng), randomVec3(rng, 5.0f)));
        const Aabb obbBounds = obb.bounds().inflated(1e-4f);
        for (u32 c = 0; c < 8; ++c) {
            const Vec3 s{(c & 1) ? 1.0f : -1.0f, (c & 2) ? 1.0f : -1.0f, (c & 4) ? 1.0f : -1.0f};
            NT_EXPECT(obbBounds.contains(obb.toWorld(s * obb.halfExtents)));
        }
    }
}

NT_TEST(Intersection, Raycasts) {
    f32 t = 0.0f;
    const Ray down{{0, 5, 0}, {0, -1, 0}};
    NT_EXPECT(raycast(down, Sphere{{0, 0, 0}, 1.0f}, t));
    NT_EXPECT_NEAR(t, 4.0, 1e-6);
    NT_EXPECT(!raycast(Ray{{3, 5, 0}, {0, -1, 0}}, Sphere{{0, 0, 0}, 1.0f}, t));
    NT_EXPECT(!raycast(Ray{{0, 5, 0}, {0, 1, 0}}, Sphere{{0, 0, 0}, 1.0f}, t)); // behind
    NT_EXPECT(raycast(Ray{{0, 0.5f, 0}, {1, 0, 0}}, Sphere{{0, 0, 0}, 1.0f}, t));
    NT_EXPECT_EQ(t, 0.0f); // inside

    NT_EXPECT(raycast(down, Aabb{{-1, -1, -1}, {1, 1, 1}}, t));
    NT_EXPECT_NEAR(t, 4.0, 1e-6);
    NT_EXPECT(!raycast(Ray{{2, 5, 0}, {0, -1, 0}}, Aabb{{-1, -1, -1}, {1, 1, 1}}, t)); // parallel, outside slab
    NT_EXPECT(raycast(Ray{{0, 0, 0}, {0, 0, 1}}, Aabb{{-1, -1, -1}, {1, 1, 1}}, t));
    NT_EXPECT_EQ(t, 0.0f);

    NT_EXPECT(raycast(down, Plane{{0, 1, 0}, 1.0f}, t));
    NT_EXPECT_NEAR(t, 4.0, 1e-6);
    NT_EXPECT(!raycast(Ray{{0, 5, 0}, {1, 0, 0}}, Plane{{0, 1, 0}, 1.0f}, t));

    f32 u, v;
    const Triangle tri{{-1, 0, -1}, {1, 0, -1}, {0, 0, 1}};
    NT_EXPECT(raycast(down, tri, t, u, v));
    NT_EXPECT_NEAR(t, 5.0, 1e-6);
    NT_EXPECT_NEAR(u, 0.25, 1e-6);
    NT_EXPECT_NEAR(v, 0.5, 1e-6);
    NT_EXPECT(!raycast(Ray{{2, 5, 0}, {0, -1, 0}}, tri, t));

    // Capsule along X from -1 to 1, radius 0.5: body, end cap and inside cases.
    const Capsule capsule{{-1, 0, 0}, {1, 0, 0}, 0.5f};
    NT_EXPECT(raycast(down, capsule, t));
    NT_EXPECT_NEAR(t, 4.5, 1e-5);
    NT_EXPECT(raycast(Ray{{5, 0, 0}, {-1, 0, 0}}, capsule, t));
    NT_EXPECT_NEAR(t, 3.5, 1e-5);
    NT_EXPECT(raycast(Ray{{5, 0.4f, 0}, {-1, 0, 0}}, capsule, t));
    NT_EXPECT_NEAR(t, 5.0 - 1.3, 1e-5);
    NT_EXPECT(!raycast(Ray{{5, 0.6f, 0}, {-1, 0, 0}}, capsule, t));
    NT_EXPECT(raycast(Ray{{0.5f, 0.1f, 0}, {0, 1, 0}}, capsule, t));
    NT_EXPECT_EQ(t, 0.0f);
}

NT_TEST(Intersection, RaycastsAgreeAcrossShapes) {
    Random rng(3);
    for (int i = 0; i < 500; ++i) {
        const Ray ray{randomVec3(rng, 10.0f), randomUnit(rng)};
        const Aabb box = Aabb::fromCenterExtents(randomVec3(rng, 3.0f), {rng.nextFloat(0.1f, 3), rng.nextFloat(0.1f, 3), rng.nextFloat(0.1f, 3)});

        // The precomputed-inverse slab test matches the general one.
        f32 t1 = 0.0f, t2 = 0.0f;
        const Vec3 inverseDirection{1.0f / ray.direction.x, 1.0f / ray.direction.y, 1.0f / ray.direction.z};
        const bool hit1 = raycast(ray, box, t1);
        const bool hit2 = raycastInverse(ray.origin, inverseDirection, box, kMaxF32, t2);
        NT_EXPECT_EQ(hit1, hit2);
        if (hit1 && hit2) {
            NT_EXPECT_NEAR(t1, t2, 1e-4);
        }

        // A rigidly moved box hit by the equally moved ray gives the same distance.
        const Mat3x4 rigid = Mat3x4::fromMat3(randomRotation(rng), randomVec3(rng, 5.0f));
        const Obb obb = Obb::fromAabb(box, rigid);
        const Ray moved{rigid.transformPoint(ray.origin), rigid.transformVector(ray.direction)};
        f32 t3 = 0.0f;
        NT_EXPECT_EQ(raycast(moved, obb, t3), hit1);
        if (hit1) {
            NT_EXPECT_NEAR(t3, t1, 1e-3);
            NT_EXPECT(obb.inflated(1e-3f).contains(moved.at(t3)));
        }

        // Capsule hits lie on the surface and match a dense march along the ray.
        const Capsule capsule{randomVec3(rng, 3.0f), randomVec3(rng, 3.0f), rng.nextFloat(0.2f, 1.5f)};
        f32 tc = 0.0f;
        const bool hitCapsule = raycast(ray, capsule, tc);
        f32 marched = -1.0f;
        for (f32 s = 0.0f; s < 30.0f; s += 0.002f) {
            if (distanceSquared(capsule.segment(), ray.at(s)) <= capsule.radius * capsule.radius) {
                marched = s;
                break;
            }
        }
        if (!(hitCapsule && tc >= 29.0f)) { // the march only covers 30 units
            NT_EXPECT_EQ(hitCapsule, marched >= 0.0f);
        }
        if (hitCapsule && marched >= 0.0f) {
            NT_EXPECT_NEAR(tc, marched, 3e-3);
        }
    }
}

NT_TEST(Intersection, Overlaps) {
    NT_EXPECT(overlaps(Sphere{{0, 0, 0}, 1}, Sphere{{1.9f, 0, 0}, 1}));
    NT_EXPECT(!overlaps(Sphere{{0, 0, 0}, 1}, Sphere{{2.1f, 0, 0}, 1}));
    NT_EXPECT(overlaps(Aabb{{0, 0, 0}, {1, 1, 1}}, Aabb{{1, 1, 1}, {2, 2, 2}})); // touching counts
    NT_EXPECT(!overlaps(Aabb{{0, 0, 0}, {1, 1, 1}}, Aabb{{1.1f, 0, 0}, {2, 1, 1}}));
    NT_EXPECT(overlaps(Sphere{{2, 2, 0}, 1.5f}, Aabb{{0, 0, 0}, {1, 1, 1}}));
    NT_EXPECT(!overlaps(Sphere{{2, 2, 0}, 1.4f}, Aabb{{0, 0, 0}, {1, 1, 1}}));
    NT_EXPECT(overlaps(Sphere{{0, 2, 0}, 1.0f}, Plane{{0, 1, 0}, 1.0f}));
    NT_EXPECT(!overlaps(Sphere{{0, 2.5f, 0}, 1.0f}, Plane{{0, 1, 0}, 1.0f}));
    NT_EXPECT(overlaps(Aabb{{0, 0, 0}, {1, 1, 1}}, Plane{{0, 1, 0}, 0.5f}));
    NT_EXPECT(!overlaps(Aabb{{0, 0, 0}, {1, 1, 1}}, Plane{{0, 1, 0}, 1.5f}));
    NT_EXPECT(overlaps(Capsule{{0, 0, 0}, {0, 4, 0}, 0.5f}, Capsule{{0.9f, 2, -3}, {0.9f, 2, 3}, 0.5f}));
    NT_EXPECT(!overlaps(Capsule{{0, 0, 0}, {0, 4, 0}, 0.5f}, Capsule{{1.1f, 2, -3}, {1.1f, 2, 3}, 0.5f}));
    NT_EXPECT(overlaps(Sphere{{0, 5, 0}, 1.1f}, Capsule{{0, 0, 0}, {0, 4, 0}, 0.0f}));

    const Triangle tri{{-5, 0.5f, -5}, {5, 0.5f, -5}, {0, 0.5f, 5}};
    NT_EXPECT(overlaps(Aabb{{-1, 0, -1}, {1, 1, 1}}, tri));
    NT_EXPECT(!overlaps(Aabb{{-1, 0.6f, -1}, {1, 1, 1}}, tri));
    // Box near a slanted triangle's edge: separated only by an edge-cross axis.
    const Triangle slanted{{0, 0, 0}, {4, 4, 0}, {0, 4, 4}};
    NT_EXPECT(overlaps(Aabb{{0.5f, 1.5f, 0.5f}, {1.5f, 2.5f, 1.5f}}, slanted));
    NT_EXPECT(!overlaps(Aabb{{3, -1, 3}, {4, 0, 4}}, slanted));
    NT_EXPECT(overlaps(Sphere{{0, 1, 0}, 0.6f}, tri));
    NT_EXPECT(!overlaps(Sphere{{0, 1, 0}, 0.4f}, tri));

    // A unit cube and one rotated 45 degrees about Z: the rotated one reaches sqrt(2) along X.
    const Obb a{{0, 0, 0}, {1, 1, 1}, Mat3{}};
    Obb b{{2.4f, 0, 0}, {1, 1, 1}, Mat3::rotationZ(kPi / 4.0f)};
    NT_EXPECT(overlaps(a, b));
    b.center.x = 2.45f;
    NT_EXPECT(!overlaps(a, b));
}

NT_TEST(Intersection, ObbMatchesBruteForceSat) {
    Random rng(4);
    u32 overlapping = 0;
    for (int i = 0; i < 2000; ++i) {
        const Obb a{randomVec3(rng, 2.0f), {rng.nextFloat(0.2f, 2), rng.nextFloat(0.2f, 2), rng.nextFloat(0.2f, 2)}, randomRotation(rng)};
        const Obb b{randomVec3(rng, 4.0f), {rng.nextFloat(0.2f, 2), rng.nextFloat(0.2f, 2), rng.nextFloat(0.2f, 2)}, randomRotation(rng)};
        const bool expected = obbOverlapBruteForce(a, b);
        // Skip near-touching cases, where the two float computations may disagree.
        Obb grown = b, shrunk = b;
        grown.halfExtents = b.halfExtents + Vec3{1e-3f};
        shrunk.halfExtents = b.halfExtents - Vec3{1e-3f};
        if (obbOverlapBruteForce(a, grown) != obbOverlapBruteForce(a, shrunk)) {
            continue;
        }
        overlapping += expected ? 1 : 0;
        if (!NT_EXPECT_EQ(overlaps(a, b), expected)) {
            return;
        }
    }
    NT_EXPECT(overlapping > 200); // both outcomes were exercised
}

NT_TEST(Intersection, Classification) {
    const Plane plane{{0, 1, 0}, 0.0f};
    NT_EXPECT(classify(plane, Vec3{0, 1, 0}) == PlaneSide::Front);
    NT_EXPECT(classify(plane, Sphere{{0, -2, 0}, 1}) == PlaneSide::Back);
    NT_EXPECT(classify(plane, Aabb{{-1, -1, -1}, {1, 1, 1}}) == PlaneSide::Straddling);

    const Mat4 viewProjection = perspectiveReversedZ(kHalfPi, 1.0f, 0.5f, 50.0f) * lookAt({0, 0, 10}, {0, 0, 0});
    const Frustum frustum = Frustum::fromMatrix(viewProjection);
    NT_EXPECT(frustum.contains({0, 0, 0}));
    NT_EXPECT(!frustum.contains({0, 0, 11}));  // behind the camera
    NT_EXPECT(!frustum.contains({0, 0, -45})); // beyond the far plane
    NT_EXPECT(!frustum.contains({20, 0, 0}));  // outside the 90-degree cone
    NT_EXPECT(frustum.contains({9, 0, 0}));
    NT_EXPECT(classify(frustum, Sphere{{0, 0, 0}, 1}) == Containment::Inside);
    NT_EXPECT(classify(frustum, Sphere{{10, 0, 0}, 1}) == Containment::Intersects);
    NT_EXPECT(classify(frustum, Sphere{{30, 0, 0}, 1}) == Containment::Outside);
    NT_EXPECT(classify(frustum, Aabb{{-1, -1, -1}, {1, 1, 1}}) == Containment::Inside);
    NT_EXPECT(classify(frustum, Aabb{{9, -1, -1}, {11, 1, 1}}) == Containment::Intersects);
    NT_EXPECT(!overlaps(frustum, Aabb{{0, 0, 12}, {1, 1, 13}}));
    // Points on the near plane are inside; the plane normals face inward and are unit length.
    NT_EXPECT(frustum.contains({0, 0, 9.5f - 1e-4f}));
    for (const Plane& p : frustum.planes) {
        NT_EXPECT_NEAR(length(p.normal), 1.0, 1e-5);
    }

    // With an infinite far plane, distant points stay inside.
    const Frustum infinite = Frustum::fromMatrix(perspectiveInfiniteReversedZ(kHalfPi, 1.0f, 0.5f) * lookAt({0, 0, 10}, {0, 0, 0}));
    NT_EXPECT(infinite.contains({0, 0, -1e6f}));
    NT_EXPECT(!infinite.contains({0, 0, 11}));
}

NT_TEST(Intersection, ClosestPointsMatchSampling) {
    Random rng(5);
    for (int i = 0; i < 200; ++i) {
        const Triangle tri{randomVec3(rng, 3.0f), randomVec3(rng, 3.0f), randomVec3(rng, 3.0f)};
        const Vec3 p = randomVec3(rng, 6.0f);
        const Vec3 closest = closestPoint(tri, p);
        // The result lies on the triangle...
        const Vec3 bary = tri.barycentric(closest);
        if (tri.area() > 0.1f) {
            NT_EXPECT(bary.x > -1e-3f && bary.y > -1e-3f && bary.z > -1e-3f);
        }
        // ...and no sampled point of the triangle is closer.
        f32 best = kMaxF32;
        for (u32 s = 0; s <= 40; ++s) {
            for (u32 t = 0; s + t <= 40; ++t) {
                const Vec3 q = tri.a + (tri.b - tri.a) * (s / 40.0f) + (tri.c - tri.a) * (t / 40.0f);
                best = min(best, distanceSquared(q, p));
            }
        }
        NT_EXPECT(distanceSquared(closest, p) <= best + 1e-4f);

        const Segment s1{randomVec3(rng, 3.0f), randomVec3(rng, 3.0f)};
        const Segment s2{randomVec3(rng, 3.0f), randomVec3(rng, 3.0f)};
        f32 bestSegments = kMaxF32;
        for (u32 a = 0; a <= 100; ++a) {
            for (u32 b = 0; b <= 100; ++b) {
                bestSegments = min(bestSegments, distanceSquared(s1.at(a / 100.0f), s2.at(b / 100.0f)));
            }
        }
        const f32 exact = distanceSquared(s1, s2);
        NT_EXPECT(exact <= bestSegments + 1e-5f);
        NT_EXPECT(exact >= bestSegments - 0.05f);

        const Aabb box{Vec3{-1.0f}, Vec3{1.0f}};
        NT_EXPECT_NEAR(distanceSquared(box, p), distanceSquared(closestPoint(box, p), p), 1e-6);
        const Obb obb{randomVec3(rng, 1.0f), {1, 2, 0.5f}, randomRotation(rng)};
        NT_EXPECT(obb.inflated(1e-4f).contains(closestPoint(obb, p)));
    }
    NT_EXPECT(closestPoint(Segment{{0, 0, 0}, {2, 0, 0}}, {1, 5, 0}) == (Vec3{1, 0, 0}));
    NT_EXPECT(closestPoint(Segment{{0, 0, 0}, {2, 0, 0}}, {-3, 1, 0}) == (Vec3{0, 0, 0}));
    NT_EXPECT(closestPoint(Sphere{{0, 0, 0}, 2}, {0, 4, 0}) == (Vec3{0, 2, 0}));
    NT_EXPECT_NEAR(distance(Sphere{{0, 0, 0}, 2}, {0, 4, 0}), 2.0, 1e-6);
}
