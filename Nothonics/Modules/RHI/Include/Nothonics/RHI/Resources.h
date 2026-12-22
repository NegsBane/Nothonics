#pragma once

// Buffers, textures, views, samplers, bind groups and the bindless heap.

#include <Nothonics/Math/Color.h>
#include <Nothonics/RHI/Types.h>

namespace nt::rhi {

// --- Buffers ---------------------------------------------------------------------------------

enum class MemoryType : u8 {
    GpuOnly,  // fastest for the GPU; filled by uploads or GPU writes
    Upload,   // CPU-written, persistently mapped (call flushBuffer after writing)
    Readback, // GPU-written, read on the CPU with readbackData
};

enum class BufferUsage : u32 {
    None = 0,
    Vertex = 1u << 0,
    Index = 1u << 1,
    Uniform = 1u << 2,
    Storage = 1u << 3,
    Indirect = 1u << 4,
    CopySource = 1u << 5,
    CopyDest = 1u << 6,
    AccelerationStructureInput = 1u << 7,   // vertex / index / instance data for builds
    AccelerationStructureStorage = 1u << 8, // backing memory of an acceleration structure
    AccelerationStructureScratch = 1u << 9,
    ShaderBindingTable = 1u << 10,
    QueryResolve = 1u << 11,
};
NT_RHI_FLAGS(BufferUsage)

struct BufferDesc {
    u64 size = 0;
    BufferUsage usage = BufferUsage::Vertex;
    MemoryType memory = MemoryType::GpuOnly;
    const char* debugName = nullptr;
};

Buffer* createBuffer(Device* device, const BufferDesc& desc);
void destroyBuffer(Device* device, Buffer* buffer);
u64 bufferSize(const Buffer* buffer);
// CPU pointer of an Upload buffer; null otherwise.
void* bufferMappedData(Buffer* buffer);
// Makes CPU writes to an Upload buffer visible to the GPU (a no-op on coherent memory; the
// WebGPU backend copies the range to the GPU here).
void flushBuffer(Device* device, Buffer* buffer, u64 offset = 0, u64 size = ~0ull);
// For a Readback buffer whose GPU writes have completed (see isComplete): the data, or null if
// it is not yet readable (the WebGPU backend maps asynchronously: call again on a later frame).
const void* readbackData(Device* device, Buffer* buffer);
// GPU address (Features::bufferDeviceAddress).
u64 bufferDeviceAddress(const Buffer* buffer);

// --- Textures --------------------------------------------------------------------------------

enum class TextureType : u8 { Texture2D, Texture2DArray, TextureCube, TextureCubeArray, Texture3D };

enum class TextureUsage : u32 {
    None = 0,
    Sampled = 1u << 0,
    Storage = 1u << 1,
    ColorAttachment = 1u << 2,
    DepthStencilAttachment = 1u << 3,
    CopySource = 1u << 4,
    CopyDest = 1u << 5,
    InputAttachment = 1u << 6, // read in the same pass with local read
    Transient = 1u << 7,       // contents never leave the pass (tile memory where supported)
};
NT_RHI_FLAGS(TextureUsage)

struct TextureDesc {
    TextureType type = TextureType::Texture2D;
    Format format = Format::RGBA8Unorm;
    u32 width = 1;
    u32 height = 1;
    u32 depth = 1;  // Texture3D
    u32 layers = 1; // arrays; cubes count 6 per cube
    u32 mipLevels = 1;
    u32 samples = 1;
    TextureUsage usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    const char* debugName = nullptr;
};

Texture* createTexture(Device* device, const TextureDesc& desc);
void destroyTexture(Device* device, Texture* texture);
const TextureDesc& textureDesc(const Texture* texture);
// A view of every mip and layer, created with the texture.
TextureView* textureView(Texture* texture);

enum class TextureAspect : u8 { Auto, Color, Depth, Stencil };

struct TextureViewDesc {
    TextureType type = TextureType::Texture2D;
    Format format = Format::Undefined; // Undefined: the texture's format
    u32 baseMip = 0;
    u32 mipCount = 0; // 0: all from baseMip
    u32 baseLayer = 0;
    u32 layerCount = 0; // 0: all from baseLayer
    TextureAspect aspect = TextureAspect::Auto;
    const char* debugName = nullptr;
};

TextureView* createTextureView(Device* device, Texture* texture, const TextureViewDesc& desc);
void destroyTextureView(Device* device, TextureView* view);
Texture* viewTexture(const TextureView* view);

// --- Samplers --------------------------------------------------------------------------------

enum class Filter : u8 { Nearest, Linear };
enum class AddressMode : u8 { Repeat, MirrorRepeat, ClampToEdge, ClampToBorder };
enum class BorderColor : u8 { TransparentBlack, OpaqueBlack, OpaqueWhite };

struct SamplerDesc {
    Filter minFilter = Filter::Linear;
    Filter magFilter = Filter::Linear;
    Filter mipFilter = Filter::Linear;
    AddressMode addressU = AddressMode::Repeat;
    AddressMode addressV = AddressMode::Repeat;
    AddressMode addressW = AddressMode::Repeat;
    f32 mipLodBias = 0.0f;
    f32 minLod = 0.0f;
    f32 maxLod = 1000.0f;
    f32 maxAnisotropy = 1.0f;          // > 1 enables anisotropic filtering
    CompareOp compare = CompareOp::Never; // anything else makes a comparison (shadow) sampler
    BorderColor border = BorderColor::TransparentBlack;
    const char* debugName = nullptr;
};

Sampler* createSampler(Device* device, const SamplerDesc& desc);
void destroySampler(Device* device, Sampler* sampler);

// --- Bindless heap (Features::bindless) ------------------------------------------------------
//
// One descriptor set holds every texture view, sampler and storage buffer; shaders index it
// with integers passed in push constants or buffers. Bind bindlessGroup() at the set index the
// shaders declare. Bindings, in Slang:
//   [[vk::binding(0, S)]] Texture2D gTextures[];          (also TextureCube, Texture2DArray, Texture3D)
//   [[vk::binding(1, S)]] RWTexture2D<float4> gImages[];
//   [[vk::binding(2, S)]] SamplerState gSamplers[];
//   [[vk::binding(3, S)]] ByteAddressBuffer gBuffers[];   (or StructuredBuffer<T>)
// Resources get their indices at creation; kInvalidBindlessIndex without bindless support.

u32 bindlessTextureIndex(const TextureView* view); // views of Sampled textures
u32 bindlessImageIndex(const TextureView* view);   // views of Storage textures (single mip)
u32 bindlessSamplerIndex(const Sampler* sampler);
u32 bindlessBufferIndex(const Buffer* buffer);     // Storage buffers
BindGroupLayout* bindlessLayout(Device* device);
BindGroup* bindlessGroup(Device* device);

// --- Bind groups (descriptor sets / WebGPU bind groups) ----------------------------------------

enum class BindingType : u8 {
    UniformBuffer,
    StorageBuffer,         // read-write
    ReadOnlyStorageBuffer,
    SampledTexture,
    StorageTexture,
    Sampler,
    ComparisonSampler,
    AccelerationStructure,
    InputAttachment,
};

enum class TextureSampleType : u8 { Float, UnfilterableFloat, Depth, Uint, Sint };
enum class StorageAccess : u8 { ReadWrite, ReadOnly, WriteOnly };

struct BindGroupLayoutEntry {
    u32 binding = 0;
    BindingType type = BindingType::UniformBuffer;
    ShaderStage stages = ShaderStage::All;
    u32 count = 1;
    bool dynamicOffset = false; // uniform buffers: offset given at bind time
    // Textures (WebGPU needs these in the layout):
    TextureType viewType = TextureType::Texture2D;
    TextureSampleType sampleType = TextureSampleType::Float;
    bool multisampled = false;
    Format storageFormat = Format::RGBA8Unorm;
    StorageAccess storageAccess = StorageAccess::ReadWrite;
    u32 inputAttachmentIndex = 0;
};

struct BindGroupLayoutDesc {
    Span<const BindGroupLayoutEntry> entries;
    const char* debugName = nullptr;
};

BindGroupLayout* createBindGroupLayout(Device* device, const BindGroupLayoutDesc& desc);
void destroyBindGroupLayout(Device* device, BindGroupLayout* layout);

struct BindGroupEntry {
    u32 binding = 0;
    u32 arrayElement = 0;
    Buffer* buffer = nullptr;
    u64 offset = 0;
    u64 size = 0; // 0: to the end (dynamic uniform buffers: the size of one element)
    TextureView* texture = nullptr;
    Sampler* sampler = nullptr;
    AccelerationStructure* accelerationStructure = nullptr;
};

struct BindGroupDesc {
    BindGroupLayout* layout = nullptr;
    Span<const BindGroupEntry> entries;
    const char* debugName = nullptr;
};

// Bind groups are immutable; create a new one to change what is bound.
BindGroup* createBindGroup(Device* device, const BindGroupDesc& desc);
void destroyBindGroup(Device* device, BindGroup* group);

} // namespace nt::rhi
