#pragma once

// Render features add their own geometry and effects to the renderer's passes (terrain, foliage,
// water, particles, debug drawing). Each hook is called inside the matching pass with its
// targets bound; the frame and scene bind groups (sets 0 and 1) are valid for their pipelines.
//
//   pass           color targets                                   depth
//   prepare        (outside any render pass: compute, uploads)     -
//   depthNormal    normals RGBA8 (octahedral normal, roughness, metallic)   D32, write
//   shadow         -                                               D32 shadow layer, write
//   opaque         HDR RGBA16F, motion RG16F                       D32, read-only (GreaterEqual)
//   transparent    HDR RGBA16F (blend), motion RG16F               D32, read-only; scene color/depth available
//                  (features draw before the scene's sorted transparent instances)

#include <Nothonics/Render/Camera.h>
#include <Nothonics/Render/GpuTypes.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

class Scene;

struct FeatureContext {
    rhi::Device* device = nullptr;
    rhi::CommandList* commands = nullptr;
    Scene* scene = nullptr;
    const ViewMatrices* view = nullptr;
    const gpu::FrameConstants* constants = nullptr;
    rhi::BindGroup* frameGroup = nullptr;   // set 0
    rhi::BindGroup* sceneGroup = nullptr;   // set 1
    rhi::BindGroupLayout* frameLayout = nullptr;
    rhi::BindGroupLayout* sceneLayout = nullptr;
    rhi::Buffer* frameBuffer = nullptr; // FrameConstants (uniform) and its offset
    u64 frameOffset = 0;
    rhi::Buffer* shadowMatrices = nullptr; // one Mat4 per shadow layer
    u64 shadowMatricesOffset = 0;
    u32 shadowLayer = 0;                    // shadow hook: the layer being rendered
    const Mat4* shadowMatrix = nullptr;     // and its matrix
    rhi::TextureView* sceneColor = nullptr; // transparent hook: the opaque scene (copy)
    rhi::TextureView* sceneDepth = nullptr; // transparent hook: depth (copy)
    rhi::Buffer* exposure = nullptr;        // [0]: the auto-exposure multiplier (with constants->exposure.x)
    rhi::Sampler* linearClamp = nullptr;
    rhi::Sampler* linearRepeat = nullptr;
    u32 width = 0;
    u32 height = 0;
    f64 deltaSeconds = 0.0;
    u32 samples = 1;      // of the targets of depthNormal and opaque: 4 with multisampling (see ScenePipeline)
    u64 frameIndex = 0;   // the same for all views of a frame
    bool capture = false; // a reflection probe capture (a frame of its own, in which no time passes)
};

// Formats of the renderer's targets, for feature pipelines.
inline constexpr rhi::Format kHdrFormat = rhi::Format::RGBA16Float;
inline constexpr rhi::Format kMotionFormat = rhi::Format::RG16Float;
inline constexpr rhi::Format kNormalFormat = rhi::Format::RGBA8Unorm;
inline constexpr rhi::Format kDepthFormat = rhi::Format::D32Float;

// The pipeline of a feature for depthNormal() or opaque(), whose targets are multisampled in some views. The spans of the
// description must stay valid.
class ScenePipeline {
public:
    bool create(rhi::Device* device, const rhi::GraphicsPipelineDesc& desc) {
        m_desc = desc;
        return get(device, 1) != nullptr;
    }
    rhi::Pipeline* get(rhi::Device* device, u32 samples) {
        rhi::Pipeline*& pipeline = m_pipelines[samples > 1 ? 1 : 0];
        if (!pipeline) {
            m_desc.sampleCount = samples;
            pipeline = rhi::createGraphicsPipeline(device, m_desc);
        }
        return pipeline;
    }
    void destroy(rhi::Device* device) {
        for (rhi::Pipeline*& pipeline : m_pipelines) {
            if (pipeline) rhi::destroyPipeline(device, pipeline);
            pipeline = nullptr;
        }
    }

private:
    rhi::GraphicsPipelineDesc m_desc;
    rhi::Pipeline* m_pipelines[2] = {}; // plain, multisampled
};

class RenderFeature {
public:
    virtual ~RenderFeature() = default;
    virtual void prepare(FeatureContext&) {} // once per view
    virtual void depthNormal(FeatureContext&) {}
    virtual void shadow(FeatureContext&) {}
    virtual void opaque(FeatureContext&) {}
    virtual void transparent(FeatureContext&) {}
    // Lower ones come first, whenever they were added: water replaces what is behind it, so particles must come after it.
    virtual i32 order() const { return 0; }
    // See Renderer::shiftOrigin.
    virtual void shiftOrigin(Vec3) {}
    // Whether transparent() draws what has a material of water (MaterialDesc::water), so that the renderer does not.
    virtual bool drawsWater() const { return false; }
    // Whether shadow() has anything to draw (skips the hook otherwise).
    virtual bool castsShadows() const { return false; }
};

} // namespace nt::render
