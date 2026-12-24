#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Geometry/Mesh.h>

// Bodies from round shapes that melt into each other, tied to a skeleton: people, animals, monsters, gloves, hats.
//
//   Sculptor body(skeleton);
//   Sculptor::Layer& skin = body.layer(0, 0.012f);           // material 0, a vertex every 12 mm
//   skin.egg(kBelly, {}, {0.2f, 0.25f, 0.4f});
//   skin.cone(kNeck, {}, 0.1f, {0, 0.2f, -0.2f}, 0.07f);
//   body.grow(mesh);
namespace nt::characters {

class Sculptor {
public:
    // A ball at each end and what is between, or an ellipsoid. All in the space of a joint.
    struct Blob {
        u32 joint;
        Vec3 a, b;
        f32 ra, rb;
        Vec3 radii{};       // not 0: an ellipsoid at a
        f32 blend = 0.03f;  // how softly it joins what came before; below 0 it is cut away
        Quat turned{};      // of an ellipsoid
    };
    struct Cut {
        u32 joint;
        Vec3 at, out; // what lies on this side of the plane is removed
    };
    struct Layer {
        u32 material = 0;
        f32 step = 0.01f;    // of the grid, meters
        f32 thicker = 0.0f;  // than the shapes say: for clothes over a body
        Array<Blob> blobs;
        Array<Cut> cuts;
        i32 rigid = -1;      // moves with this joint alone
        // Stripes, bellies: the material at a place of the surface. Without one: `material` everywhere
        u32 (*paint)(const void* user, Vec3 at, Vec3 normal) = nullptr;
        const void* painter = nullptr;

        void ball(u32 joint, Vec3 a, f32 r, f32 blend = 0.03f) { blobs.push(Blob{joint, a, a, r, r, {}, blend, {}}); }
        void cone(u32 joint, Vec3 a, f32 ra, Vec3 b, f32 rb, f32 blend = 0.03f) { blobs.push(Blob{joint, a, b, ra, rb, {}, blend, {}}); }
        void egg(u32 joint, Vec3 at, Vec3 radii, f32 blend = 0.04f, Quat turned = {}) { blobs.push(Blob{joint, at, at, 0, 0, radii, blend, turned}); }
        void cut(u32 joint, Vec3 at, Vec3 out) { cuts.push(Cut{joint, at, normalize(out)}); }
        // Cones one after the other through these points, thick as said: horns, tails, tusks.
        void curve(u32 joint, Span<const Vec3> points, f32 first, f32 last, f32 blend = 0.004f);
    };

    // Which joints hold a point. Without one: those whose blobs are near it.
    using Weigh = void (*)(const void* user, Vec3 at, geometry::JointIndices& joints, Vec4& weights);

    // The skeleton is modeled in its bind pose and has to outlive this.
    explicit Sculptor(const animation::Skeleton& skeleton, Weigh weigh = nullptr, const void* user = nullptr);
    Layer& layer(u32 material, f32 step, f32 thicker = 0.0f); // stays where it is until grow()
    // All layers, on all cores. There is a submesh for each material.
    void grow(geometry::Mesh& mesh);

    f32 detail = 1.0f; // 2: steps twice as long, for those who are seen from afar. A quarter of the triangles
    Vec3 place(u32 joint, Vec3 at) const { return m_bind[joint].transformPoint(at); } // in the space of the mesh

private:
    f32 distanceTo(const Blob& blob, Vec3 p) const;
    f32 value(const Layer& layer, Vec3 p) const;
    Vec3 gradient(const Layer& layer, Vec3 p) const;
    void weigh(const Layer& layer, Vec3 p, geometry::JointIndices& joints, Vec4& weights) const;
    void growLayer(const Layer& layer, geometry::Mesh& mesh) const;

    Array<Transform> m_bind, m_unbind;
    Array<Layer> m_layers;
    Weigh m_weigh = nullptr;
    const void* m_user = nullptr;
};

} // namespace nt::characters
