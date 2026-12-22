#include <Nothonics/Render/ColorFilter.h>

#include "FeatureCommon.h"

#include <Nothonics/Math/Scalar.h>

#include "ColorFilter.filterFragment.h"
#include "ColorFilter.filterVertex.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
struct FilterPush {
    Vec4 rows[3];
    u32 outputSpace;
    u32 padding[3];
};

} // namespace

Mat3 simulateColorVision(ColorVision vision) {
    switch (vision) {
    case ColorVision::Protanopia:
        return Mat3::fromRows({0.152286f, 1.052583f, -0.204869f}, {0.114503f, 0.786281f, 0.099216f}, {-0.003882f, -0.048116f, 1.051998f});
    case ColorVision::Deuteranopia:
        return Mat3::fromRows({0.367322f, 0.860646f, -0.227968f}, {0.280085f, 0.672501f, 0.047414f}, {-0.011820f, 0.042940f, 0.968880f});
    case ColorVision::Tritanopia:
        return Mat3::fromRows({1.255528f, -0.076749f, -0.178779f}, {-0.078411f, 0.930809f, 0.147602f}, {0.004733f, 0.691367f, 0.303900f});
    case ColorVision::Normal: break;
    }
    return Mat3::identity();
}

Mat3 correctColorVision(ColorVision vision) {
    if (vision == ColorVision::Normal) return Mat3::identity();
    // color + shift * (color - seen)
    const Mat3 seen = simulateColorVision(vision);
    const Mat3 shift = vision == ColorVision::Tritanopia ? Mat3::fromRows({1, 0, 0.7f}, {0, 1, 0.7f}, {0, 0, 0}) : Mat3::fromRows({0, 0, 0}, {0.7f, 1, 0}, {0.7f, 0, 1});
    Mat3 result = Mat3::identity();
    for (u32 column = 0; column < 3; ++column) {
        for (u32 row = 0; row < 3; ++row) {
            for (u32 k = 0; k < 3; ++k) result(row, column) += shift(row, k) * ((k == column ? 1.0f : 0.0f) - seen(k, column));
        }
    }
    return result;
}

Result<void> ColorFilter::initialize(Device* device, Format format, ColorSpace space) {
    m_device = device;
    m_space = space;
    if (format == Format::Undefined) format = swapchainFormat(device);
    const BindGroupLayoutEntry entries[] = {textureBinding(0)};
    m_groupLayout = createBindGroupLayout(device, {entries, "Color filter"});
    BindGroupLayout* const groups[] = {m_groupLayout};
    m_layout = createPipelineLayout(device, {groups, sizeof(FilterPush), "Color filter"});
    m_vertex = createShaderModule(device, kColorFilter_filterVertex, "filterVertex");
    m_fragment = createShaderModule(device, kColorFilter_filterFragment, "filterFragment");
    const ColorTargetState target{format, BlendState::opaque()};
    GraphicsPipelineDesc desc;
    desc.layout = m_layout;
    desc.vertex = m_vertex;
    desc.fragment = m_fragment;
    desc.colorTargets = {&target, 1};
    desc.debugName = "Color filter";
    m_pipeline = createGraphicsPipeline(device, desc);
    if (m_pipeline) return {};
    shutdown();
    return makeError("Failed to create the color filter's pipeline");
}

void ColorFilter::shutdown() {
    if (!m_device) return;
    if (m_group) destroyBindGroup(m_device, m_group);
    if (m_picture) destroyTexture(m_device, m_picture);
    if (m_pipeline) destroyPipeline(m_device, m_pipeline);
    if (m_layout) destroyPipelineLayout(m_device, m_layout);
    if (m_groupLayout) destroyBindGroupLayout(m_device, m_groupLayout);
    if (m_vertex) destroyShaderModule(m_device, m_vertex);
    if (m_fragment) destroyShaderModule(m_device, m_fragment);
    m_group = nullptr;
    m_picture = nullptr;
    m_pipeline = nullptr;
    m_layout = nullptr;
    m_groupLayout = nullptr;
    m_vertex = m_fragment = nullptr;
    m_device = nullptr;
}

Texture* ColorFilter::begin(CommandList* commands, Texture* target) {
    if (!active() || !target) return nullptr;
    const TextureDesc& size = textureDesc(target);
    if (!m_picture || textureDesc(m_picture).width != size.width || textureDesc(m_picture).height != size.height || textureDesc(m_picture).format != size.format) {
        if (m_group) destroyBindGroup(m_device, m_group);
        if (m_picture) destroyTexture(m_device, m_picture);
        m_group = nullptr;
        TextureDesc desc;
        desc.format = size.format;
        desc.width = size.width;
        desc.height = size.height;
        desc.usage = TextureUsage::ColorAttachment | TextureUsage::Sampled;
        desc.debugName = "Color filter";
        m_picture = createTexture(m_device, desc);
        if (!m_picture) return nullptr;
        const BindGroupEntry entries[] = {textureEntry(0, textureView(m_picture))};
        m_group = createBindGroup(m_device, {m_groupLayout, entries, "Color filter"});
    }
    cmdBarrier(commands, TextureBarrier{m_picture, ResourceState::Undefined, ResourceState::ColorAttachment});
    return m_picture;
}

void ColorFilter::end(CommandList* commands, Texture* target, ResourceState state) {
    FilterPush push{};
    push.outputSpace = static_cast<u32>(m_space);
    const Mat3 m = simulate ? simulateColorVision(vision) : correctColorVision(vision);
    const f32 share = saturate(strength);
    for (u32 row = 0; row < 3; ++row) {
        for (u32 column = 0; column < 3; ++column) push.rows[row][column] = lerp(row == column ? 1.0f : 0.0f, m(row, column), share);
    }
    cmdBarrier(commands, TextureBarrier{m_picture, ResourceState::ColorAttachment, ResourceState::ShaderRead});
    if (state != ResourceState::ColorAttachment) cmdBarrier(commands, TextureBarrier{target, state, ResourceState::ColorAttachment});
    const ColorAttachment color{textureView(target), LoadOp::DontCare, StoreOp::Store, {}};
    RenderingDesc pass;
    pass.colors = {&color, 1};
    pass.debugName = "Color filter";
    cmdBeginRendering(commands, pass);
    cmdBindPipeline(commands, m_pipeline);
    cmdPushConstants(commands, &push, sizeof(push));
    cmdBindGroup(commands, 0, m_group);
    cmdDraw(commands, 3);
    cmdEndRendering(commands);
    if (state != ResourceState::ColorAttachment) cmdBarrier(commands, TextureBarrier{target, ResourceState::ColorAttachment, state});
}

} // namespace nt::render
