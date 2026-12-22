// What rays without ray tracing hardware search (RayScene.slang): a hierarchy over the instances, for each view.

#include "RendererInternal.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

namespace {

constexpr u32 kMaxRayInstances = 4096;
constexpr f32 kSmallest = 0.005f; // instances that look smaller than this (radius over distance) are left out
constexpr u32 kRefitsPerBuild = 60;

} // namespace

bool updateRayScene(Renderer::Internal& r, ViewState& v, Scene& scene, Vec3 eye) {
    const MeshPool& meshes = scene.meshes();
    if (!meshes.rayNodeBuffer()) return false;
    Array<RayInstance> instances;
    Array<Aabb> boxes;
    for (u32 i = 0; i < scene.instanceHighWater() && instances.size() < kMaxRayInstances; ++i) {
        if (!scene.instanceAlive(i)) continue;
        const MaterialId material = scene.instanceMaterial(i);
        if (scene.material(material).transparent) continue;
        const MeshId mesh = scene.instanceMesh(i);
        u32 root = 0;
        Aabb local{};
        if (meshes.version(mesh) == 0 || !meshes.rayMesh(mesh, root, local)) continue;
        const Mat4& m = scene.transform(i);
        const Vec3 half = (local.max - local.min) * 0.5f, middle = m.transformPoint((local.min + local.max) * 0.5f);
        Vec3 extent{};
        for (u32 c = 0; c < 3; ++c) extent += abs(m.columns[c].xyz()) * half[c];
        if (length(extent) < kSmallest * length(middle - eye)) continue;
        const Mat4 inverse = affineInverse(m);
        RayInstance instance{};
        for (u32 row = 0; row < 3; ++row) instance.toObject[row] = Vec4{inverse(row, 0), inverse(row, 1), inverse(row, 2), inverse(row, 3)};
        instance.root = root;
        instance.material = material;
        instance.mask = scene.instanceCastsShadows(i) ? 3u : 1u; // kRaysAll, kRaysShadow in RayScene.slang
        instances.push(instance);
        boxes.push(Aabb{middle - extent, middle + extent});
    }
    const u32 count = instances.size();
    if (count == 0) return false;
    if (count > v.rayCapacity) {
        if (v.rayTop) destroyBuffer(r.device, v.rayTop);
        if (v.rayInstances) destroyBuffer(r.device, v.rayInstances);
        v.rayCapacity = min(max(count * 2, 64u), kMaxRayInstances);
        BufferDesc desc;
        desc.usage = BufferUsage::Storage | BufferUsage::CopyDest;
        desc.size = static_cast<u64>(v.rayCapacity) * 2 * sizeof(geometry::BvhNode);
        desc.debugName = "Ray instance nodes";
        v.rayTop = createBuffer(r.device, desc);
        desc.size = static_cast<u64>(v.rayCapacity) * sizeof(RayInstance);
        desc.debugName = "Ray instances";
        v.rayInstances = createBuffer(r.device, desc);
        v.rayLast.clear();
        if (!v.rayTop || !v.rayInstances) return false;
    }
    if (v.rayLast.size() == count && __builtin_memcmp(v.rayLast.data(), instances.data(), count * sizeof(RayInstance)) == 0) return true;
    if (v.rayLast.size() == count && v.rayRefits < kRefitsPerBuild) {
        v.rayBvh.refit(boxes.span());
        ++v.rayRefits;
    } else {
        v.rayBvh.build(boxes.span(), 1);
        v.rayRefits = 0;
    }
    Array<RayInstance> sorted; // as the leaves refer to them
    sorted.reserve(count);
    for (u32 i : v.rayBvh.primitives()) sorted.push(instances[i]);
    uploadBuffer(r.device, v.rayTop, 0, v.rayBvh.nodes().data(), v.rayBvh.nodes().size() * sizeof(geometry::BvhNode));
    uploadBuffer(r.device, v.rayInstances, 0, sorted.data(), count * sizeof(RayInstance));
    v.rayLast = static_cast<Array<RayInstance>&&>(instances);
    return true;
}

} // namespace nt::render
