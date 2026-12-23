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

static void removeProgram(Renderer::Internal& r, MaterialProgram& p) {
    const auto drop = [](auto& all, auto* one) {
        for (u32 i = 0; i < all.size(); ++i) {
            if (all[i] == one) return all.removeAtSwap(i);
        }
    };
    for (auto& ofPass : p.pipelines) {
        for (auto& ofCull : ofPass) {
            for (auto& ofKind : ofCull) {
                for (Pipeline* pipeline : ofKind) {
                    if (!pipeline) continue;
                    drop(r.pipelines, pipeline);
                    destroyPipeline(r.device, pipeline);
                }
            }
        }
    }
    p.fragments[static_cast<u32>(DrawPass::Transparent)] = nullptr; // that of Forward
    const auto destroy = [&](ShaderModule* m) {
        if (!m) return;
        drop(r.shaders, m);
        destroyShaderModule(r.device, m);
    };
    destroy(p.vertex), destroy(p.shadowVertex), destroy(p.task), destroy(p.mesh);
    for (ShaderModule* m : p.fragments) destroy(m);
    p = MaterialProgram{};
}

bool addProgram(Renderer::Internal& r, const MaterialShaderCode& code, const char* name, u32* index) {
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
    if (!ok || !p.vertex) return removeProgram(r, p), false;
    u32 at = 0; // the place of one that was removed, or a new one
    while (at < r.programs.size() && r.programs[at].vertex) ++at;
    if (at == kMaxMaterialShaders) return removeProgram(r, p), false;
    if (at == r.programs.size()) r.programs.push(p);
    else r.programs[at] = p;
    if (index) *index = at;
    // What nearly every scene draws with it.
    const u32 group = at * 4 + static_cast<u32>(CullMode::Back);
    if (drawPipeline(r, DrawPass::DepthNormal, group, false, 1) && drawPipeline(r, DrawPass::Forward, group, false, 1) &&
        drawPipeline(r, DrawPass::Shadow, group, false, 1)) return true;
    removeProgram(r, r.programs[at]);
    return false;
}

Pipeline* drawPipeline(Renderer::Internal& r, DrawPass pass, u32 group, bool meshlets, u32 samples) {
    const u32 shader = group / 4 < r.programs.size() && r.programs[group / 4].vertex ? group / 4 : 0;
    // Shadows come from both sides of a surface: nothing leaks light where a mesh is open.
    const u32 cull = pass == DrawPass::Shadow ? 0 : group % 4;
    Pipeline*& pipeline = r.programs[shader].pipelines[static_cast<u32>(pass)][cull][meshlets ? 1 : 0][samples > 1 ? 1 : 0];
    if (!pipeline) pipeline = createDrawPipeline(r, r.programs[shader], pass, static_cast<CullMode>(cull), meshlets, samples);
    return pipeline;
}

MaterialShaderId Renderer::addMaterialShader(const MaterialShaderCode& code, const char* name) {
    Internal& r = *m_internal;
    u32 index = kStandardShader;
    if (addProgram(r, code, name, &index)) return index;
    u32 used = 0;
    for (const MaterialProgram& p : r.programs) used += p.vertex ? 1 : 0;
    NT_LOG_ERROR("Render", "The material shader '%s' cannot be used%s", name, used >= kMaxMaterialShaders ? ": too many" : "");
    return kStandardShader;
}

void Renderer::removeMaterialShader(MaterialShaderId id) {
    if (id != kStandardShader && id < m_internal->programs.size()) removeProgram(*m_internal, m_internal->programs[id]);
}

} // namespace nt::render
