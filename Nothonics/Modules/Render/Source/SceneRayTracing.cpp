#include "RendererInternal.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

namespace {

BlasDesc meshBlasDesc(Scene& scene, const GpuMesh& mesh, AccelerationStructureGeometry& geometry) {
    MeshPool& pool = scene.meshes();
    geometry = AccelerationStructureGeometry{};
    geometry.vertices = pool.vertexBuffer();
    geometry.vertexOffset = static_cast<u64>(mesh.vertexOffset) * sizeof(Vertex);
    geometry.vertexStride = sizeof(Vertex);
    geometry.vertexCount = mesh.vertexCount;
    geometry.indices = pool.indexBuffer();
    geometry.indexOffset = static_cast<u64>(mesh.firstIndex) * 4;
    geometry.indexCount = mesh.indexCount;
    BlasDesc desc;
    desc.geometries = {&geometry, 1};
    desc.debugName = "Mesh BLAS";
    return desc;
}

// Updating a BLAS is much cheaper than building it, but tracing slows down as the mesh moves away
// from the shape it was built for.
constexpr u32 kUpdatesPerBuild = 60;
// A BLAS that no instance used for this many frames is dropped (its mesh was removed or hidden).
constexpr u64 kUnusedFrames = 240;

struct BlasBuild {
    AccelerationStructure* structure;
    MeshId mesh;
    bool deforms, update;
};

u64 alignUp(u64 value, u64 alignment) { return (value + alignment - 1) / alignment * alignment; }

} // namespace

AccelerationStructure* sceneTlas(Renderer::Internal& r, SceneState& state, Scene& scene, CommandList* commands, u64 frame, bool capture) {
    if (state.tlasFrame == frame) return state.tlasEmpty ? nullptr : state.tlas; // built for another view
    state.tlasFrame = frame;
    state.tlasEmpty = true;
    Device* device = r.device;
    const u32 frameSlot = frameIndex(device) + (capture ? kMaxFramesInFlight : 0);
    // Instances to trace: alive and opaque.
    Array<AccelerationStructureInstance> instances;
    Array<BlasBuild> builds;
    bool deformed = false;
    ++state.tlasBuilds;
    for (u32 i = 0; i < scene.instanceHighWater(); ++i) {
        if (!scene.instanceAlive(i)) continue;
        const MaterialId material = scene.instanceMaterial(i);
        if (scene.material(material).transparent) continue;
        const MeshId meshId = scene.instanceMesh(i);
        const u64 version = scene.meshes().version(meshId);
        if (version == 0) continue; // the mesh was removed
        const u32 deformations = scene.meshes().deformations(meshId);
        MeshBlas* blas = state.blases.find(version);
        if (!blas) {
            AccelerationStructureGeometry geometry;
            BlasDesc desc = meshBlasDesc(scene, scene.meshes().mesh(meshId), geometry);
            desc.allowUpdate = deformations > 0;
            AccelerationStructure* created = createBlas(device, desc);
            if (!created) continue;
            state.blases.set(version, {created, deformations, 0, state.tlasBuilds});
            blas = state.blases.find(version);
            builds.push(BlasBuild{created, meshId, deformations > 0, false});
        } else if (blas->deformations != deformations) {
            if (blas->deformations == 0) { // built when the mesh was still rigid: without update support
                destroyAccelerationStructure(device, blas->structure);
                AccelerationStructureGeometry geometry;
                BlasDesc desc = meshBlasDesc(scene, scene.meshes().mesh(meshId), geometry);
                desc.allowUpdate = true;
                blas->structure = createBlas(device, desc);
                if (!blas->structure) {
                    state.blases.remove(version);
                    continue;
                }
                blas->updates = kUpdatesPerBuild;
            }
            const bool update = blas->updates < kUpdatesPerBuild;
            blas->updates = update ? blas->updates + 1 : 0;
            blas->deformations = deformations;
            builds.push(BlasBuild{blas->structure, meshId, true, update});
        }
        blas->lastUsed = state.tlasBuilds;
        deformed = deformed || deformations > 0;
        AccelerationStructureInstance instance{};
        const Mat4& m = scene.transform(i);
        for (u32 row = 0; row < 3; ++row) {
            for (u32 column = 0; column < 4; ++column) instance.transform[row][column] = m(row, column);
        }
        instance.instanceId = i;
        instance.mask = scene.instanceCastsShadows(i) ? 3u : 1u; // kRaysAll, kRaysShadow in Effects.slang
        instance.flags = kInstanceDisableCulling | kInstanceForceOpaque;
        instance.blasAddress = accelerationStructureAddress(blas->structure);
        instances.push(instance);
    }
    Array<u64> unused;
    for (const auto& entry : state.blases) {
        if (entry.value.lastUsed + kUnusedFrames < state.tlasBuilds) unused.push(entry.key);
    }
    for (u64 version : unused) {
        destroyAccelerationStructure(device, state.blases.find(version)->structure);
        state.blases.remove(version);
    }
    if (instances.empty()) return nullptr;

    // Capacity of the TLAS and its buffers.
    if (instances.size() > state.tlasCapacity) {
        if (state.tlas) destroyAccelerationStructure(device, state.tlas);
        for (Buffer*& b : state.tlasInstances) {
            if (b) destroyBuffer(device, b);
            b = nullptr;
        }
        state.tlasCapacity = max(instances.size() * 2, 64u);
        state.tlas = createTlas(device, {state.tlasCapacity, false, "Scene TLAS"});
        for (Buffer*& b : state.tlasInstances) {
            BufferDesc desc;
            desc.size = static_cast<u64>(state.tlasCapacity) * sizeof(AccelerationStructureInstance);
            desc.usage = BufferUsage::AccelerationStructureInput;
            desc.memory = MemoryType::Upload;
            desc.debugName = "TLAS instances";
            b = createBuffer(device, desc);
        }
    }
    // Scratch: the TLAS build, and any BLAS builds placed after it.
    u64 scratchNeeded = alignUp(accelerationStructureScratchSize(state.tlas), 256);
    for (const BlasBuild& b : builds) scratchNeeded += alignUp(accelerationStructureScratchSize(b.structure, b.update), 256);
    if (scratchNeeded > state.tlasScratchSize) {
        if (state.tlasScratch) destroyBuffer(device, state.tlasScratch);
        state.tlasScratchSize = scratchNeeded * 2;
        BufferDesc desc;
        desc.size = state.tlasScratchSize;
        desc.usage = BufferUsage::AccelerationStructureScratch;
        desc.debugName = "Acceleration structure scratch";
        state.tlasScratch = createBuffer(device, desc);
    }
    Buffer* instanceBuffer = state.tlasInstances[frameSlot];
    __builtin_memcpy(bufferMappedData(instanceBuffer), instances.data(), instances.size() * sizeof(AccelerationStructureInstance));
    flushBuffer(device, instanceBuffer);

    ScopedMarker marker(commands, "Scene acceleration structures");
    cmdAccelerationStructureBarrier(commands); // earlier frames may still trace what is rebuilt here
    Buffer* vertices = scene.meshes().vertexBuffer();
    if (deformed) cmdBarrier(commands, BufferBarrier{vertices, ResourceState::ShaderRead, ResourceState::AccelerationStructureBuild});
    u64 offset = alignUp(accelerationStructureScratchSize(state.tlas), 256);
    for (const BlasBuild& b : builds) {
        AccelerationStructureGeometry geometry;
        BlasDesc desc = meshBlasDesc(scene, scene.meshes().mesh(b.mesh), geometry);
        desc.allowUpdate = b.deforms;
        cmdBuildBlas(commands, b.structure, desc, state.tlasScratch, offset, b.update);
        offset += alignUp(accelerationStructureScratchSize(b.structure, b.update), 256);
    }
    if (!builds.empty()) cmdAccelerationStructureBarrier(commands);
    if (deformed) cmdBarrier(commands, BufferBarrier{vertices, ResourceState::AccelerationStructureBuild, ResourceState::ShaderRead});
    cmdBuildTlas(commands, state.tlas, instanceBuffer, 0, instances.size(), state.tlasScratch, 0);
    cmdAccelerationStructureBarrier(commands);
    state.tlasEmpty = false;
    return state.tlas;
}

} // namespace nt::render
