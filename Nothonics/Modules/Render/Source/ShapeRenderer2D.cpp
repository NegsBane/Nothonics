#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Render/ShapeRenderer2D.h>

#include "Shape2D.fragmentMain.h"
#include "Shape2D.vertexMain.h"

namespace nt::render {

namespace {
constexpr u32 kShapeRect = 0;   // must match Shape2D.slang
constexpr u32 kShapeCircle = 1; // must match Shape2D.slang
} // namespace

Result<void> ShapeRenderer2D::initialize(rhi::Device* device, u32 maxShapes, rhi::Format colorFormat) {
    m_device = device;
    m_maxShapes = maxShapes;
    m_shapes.reserve(maxShapes);
    if (colorFormat == rhi::Format::Undefined) colorFormat = rhi::swapchainFormat(device);

    m_vertexShader = rhi::createShaderModule(device, kShape2D_vertexMain, "Shape2D vertex");
    m_fragmentShader = rhi::createShaderModule(device, kShape2D_fragmentMain, "Shape2D fragment");
    rhi::PipelineLayoutDesc layoutDesc;
    layoutDesc.pushConstantSize = sizeof(ViewParams);
    layoutDesc.debugName = "ShapeRenderer2D";
    m_layout = rhi::createPipelineLayout(device, layoutDesc);
    if (!m_vertexShader || !m_fragmentShader || !m_layout) {
        return makeError("Failed to create the 2D shape shaders");
    }

    const rhi::VertexAttribute attributes[] = {
        {0, rhi::Format::RG32Float, __builtin_offsetof(ShapeInstance, center)},
        {1, rhi::Format::RG32Float, __builtin_offsetof(ShapeInstance, halfSize)},
        {2, rhi::Format::RGBA32Float, __builtin_offsetof(ShapeInstance, color)},
        {3, rhi::Format::R32Uint, __builtin_offsetof(ShapeInstance, kind)},
    };
    const rhi::VertexBufferLayout instanceLayout{sizeof(ShapeInstance), true, attributes};
    const rhi::ColorTargetState target{colorFormat, rhi::BlendState::alpha()};

    rhi::GraphicsPipelineDesc pipelineDesc;
    pipelineDesc.layout = m_layout;
    pipelineDesc.vertex = m_vertexShader;
    pipelineDesc.fragment = m_fragmentShader;
    pipelineDesc.vertexBuffers = {&instanceLayout, 1};
    pipelineDesc.colorTargets = {&target, 1};
    pipelineDesc.debugName = "ShapeRenderer2D";
    m_pipeline = rhi::createGraphicsPipeline(device, pipelineDesc);
    if (!m_pipeline) {
        return makeError("Failed to create the 2D shape pipeline");
    }
    return {};
}

void ShapeRenderer2D::shutdown() {
    if (!m_device) {
        return;
    }
    rhi::destroyPipeline(m_device, m_pipeline);
    rhi::destroyPipelineLayout(m_device, m_layout);
    rhi::destroyShaderModule(m_device, m_vertexShader);
    rhi::destroyShaderModule(m_device, m_fragmentShader);
    m_pipeline = nullptr;
    m_layout = nullptr;
    m_vertexShader = nullptr;
    m_fragmentShader = nullptr;
    m_device = nullptr;
}

void ShapeRenderer2D::begin(const Camera2D& camera, platform::Extent2D target) {
    m_shapes.clear();
    const f32 aspect = target.height > 0 ? static_cast<f32>(target.width) / static_cast<f32>(target.height) : 1.0f;
    const f32 scaleX = 2.0f / camera.viewWidth(aspect);
    const f32 scaleY = 2.0f / camera.viewHeight; // world y up, clip y up
    m_view.scale = Vec2{scaleX, scaleY};
    m_view.offset = Vec2{-camera.center.x * scaleX, -camera.center.y * scaleY};
}

void ShapeRenderer2D::drawRect(Vec2 center, Vec2 halfSize, LinearColor color) {
    if (m_frameUsed + m_shapes.size() < m_maxShapes) {
        m_shapes.push(ShapeInstance{center, halfSize, color, kShapeRect, {}});
    }
}

void ShapeRenderer2D::drawCircle(Vec2 center, f32 radius, LinearColor color) {
    if (m_frameUsed + m_shapes.size() < m_maxShapes) {
        m_shapes.push(ShapeInstance{center, Vec2{radius}, color, kShapeCircle, {}});
    }
}

void ShapeRenderer2D::beginFrame() {
    m_frameUsed = 0;
    m_shapes.clear();
}

void ShapeRenderer2D::beginScreen(platform::Extent2D target) {
    m_shapes.clear();
    // Pixels with the origin at the top-left and y down; clip space is y up.
    const f32 width = target.width > 0 ? static_cast<f32>(target.width) : 1.0f;
    const f32 height = target.height > 0 ? static_cast<f32>(target.height) : 1.0f;
    m_view.scale = Vec2{2.0f / width, -2.0f / height};
    m_view.offset = Vec2{-1.0f, 1.0f};
}

void ShapeRenderer2D::render(rhi::CommandList* commands) {
    const u32 available = m_maxShapes - m_frameUsed;
    const u32 count = m_shapes.size() < available ? m_shapes.size() : available;
    if (count > 0) {
        const rhi::TransientAllocation instances = rhi::allocateTransient(m_device, sizeof(ShapeInstance) * count, 16);
        if (instances.cpu) {
            copyMemory(instances.cpu, m_shapes.data(), sizeof(ShapeInstance) * count);
            rhi::cmdBindPipeline(commands, m_pipeline);
            rhi::cmdPushConstants(commands, &m_view, sizeof(m_view));
            rhi::cmdBindVertexBuffer(commands, 0, instances.buffer, instances.offset);
            rhi::cmdDraw(commands, 6, count);
            m_frameUsed += count;
        }
    }
    m_shapes.clear();
}

} // namespace nt::render
