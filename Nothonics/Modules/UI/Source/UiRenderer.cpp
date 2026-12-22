#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/UiRenderer.h>

#include "UI.uiFragment.h"
#include "UI.uiVertex.h"

namespace nt::ui {

using namespace rhi;

namespace {
struct View {
    Vec2 scale, offset;
    u32 outputSpace;
    f32 paperWhite;
};
} // namespace

Result<void> UiRenderer::initialize(Device* device, Format colorFormat, ColorSpace colorSpace) {
    m_device = device;
    m_colorSpace = colorSpace;
    if (colorFormat == Format::Undefined) colorFormat = swapchainFormat(device);

    BindGroupLayoutEntry entries[2];
    entries[0].binding = 0;
    entries[0].type = BindingType::SampledTexture;
    entries[1].binding = 1;
    entries[1].type = BindingType::Sampler;
    m_groupLayout = createBindGroupLayout(device, {entries, "UI texture"});
    BindGroupLayout* groups[] = {m_groupLayout, m_groupLayout};
    m_layout = createPipelineLayout(device, {groups, sizeof(View), "UI"});
    m_vertex = createShaderModule(device, kUI_uiVertex, "uiVertex");
    m_fragment = createShaderModule(device, kUI_uiFragment, "uiFragment");

    m_pipeline = createPipeline(colorFormat);

    SamplerDesc sampler;
    sampler.addressU = sampler.addressV = sampler.addressW = AddressMode::ClampToEdge;
    sampler.debugName = "UI (linear)";
    m_linear = createSampler(device, sampler);
    sampler.minFilter = sampler.magFilter = sampler.mipFilter = Filter::Nearest;
    sampler.debugName = "UI (nearest)";
    m_nearest = createSampler(device, sampler);

    TextureDesc white;
    white.format = Format::RGBA8Unorm;
    white.width = white.height = 1;
    white.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    white.debugName = "UI white";
    m_white = createTexture(device, white);
    if (!m_pipeline || !m_linear || !m_nearest || !m_white) {
        shutdown();
        return makeError("Failed to create the UI pipeline");
    }
    const u32 pixel = 0xFFFFFFFFu;
    uploadTexture(device, m_white, 0, 0, 1, &pixel);
    m_images.push(createImageGroup(textureView(m_white), false));
    return {};
}

Pipeline* UiRenderer::createPipeline(Format format) {
    const VertexAttribute attributes[] = {
        {0, Format::RGBA32Float, __builtin_offsetof(DrawList::Quad, rect)},
        {1, Format::RGBA32Float, __builtin_offsetof(DrawList::Quad, uv)},
        {2, Format::RGBA32Float, __builtin_offsetof(DrawList::Quad, shape)},
        {3, Format::RGBA32Uint, __builtin_offsetof(DrawList::Quad, colors)},
    };
    const VertexBufferLayout instances{sizeof(DrawList::Quad), true, attributes};
    const ColorTargetState target{format, BlendState::alpha()};
    GraphicsPipelineDesc desc;
    desc.layout = m_layout;
    desc.vertex = m_vertex;
    desc.fragment = m_fragment;
    desc.vertexBuffers = {&instances, 1};
    desc.colorTargets = {&target, 1};
    desc.debugName = "UI";
    return createGraphicsPipeline(m_device, desc);
}

void UiRenderer::shutdown() {
    if (!m_device) return;
    for (BindGroup* group : m_images) {
        if (group) destroyBindGroup(m_device, group);
    }
    m_images.clear();
    if (m_atlasGroup) destroyBindGroup(m_device, m_atlasGroup);
    if (m_atlas) destroyTexture(m_device, m_atlas);
    if (m_white) destroyTexture(m_device, m_white);
    if (m_pipeline) destroyPipeline(m_device, m_pipeline);
    if (m_texturePipeline) destroyPipeline(m_device, m_texturePipeline);
    if (m_layout) destroyPipelineLayout(m_device, m_layout);
    if (m_groupLayout) destroyBindGroupLayout(m_device, m_groupLayout);
    if (m_vertex) destroyShaderModule(m_device, m_vertex);
    if (m_fragment) destroyShaderModule(m_device, m_fragment);
    if (m_linear) destroySampler(m_device, m_linear);
    if (m_nearest) destroySampler(m_device, m_nearest);
    *this = UiRenderer();
}

BindGroup* UiRenderer::createImageGroup(TextureView* view, bool pixelArt) {
    BindGroupEntry entries[2];
    entries[0].binding = 0;
    entries[0].texture = view;
    entries[1].binding = 1;
    entries[1].sampler = pixelArt ? m_nearest : m_linear;
    return createBindGroup(m_device, {m_groupLayout, entries, "UI texture"});
}

ImageId UiRenderer::addImage(TextureView* view, bool pixelArt) {
    BindGroup* group = view ? createImageGroup(view, pixelArt) : nullptr;
    if (!group) return 0;
    for (u32 i = 1; i < m_images.size(); ++i) {
        if (m_images[i]) continue;
        m_images[i] = group;
        return i;
    }
    m_images.push(group);
    return m_images.size() - 1;
}

void UiRenderer::removeImage(ImageId image) {
    if (image == 0 || image >= m_images.size() || !m_images[image]) return;
    destroyBindGroup(m_device, m_images[image]);
    m_images[image] = nullptr;
}

void UiRenderer::createAtlas(u32 height) {
    if (m_atlasGroup) destroyBindGroup(m_device, m_atlasGroup);
    if (m_atlas) destroyTexture(m_device, m_atlas);
    m_atlasGroup = nullptr;
    TextureDesc desc;
    desc.format = Format::R8Unorm;
    desc.width = GlyphAtlas::kWidth;
    desc.height = height;
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    desc.debugName = "Glyphs";
    m_atlas = createTexture(m_device, desc);
    if (!m_atlas) return;
    m_atlasGroup = createImageGroup(textureView(m_atlas), false);
    m_atlasHeight = height;
    m_atlasNew = true;
}

void UiRenderer::prepare(CommandList* commands, GlyphAtlas& atlas) {
    if (!m_device) return;
    if (!m_atlas || m_atlasHeight != atlas.height()) createAtlas(atlas.height());
    if (!m_atlas) return;
    u32 first = 0, rows = 0;
    const bool changed = atlas.takeChanges(first, rows);
    if (m_atlasNew) {
        first = 0;
        rows = atlas.height();
    } else if (!changed) {
        return;
    }
    static_assert(GlyphAtlas::kWidth % 256 == 0, "rows as the copy wants them");
    const TransientAllocation staging = allocateTransient(m_device, static_cast<u64>(rows) * GlyphAtlas::kWidth, 256);
    if (!staging.cpu) return;
    copyMemory(staging.cpu, atlas.pixels() + first * GlyphAtlas::kWidth, static_cast<usize>(rows) * GlyphAtlas::kWidth);
    cmdBarrier(commands, TextureBarrier{m_atlas, m_atlasNew ? ResourceState::Undefined : ResourceState::ShaderRead, ResourceState::CopyDest});
    TextureRegion region;
    region.y = first;
    region.width = GlyphAtlas::kWidth;
    region.height = rows;
    region.depth = 1;
    cmdCopyBufferToTexture(commands, staging.buffer, staging.offset, GlyphAtlas::kWidth, m_atlas, region);
    cmdBarrier(commands, TextureBarrier{m_atlas, ResourceState::CopyDest, ResourceState::ShaderRead});
    m_atlasNew = false;
}

void UiRenderer::render(CommandList* commands, const DrawList& list, platform::Extent2D target) {
    draw(commands, list, target, m_pipeline, m_colorSpace);
}

void UiRenderer::renderToTexture(CommandList* commands, const DrawList& list, platform::Extent2D target) {
    if (!m_texturePipeline && m_device) m_texturePipeline = createPipeline(Format::RGBA8Srgb);
    if (m_texturePipeline) draw(commands, list, target, m_texturePipeline, ColorSpace::SrgbNonLinear);
}

void UiRenderer::draw(CommandList* commands, const DrawList& list, platform::Extent2D target, Pipeline* pipeline, ColorSpace space) {
    const u32 count = list.quads().size();
    if (!m_atlasGroup || m_atlasNew || count == 0 || target.width == 0 || target.height == 0) return;
    const TransientAllocation quads = allocateTransient(m_device, sizeof(DrawList::Quad) * static_cast<u64>(count), 16);
    if (!quads.cpu) return;
    copyMemory(quads.cpu, list.quads().data(), sizeof(DrawList::Quad) * static_cast<usize>(count));
    const f32 width = static_cast<f32>(target.width), height = static_cast<f32>(target.height);
    const View view{{2.0f / width, -2.0f / height}, {-1.0f, 1.0f}, static_cast<u32>(space), paperWhite};
    cmdBindPipeline(commands, pipeline);
    cmdPushConstants(commands, &view, sizeof(view));
    cmdBindVertexBuffer(commands, 0, quads.buffer, quads.offset);
    cmdBindGroup(commands, 0, m_atlasGroup);
    u32 bound = kMaxU32;
    for (const DrawList::Command& command : list.commands()) {
        const i32 left = static_cast<i32>(clamp(command.clip.min.x, 0.0f, width)), right = static_cast<i32>(clamp(command.clip.max.x, 0.0f, width));
        const i32 top = static_cast<i32>(clamp(command.clip.min.y, 0.0f, height)), bottom = static_cast<i32>(clamp(command.clip.max.y, 0.0f, height));
        if (right <= left || bottom <= top) continue;
        const u32 image = command.image < m_images.size() && m_images[command.image] ? command.image : 0;
        if (image != bound) {
            cmdBindGroup(commands, 1, m_images[image]);
            bound = image;
        }
        cmdSetScissor(commands, left, top, static_cast<u32>(right - left), static_cast<u32>(bottom - top));
        cmdDraw(commands, 6, command.count, 0, command.first);
    }
    cmdSetScissor(commands, 0, 0, target.width, target.height);
}

} // namespace nt::ui
