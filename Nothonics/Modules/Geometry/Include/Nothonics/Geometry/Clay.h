#pragma once

#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Quaternion.h>

// Sculpting in code: round shapes that melt into each other, as if made of clay.
//
//   Clay clay;
//   clay.egg({0, 0, 0}, {0.3f, 0.2f, 0.4f});
//   clay.cone({0, 0.1f, -0.3f}, 0.1f, {0, 0.5f, -0.5f}, 0.07f, 0.08f);  // a neck
//   clay.ball({0.05f, 0.55f, -0.55f}, 0.02f, -0.01f);                    // cut away
//   Mesh mesh = clay.toMesh(0.015f);
namespace nt::geometry {

class Clay {
public:
    bool mirrored = false; // everything is there again at the other side of x = 0

    // blend: how softly it joins what came before, in units of length; below 0 it is cut away from that instead.
    void ball(Vec3 at, f32 radius, f32 blend = 0.03f) { cone(at, radius, at, radius, blend); }
    void cone(Vec3 a, f32 radiusA, Vec3 b, f32 radiusB, f32 blend = 0.03f);
    void egg(Vec3 at, Vec3 radii, f32 blend = 0.03f, Quat turned = {});
    // Cones one after the other, through points on a curve.
    void tube(Span<const Vec3> points, f32 from, f32 to, f32 blend = 0.03f);

    bool empty() const { return m_blobs.empty(); }
    Aabb bounds() const;
    f32 distance(Vec3 p) const; // to the surface, about; below 0 inside
    // Watertight, with smooth normals; where it is thinner than a step, four triangles can share an edge. step: the size of
    // its triangles.
    Mesh toMesh(f32 step) const;

private:
    struct Blob {
        Vec3 a, b;
        f32 ra, rb;
        Vec3 radii{}; // not 0: an egg at a
        Quat turned{};
        f32 blend;
    };
    Array<Blob> m_blobs;
};

} // namespace nt::geometry
