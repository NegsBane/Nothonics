#pragma once

// Handles and small shared enums of the RHI. Every object is an opaque pointer owned by its
// Device; destroy* calls are deferred until the GPU has finished with the object.

#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/Types.h>
#include <Nothonics/RHI/Format.h>

namespace nt::rhi {

class Device;
class CommandList;
struct Buffer;
struct Texture;
struct TextureView;
struct Sampler;
struct BindGroupLayout;
struct BindGroup;
struct PipelineLayout;
struct ShaderModule;
struct Pipeline;
struct QueryPool;
struct AccelerationStructure;

inline constexpr u32 kMaxFramesInFlight = 2;
inline constexpr u32 kMaxColorAttachments = 8;
inline constexpr u32 kMaxBindGroups = 4;
inline constexpr u32 kMaxVertexBuffers = 8;
inline constexpr u32 kInvalidBindlessIndex = 0xFFFFFFFFu;

#define NT_RHI_FLAGS(Type)                                                                                         \
    constexpr Type operator|(Type a, Type b) { return static_cast<Type>(static_cast<u32>(a) | static_cast<u32>(b)); } \
    constexpr Type operator&(Type a, Type b) { return static_cast<Type>(static_cast<u32>(a) & static_cast<u32>(b)); } \
    constexpr Type& operator|=(Type& a, Type b) { return a = a | b; }                                                \
    constexpr bool any(Type a) { return static_cast<u32>(a) != 0; }

// The capability tier a device runs at. Higher tiers add features; a device can be capped to
// a lower tier (DeviceDesc::maxTier) to exercise the mobile and web paths on a desktop GPU.
enum class Tier : u8 {
    Web,     // WebGPU core plus optional features
    Mobile,  // Vulkan 1.3 without bindless, mesh shaders or ray tracing
    Desktop, // Vulkan 1.3 with bindless, timeline semaphores and device addresses
};

enum class QueueType : u8 { Graphics, Compute, Transfer, Count };

enum class ShaderStage : u32 {
    None = 0,
    Vertex = 1u << 0,
    Fragment = 1u << 1,
    Compute = 1u << 2,
    Task = 1u << 3,
    Mesh = 1u << 4,
    RayGen = 1u << 5,
    Miss = 1u << 6,
    ClosestHit = 1u << 7,
    AnyHit = 1u << 8,
    Intersection = 1u << 9,
    Callable = 1u << 10,
    AllGraphics = Vertex | Fragment | Task | Mesh,
    AllRayTracing = RayGen | Miss | ClosestHit | AnyHit | Intersection | Callable,
    All = 0x7FF,
};
NT_RHI_FLAGS(ShaderStage)

enum class CompareOp : u8 { Never, Less, Equal, LessEqual, Greater, NotEqual, GreaterEqual, Always };

enum class IndexType : u8 { UInt16, UInt32 };

enum class ColorSpace : u8 {
    SrgbNonLinear,      // SDR
    Hdr10St2084,        // HDR10: Rec.2020 primaries, PQ transfer (10-bit swapchain)
    ExtendedSrgbLinear, // scRGB: linear, sRGB primaries, values above 1 are brighter (FP16 swapchain)
};

} // namespace nt::rhi
