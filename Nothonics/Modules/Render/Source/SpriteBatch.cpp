#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Render/SpriteBatch.h>

#include "FeatureCommon.h"
#include "Sprites.spriteFragment.h"
#include "Sprites.spriteVertex.h"
#include "Tiles.tileFragment.h"
#include "Tiles.tileVertex.h"

namespace nt::render {

using namespace rhi;

namespace {

struct alignas(16) TileParams { // must match TileParams in Tiles.slang
    Vec2 origin, tileSize;
    u32 mapSize[2];
    u32 columns, animations;
    Vec4 color;
    Vec2 pictureSize, pictureStep, margin, halfTexel;
    Vec4 animation[16];
};
static_assert(sizeof(TileParams) == 336, "Must match TileParams in Tiles.slang");

} // namespace

Result<void> SpriteBatch::initialize(Device* device, u32 maxSprites, Format colorFormat) {
    m_device = device;
    m_maxSprites = maxSprites;
    m_sprites.reserve(maxSprites);
    if (colorFormat == Format::Undefined) colorFormat = swapchainFormat(device);

    BindGroupLayoutEntry entries[2];
    entries[0].binding = 0;
    entries[0].type = BindingType::SampledTexture;
    entries[1].binding = 1;
    entries[1].type = BindingType::Sampler;
    m_layout = createBindGroupLayout(device, {entries, "Sprite texture"});
    BindGroupLayout* groups[] = {m_layout};
    m_pipelineLayout = createPipelineLayout(device, {groups, sizeof(ViewParams), "SpriteBatch"});
    m_vertex = createShaderModule(device, kSprites_spriteVertex, "spriteVertex");
    m_fragment = createShaderModule(device, kSprites_spriteFragment, "spriteFragment");

    const VertexAttribute attributes[] = {
        {0, Format::RGBA32Float, __builtin_offsetof(Instance, positionSize)},
        {1, Format::RGBA32Float, __builtin_offsetof(Instance, originRotation)},
        {2, Format::RGBA32Float, __builtin_offsetof(Instance, uvRect)},
        {3, Format::RGBA32Float, __builtin_offsetof(Instance, color)},
    };
    const VertexBufferLayout instanceLayout{sizeof(Instance), true, attributes};
    const ColorTargetState target{colorFormat, BlendState::alpha()};
    GraphicsPipelineDesc desc;
    desc.layout = m_pipelineLayout;
    desc.vertex = m_vertex;
    desc.fragment = m_fragment;
    desc.vertexBuffers = {&instanceLayout, 1};
    desc.colorTargets = {&target, 1};
    desc.debugName = "SpriteBatch";
    m_pipeline = createGraphicsPipeline(device, desc);

    const BindGroupLayoutEntry tiles[] = {feature::bufferBinding(0, BindingType::UniformBuffer), feature::bufferBinding(1, BindingType::ReadOnlyStorageBuffer)};
    m_tileLayout = createBindGroupLayout(device, {tiles, "Tiles"});
    BindGroupLayout* tileGroups[] = {m_layout, m_tileLayout};
    m_tilePipelineLayout = createPipelineLayout(device, {tileGroups, sizeof(ViewParams), "Tiles"});
    m_tileVertex = createShaderModule(device, kTiles_tileVertex, "tileVertex");
    m_tileFragment = createShaderModule(device, kTiles_tileFragment, "tileFragment");
    desc.layout = m_tilePipelineLayout;
    desc.vertex = m_tileVertex;
    desc.fragment = m_tileFragment;
    desc.vertexBuffers = {};
    desc.debugName = "Tiles";
    m_tilePipeline = createGraphicsPipeline(device, desc);

    SamplerDesc sampler;
    sampler.addressU = sampler.addressV = sampler.addressW = AddressMode::ClampToEdge;
    sampler.debugName = "Sprites (linear)";
    m_linear = createSampler(device, sampler);
    sampler.minFilter = sampler.magFilter = sampler.mipFilter = Filter::Nearest;
    sampler.debugName = "Sprites (nearest)";
    m_nearest = createSampler(device, sampler);
    if (!m_pipeline || !m_tilePipeline || !m_linear || !m_nearest) {
        shutdown();
        return makeError("Failed to create the sprite pipeline");
    }
    return {};
}

void SpriteBatch::shutdown() {
    if (!m_device) return;
    for (Texture& t : m_textures) {
        if (t.group) destroyBindGroup(m_device, t.group);
        if (t.texture) destroyTexture(m_device, t.texture);
    }
    m_textures.clear();
    m_freeTextures.clear();
    for (const TileBuffer& t : m_tileBuffers) destroyBuffer(m_device, t.buffer);
    m_tileBuffers.clear();
    m_tileDraws.clear();
    if (m_tilePipeline) destroyPipeline(m_device, m_tilePipeline);
    if (m_tilePipelineLayout) destroyPipelineLayout(m_device, m_tilePipelineLayout);
    if (m_tileLayout) destroyBindGroupLayout(m_device, m_tileLayout);
    if (m_tileVertex) destroyShaderModule(m_device, m_tileVertex);
    if (m_tileFragment) destroyShaderModule(m_device, m_tileFragment);
    m_tilePipeline = nullptr;
    m_tilePipelineLayout = nullptr;
    m_tileLayout = nullptr;
    m_tileVertex = m_tileFragment = nullptr;
    if (m_pipeline) destroyPipeline(m_device, m_pipeline);
    if (m_pipelineLayout) destroyPipelineLayout(m_device, m_pipelineLayout);
    if (m_layout) destroyBindGroupLayout(m_device, m_layout);
    if (m_vertex) destroyShaderModule(m_device, m_vertex);
    if (m_fragment) destroyShaderModule(m_device, m_fragment);
    if (m_linear) destroySampler(m_device, m_linear);
    if (m_nearest) destroySampler(m_device, m_nearest);
    m_pipeline = nullptr;
    m_pipelineLayout = nullptr;
    m_layout = nullptr;
    m_vertex = m_fragment = nullptr;
    m_linear = m_nearest = nullptr;
    m_device = nullptr;
}

SpriteTexture SpriteBatch::addTexture(const Image& image, bool pixelArt) {
    if (image.width == 0 || image.height == 0) return kInvalidSpriteTexture;
    TextureDesc desc;
    desc.format = Format::RGBA8Srgb;
    desc.width = image.width;
    desc.height = image.height;
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    desc.debugName = "Sprite texture";
    Texture t;
    t.texture = createTexture(m_device, desc);
    if (!t.texture) return kInvalidSpriteTexture;
    uploadTexture(m_device, t.texture, 0, 0, 1, image.pixels.data());
    BindGroupEntry entries[2];
    entries[0].binding = 0;
    entries[0].texture = textureView(t.texture);
    entries[1].binding = 1;
    entries[1].sampler = pixelArt ? m_nearest : m_linear;
    t.group = createBindGroup(m_device, {m_layout, entries, "Sprite texture"});
    t.size = Vec2{static_cast<f32>(image.width), static_cast<f32>(image.height)};
    SpriteTexture id;
    if (!m_freeTextures.empty()) {
        id = m_freeTextures.back();
        m_freeTextures.pop();
        m_textures[id] = t;
    } else {
        id = m_textures.size();
        m_textures.push(t);
    }
    return id;
}

void SpriteBatch::removeTexture(SpriteTexture texture) {
    if (texture >= m_textures.size() || !m_textures[texture].texture) return;
    Texture& t = m_textures[texture];
    destroyBindGroup(m_device, t.group);
    destroyTexture(m_device, t.texture);
    t = Texture{};
    m_freeTextures.push(texture);
}

Vec2 SpriteBatch::textureSize(SpriteTexture texture) const { return m_textures[texture].size; }

void SpriteBatch::beginFrame() {
    m_frameUsed = 0;
    m_sprites.clear();
    m_tileDraws.clear();
    ++m_frame;
    // Of maps that are gone, or have not been seen for a while.
    for (u32 i = 0; i < m_tileBuffers.size();) {
        if (m_frame - m_tileBuffers[i].lastUsed > 120) {
            destroyBuffer(m_device, m_tileBuffers[i].buffer);
            m_tileBuffers.removeAtSwap(i);
        } else {
            ++i;
        }
    }
}

// The tiles on the GPU, up to date.
Buffer* SpriteBatch::tileBuffer(const TileMap& map) {
    TileBuffer* found = nullptr;
    for (TileBuffer& t : m_tileBuffers) {
        if (t.map == map.id()) found = &t;
    }
    if (!found) {
        BufferDesc desc;
        desc.size = map.tiles().size() * sizeof(Tile);
        desc.usage = BufferUsage::Storage | BufferUsage::CopyDest;
        desc.debugName = "Tile map";
        Buffer* const buffer = createBuffer(m_device, desc);
        if (!buffer) return nullptr;
        found = &m_tileBuffers.push(TileBuffer{map.id(), buffer, 0, 0});
    }
    found->lastUsed = m_frame;
    const usize row = map.width() * sizeof(Tile);
    u32 first = 0, end = 0;
    if (map.changes(found->version, first, end)) uploadBuffer(m_device, found->buffer, first * row, map.tiles().data() + static_cast<usize>(first) * map.width(), (end - first) * row);
    return found->buffer;
}

void SpriteBatch::drawTiles(const TileMap& map, const TileSet& set, const TileMapPlace& place) {
    if (set.texture >= m_textures.size() || !m_textures[set.texture].group || set.tileWidth == 0 || set.tileHeight == 0) return;
    const Vec2 size = m_textures[set.texture].size;
    TileParams p{};
    p.origin = place.origin;
    p.tileSize = Vec2{place.tileSize.x, m_screen ? place.tileSize.y : -place.tileSize.y};
    p.mapSize[0] = map.width();
    p.mapSize[1] = map.height();
    const f32 step = static_cast<f32>(set.tileWidth + set.spacing);
    p.columns = max(static_cast<u32>((size.x - 2.0f * static_cast<f32>(set.margin) + static_cast<f32>(set.spacing)) / step), 1u);
    p.color = Vec4{place.color.r, place.color.g, place.color.b, place.color.a};
    p.pictureSize = Vec2{static_cast<f32>(set.tileWidth), static_cast<f32>(set.tileHeight)} / size;
    p.pictureStep = Vec2{step, static_cast<f32>(set.tileHeight + set.spacing)} / size;
    p.margin = Vec2{static_cast<f32>(set.margin), static_cast<f32>(set.margin)} / size;
    p.halfTexel = Vec2{0.5f, 0.5f} / size;
    for (const TileAnimation& a : set.animations) {
        if (p.animations == 16 || a.count == 0) break;
        const u64 shown = static_cast<u64>(max(place.time, 0.0) * static_cast<f64>(a.picturesPerSecond)) % a.count;
        p.animation[p.animations++] = Vec4{static_cast<f32>(a.first), static_cast<f32>(a.count), static_cast<f32>(shown), 0.0f};
    }
    TileDraw draw{&map, set.texture, allocateTransient(m_device, sizeof(p), 256)};
    if (!draw.params.cpu) return;
    __builtin_memcpy(draw.params.cpu, &p, sizeof(p));
    m_tileDraws.push(draw);
    Pending item{};
    item.texture = 0; // sorts before the sprites of the layer
    item.layer = place.layer;
    item.order = m_sprites.size();
    item.tiles = m_tileDraws.size();
    m_sprites.push(item);
}

void SpriteBatch::begin(const Camera2D& camera, platform::Extent2D target) {
    m_sprites.clear();
    const f32 aspect = target.height > 0 ? static_cast<f32>(target.width) / static_cast<f32>(target.height) : 1.0f;
    const f32 scaleX = 2.0f / camera.viewWidth(aspect);
    const f32 scaleY = 2.0f / camera.viewHeight;
    m_view.scale = Vec2{scaleX, scaleY};
    m_view.offset = Vec2{-camera.center.x * scaleX, -camera.center.y * scaleY};
    m_screen = false;
}

void SpriteBatch::beginScreen(platform::Extent2D target) {
    m_sprites.clear();
    const f32 width = target.width > 0 ? static_cast<f32>(target.width) : 1.0f;
    const f32 height = target.height > 0 ? static_cast<f32>(target.height) : 1.0f;
    m_view.scale = Vec2{2.0f / width, -2.0f / height};
    m_view.offset = Vec2{-1.0f, 1.0f};
    m_screen = true;
}

void SpriteBatch::draw(SpriteTexture texture, const Sprite& sprite) {
    if (texture >= m_textures.size() || !m_textures[texture].group) return;
    if (m_frameUsed + m_sprites.size() >= m_maxSprites) return;
    Pending p;
    p.instance.positionSize = Vec4{sprite.position.x, sprite.position.y, sprite.size.x, sprite.size.y};
    p.instance.originRotation = Vec4{sprite.origin.x, sprite.origin.y, sprite.rotation, 0.0f};
    // Screen batches grow y downward, so the image's top is at the sprite's -y end.
    p.instance.uvRect = m_screen ? Vec4{sprite.uv.x, sprite.uv.w, sprite.uv.z, sprite.uv.y} : sprite.uv;
    p.instance.color = Vec4{sprite.color.r, sprite.color.g, sprite.color.b, sprite.color.a};
    p.texture = texture;
    p.layer = sprite.layer;
    p.order = m_sprites.size();
    m_sprites.push(p);
}

void SpriteBatch::draw(SpriteTexture texture, Vec2 position, Vec2 size, LinearColor color) {
    Sprite s;
    s.position = position;
    s.size = size;
    s.color = color;
    draw(texture, s);
}

void SpriteBatch::render(CommandList* commands) {
    m_drawCalls = 0;
    const u32 count = m_sprites.size();
    if (count == 0) return;
    // Layer, then texture (fewer draws), then submission order (stable within a layer and texture).
    m_order.resize(count);
    for (u32 i = 0; i < count; ++i) m_order[i] = i;
    const Pending* sprites = m_sprites.data();
    sort(Span<u32>(m_order.data(), count), [sprites](u32 a, u32 b) {
        const Pending& x = sprites[a];
        const Pending& y = sprites[b];
        if (x.layer != y.layer) return x.layer < y.layer;
        if ((x.tiles != 0) != (y.tiles != 0)) return x.tiles != 0;
        if (x.tiles != 0) return x.order < y.order;
        if (x.texture != y.texture) return x.texture < y.texture;
        return x.order < y.order;
    });
    const TransientAllocation instances = allocateTransient(m_device, sizeof(Instance) * count, 16);
    if (!instances.cpu) return;
    Instance* out = static_cast<Instance*>(instances.cpu);
    for (u32 i = 0; i < count; ++i) out[i] = m_sprites[m_order[i]].instance;
    Pipeline* bound = nullptr;
    const auto bind = [&](Pipeline* pipeline) {
        if (pipeline == bound) return;
        cmdBindPipeline(commands, pipeline);
        cmdPushConstants(commands, &m_view, sizeof(m_view));
        if (pipeline == m_pipeline) cmdBindVertexBuffer(commands, 0, instances.buffer, instances.offset);
        bound = pipeline;
    };
    u32 start = 0;
    while (start < count) {
        if (const u32 tiles = m_sprites[m_order[start]].tiles) {
            const TileDraw& draw = m_tileDraws[tiles - 1];
            if (Buffer* const map = tileBuffer(*draw.map)) {
                const BindGroupEntry entries[] = {feature::bufferEntry(0, draw.params.buffer, draw.params.offset, sizeof(TileParams)), feature::bufferEntry(1, map)};
                BindGroup* const group = createBindGroup(m_device, {m_tileLayout, entries, "Tiles"});
                bind(m_tilePipeline);
                cmdBindGroup(commands, 0, m_textures[draw.texture].group);
                cmdBindGroup(commands, 1, group);
                cmdDraw(commands, 6);
                destroyBindGroup(m_device, group);
                ++m_drawCalls;
            }
            ++start;
            continue;
        }
        bind(m_pipeline);
        const SpriteTexture texture = m_sprites[m_order[start]].texture;
        u32 end = start + 1;
        while (end < count && m_sprites[m_order[end]].texture == texture && m_sprites[m_order[end]].tiles == 0) ++end;
        cmdBindGroup(commands, 0, m_textures[texture].group);
        cmdDraw(commands, 6, end - start, 0, start);
        ++m_drawCalls;
        start = end;
    }
    m_frameUsed += count;
    m_sprites.clear();
}

} // namespace nt::render
