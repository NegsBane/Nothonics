#pragma once

// 2D sprite batching: textured, tinted, rotated quads, sorted by layer (then texture, keeping
// submission order within a layer) and drawn with one instanced draw per run of sprites that
// share a texture. Works like ShapeRenderer2D: per frame beginFrame(), then batches inside a
// render pass: begin(camera, extent) or beginScreen(extent) -> draw() -> render(commands).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Result.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Render/Camera2D.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Render/TileMap.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

inline constexpr SpriteTexture kInvalidSpriteTexture = 0xFFFFFFFFu;

struct Sprite {
    Vec2 position{};
    Vec2 size{1, 1};
    Vec2 origin{0.5f, 0.5f}; // the pivot within the sprite (0..1): position and rotation center
    f32 rotation = 0.0f;     // radians, counter-clockwise in world batches
    Vec4 uv{0, 0, 1, 1};     // u0, v0, u1, v1 (texture space, v down)
    LinearColor color{1, 1, 1, 1};
    f32 layer = 0.0f;        // higher layers draw on top
};

class SpriteBatch {
public:
    // colorFormat: the target's format (Undefined: the swapchain's).
    Result<void> initialize(rhi::Device* device, u32 maxSprites = 65536, rhi::Format colorFormat = rhi::Format::Undefined);
    void shutdown();

    // pixelArt: nearest filtering. Images are sRGB-encoded RGBA8.
    SpriteTexture addTexture(const Image& image, bool pixelArt = false);
    void removeTexture(SpriteTexture texture);
    Vec2 textureSize(SpriteTexture texture) const;

    void beginFrame();
    void begin(const Camera2D& camera, platform::Extent2D target);
    void beginScreen(platform::Extent2D target); // pixels, origin top-left, y down
    void draw(SpriteTexture texture, const Sprite& sprite);
    void draw(SpriteTexture texture, Vec2 position, Vec2 size, LinearColor color = {1, 1, 1, 1});
    // A layer of tiles (TileMap.h). The map is needed until render().
    void drawTiles(const TileMap& map, const TileSet& set, const TileMapPlace& place);
    void render(rhi::CommandList* commands);

    u32 spriteCount() const { return m_sprites.size(); }
    u32 lastDrawCalls() const { return m_drawCalls; }

private:
    struct alignas(16) Instance {
        Vec4 positionSize;
        Vec4 originRotation;
        Vec4 uvRect;
        Vec4 color;
    };
    static_assert(sizeof(Instance) == 64, "Must match SpriteInstance in Sprites.slang");
    struct Pending {
        Instance instance;
        SpriteTexture texture;
        f32 layer;
        u32 order;
        u32 tiles = 0; // 1 + index in m_tileDraws: not a sprite
    };
    struct TileDraw {
        const TileMap* map;
        SpriteTexture texture;
        rhi::TransientAllocation params;
    };
    struct TileBuffer { // of a map
        u64 map = 0;
        rhi::Buffer* buffer = nullptr;
        u64 lastUsed = 0; // m_frame
        u32 version = 0;
    };
    struct Texture {
        rhi::Texture* texture = nullptr;
        rhi::BindGroup* group = nullptr;
        Vec2 size{};
    };
    struct ViewParams {
        Vec2 scale;
        Vec2 offset;
    };

    rhi::Device* m_device = nullptr;
    rhi::BindGroupLayout* m_layout = nullptr;
    rhi::PipelineLayout* m_pipelineLayout = nullptr;
    rhi::ShaderModule* m_vertex = nullptr;
    rhi::ShaderModule* m_fragment = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    rhi::BindGroupLayout* m_tileLayout = nullptr;
    rhi::PipelineLayout* m_tilePipelineLayout = nullptr;
    rhi::ShaderModule* m_tileVertex = nullptr;
    rhi::ShaderModule* m_tileFragment = nullptr;
    rhi::Pipeline* m_tilePipeline = nullptr;
    Array<TileDraw> m_tileDraws;
    Array<TileBuffer> m_tileBuffers;
    u64 m_frame = 0;
    rhi::Buffer* tileBuffer(const TileMap& map);
    rhi::Sampler* m_linear = nullptr;
    rhi::Sampler* m_nearest = nullptr;
    Array<Texture> m_textures;
    Array<SpriteTexture> m_freeTextures;
    Array<Pending> m_sprites;
    Array<u32> m_order;
    u32 m_maxSprites = 0;
    u32 m_frameUsed = 0;
    u32 m_drawCalls = 0;
    ViewParams m_view{};
    bool m_screen = false;
};

} // namespace nt::render
