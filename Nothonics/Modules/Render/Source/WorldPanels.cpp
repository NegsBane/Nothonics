#include <Nothonics/Render/WorldPanels.h>

#include "FeatureCommon.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Renderer.h>

#include "WorldPanels.panelFragment.h"
#include "WorldPanels.panelVertex.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {

struct Corner {
    Vec4 position; // w: brightness
    Vec4 previous;
    Vec4 uv;
};

Vec3 cornerOf(const PanelPlace& place, Vec2 at) {
    return place.center + place.rotation.rotate({at.x * place.size.x * 0.5f, at.y * place.size.y * 0.5f, 0.0f});
}

} // namespace

struct WorldPanels::Gpu {
    GpuObjects objects;
    FrameGroups groups;
    BindGroupLayout* layout = nullptr;
    Pipeline* pipelines[2] = {}; // hidden by the scene, on top
    Sampler* sampler = nullptr;
};

WorldPanels::WorldPanels() = default;
WorldPanels::~WorldPanels() { shutdown(); }

bool WorldPanels::initialize(Renderer& renderer) {
    shutdown();
    m_device = renderer.device();
    m_gpu = makeUnique<Gpu>();
    Gpu& g = *m_gpu;
    g.objects.device = m_device;
    const BindGroupLayoutEntry entries[] = {textureBinding(0), samplerBinding(1), bufferBinding(2, BindingType::ReadOnlyStorageBuffer)};
    g.layout = g.objects.layout(entries, "World panels");
    BindGroupLayout* const groups[] = {renderer.frameLayout(), renderer.sceneLayout(), g.layout};
    PipelineLayout* const layout = g.objects.pipelineLayout(groups, 0, "World panels");
    const VertexAttribute attributes[] = {{0, Format::RGBA32Float, __builtin_offsetof(Corner, position)},
                                          {1, Format::RGBA32Float, __builtin_offsetof(Corner, previous)},
                                          {2, Format::RGBA32Float, __builtin_offsetof(Corner, uv)}};
    const VertexBufferLayout corners{sizeof(Corner), false, attributes};
    const ColorTargetState targets[] = {{kHdrFormat, BlendState::premultiplied()}, {kMotionFormat, BlendState::alpha()}};
    GraphicsPipelineDesc desc;
    desc.layout = layout;
    desc.vertex = g.objects.shader(kWorldPanels_panelVertex);
    desc.fragment = g.objects.shader(kWorldPanels_panelFragment);
    desc.vertexBuffers = {&corners, 1};
    desc.colorTargets = targets;
    desc.debugName = "World panels";
    for (u32 onTop = 0; onTop < 2 && !g.objects.failed; ++onTop) {
        desc.depth = depthTest(kDepthFormat, false);
        desc.depth.test = onTop == 0;
        g.pipelines[onTop] = g.objects.keep(createGraphicsPipeline(m_device, desc));
    }
    SamplerDesc sampler;
    sampler.addressU = sampler.addressV = sampler.addressW = AddressMode::ClampToEdge;
    sampler.maxAnisotropy = 8.0f; // read at an angle
    sampler.debugName = "World panels";
    g.sampler = createSampler(m_device, sampler);
    if (g.objects.failed || !g.sampler) {
        NT_LOG_ERROR("Render", "World panels: GPU objects could not be created");
        shutdown();
        return false;
    }
    return true;
}

void WorldPanels::shutdown() {
    if (!m_gpu) return;
    for (u32 i = 0; i < m_panels.size(); ++i) remove(i);
    m_panels.clear();
    m_gpu->groups.destroy(m_device);
    if (m_gpu->sampler) destroySampler(m_device, m_gpu->sampler);
    m_gpu->objects.destroy();
    m_gpu.reset();
    m_device = nullptr;
    m_frame = ~0ull;
}

PanelId WorldPanels::add(u32 width, u32 height) {
    if (!m_device) return kInvalidPanel;
    TextureDesc desc;
    desc.format = kFormat;
    desc.width = max(width, 1u);
    desc.height = max(height, 1u);
    for (u32 size = max(desc.width, desc.height); size > 1; size >>= 1) ++desc.mipLevels;
    desc.usage = TextureUsage::ColorAttachment | TextureUsage::Sampled | TextureUsage::CopySource | TextureUsage::CopyDest;
    desc.debugName = "World panel";
    Panel panel;
    panel.texture = createTexture(m_device, desc);
    if (!panel.texture) return kInvalidPanel;
    TextureViewDesc view;
    view.mipCount = 1;
    view.debugName = "World panel";
    panel.target = createTextureView(m_device, panel.texture, view);
    u32 id = 0;
    while (id < m_panels.size() && m_panels[id].texture) ++id;
    if (id == m_panels.size()) m_panels.push(panel);
    else m_panels[id] = panel;
    return id;
}

void WorldPanels::remove(PanelId id) {
    if (id >= m_panels.size() || !m_panels[id].texture) return;
    if (m_panels[id].target) destroyTextureView(m_device, m_panels[id].target);
    destroyTexture(m_device, m_panels[id].texture);
    m_panels[id] = {};
}

void WorldPanels::place(PanelId id, const PanelPlace& place) {
    if (id < m_panels.size()) m_panels[id].place = place;
}

platform::Extent2D WorldPanels::extent(PanelId id) const {
    if (id >= m_panels.size() || !m_panels[id].texture) return {};
    const TextureDesc& desc = textureDesc(m_panels[id].texture);
    return {desc.width, desc.height};
}

u32 WorldPanels::count() const {
    u32 result = 0;
    for (const Panel& panel : m_panels) result += panel.texture != nullptr;
    return result;
}

void WorldPanels::beginDrawing(CommandList* commands, PanelId id) {
    const Panel& panel = m_panels[id];
    cmdBarrier(commands, TextureBarrier{panel.texture, ResourceState::Undefined, ResourceState::ColorAttachment, 0, 1});
    const ColorAttachment color{panel.target, LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}};
    RenderingDesc pass;
    pass.colors = {&color, 1};
    pass.debugName = "World panel";
    cmdBeginRendering(commands, pass);
}

void WorldPanels::endDrawing(CommandList* commands, PanelId id) {
    Panel& panel = m_panels[id];
    cmdEndRendering(commands);
    cmdBarrier(commands, TextureBarrier{panel.texture, ResourceState::ColorAttachment, ResourceState::CopyDest, 0, 1});
    cmdGenerateMips(commands, panel.texture, ResourceState::CopyDest);
    panel.drawn = true;
}

void WorldPanels::shiftOrigin(Vec3 offset) {
    for (Panel& panel : m_panels) {
        panel.place.center -= offset;
        panel.shown.center -= offset;
        panel.before.center -= offset;
    }
}

void WorldPanels::prepare(FeatureContext& context) {
    if (context.frameIndex == m_frame) return; // another view of the same frame
    m_frame = context.frameIndex;
    for (Panel& panel : m_panels) {
        panel.before = panel.known ? panel.shown : panel.place;
        panel.shown = panel.place;
        panel.known = panel.texture != nullptr;
    }
}

void WorldPanels::transparent(FeatureContext& context) {
    m_order.clear();
    const Vec3 eye = context.view->position;
    for (u32 i = 0; i < m_panels.size(); ++i) {
        const Panel& panel = m_panels[i];
        const PanelPlace& at = panel.shown;
        if (!panel.drawn || !at.visible || (at.layers & context.constants->layerMask) == 0) continue;
        if (!overlaps(context.view->frustum, Sphere{at.center, length(at.size) * 0.5f})) continue;
        // Orthographic views have no eye, but then the panel's direction does not depend on where it is.
        const bool perspective = context.view->projection.columns[3].w == 0.0f;
        const Vec3 toEye = perspective ? eye - at.center : context.view->view.row(2).xyz();
        if (!at.twoSided && dot(at.rotation.rotate({0, 0, 1}), toEye) <= 0.0f) continue;
        m_order.push(i);
    }
    if (m_order.empty()) return;
    // Those on top last, the others from far to near
    sort(m_order.span(), [&](u32 a, u32 b) {
        const PanelPlace &p = m_panels[a].shown, &q = m_panels[b].shown;
        if (p.onTop != q.onTop) return q.onTop;
        const f32 dp = lengthSquared(p.center - eye), dq = lengthSquared(q.center - eye);
        return dp != dq ? dp > dq : a < b;
    });
    const TransientAllocation vertices = allocateTransient(m_device, m_order.size() * 6 * sizeof(Corner), 16);
    if (!vertices.cpu) return;
    Corner* out = static_cast<Corner*>(vertices.cpu);
    for (u32 index : m_order) {
        const Panel& panel = m_panels[index];
        constexpr Vec2 kCorners[6] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
        for (const Vec2 corner : kCorners) {
            const Vec3 now = cornerOf(panel.shown, corner), before = cornerOf(panel.before, corner);
            *out++ = Corner{Vec4{now, panel.shown.brightness}, Vec4{before, 1.0f}, Vec4{corner.x * 0.5f + 0.5f, 0.5f - corner.y * 0.5f, 0, 0}};
        }
    }
    CommandList* const cmd = context.commands;
    Pipeline* bound = nullptr;
    u32 first = 0;
    for (u32 index : m_order) {
        const Panel& panel = m_panels[index];
        Pipeline* const pipeline = m_gpu->pipelines[panel.shown.onTop ? 1 : 0];
        if (pipeline != bound) {
            cmdBindPipeline(cmd, pipeline);
            cmdBindGroup(cmd, 0, context.frameGroup);
            cmdBindGroup(cmd, 1, context.sceneGroup);
            cmdBindVertexBuffer(cmd, 0, vertices.buffer, vertices.offset);
            bound = pipeline;
        }
        const BindGroupEntry entries[] = {textureEntry(0, textureView(panel.texture)), samplerEntry(1, m_gpu->sampler), bufferEntry(2, context.exposure, 0, 16)};
        cmdBindGroup(cmd, 2, m_gpu->groups.make(m_device, context.frameIndex, m_gpu->layout, entries, "World panel"));
        cmdDraw(cmd, 6, 1, first);
        first += 6;
    }
}

} // namespace nt::render
