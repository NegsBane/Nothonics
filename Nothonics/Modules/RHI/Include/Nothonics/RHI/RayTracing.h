#pragma once

// Ray tracing (Features::rayTracingPipeline / rayQuery): acceleration structures, ray tracing
// pipelines with their shader binding table, and tracing.

#include <Nothonics/RHI/Pipeline.h>
#include <Nothonics/RHI/Resources.h>

namespace nt::rhi {

struct AccelerationStructureGeometry {
    Buffer* vertices = nullptr; // AccelerationStructureInput usage
    u64 vertexOffset = 0;
    u32 vertexStride = 12;
    u32 vertexCount = 0;
    Format vertexFormat = Format::RGB32Float;
    Buffer* indices = nullptr; // optional
    u64 indexOffset = 0;
    u32 indexCount = 0;
    IndexType indexType = IndexType::UInt32;
    bool opaque = true; // false: any-hit shaders run
};

// One instance in a TLAS instance buffer (the layout the GPU reads).
struct AccelerationStructureInstance {
    f32 transform[3][4]; // row-major 3x4 object-to-world
    u32 instanceId : 24; // InstanceID() in shaders
    u32 mask : 8;
    u32 hitGroupOffset : 24;
    u32 flags : 8; // see kInstance*
    u64 blasAddress; // accelerationStructureAddress of a BLAS
};
static_assert(sizeof(AccelerationStructureInstance) == 64, "Must match VkAccelerationStructureInstanceKHR");

inline constexpr u32 kInstanceDisableCulling = 0x1;
inline constexpr u32 kInstanceForceOpaque = 0x4;

struct BlasDesc {
    Span<const AccelerationStructureGeometry> geometries;
    bool allowUpdate = false;
    bool preferFastBuild = false; // default: fastest tracing
    const char* debugName = nullptr;
};

struct TlasDesc {
    u32 maxInstances = 0;
    bool allowUpdate = false;
    const char* debugName = nullptr;
};

AccelerationStructure* createBlas(Device* device, const BlasDesc& desc);
AccelerationStructure* createTlas(Device* device, const TlasDesc& desc);
void destroyAccelerationStructure(Device* device, AccelerationStructure* structure);
u64 accelerationStructureAddress(const AccelerationStructure* structure);
// Scratch memory a build (or update) needs (AccelerationStructureScratch buffers).
u64 accelerationStructureScratchSize(const AccelerationStructure* structure, bool update = false);

// Builds a BLAS from the same geometry it was created with (buffers may hold new data).
// Inputs are in ShaderRead / AccelerationStructureBuild; separate builds that share scratch
// need a barrier between them.
void cmdBuildBlas(CommandList* commands, AccelerationStructure* blas, const BlasDesc& desc, Buffer* scratch, u64 scratchOffset,
                  bool update = false);
void cmdBuildTlas(CommandList* commands, AccelerationStructure* tlas, Buffer* instances, u64 instanceOffset, u32 instanceCount,
                  Buffer* scratch, u64 scratchOffset, bool update = false);
// Makes finished builds visible to later builds and to tracing, and makes later builds wait for
// earlier tracing (needed before rebuilding or updating a structure in place).
void cmdAccelerationStructureBarrier(CommandList* commands);

// --- Ray tracing pipelines -------------------------------------------------------------------

struct HitGroup {
    ShaderModule* closestHit = nullptr;
    ShaderModule* anyHit = nullptr;
    ShaderModule* intersection = nullptr; // procedural geometry; null for triangles
};

struct RayTracingPipelineDesc {
    PipelineLayout* layout = nullptr;
    ShaderModule* rayGen = nullptr;
    Span<ShaderModule* const> missShaders;
    Span<const HitGroup> hitGroups;
    u32 maxRecursionDepth = 1;
    const char* debugName = nullptr;
};

// The shader binding table is built with the pipeline: miss shader i is index i in
// TraceRay's miss index, hit group i is the instance's hitGroupOffset (plus the geometry index).
Pipeline* createRayTracingPipeline(Device* device, const RayTracingPipelineDesc& desc);
// Traces with the bound ray tracing pipeline.
void cmdTraceRays(CommandList* commands, u32 width, u32 height, u32 depth = 1);

} // namespace nt::rhi
