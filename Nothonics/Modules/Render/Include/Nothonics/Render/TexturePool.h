#pragma once

#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/Render/Image.h>

// The textures materials use. With bindless resources (desktop) each is a texture of its own, of any
// size and format. Elsewhere (Web, mobile) they are layers of texture arrays in four sizes, 256 to
// 2048: a texture goes into the smallest that holds it, scaled to fill the layer, and larger ones are
// scaled down. Arrays grow as needed.
//
// Streaming: textures whose larger levels are in files of their own (the cooker does this) start small. With bindless
// resources, the levels that the cameras are near enough to see are loaded in the background, within a budget:
//
//   scene.textures().setAssets(&assets);          // the Engine does this
//   scene.textures().setBudget(1024ull << 20);

namespace nt::render {

using TextureId = u32;

// The format of a texture asset on the GPU, and whether this GPU reads it.
rhi::Format gpuFormat(asset::TextureFormat format, bool srgb);
bool gpuReads(rhi::Device* device, rhi::Format format);

inline constexpr TextureId kNoTexture = 0xFFFFFFFFu;

// Pixels in a GPU format, for textures that are compressed or carry their own mips.
struct TextureData {
    u32 width = 0;
    u32 height = 0;
    rhi::Format format = rhi::Format::RGBA8Unorm;
    u32 mipLevels = 1;   // 1: the rest is generated (not for compressed formats)
    Span<const u8> data; // every mip, largest first, tightly packed
};

class TexturePool {
public:
    struct Desc {
        u32 maxTextures = 16384;
    };

    bool initialize(rhi::Device* device, const Desc& desc);
    void shutdown();

    // The pixels are copied and reach the GPU with the next frame. `srgb`: color (base color, emissive);
    // otherwise data (normals, roughness, masks). kNoTexture when the pool is full.
    TextureId add(const Image& image, bool srgb, const char* name = nullptr);
    // Without bindless only RGBA8 formats: check supports().
    TextureId add(const TextureData& texture, const char* name = nullptr);
    // One layer of a texture from a file. Formats the GPU cannot read are unpacked first (not BC6H).
    TextureId add(const asset::Texture& texture, const char* name = nullptr, u32 layer = 0);
    bool supports(rhi::Format format) const;
    // A texture that shows what is rendered to target(id), an sRGB color target of this size: use it as
    // RenderView::target. Materials show the last finished picture, so a view may even see itself.
    // The target is kept in ShaderRead between uses (RenderView::targetState).
    TextureId addTarget(u32 width, u32 height, const char* name = nullptr);
    rhi::Texture* target(TextureId id) const { return alive(id) ? m_textures[id].target : nullptr; }
    void remove(TextureId id);
    bool alive(TextureId id) const { return id < m_textures.size() && m_textures[id].used; }
    u32 count() const { return m_count; }
    u64 gpuBytes() const { return m_gpuBytes; }

    // Where the levels of streamed textures come from. Without it they stay small. Must outlive the pool, or be taken back.
    void setAssets(asset::AssetManager* assets) { m_assets = assets; }
    // GPU memory for streamed textures. If all that is wanted takes more, everything gets a little less detail.
    void setBudget(u64 bytes) { m_budget = bytes; }
    u64 budget() const { return m_budget; }
    u64 streamedBytes() const { return m_streamedBytes; }
    u32 streamedCount() const { return m_streams.size(); }
    u32 streamingLoads() const; // levels being read, and textures on their way to the GPU
    u32 droppedLevels() const { return m_bias; } // of every texture, for want of memory
    // The scene finds out what its instances need. For other uses: asks for a level (0: the largest) once more every frame.
    void want(TextureId id, f32 mip);
    u32 residentMip(TextureId id) const; // the largest level that is there

    // --- The renderer's side ---------------------------------------------------------------------
    static constexpr u32 kSizes = 4;
    static constexpr u32 kSmallestSize = 256;
    bool bindless() const { return m_bindless; }
    // What shaders take as a texture index; kNoTexture for removed textures.
    u32 gpuIndex(TextureId id) const { return alive(id) ? m_textures[id].gpuIndex : kNoTexture; }
    // The texture with this target, or kNoTexture.
    TextureId findTarget(const rhi::Texture* target) const;
    // Where the texture's pixels are.
    rhi::Texture* gpuTexture(TextureId id, u32& layer) const;
    // Once per frame. `everyUseSeen`: want() was called for all uses since the last time. True if indices changed.
    bool stream(bool everyUseSeen);
    bool isStreamed(TextureId id) const { return alive(id) && m_textures[id].stream != kNoStream; }
    u32 fullSize(TextureId id) const { return max(m_streams[m_textures[id].stream].width, m_streams[m_textures[id].stream].height); }
    // Records the copies of new textures.
    void upload(rhi::CommandList* commands);
    // The array of a size class (0 to kSizes - 1), without bindless.
    rhi::TextureView* arrayView(bool srgb, u32 size) const { return rhi::textureView(m_arrays[srgb ? 0 : 1][size].texture); }

private:
    static constexpr u32 kNoStream = 0xFFFFFFFFu;
    struct Entry {
        rhi::Texture* texture = nullptr; // bindless
        rhi::Texture* target = nullptr;
        u32 gpuIndex = kNoTexture;
        u64 bytes = 0;
        u32 stream = kNoStream; // of m_streams
        bool srgb = false;
        bool used = false;
        bool uploaded = false; // bindless: its first pixels are on the GPU
    };
    struct Stream {
        TextureId id = kNoTexture;
        String path;
        rhi::Format format = rhi::Format::RGBA8Unorm;
        u32 width = 0, height = 0, mips = 1; // in full
        u32 tail = 0;     // the first level that is always there
        u32 resident = 0; // the first level that is there
        u32 target = 0;   // that should be
        f32 wanted = 0.0f, next = 0.0f; // the lowest level asked for: in the last round, and so far in this one
        rhi::Texture* arriving = nullptr; // larger, with its new levels on their way to the GPU
        u32 arrivingFirst = 0;
        u64 ticket = 0;
        bool failed = false;
        Array<asset::AssetHandle<asset::Blob>> levels; // those being loaded
    };
    // A streamed texture that got a new size: levels move over from the old one.
    struct Resize {
        TextureId id = kNoTexture;
        rhi::Texture* old = nullptr;
        u32 oldFirst = 0, first = 0;
    };
    struct Pending {
        TextureId id = kNoTexture;
        rhi::Format format = rhi::Format::RGBA8Unorm;
        u32 width = 0, height = 0, mipLevels = 1;
        Array<u8> data;
    };
    struct TextureArray {
        rhi::Texture* texture = nullptr;
        u32 capacity = 0;
        u32 used = 0; // layers handed out so far, free ones included
        Array<u32> freeLayers;
    };

    TextureId allocate(bool srgb);
    TextureId addLayer(const Image& image, bool srgb);
    void grow(rhi::CommandList* commands, bool srgb, u32 size);
    void addStream(TextureId id, const asset::Texture& texture, rhi::Format format);
    void removeStream(TextureId id);
    void chooseLevels();
    rhi::Texture* createResized(const Stream& stream, u32 first);
    bool replaceStreamed(Stream& stream, rhi::Texture* texture, u32 first);
    void uploadResizes(rhi::CommandList* commands);
    u64 levelBytes(const Stream& stream, u32 firstMip) const;

    rhi::Device* m_device = nullptr;
    Desc m_desc;
    bool m_bindless = false;
    Array<Entry> m_textures;
    Array<TextureId> m_free;
    Array<Pending> m_pending;
    Array<TextureId> m_targets;
    bool m_addingTarget = false;
    Array<rhi::Texture*> m_newTargets; // not in ShaderRead yet
    TextureArray m_arrays[2][kSizes]; // color, data
    u32 m_count = 0;
    u64 m_gpuBytes = 0;
    asset::AssetManager* m_assets = nullptr;
    Array<Stream> m_streams;
    Array<Resize> m_resizes;
    u64 m_budget = 512ull << 20;
    u64 m_streamedBytes = 0;
    u32 m_bias = 0;
    bool m_addingStream = false;
};

} // namespace nt::render
