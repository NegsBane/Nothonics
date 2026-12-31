#include "FeatureCommon.h"
#include "RendererInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

#include "Blit.blitFragment.h"
#include "Blit.blitVertex.h"
#include "Culling.assignClusters.h"
#include "Culling.buildHiZ.h"
#include "Culling.clearCounts.h"
#include "Culling.cullInstances.h"
#include "Denoise.denoiseSpatial.h"
#include "Denoise.denoiseTemporal.h"
#include "Denoise.storeGeometry.h"
#include "Deferred.deferredLighting.h"
#include "Deferred.tiledLightingFragment.h"
#include "Deferred.tiledVertex.h"
#include "Display.copyFragment.h"
#include "Display.displayVertex.h"
#include "Display.fxaaFragment.h"
#include "Display.outlineFragment.h"
#include "Display.pixelFragment.h"
#include "Effects.ambientOcclusion.h"
#include "Effects.applyFogFragment.h"
#include "Effects.bilateralBlur.h"
#include "Effects.fogVertex.h"
#include "Effects.injectFog.h"
#include "Effects.integrateFog.h"
#include "Effects.rayTracedAmbientOcclusion.h"
#include "Effects.rayTracedReflections.h"
#include "Effects.rayTracedShadows.h"
#include "Effects.screenSpaceReflections.h"
#include "Probes.traceProbes.h"
#include "Probes.updateProbes.h"
#include "ProbesBindless.traceProbes.h"
#include "ProbesHardware.traceProbes.h"
#include "Ink.inkFragment.h"
#include "Ink.inkVertex.h"
#include "IBL.integrateBrdf.h"
#include "IBL.prefilterEnvironment.h"
#include "IBL.projectIrradiance.h"
#include "Mesh.material.h"
#include "Post.averageExposure.h"
#include "Post.bloomDownsample.h"
#include "Post.bloomUpsample.h"
#include "Post.depthOfField.h"
#include "Post.fullscreenVertex.h"
#include "Post.luminanceHistogram.h"
#include "Post.mirrorCopy.h"
#include "Post.motionBlur.h"
#include "Post.temporalResolve.h"
#include "Post.tonemapFragment.h"
#include "Resolve.resolveColor.h"
#include "Resolve.resolveGeometry.h"
#include "Resolve.resolveVertex.h"
#include "Sky.captureSky.h"
#include "Sky.multiScatteringLut.h"
#include "Sky.skyFragment.h"
#include "Sky.skyVertex.h"
#include "Sky.skyViewLut.h"
#include "Sky.transmittanceLut.h"

namespace nt::render {

using namespace rhi;

namespace {
constexpr const char* kLog = "Render";

BindGroupLayoutEntry buffer(u32 binding, BindingType type, ShaderStage stages = ShaderStage::All) {
    BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = type;
    e.stages = stages;
    return e;
}
BindGroupLayoutEntry texture(u32 binding, TextureType view, TextureSampleType sample = TextureSampleType::Float) {
    BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = BindingType::SampledTexture;
    e.viewType = view;
    e.sampleType = sample;
    return e;
}
BindGroupLayoutEntry storageTexture(u32 binding, TextureType view, Format format, StorageAccess access = StorageAccess::WriteOnly) {
    BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = BindingType::StorageTexture;
    e.viewType = view;
    e.storageFormat = format;
    e.storageAccess = access;
    return e;
}
BindGroupLayoutEntry sampler(u32 binding, bool comparison = false) {
    BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = comparison ? BindingType::ComparisonSampler : BindingType::Sampler;
    return e;
}
BindGroupLayoutEntry inputAttachment(u32 binding) {
    BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = BindingType::InputAttachment;
    e.stages = ShaderStage::Fragment;
    e.inputAttachmentIndex = binding;
    return e;
}
} // namespace

rhi::BindGroupLayout* makeLayout(Device* device, Span<const BindGroupLayoutEntry> entries, const char* name) {
    return createBindGroupLayout(device, {entries, name});
}

rhi::PipelineLayout* makePipelineLayout(Device* device, Span<BindGroupLayout* const> groups, u32 pushSize, const char* name) {
    return createPipelineLayout(device, {groups, pushSize, name});
}

rhi::Texture* makeTexture(Device* device, TextureType type, Format format, u32 width, u32 height, u32 layers, u32 mips, TextureUsage usage,
                          const char* name) {
    TextureDesc desc;
    desc.type = type;
    desc.format = format;
    desc.width = width;
    desc.height = height;
    desc.layers = layers;
    desc.mipLevels = mips;
    desc.usage = usage;
    desc.debugName = name;
    if (type == TextureType::Texture3D) {
        desc.depth = layers;
        desc.layers = 1;
    }
    return createTexture(device, desc);
}

RenderSettings qualitySettings(QualityPreset preset, const DeviceInfo& device) {
    RenderSettings s;
    const Features& f = device.features;
    switch (preset) {
    case QualityPreset::Low:
        s.renderScale = 0.67f;
        s.shadowMapSize = 1024;
        s.cascades = 2;
        s.shadowFilterRadius = 1.0f;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.bloom = false;
        s.maxShadowedLights = 2;
        break;
    case QualityPreset::Medium:
        s.renderScale = 0.85f;
        s.shadowMapSize = 2048;
        s.cascades = 3;
        s.maxShadowedLights = 4;
        break;
    case QualityPreset::High:
        s.cascades = 4;
        s.globalIllumination = f.rayQuery;
        s.volumetricFog = true;
        break;
    case QualityPreset::Ultra:
        s.shadowMapSize = 4096;
        s.cascades = 4;
        s.shadowSoftness = 0.5f;
        s.globalIllumination = f.rayQuery;
        s.volumetricFog = true;
        s.ambientOcclusion = f.rayQuery ? AmbientOcclusionMode::RayTraced : AmbientOcclusionMode::ScreenSpace;
        s.reflections = f.rayQuery ? ReflectionMode::RayTraced : ReflectionMode::ScreenSpace;
        s.shadows = f.rayQuery ? ShadowMode::RayTraced : ShadowMode::Maps;
        s.meshShaders = f.meshShaders;
        s.maxShadowedLights = 16;
        break;
    }
    if (device.tier != Tier::Desktop) {
        s.shadowMapSize = min(s.shadowMapSize, 2048u);
        s.globalIllumination = false;
        s.maxShadowedLights = min(s.maxShadowedLights, 4u);
        if (s.ambientOcclusion == AmbientOcclusionMode::RayTraced) s.ambientOcclusion = AmbientOcclusionMode::ScreenSpace;
        if (s.reflections == ReflectionMode::RayTraced) s.reflections = ReflectionMode::ScreenSpace;
        if (s.shadows == ShadowMode::RayTraced) s.shadows = ShadowMode::Maps;
        s.meshShaders = false;
    }
    return s;
}

rhi::BindGroupLayout* Renderer::frameLayout() const { return m_internal ? m_internal->frameLayout : nullptr; }
rhi::BindGroupLayout* Renderer::sceneLayout() const { return m_internal ? m_internal->sceneLayout : nullptr; }

RenderPath Renderer::pathFor(const RenderSettings& s) const {
    if (s.path != RenderPath::Auto) {
        if (s.path == RenderPath::TiledDeferred && !(m_internal && m_internal->tiledLightingPipeline)) return RenderPath::Deferred;
        return s.path;
    }
    if (rhi::deviceInfo(m_device).tier == Tier::Mobile && m_internal && m_internal->tiledLightingPipeline) return RenderPath::TiledDeferred;
    return RenderPath::Forward;
}

void Renderer::shiftOrigin(Scene& scene, Vec3 offset) {
    scene.shiftOrigin(offset);
    for (const FeatureSlot& slot : m_features) {
        if (!slot.scene || slot.scene == &scene) slot.feature->shiftOrigin(offset);
    }
    for (ViewState* view : m_internal->views) {
        if (!view || view->scene != scene.id()) continue;
        view->matrices.viewProjection = view->matrices.viewProjection * Mat4::translation(offset);
        view->matrices.position -= offset;
        for (u32 i = 0; i < 3; ++i) {
            const f32 cells = offset[i] / kGiSpacing;
            view->giShift[i] += static_cast<i32>(cells);
            if (cells != floor(cells)) view->giValid = false;
        }
    }
}

void Renderer::addFeature(RenderFeature* feature, const Scene* scene) {
    m_features.push(FeatureSlot{feature, scene});
    for (u32 i = m_features.size() - 1; i > 0 && m_features[i].feature->order() < m_features[i - 1].feature->order(); --i) {
        const FeatureSlot before = m_features[i - 1];
        m_features[i - 1] = m_features[i], m_features[i] = before;
    }
}

void Renderer::removeFeature(RenderFeature* feature) {
    for (u32 i = 0; i < m_features.size(); ++i) {
        if (m_features[i].feature == feature) {
            m_features.removeAt(i);
            return;
        }
    }
}

Result<void> Renderer::initialize(Device* device, const RendererDesc& desc) {
    m_device = device;
    Internal& r = *newObject<Internal>(heapAllocator());
    m_internal = &r;
    r.device = device;
    r.outputFormat = desc.outputFormat != Format::Undefined ? desc.outputFormat : swapchainFormat(device);
    r.outputColorSpace = desc.outputColorSpace;
    r.features = &deviceFeatures(device);
    r.compactDraws = r.features->drawIndirectCount;
    r.graph = newObject<FrameGraph>(heapAllocator(), device);
    settings = qualitySettings(QualityPreset::High, deviceInfo(device));
    m_profiler.initialize(device);
    const bool rt = r.features->rayQuery;
    const bool desktop = deviceInfo(device).tier == Tier::Desktop;

    // --- Layouts
    // On the Web, storage buffers are shown only to the stages that need them (see Bindings.slang).
    const bool web = deviceInfo(device).tier == Tier::Web;
    constexpr ShaderStage kCompute = ShaderStage::Compute, kFragment = ShaderStage::Fragment, kVertex = ShaderStage::Vertex;
    const auto shown = [&](ShaderStage stages) { return web ? stages : ShaderStage::All; };
    BindGroupLayoutEntry frameEntries[] = {
        buffer(0, BindingType::UniformBuffer),
        buffer(1, BindingType::ReadOnlyStorageBuffer),
        buffer(2, BindingType::ReadOnlyStorageBuffer, shown(kFragment)),
        buffer(3, BindingType::ReadOnlyStorageBuffer, shown(kFragment)),
        texture(4, TextureType::Texture2DArray, TextureSampleType::Depth),
        buffer(5, BindingType::UniformBuffer),
        sampler(6, true),
        sampler(7),
        sampler(8),
        texture(9, TextureType::TextureCube),
        texture(10, TextureType::Texture2D),
        buffer(11, BindingType::ReadOnlyStorageBuffer, shown(kFragment)),
        texture(12, TextureType::Texture2DArray),
        texture(13, TextureType::Texture2D),
        texture(14, TextureType::Texture2D),
        sampler(15),
        buffer(16, BindingType::UniformBuffer),
        texture(17, TextureType::Texture2D),
        texture(18, TextureType::Texture2D),
    };
    r.frameLayout = makeLayout(device, frameEntries, "Frame bindings");
    if (web) { // for the compute passes that light things
        for (BindGroupLayoutEntry& e : frameEntries) {
            if (e.stages == kFragment) e.stages = kFragment | kCompute;
        }
        r.litFrameLayout = makeLayout(device, frameEntries, "Frame bindings (lighting)");
    }
    BindGroupLayout* const litFrameLayout = web ? r.litFrameLayout : r.frameLayout;
    const BindGroupLayoutEntry sceneEntries[] = {
        buffer(0, BindingType::ReadOnlyStorageBuffer), buffer(1, BindingType::ReadOnlyStorageBuffer, shown(kVertex | kCompute)),
        buffer(2, BindingType::ReadOnlyStorageBuffer), buffer(3, BindingType::ReadOnlyStorageBuffer, shown(kVertex)),
        buffer(6, BindingType::ReadOnlyStorageBuffer, shown(kVertex)),
    };
    r.sceneLayout = makeLayout(device, sceneEntries, "Scene bindings");
    BindGroupLayout* materialTextures = bindlessLayout(device);
    if (!materialTextures) {
        BindGroupLayoutEntry arrays[TexturePool::kSizes * 2];
        for (u32 i = 0; i < TexturePool::kSizes * 2; ++i) arrays[i] = texture(i, TextureType::Texture2DArray);
        materialTextures = r.textureArrayLayout = makeLayout(device, arrays, "Material textures");
    }
    const bool bindless = r.textureArrayLayout == nullptr;
    r.emptyLayout = makeLayout(device, {}, "Empty");
    r.emptyGroup = createBindGroup(device, {r.emptyLayout, {}, "Empty"});
    const BindGroupLayoutEntry cullEntries[] = {buffer(0, BindingType::StorageBuffer, kCompute), buffer(1, BindingType::StorageBuffer, kCompute),
                                                buffer(2, BindingType::StorageBuffer, kCompute),
                                                texture(3, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
                                                buffer(4, BindingType::UniformBuffer)};
    r.cullLayout = makeLayout(device, cullEntries, "Culling");
    const BindGroupLayoutEntry hizEntries[] = {texture(0, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
                                               storageTexture(1, TextureType::Texture2D, Format::R32Float)};
    r.hizLayout = makeLayout(device, hizEntries, "Hi-Z");
    const BindGroupLayoutEntry clusterFrameEntries[] = {buffer(0, BindingType::UniformBuffer), buffer(1, BindingType::ReadOnlyStorageBuffer),
                                                        buffer(11, BindingType::ReadOnlyStorageBuffer)};
    r.clusterFrameLayout = makeLayout(device, clusterFrameEntries, "Cluster frame");
    const BindGroupLayoutEntry clusterOutEntries[] = {buffer(0, BindingType::StorageBuffer), buffer(1, BindingType::StorageBuffer)};
    r.clusterOutLayout = makeLayout(device, clusterOutEntries, "Cluster output");
    const BindGroupLayoutEntry skyEntries[] = {buffer(0, BindingType::UniformBuffer), texture(1, TextureType::Texture2D),
                                               texture(2, TextureType::Texture2D), texture(3, TextureType::Texture2D),
                                               storageTexture(4, TextureType::Texture2D, Format::RGBA16Float),
                                               storageTexture(5, TextureType::Texture2DArray, Format::RGBA16Float),
                                               texture(6, TextureType::TextureCube)};
    r.skyLayout = makeLayout(device, skyEntries, "Atmosphere");
    const BindGroupLayoutEntry iblEntries[] = {texture(0, TextureType::TextureCube), sampler(1),
                                               storageTexture(2, TextureType::Texture2DArray, Format::RGBA16Float),
                                               buffer(3, BindingType::StorageBuffer), storageTexture(4, TextureType::Texture2D, Format::RGBA16Float)};
    r.iblLayout = makeLayout(device, iblEntries, "IBL");
    const BindGroupLayoutEntry postEntries[] = {buffer(0, BindingType::UniformBuffer), sampler(1), sampler(2), buffer(3, BindingType::UniformBuffer),
                                                texture(4, TextureType::Texture2D), texture(5, TextureType::Texture2D),
                                                texture(6, TextureType::Texture3D), buffer(7, BindingType::ReadOnlyStorageBuffer)};
    r.postLayout = makeLayout(device, postEntries, "Post");
    const BindGroupLayoutEntry postComputeEntries[] = {
        buffer(0, BindingType::UniformBuffer),
        sampler(1),
        sampler(2),
        texture(8, TextureType::Texture2D),
        texture(9, TextureType::Texture2D),
        texture(10, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
        storageTexture(11, TextureType::Texture2D, Format::RGBA16Float),
        buffer(12, BindingType::StorageBuffer),
        buffer(13, BindingType::StorageBuffer),
        texture(14, TextureType::Texture2D),
    };
    r.postComputeLayout = makeLayout(device, postComputeEntries, "Post compute");
    const BindGroupLayoutEntry effectEntries[] = {
        texture(0, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
        texture(1, TextureType::Texture2D),
        texture(2, TextureType::Texture2D),
        texture(3, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
        storageTexture(4, TextureType::Texture2D, Format::RGBA16Float),
        texture(5, TextureType::Texture2D),
    };
    r.effectLayout = makeLayout(device, effectEntries, "Effects");
    const BindGroupLayoutEntry fogEntries[] = {
        texture(0, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
        storageTexture(6, TextureType::Texture3D, Format::RGBA16Float),
        texture(7, TextureType::Texture3D),
    };
    r.fogLayout = makeLayout(device, fogEntries, "Volumetric fog");
    const BindGroupLayoutEntry inkEntries[] = {texture(0, TextureType::Texture2D, TextureSampleType::UnfilterableFloat), texture(1, TextureType::Texture2D)};
    r.inkLayout = makeLayout(device, inkEntries, "Ink");
    const BindGroupLayoutEntry deferredEntries[] = {
        texture(0, TextureType::Texture2D), texture(1, TextureType::Texture2D), texture(2, TextureType::Texture2D),
        texture(3, TextureType::Texture2D), texture(4, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
        storageTexture(5, TextureType::Texture2D, Format::RGBA16Float),
    };
    r.deferredLayout = makeLayout(device, deferredEntries, "Deferred");

    BindGroupLayout* draw[] = {r.frameLayout, r.sceneLayout, materialTextures};
    r.drawLayout = makePipelineLayout(device, draw, sizeof(DrawPush), "Draw");
    BindGroupLayout* cull[] = {r.frameLayout, r.sceneLayout, r.cullLayout};
    r.cullPipelineLayout = makePipelineLayout(device, cull, sizeof(CullPush), "Culling");
    BindGroupLayout* hiz[] = {r.hizLayout};
    r.hizPipelineLayout = makePipelineLayout(device, hiz, sizeof(HiZPush), "Hi-Z");
    BindGroupLayout* cluster[] = {r.clusterFrameLayout, r.emptyLayout, r.clusterOutLayout};
    r.clusterPipelineLayout = makePipelineLayout(device, cluster, sizeof(ClusterPush), "Clusters");
    BindGroupLayout* sky[] = {r.frameLayout, r.sceneLayout, r.skyLayout};
    r.skyPipelineLayout = makePipelineLayout(device, sky, sizeof(CapturePush), "Atmosphere");
    BindGroupLayout* ink[] = {r.frameLayout, r.sceneLayout, r.inkLayout};
    r.inkPipelineLayout = makePipelineLayout(device, ink, 0, "Ink");
    BindGroupLayout* ibl[] = {r.iblLayout};
    r.iblPipelineLayout = makePipelineLayout(device, ibl, sizeof(IblPush), "IBL");
    BindGroupLayout* post[] = {r.postLayout};
    r.postPipelineLayout = makePipelineLayout(device, post, 0, "Post");
    BindGroupLayout* postCompute[] = {r.postComputeLayout};
    r.postComputePipelineLayout = makePipelineLayout(device, postCompute, sizeof(PostPush), "Post compute");
    BindGroupLayout* effects[] = {r.frameLayout, r.sceneLayout, r.effectLayout};
    r.effectPipelineLayout = makePipelineLayout(device, effects, sizeof(EffectPush), "Effects");
    BindGroupLayout* fog[] = {litFrameLayout, r.sceneLayout, r.fogLayout};
    r.fogPipelineLayout = makePipelineLayout(device, fog, sizeof(EffectPush), "Volumetric fog");
    BindGroupLayout* deferred[] = {litFrameLayout, r.sceneLayout, r.deferredLayout};
    r.deferredPipelineLayout = makePipelineLayout(device, deferred, 0, "Deferred");

    // --- Pipelines
    auto shader = [&](const ShaderCode& code) {
        ShaderModule* module = createShaderModule(device, code, code.entryPoint);
        r.shaders.push(module);
        return module;
    };
    auto keep = [&](Pipeline* p) {
        if (p) r.pipelines.push(p);
        return p;
    };
    GraphicsPipelineDesc skyDraw;
    skyDraw.layout = r.skyPipelineLayout;
    skyDraw.vertex = shader(kSky_skyVertex);
    skyDraw.fragment = shader(kSky_skyFragment);
    skyDraw.colorTargets = feature::kSceneTargets;
    skyDraw.depth = depthTest(kDepthFormat, false);
    skyDraw.debugName = "Sky";
    const bool skyReady = r.skyPipeline.create(device, skyDraw);

    // Multisampled targets into plain ones.
    BindGroupLayoutEntry resolveEntries[] = {texture(0, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
                                             texture(1, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
                                             texture(2, TextureType::Texture2D, TextureSampleType::UnfilterableFloat)};
    for (BindGroupLayoutEntry& e : resolveEntries) e.multisampled = true;
    r.resolveLayout = makeLayout(device, resolveEntries, "Resolve");
    BindGroupLayout* const resolveGroups[] = {r.resolveLayout};
    r.resolvePipelineLayout = makePipelineLayout(device, resolveGroups, 0, "Resolve");
    GraphicsPipelineDesc resolve;
    resolve.layout = r.resolvePipelineLayout;
    resolve.vertex = shader(kResolve_resolveVertex);
    resolve.fragment = shader(kResolve_resolveGeometry);
    resolve.colorTargets = {&feature::kNormalTarget, 1};
    resolve.depth = depthTest(kDepthFormat, true, CompareOp::Always);
    resolve.debugName = "Resolve depth + normals";
    r.resolveGeometryPipeline = keep(createGraphicsPipeline(device, resolve));
    resolve.fragment = shader(kResolve_resolveColor);
    resolve.colorTargets = feature::kSceneTargets;
    resolve.depth = DepthState{};
    resolve.debugName = "Resolve color";
    r.resolveColorPipeline = keep(createGraphicsPipeline(device, resolve));

    const SpecializationConstant drawArgs[] = {SpecializationConstant::boolValue(1, false)};
    r.cullPipeline = keep(createComputePipeline(device, {r.cullPipelineLayout, shader(kCulling_cullInstances), "Culling", drawArgs}));
    r.clearCountsPipeline = keep(createComputePipeline(device, {r.cullPipelineLayout, shader(kCulling_clearCounts), "Clear draw counts"}));
    r.hizPipeline = keep(createComputePipeline(device, {r.hizPipelineLayout, shader(kCulling_buildHiZ), "Hi-Z"}));
    r.clusterPipeline = keep(createComputePipeline(device, {r.clusterPipelineLayout, shader(kCulling_assignClusters), "Light clusters"}));
    r.transmittancePipeline = keep(createComputePipeline(device, {r.skyPipelineLayout, shader(kSky_transmittanceLut), "Transmittance LUT"}));
    r.multiScatteringPipeline = keep(createComputePipeline(device, {r.skyPipelineLayout, shader(kSky_multiScatteringLut), "Multi-scattering LUT"}));
    r.skyViewPipeline = keep(createComputePipeline(device, {r.skyPipelineLayout, shader(kSky_skyViewLut), "Sky-view LUT"}));
    r.captureSkyPipeline = keep(createComputePipeline(device, {r.skyPipelineLayout, shader(kSky_captureSky), "Capture sky"}));
    r.prefilterPipeline = keep(createComputePipeline(device, {r.iblPipelineLayout, shader(kIBL_prefilterEnvironment), "Prefilter environment"}));
    r.irradiancePipeline = keep(createComputePipeline(device, {r.iblPipelineLayout, shader(kIBL_projectIrradiance), "Irradiance SH"}));
    r.brdfPipeline = keep(createComputePipeline(device, {r.iblPipelineLayout, shader(kIBL_integrateBrdf), "BRDF LUT"}));

    // Screen-space effects, fog, deferred lighting, post.
    r.aoPipeline = keep(createComputePipeline(device, {r.effectPipelineLayout, shader(kEffects_ambientOcclusion), "SSAO"}));
    r.blurPipeline = keep(createComputePipeline(device, {r.effectPipelineLayout, shader(kEffects_bilateralBlur), "Bilateral blur"}));
    r.denoiseTemporalPipeline = keep(createComputePipeline(device, {r.effectPipelineLayout, shader(kDenoise_denoiseTemporal), "Denoise (time)"}));
    r.denoiseSpatialPipeline = keep(createComputePipeline(device, {r.effectPipelineLayout, shader(kDenoise_denoiseSpatial), "Denoise (neighbors)"}));
    r.storeGeometryPipeline = keep(createComputePipeline(device, {r.effectPipelineLayout, shader(kDenoise_storeGeometry), "Store surfaces"}));
    r.ssrPipeline = keep(createComputePipeline(device, {r.effectPipelineLayout, shader(kEffects_screenSpaceReflections), "SSR"}));
    r.injectFogPipeline = keep(createComputePipeline(device, {r.fogPipelineLayout, shader(kEffects_injectFog), "Fog injection"}));
    r.integrateFogPipeline = keep(createComputePipeline(device, {r.fogPipelineLayout, shader(kEffects_integrateFog), "Fog integration"}));
    BlendState fogBlend;
    fogBlend.enable = true;
    fogBlend.srcColor = BlendFactor::One;
    fogBlend.dstColor = BlendFactor::SrcAlpha;
    fogBlend.srcAlpha = BlendFactor::Zero;
    fogBlend.dstAlpha = BlendFactor::One;
    const ColorTargetState fogTarget{kHdrFormat, fogBlend};
    GraphicsPipelineDesc applyFog;
    applyFog.layout = r.fogPipelineLayout;
    applyFog.vertex = shader(kEffects_fogVertex);
    applyFog.fragment = shader(kEffects_applyFogFragment);
    applyFog.colorTargets = {&fogTarget, 1};
    applyFog.debugName = "Apply fog";
    r.applyFogPipeline = keep(createGraphicsPipeline(device, applyFog));
    BlendState inkBlend; // darkens what is there
    inkBlend.enable = true;
    inkBlend.srcColor = BlendFactor::Zero;
    inkBlend.dstColor = BlendFactor::SrcColor;
    inkBlend.srcAlpha = BlendFactor::Zero;
    inkBlend.dstAlpha = BlendFactor::One;
    const ColorTargetState inkTarget{kHdrFormat, inkBlend};
    GraphicsPipelineDesc inkDraw;
    inkDraw.layout = r.inkPipelineLayout;
    inkDraw.vertex = shader(kInk_inkVertex);
    inkDraw.fragment = shader(kInk_inkFragment);
    inkDraw.colorTargets = {&inkTarget, 1};
    inkDraw.debugName = "Ink";
    r.inkPipeline = keep(createGraphicsPipeline(device, inkDraw));
    r.deferredPipeline = keep(createComputePipeline(device, {r.deferredPipelineLayout, shader(kDeferred_deferredLighting), "Deferred lighting"}));
    r.histogramPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_luminanceHistogram), "Luminance histogram"}));
    r.exposurePipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_averageExposure), "Exposure"}));
    r.bloomDownPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_bloomDownsample), "Bloom down"}));
    r.bloomUpPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_bloomUpsample), "Bloom up"}));
    r.temporalPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_temporalResolve), "Temporal resolve"}));
    r.dofPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_depthOfField), "Depth of field"}));
    r.motionBlurPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_motionBlur), "Motion blur"}));
    r.mirrorPipeline = keep(createComputePipeline(device, {r.postComputePipelineLayout, shader(kPost_mirrorCopy), "Mirror copy"}));

    // Tonemapping and display pipelines are created per target format (FramePost.cpp).
    r.displayVertex = shader(kDisplay_displayVertex);
    r.displayFragments[0] = shader(kDisplay_copyFragment);
    r.displayFragments[1] = shader(kDisplay_fxaaFragment);
    r.displayFragments[2] = shader(kDisplay_outlineFragment);
    r.displayFragments[3] = shader(kDisplay_pixelFragment);
    const BindGroupLayoutEntry displayEntries[] = {texture(0, TextureType::Texture2D), sampler(1),
                                                   texture(2, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
                                                   texture(3, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
                                                   buffer(4, BindingType::UniformBuffer)};
    r.displayLayout = makeLayout(device, displayEntries, "Display");
    BindGroupLayout* const displayGroups[] = {r.displayLayout};
    r.displayPipelineLayout = makePipelineLayout(device, displayGroups, 0, "Display");
    r.fullscreenVertex = shader(kPost_fullscreenVertex);
    r.tonemapFragment = shader(kPost_tonemapFragment);
    const BindGroupLayoutEntry blitEntries[] = {texture(0, TextureType::Texture2D), sampler(1)};
    r.blitLayout = makeLayout(device, blitEntries, "Blit");
    BindGroupLayout* const blitGroups[] = {r.blitLayout};
    r.blitPipelineLayout = makePipelineLayout(device, blitGroups, 0, "Blit");
    const ColorTargetState blitTarget{Format::RGBA8Srgb, BlendState::opaque()};
    GraphicsPipelineDesc blit;
    blit.layout = r.blitPipelineLayout;
    blit.vertex = shader(kBlit_blitVertex);
    blit.fragment = shader(kBlit_blitFragment);
    blit.colorTargets = {&blitTarget, 1};
    blit.debugName = "Blit";
    r.blitPipeline = keep(createGraphicsPipeline(device, blit));

    // Desktop: ray-traced effects and GI probes, mesh shaders. Mobile: tiled deferred via local read.
    if (desktop && rt && bindless) {
        const BindGroupLayoutEntry rtEntries[] = {
            texture(0, TextureType::Texture2D, TextureSampleType::UnfilterableFloat),
            texture(1, TextureType::Texture2D),
            storageTexture(4, TextureType::Texture2D, Format::RGBA16Float),
            buffer(8, BindingType::AccelerationStructure),
        };
        r.rtLayout = makeLayout(device, rtEntries, "Ray tracing");
        BindGroupLayout* rtGroups[] = {r.frameLayout, r.sceneLayout, r.rtLayout, materialTextures};
        r.rtPipelineLayout = makePipelineLayout(device, rtGroups, sizeof(EffectPush), "Ray tracing");
        r.rtShadowsPipeline = keep(createComputePipeline(device, {r.rtPipelineLayout, shader(kEffects_rayTracedShadows), "Ray-traced shadows"}));
        r.rtAoPipeline = keep(createComputePipeline(device, {r.rtPipelineLayout, shader(kEffects_rayTracedAmbientOcclusion), "Ray-traced AO"}));
        r.rtReflectionsPipeline =
            keep(createComputePipeline(device, {r.rtPipelineLayout, shader(kEffects_rayTracedReflections), "Ray-traced reflections"}));
        const BindGroupLayoutEntry probes[] = {buffer(8, BindingType::AccelerationStructure), buffer(9, BindingType::StorageBuffer),
                                               storageTexture(10, TextureType::Texture2D, Format::RGBA16Float)};
        r.probeHardwareLayout = makeLayout(device, probes, "GI probes (hardware)");
        BindGroupLayout* const probeGroups[] = {r.frameLayout, r.sceneLayout, r.probeHardwareLayout, materialTextures};
        r.probePipelineLayouts[2] = makePipelineLayout(device, probeGroups, sizeof(ProbePush), "GI probes (hardware)");
        r.traceProbesPipeline = keep(createComputePipeline(device, {r.probePipelineLayouts[2], shader(kProbesHardware_traceProbes), "Trace GI probes"}));
    }
    {
        // GI probes on their own: with rays that need no hardware.
        const BindGroupLayoutEntry scene[] = {buffer(2, BindingType::ReadOnlyStorageBuffer, kCompute), buffer(20, BindingType::ReadOnlyStorageBuffer, kCompute),
                                              buffer(21, BindingType::ReadOnlyStorageBuffer, kCompute), buffer(22, BindingType::ReadOnlyStorageBuffer, kCompute),
                                              buffer(23, BindingType::ReadOnlyStorageBuffer, kCompute)};
        r.raySceneLayout = makeLayout(device, scene, "Ray scene");
        const BindGroupLayoutEntry probes[] = {buffer(9, BindingType::StorageBuffer, kCompute), storageTexture(10, TextureType::Texture2D, Format::RGBA16Float)};
        r.probeLayout = makeLayout(device, probes, "GI probes");
        BindGroupLayout* const updateGroups[] = {r.frameLayout, r.emptyLayout, r.probeLayout};
        BindGroupLayout* const traceGroups[] = {r.frameLayout, r.raySceneLayout, r.probeLayout, materialTextures};
        r.probePipelineLayouts[0] = makePipelineLayout(device, updateGroups, sizeof(ProbePush), "GI probes (update)");
        r.probePipelineLayouts[1] = makePipelineLayout(device, traceGroups, sizeof(ProbePush), "GI probes");
        r.traceProbesSoftwarePipeline =
            keep(createComputePipeline(device, {r.probePipelineLayouts[1], shader(bindless ? kProbesBindless_traceProbes : kProbes_traceProbes), "Trace GI probes (software)"}));
        r.updateProbesPipeline = keep(createComputePipeline(device, {r.probePipelineLayouts[0], shader(kProbes_updateProbes), "Update GI probes"}));
    }
    if (r.features->meshShaders) {
        const BindGroupLayoutEntry meshletEntries[] = {buffer(0, BindingType::ReadOnlyStorageBuffer), buffer(1, BindingType::ReadOnlyStorageBuffer),
                                                       buffer(2, BindingType::ReadOnlyStorageBuffer), buffer(3, BindingType::ReadOnlyStorageBuffer)};
        r.meshletLayout = makeLayout(device, meshletEntries, "Meshlets");
        BindGroupLayout* meshletGroups[] = {r.frameLayout, r.sceneLayout, materialTextures, r.meshletLayout};
        r.meshletPipelineLayout = makePipelineLayout(device, meshletGroups, sizeof(DrawPush), "Meshlets");
        const SpecializationConstant meshletArgs[] = {SpecializationConstant::boolValue(1, true)};
        r.cullMeshletPipeline = keep(createComputePipeline(device, {r.cullPipelineLayout, shader(kCulling_cullInstances), "Culling (meshlets)", meshletArgs}));
    }
    if (r.features->localRead) {
        const BindGroupLayoutEntry tiledEntries[] = {inputAttachment(0), inputAttachment(1), inputAttachment(2), inputAttachment(3)};
        r.tiledLayout = makeLayout(device, tiledEntries, "Tiled deferred");
        BindGroupLayout* tiledGroups[] = {r.frameLayout, r.sceneLayout, r.tiledLayout};
        r.tiledPipelineLayout = makePipelineLayout(device, tiledGroups, sizeof(DrawPush), "Tiled deferred");
        BlendState masked = BlendState::opaque();
        masked.writeMask = 0;
        const ColorTargetState lightingTargets[] = {{Format::RGBA8Unorm, masked}, {Format::RG16Float, masked},
                                                    {Format::RGBA8Unorm, masked}, {Format::R32Float, masked},
                                                    {kHdrFormat, BlendState::additive()}, {kMotionFormat, masked}};
        GraphicsPipelineDesc l;
        l.layout = r.tiledPipelineLayout;
        l.vertex = shader(kDeferred_tiledVertex);
        l.fragment = shader(kDeferred_tiledLightingFragment);
        l.colorTargets = lightingTargets;
        l.depth.format = kDepthFormat; // bound read-only in the pass
        l.localRead = true;
        l.debugName = "Tiled lighting";
        r.tiledLightingPipeline = keep(createGraphicsPipeline(device, l));
    }

    // --- Samplers
    SamplerDesc s;
    s.addressU = s.addressV = s.addressW = AddressMode::ClampToEdge;
    s.debugName = "Linear clamp";
    r.linearClamp = createSampler(device, s);
    s.minFilter = s.magFilter = s.mipFilter = Filter::Nearest;
    s.debugName = "Point clamp";
    r.pointClamp = createSampler(device, s);
    SamplerDesc repeat;
    repeat.maxAnisotropy = 8.0f;
    repeat.debugName = "Linear repeat";
    r.linearRepeat = createSampler(device, repeat);
    SamplerDesc shadowSampler;
    shadowSampler.addressU = shadowSampler.addressV = AddressMode::ClampToEdge;
    shadowSampler.mipFilter = Filter::Nearest;
    shadowSampler.compare = CompareOp::GreaterEqual;
    shadowSampler.debugName = "Shadow comparison";
    r.shadowSampler = createSampler(device, shadowSampler);

    // --- Persistent resources
    auto storage = [&](u64 size, const char* name) {
        BufferDesc d;
        d.size = size;
        d.usage = BufferUsage::Storage;
        d.debugName = name;
        return createBuffer(device, d);
    };
    for (u32 slot = 0; slot < kMaxFramesInFlight; ++slot) {
        r.clusterGrids[slot] = storage(gpu::kClusterCount * 16, "Cluster grid");
        r.clusterItemLists[slot] = storage(static_cast<u64>(gpu::kClusterCount) * gpu::kMaxItemsPerCluster * 4, "Cluster items");
    }
    r.clusterGrid = r.clusterGrids[0];
    r.clusterItems = r.clusterItemLists[0];
    r.dummyGrid = storage(16, "Dummy grid");
    r.dummyItems = storage(16, "Dummy items");
    r.views.push(createViewState(r)); // the main view

    const TextureUsage sampledStorage = TextureUsage::Sampled | TextureUsage::Storage;
    r.brdfLut = makeTexture(device, TextureType::Texture2D, Format::RGBA16Float, 128, 128, 1, 1, sampledStorage, "BRDF LUT");

    r.white = makeTexture(device, TextureType::Texture2D, Format::RGBA8Unorm, 1, 1, 1, 1, TextureUsage::Sampled | TextureUsage::CopyDest, "White");
    const u8 whiteTexel[4] = {255, 255, 255, 255};
    uploadTexture(device, r.white, 0, 0, 1, whiteTexel);
    r.dummyCube = makeTexture(device, TextureType::TextureCube, Format::RGBA8Unorm, 1, 1, 6, 1, TextureUsage::Sampled | TextureUsage::CopyDest, "Dummy cube");
    const u8 cubeTexels[24] = {};
    uploadTexture(device, r.dummyCube, 0, 0, 6, cubeTexels);
    r.dummyCubeView = textureView(r.dummyCube);
    r.dummyStorageArray = makeTexture(device, TextureType::Texture2DArray, Format::RGBA16Float, 1, 1, 6, 1, sampledStorage, "Dummy storage");
    r.dummyStorage2D = makeTexture(device, TextureType::Texture2D, Format::RGBA16Float, 1, 1, 1, 1, sampledStorage, "Dummy storage 2D");
    r.dummyVolume = makeTexture(device, TextureType::Texture3D, Format::RGBA16Float, 1, 1, 1, 1, sampledStorage, "Dummy volume");
    r.dummyDepth = makeTexture(device, TextureType::Texture2D, Format::R32Float, 1, 1, 1, 1, TextureUsage::Sampled | TextureUsage::CopyDest, "Dummy depth");
    r.dummyShadow = makeTexture(device, TextureType::Texture2DArray, Format::D32Float, 1, 1, 1, 1,
                                TextureUsage::Sampled | TextureUsage::DepthStencilAttachment, "Dummy shadow map");
    const f32 zeroDepth = 0.0f;
    uploadTexture(device, r.dummyDepth, 0, 0, 1, &zeroDepth);
    TextureDesc lut3d;
    lut3d.type = TextureType::Texture3D;
    lut3d.format = Format::RGBA8Unorm;
    lut3d.width = lut3d.height = lut3d.depth = 2;
    lut3d.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    lut3d.debugName = "Identity grading LUT";
    r.dummyLut3D = createTexture(device, lut3d);
    u8 identity[2 * 2 * 2 * 4];
    for (u32 z = 0; z < 2; ++z) {
        for (u32 y = 0; y < 2; ++y) {
            for (u32 x = 0; x < 2; ++x) {
                u8* t = identity + ((z * 2 + y) * 2 + x) * 4;
                t[0] = static_cast<u8>(x * 255);
                t[1] = static_cast<u8>(y * 255);
                t[2] = static_cast<u8>(z * 255);
                t[3] = 255;
            }
        }
    }
    uploadTexture(device, r.dummyLut3D, 0, 0, 2, identity);

    // The common pipelines of the standard material; others when first needed.
    bool ok = addProgram(r, kMeshMaterial, "Standard");
    ok = ok && skyReady;
    Pipeline* const required[] = {r.resolveGeometryPipeline, r.resolveColorPipeline, r.denoiseTemporalPipeline, r.denoiseSpatialPipeline, r.cullPipeline, r.hizPipeline, r.clusterPipeline, r.transmittancePipeline, r.skyViewPipeline,
                                  r.prefilterPipeline, r.irradiancePipeline, r.brdfPipeline, r.blitPipeline, r.aoPipeline, r.ssrPipeline,
                                  r.injectFogPipeline, r.applyFogPipeline, r.deferredPipeline, r.temporalPipeline, r.bloomDownPipeline,
                                  r.exposurePipeline, r.dofPipeline, r.motionBlurPipeline};
    for (Pipeline* p : required) ok = ok && p != nullptr;
    if (!ok) {
        NT_LOG_ERROR(kLog, "Failed to create the renderer's pipelines");
        return makeError("Renderer pipelines failed");
    }
    NT_LOG_INFO(kLog, "Renderer ready: %s draws, ray tracing %s, mesh shaders %s, tiled deferred %s",
                r.compactDraws ? "GPU-counted" : "per-instance indirect", r.rtLayout ? "yes" : "no", r.meshletLayout ? "yes" : "no",
                r.tiledLayout ? "yes" : "no");
    return {};
}

void Renderer::shutdown() {
    if (!m_internal) return;
    Internal& r = *m_internal;
    Device* d = m_device;
    waitIdle(d);
    m_profiler.shutdown();
    for (ViewState* view : r.views) {
        if (view) destroyViewState(r, view);
    }
    if (r.captureView) destroyViewState(r, r.captureView);
    for (SceneState* scene : r.scenes) destroySceneState(r, scene);
    for (ShadowMapSet& set : r.shadowMapSets) destroyTexture(d, set.texture);
    deleteObject(heapAllocator(), r.graph);
    for (Pipeline* p : r.pipelines) destroyPipeline(d, p);
    r.skyPipeline.destroy(d);
    for (PostPassId id = 0; id < r.postPasses.size(); ++id) removePostPass(id);
    for (ShaderModule* s : r.shaders) destroyShaderModule(d, s);
    rhi::PipelineLayout* const layouts[] = {r.drawLayout, r.cullPipelineLayout, r.hizPipelineLayout, r.clusterPipelineLayout,
                                            r.skyPipelineLayout, r.iblPipelineLayout, r.postPipelineLayout, r.postComputePipelineLayout,
                                            r.effectPipelineLayout, r.rtPipelineLayout, r.fogPipelineLayout, r.inkPipelineLayout, r.deferredPipelineLayout,
                                            r.tiledPipelineLayout, r.meshletPipelineLayout, r.blitPipelineLayout, r.resolvePipelineLayout,
                                            r.displayPipelineLayout, r.probePipelineLayouts[0], r.probePipelineLayouts[1], r.probePipelineLayouts[2]};
    for (rhi::PipelineLayout* l : layouts) {
        if (l) destroyPipelineLayout(d, l);
    }
    destroyBindGroup(d, r.emptyGroup);
    BindGroupLayout* const groupLayouts[] = {r.frameLayout, r.litFrameLayout, r.sceneLayout,  r.textureArrayLayout, r.emptyLayout,       r.cullLayout,  r.hizLayout,
                                             r.clusterFrameLayout, r.clusterOutLayout, r.skyLayout, r.iblLayout, r.postLayout,
                                             r.postComputeLayout, r.effectLayout, r.rtLayout, r.raySceneLayout, r.probeLayout, r.probeHardwareLayout, r.fogLayout, r.inkLayout, r.deferredLayout,
                                             r.tiledLayout, r.meshletLayout, r.blitLayout, r.resolveLayout, r.displayLayout};
    for (BindGroupLayout* l : groupLayouts) {
        if (l) destroyBindGroupLayout(d, l);
    }
    Sampler* const samplers[] = {r.linearClamp, r.linearRepeat, r.pointClamp, r.shadowSampler};
    for (Sampler* s : samplers) destroySampler(d, s);
    rhi::Texture* const textures[] = {r.brdfLut, r.white, r.dummyCube, r.dummyStorageArray, r.dummyStorage2D,
                                      r.dummyVolume, r.dummyDepth, r.dummyLut3D, r.dummyShadow};
    for (rhi::Texture* t : textures) {
        if (t) destroyTexture(d, t);
    }
    rhi::Buffer* const buffers[] = {r.clusterGrids[0], r.clusterGrids[1], r.clusterItemLists[0], r.clusterItemLists[1], r.dummyGrid, r.dummyItems};
    for (rhi::Buffer* b : buffers) {
        if (b) destroyBuffer(d, b);
    }
    deleteObject(heapAllocator(), m_internal);
    m_internal = nullptr;
}

} // namespace nt::render
