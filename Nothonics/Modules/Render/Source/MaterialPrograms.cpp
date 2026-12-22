// Material shaders: their modules, and the pipelines of the passes that draw mesh instances with them.

#include <Nothonics/Core/Log.h>

#include "FeatureCommon.h"
#include "RendererInternal.h"

namespace nt::render {

using namespace rhi;

namespace {

ShaderModule* module(Renderer::Internal& r, const ShaderCode& code, bool& ok) {
    if (!code.data) return nullptr; // not for this backend
    ShaderModule* m = createShaderModule(r.device, code, code.entryPoint);
    if (m) r.shaders.push(m);
    else ok = false;
    return m;
}

constexpr const char* kPassNames[kDrawPasses] = {"depth + normals", "forward", "transparent", "G-buffer", "tiled G-buffer", "shadows", "marks"};

Pipeline* createDrawPipeline(Renderer::Internal& r, const MaterialProgram& program, DrawPass pass, CullMode cull, bool meshlets, u32 samples) {
    BlendState noMotion = BlendState::opaque();
    noMotion.writeMask = 0;
    const ColorTargetState normals[] = {feature::kNormalTarget};
    const ColorTargetState transparent[] = {{kHdrFormat, BlendState::alpha()}, {kMotionFormat, noMotion}};
    const ColorTargetState gbuffer[] = {{Format::RGBA8Srgb, BlendState::opaque()}, {Format::RG16Float, BlendState::opaque()},
                                        {Format::RGBA8Unorm, BlendState::opaque()}, {kHdrFormat, BlendState::opaque()},
                                        {kMotionFormat, BlendState::opaque()}};
    const ColorTargetState tiled[] = {{Format::RGBA8Unorm, BlendState::opaque()}, {Format::RG16Float, BlendState::opaque()},
                                      {Format::RGBA8Unorm, BlendState::opaque()}, {Format::R32Float, BlendState::opaque()},
                                      {kHdrFormat, BlendState::opaque()},         {kMotionFormat, BlendState::opaque()}};
    const ColorTargetState marks[] = {{kMarkFormat, BlendState::opaque()}};
    GraphicsPipelineDesc desc;
    desc.sampleCount = samples;
    desc.fragment = program.fragments[static_cast<u32>(pass)];
    if (meshlets) {
        desc.layout = r.meshletPipelineLayout;
        desc.task = program.task;
        desc.mesh = program.mesh;
    } else {
        desc.layout = r.drawLayout;
        desc.vertex = pass == DrawPass::Shadow ? program.shadowVertex : program.vertex;
    }
    if (!desc.fragment || !(meshlets ? desc.mesh : desc.vertex)) return nullptr;
    desc.cull = cull;
    desc.depth = depthTest(kDepthFormat, false); // after the prepass
    switch (pass) {
    case DrawPass::DepthNormal:
        desc.colorTargets = normals;
        desc.depth = depthTest(kDepthFormat, true);
        break;
    case DrawPass::Forward: desc.colorTargets = feature::kSceneTargets; break;
    case DrawPass::Transparent: desc.colorTargets = transparent; break;
    case DrawPass::GBuffer: desc.colorTargets = gbuffer; break;
    case DrawPass::TiledGBuffer:
        desc.colorTargets = tiled;
        desc.localRead = true;
        break;
    case DrawPass::Marks:
        desc.colorTargets = marks;
        desc.depth = depthTest(kDepthFormat, true);
        break;
    case DrawPass::Shadow: desc.depth = feature::shadowDepth(r.device); break;
    }
    const String name = String::format("%s (%s%s)", program.name, kPassNames[static_cast<u32>(pass)], meshlets ? ", meshlets" : "");
    desc.debugName = name.cStr();
    Pipeline* pipeline = createGraphicsPipeline(r.device, desc);
    if (pipeline) r.pipelines.push(pipeline);
    return pipeline;
}

} // namespace

bool addProgram(Renderer::Internal& r, const MaterialShaderCode& code, const char* name) {
    bool ok = true;
    MaterialProgram p;
    p.name = name;
    p.vertex = module(r, code.vertex, ok);
    p.shadowVertex = module(r, code.shadowVertex, ok);
    if (r.meshletLayout) {
        p.task = module(r, code.task, ok);
        p.mesh = module(r, code.mesh, ok);
    }
    const MaterialShaderCode::Fragments& f = r.textureArrayLayout ? code.arrays : code.bindless;
    p.fragments[static_cast<u32>(DrawPass::DepthNormal)] = module(r, f.depthNormal, ok);
    p.fragments[static_cast<u32>(DrawPass::Forward)] = p.fragments[static_cast<u32>(DrawPass::Transparent)] = module(r, f.forward, ok);
    p.fragments[static_cast<u32>(DrawPass::GBuffer)] = module(r, f.gbuffer, ok);
    if (r.tiledLayout) p.fragments[static_cast<u32>(DrawPass::TiledGBuffer)] = module(r, f.tiledGbuffer, ok);
    p.fragments[static_cast<u32>(DrawPass::Shadow)] = module(r, f.depth, ok);
    p.fragments[static_cast<u32>(DrawPass::Marks)] = module(r, f.mark, ok);
    if (!ok || !p.vertex) return false;
    r.programs.push(p);
    // What nearly every scene draws with it.
    const u32 group = (r.programs.size() - 1) * 4 + static_cast<u32>(CullMode::Back);
    return drawPipeline(r, DrawPass::DepthNormal, group, false, 1) && drawPipeline(r, DrawPass::Forward, group, false, 1) &&
           drawPipeline(r, DrawPass::Shadow, group, false, 1);
}

Pipeline* drawPipeline(Renderer::Internal& r, DrawPass pass, u32 group, bool meshlets, u32 samples) {
    const u32 shader = group / 4 < r.programs.size() ? group / 4 : 0;
    // Shadows come from both sides of a surface: nothing leaks light where a mesh is open.
    const u32 cull = pass == DrawPass::Shadow ? 0 : group % 4;
    Pipeline*& pipeline = r.programs[shader].pipelines[static_cast<u32>(pass)][cull][meshlets ? 1 : 0][samples > 1 ? 1 : 0];
    if (!pipeline) pipeline = createDrawPipeline(r, r.programs[shader], pass, static_cast<CullMode>(cull), meshlets, samples);
    return pipeline;
}

MaterialShaderId Renderer::addMaterialShader(const MaterialShaderCode& code, const char* name) {
    Internal& r = *m_internal;
    if (r.programs.size() >= kMaxMaterialShaders || !addProgram(r, code, name)) {
        NT_LOG_ERROR("Render", "The material shader '%s' cannot be used%s", name, r.programs.size() >= kMaxMaterialShaders ? ": too many" : "");
        return kStandardShader;
    }
    return r.programs.size() - 1;
}

} // namespace nt::render
