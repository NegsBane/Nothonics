#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/Water.h>

#include "FeatureCommon.h"
#include "Water.veilFragment.h"
#include "Water.veilVertex.h"
#include "Water.waterFragment.h"
#include "Water.waterVertex.h"
#include "WaterSheet.sheetFragment.h"
#include "WaterSheet.sheetVertex.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
constexpr f64 kRipplePeriod = 1280.0; // of all ripples in Water.slang, m

struct alignas(16) WaterParams { // must match Water.slang
    Vec4 area;
    Vec4 waves[kMaxWaves];
    Vec4 shape[kMaxWaves];
    Vec4 shallow;
    Vec4 deep;
    Vec4 misc;
    Vec4 ripples;
    Vec4 more;
    Vec4 foamBox;
    Vec4 foamCount;
    Vec4 foam[kMaxFoam * 2];
    Vec4 dryCount;
    struct Dry {
        Vec4 place, turn, along;
        Vec4 heights[(DrySpace::kUp + 3) / 4];
        Vec4 half[DrySpace::kUp * DrySpace::kAlong / 4];
    } dry[kMaxDry];
};

struct alignas(16) SheetParams { // must match WaterSheet.slang
    Vec4 place;
    Vec4 count;
    Vec4 ringBox;
    Vec4 rings[kMaxRings];
};
} // namespace

MaterialDesc waterSheet(const WaterSheetLook& look) {
    MaterialDesc desc;
    desc.baseColor = {look.scattering.r, look.scattering.g, look.scattering.b, 0.85f}, desc.roughness = 0.08f; // where nobody draws water
    desc.transparent = desc.water = true;
    desc.custom[0] = Vec4{look.absorption, look.sky};
    desc.custom[1] = Vec4{look.walled ? 2.0f : look.told ? 1.0f : 0.0f, look.ripples, look.foam, look.ice};
    return desc;
}

bool WaterRenderer::initialize(Renderer& renderer) {
    m_device = renderer.device();
    const BindGroupLayoutEntry entries[] = {bufferBinding(0, BindingType::UniformBuffer), textureBinding(1),
                                            textureBinding(2, TextureSampleType::UnfilterableFloat)};
    m_layout = createBindGroupLayout(m_device, {entries, "Water"});
    BindGroupLayout* groups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_layout};
    m_pipelineLayout = createPipelineLayout(m_device, {groups, 0, "Water"});
    m_vertex = createShaderModule(m_device, kWater_waterVertex, "waterVertex");
    m_fragment = createShaderModule(m_device, kWater_waterFragment, "waterFragment");
    m_veilVertex = createShaderModule(m_device, kWater_veilVertex, "veilVertex");
    m_veilFragment = createShaderModule(m_device, kWater_veilFragment, "veilFragment");
    GraphicsPipelineDesc desc;
    desc.layout = m_pipelineLayout;
    desc.vertex = m_vertex;
    desc.fragment = m_fragment;
    desc.colorTargets = kSceneTargets; // the surface composites the scene itself: no blending
    desc.depth = depthTest(kDepthFormat, false);
    desc.debugName = "Water";
    m_pipeline = createGraphicsPipeline(m_device, desc);
    const ColorTargetState veilTargets[] = {{kHdrFormat, BlendState::opaque()}, {kMotionFormat, noWrites()}};
    desc.vertex = m_veilVertex;
    desc.fragment = m_veilFragment;
    desc.colorTargets = veilTargets;
    desc.depth.test = false;
    desc.debugName = "Under water";
    m_veil = createGraphicsPipeline(m_device, desc);
    // Sheets are meshes of the scene. Their edge fades where the sea lies over them
    const ColorTargetState sheetTargets[] = {{kHdrFormat, BlendState::alpha()}, {kMotionFormat, BlendState::opaque()}};
    m_sheetVertex = createShaderModule(m_device, kWaterSheet_sheetVertex, "sheetVertex");
    m_sheetFragment = createShaderModule(m_device, kWaterSheet_sheetFragment, "sheetFragment");
    desc.vertex = m_sheetVertex;
    desc.fragment = m_sheetFragment;
    desc.colorTargets = sheetTargets;
    desc.depth.test = true;
    desc.debugName = "Water sheets";
    m_sheets = createGraphicsPipeline(m_device, desc);
    if (!m_pipeline || !m_veil || !m_sheets) {
        NT_LOG_ERROR("Render", "Water: the pipelines could not be created");
        shutdown();
        return false;
    }
    return true;
}

void WaterRenderer::shutdown() {
    if (!m_device) return;
    Pipeline* const pipelines[] = {m_pipeline, m_veil, m_sheets};
    for (Pipeline* pipeline : pipelines) {
        if (pipeline) destroyPipeline(m_device, pipeline);
    }
    if (m_pipelineLayout) destroyPipelineLayout(m_device, m_pipelineLayout);
    if (m_layout) destroyBindGroupLayout(m_device, m_layout);
    ShaderModule* const shaders[] = {m_vertex, m_fragment, m_veilVertex, m_veilFragment, m_sheetVertex, m_sheetFragment};
    for (ShaderModule* shader : shaders) {
        if (shader) destroyShaderModule(m_device, shader);
    }
    m_pipeline = m_veil = m_sheets = nullptr;
    m_pipelineLayout = nullptr;
    m_layout = nullptr;
    m_vertex = m_fragment = m_veilVertex = m_veilFragment = m_sheetVertex = m_sheetFragment = nullptr;
    m_bodies.clear();
    m_free.clear();
    m_device = nullptr;
}

u32 WaterRenderer::add(const WaterDesc& desc) {
    if (!m_free.empty()) {
        const u32 index = m_free.back();
        m_free.pop();
        m_bodies[index] = desc;
        return index;
    }
    m_bodies.push(desc);
    return m_bodies.size() - 1;
}

void WaterRenderer::remove(u32 index) {
    m_bodies[index].enabled = false;
    m_free.push(index);
}

void WaterRenderer::setFoam(Span<const WaterFoam> foam) {
    m_foam.clear();
    m_foamBox = {1e9f, 1e9f, -1e9f, -1e9f};
    for (const WaterFoam& f : foam) {
        if (m_foam.size() >= kMaxFoam) break;
        m_foam.push(f);
        const f32 wide = max(abs(f.widthA), abs(f.widthB));
        m_foamBox = {min(m_foamBox.x, min(f.a.x, f.b.x) - wide), min(m_foamBox.y, min(f.a.y, f.b.y) - wide), max(m_foamBox.z, max(f.a.x, f.b.x) + wide), max(m_foamBox.w, max(f.a.y, f.b.y) + wide)};
    }
}

f32 WaterRenderer::heightAt(u32 index, f32 x, f32 z) const {
    const WaterDesc& w = m_bodies[index];
    return w.center.y + WaveField(w.waves, m_time, m_origin[0], m_origin[1]).heightAt({x, z});
}

void WaterRenderer::setDry(Span<const DryPlace> places) {
    m_dry.clear();
    for (const DryPlace& place : places) m_dry.push(place);
}

void WaterRenderer::setRings(Span<const WaterRing> rings) {
    m_rings.clear();
    for (const WaterRing& ring : rings) {
        if (m_rings.size() < kMaxRings) m_rings.push(ring);
    }
}

void WaterRenderer::shiftOrigin(Vec3 offset) {
    for (DryPlace& place : m_dry) place.position -= offset, place.level -= offset.y;
    m_origin[0] += static_cast<f64>(offset.x);
    m_origin[1] += static_cast<f64>(offset.z);
    for (WaterDesc& w : m_bodies) w.center -= offset;
    const Vec2 aside{offset.x, offset.z};
    for (WaterFoam& f : m_foam) f.a -= aside, f.b -= aside;
    for (WaterRing& r : m_rings) r.at -= aside;
    m_foamBox = m_foamBox - Vec4{aside.x, aside.y, aside.x, aside.y};
}

void WaterRenderer::prepare(FeatureContext& context) {
    if (context.frameIndex == m_frame) return;
    m_frame = context.frameIndex;
    if (m_ownTime) m_time += context.deltaSeconds;
}

void WaterRenderer::draw(FeatureContext& context, Pipeline* pipeline, u32 index, u32 vertices) {
    const WaterDesc& w = m_bodies[index];
    const WaveField field(w.waves, m_time, m_origin[0], m_origin[1]);
    WaterParams p{};
    p.area = Vec4{w.center.x, w.center.z, w.size, w.center.y};
    f32 energy = 0.0f;
    for (u32 i = 0; i < field.count; ++i) {
        const WaveField::Part& part = field.parts[i];
        p.waves[i] = Vec4{part.direction.x, part.direction.y, part.number, part.height};
        p.shape[i] = Vec4{part.phase, part.swing, part.length, 0.0f};
        energy += part.height * part.height * 0.5f;
    }
    p.shallow = Vec4{w.scattering.r, w.scattering.g, w.scattering.b, w.roughness};
    p.deep = Vec4{w.absorption, w.refraction};
    // All ripples begin again after an hour, unseen: they are gone and new ones there.
    p.misc = Vec4{static_cast<f32>(max(w.resolution, 1u)), static_cast<f32>(m_time - floor(m_time / 3600.0) * 3600.0), w.foam, max(sqrt(energy), 1e-3f)};
    for (u32 i = 0; i < 2; ++i) p.ripples[i] = static_cast<f32>(m_origin[i] - floor(m_origin[i] / kRipplePeriod) * kRipplePeriod);
    p.ripples.z = w.ripples;
    p.ripples.w = w.underwater;
    // The grid is finest near the camera, or where the water is nearest to it.
    const f32 half = w.size * 0.5f * 0.98f;
    p.more = Vec4{clamp(context.constants->cameraPosition.x, w.center.x - half, w.center.x + half), clamp(context.constants->cameraPosition.z, w.center.z - half, w.center.z + half),
                  field.highest(), static_cast<f32>(field.count)};
    p.foamBox = m_foamBox;
    p.foamCount = Vec4{static_cast<f32>(m_foam.size()), 0, 0, 0};
    for (u32 i = 0; i < m_foam.size(); ++i) {
        const WaterFoam& f = m_foam[i];
        p.foam[i * 2] = Vec4{f.a.x, f.a.y, f.b.x, f.b.y};
        p.foam[i * 2 + 1] = Vec4{f.widthA, f.widthB, f.strengthA, f.strengthB};
    }
    // The nearest insides of hulls
    const Vec3 eye = context.constants->cameraPosition.xyz();
    u32 nearest[kMaxDry];
    u32 count = 0;
    for (u32 i = 0; i < m_dry.size(); ++i) {
        const auto far = [&](u32 k) { return lengthSquared(m_dry[k].position - eye); };
        u32 at = count;
        while (at > 0 && far(i) < far(nearest[at - 1])) --at;
        if (at >= kMaxDry) continue;
        count = min(count + 1, kMaxDry);
        for (u32 k = count - 1; k > at; --k) nearest[k] = nearest[k - 1];
        nearest[at] = i;
    }
    p.dryCount = Vec4{static_cast<f32>(count), 0, 0, 0};
    for (u32 i = 0; i < count; ++i) {
        const DryPlace& place = m_dry[nearest[i]];
        const DrySpace& space = place.space;
        p.dry[i].place = Vec4{place.position, place.level};
        p.dry[i].turn = Vec4{place.rotation.x, place.rotation.y, place.rotation.z, place.rotation.w};
        p.dry[i].along = Vec4{space.front, space.back, 0, 0};
        __builtin_memcpy(p.dry[i].heights, space.heights, sizeof(space.heights));
        static_assert(sizeof(p.dry[i].half) == sizeof(space.half));
        __builtin_memcpy(p.dry[i].half, space.half, sizeof(space.half));
    }
    const TransientAllocation params = allocateTransient(m_device, sizeof(p), 256);
    if (!params.cpu) return;
    __builtin_memcpy(params.cpu, &p, sizeof(p));
    const BindGroupEntry entries[] = {bufferEntry(0, params.buffer, params.offset, sizeof(p)), textureEntry(1, context.sceneColor), textureEntry(2, context.sceneDepth)};
    BindGroup* group = createBindGroup(m_device, {m_layout, entries, "Water"});
    CommandList* cmd = context.commands;
    cmdBindPipeline(cmd, pipeline);
    cmdBindGroup(cmd, 0, context.frameGroup);
    cmdBindGroup(cmd, 1, context.sceneGroup);
    cmdBindGroup(cmd, 2, group);
    cmdDraw(cmd, vertices);
    destroyBindGroup(m_device, group);
}

// What of the scene has a material of water, the farthest first
void WaterRenderer::drawSheets(FeatureContext& context) {
    Scene& scene = *context.scene;
    if (!scene.hasWater()) return;
    struct Sheet {
        u32 instance;
        f32 far;
    };
    Array<Sheet> sheets;
    const Vec3 eye = context.constants->cameraPosition.xyz();
    for (u32 i = 0; i < scene.instanceHighWater(); ++i) {
        if (!scene.instanceAlive(i) || !scene.material(scene.instanceMaterial(i)).water) continue;
        if ((scene.instanceLayers(i) & context.constants->layerMask) == 0) continue;
        const Vec4 sphere = scene.instanceSphere(i);
        bool seen = true;
        for (const Plane& plane : context.view->frustum.planes) seen &= plane.signedDistance(sphere.xyz()) > -sphere.w;
        if (!seen) continue;
        sheets.push(Sheet{i, lengthSquared(sphere.xyz() - eye)});
    }
    if (sheets.empty()) return;
    sort(sheets.span(), [](const Sheet& a, const Sheet& b) { return a.far != b.far ? a.far > b.far : a.instance < b.instance; });

    SheetParams p{};
    for (u32 i = 0; i < 2; ++i) p.place[i] = static_cast<f32>(m_origin[i] - floor(m_origin[i] / kRipplePeriod) * kRipplePeriod);
    p.place.z = static_cast<f32>(m_time - floor(m_time / 3600.0) * 3600.0), p.place.w = -1e9f;
    for (const WaterDesc& w : m_bodies) { // the sea that goes along with whoever looks
        if (w.enabled && max(abs(eye.x - w.center.x), abs(eye.z - w.center.z)) < w.size * 0.5f) p.place.w = max(p.place.w, w.center.y);
    }
    p.count.x = static_cast<f32>(m_rings.size());
    p.ringBox = {1e9f, 1e9f, -1e9f, -1e9f};
    for (u32 i = 0; i < m_rings.size(); ++i) {
        const WaterRing& r = m_rings[i];
        const f32 wide = r.radius + 0.4f;
        p.rings[i] = Vec4{r.at.x, r.at.y, r.radius, r.strength};
        p.ringBox = {min(p.ringBox.x, r.at.x - wide), min(p.ringBox.y, r.at.y - wide), max(p.ringBox.z, r.at.x + wide), max(p.ringBox.w, r.at.y + wide)};
    }
    const TransientAllocation params = allocateTransient(m_device, sizeof(p), 256);
    if (!params.cpu) return;
    __builtin_memcpy(params.cpu, &p, sizeof(p));
    const BindGroupEntry entries[] = {bufferEntry(0, params.buffer, params.offset, sizeof(p)), textureEntry(1, context.sceneColor), textureEntry(2, context.sceneDepth)};
    BindGroup* group = createBindGroup(m_device, {m_layout, entries, "Water sheets"});
    CommandList* cmd = context.commands;
    cmdBindPipeline(cmd, m_sheets);
    cmdBindGroup(cmd, 0, context.frameGroup);
    cmdBindGroup(cmd, 1, context.sceneGroup);
    cmdBindGroup(cmd, 2, group);
    cmdBindIndexBuffer(cmd, scene.meshes().indexBuffer(), 0, IndexType::UInt32);
    for (const Sheet& sheet : sheets) {
        const GpuMesh& mesh = scene.meshes().mesh(scene.instanceMesh(sheet.instance));
        cmdDrawIndexed(cmd, mesh.indexCount, 1, mesh.firstIndex, 0, sheet.instance);
    }
    destroyBindGroup(m_device, group);
}

void WaterRenderer::transparent(FeatureContext& context) {
    if (!context.sceneColor || !context.sceneDepth) return;
    const Vec3 eye = context.constants->cameraPosition.xyz();
    // First what is seen through the water that the camera is in, then the surfaces over it.
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        const WaterDesc& w = m_bodies[i];
        if (!w.enabled || w.underwater <= 0.0f || max(abs(eye.x - w.center.x), abs(eye.z - w.center.z)) > w.size * 0.5f) continue;
        const f32 reach = WaveField(w.waves, m_time, m_origin[0], m_origin[1]).highest() + 1.0f; // and the near plane
        if (eye.y < w.center.y + reach) draw(context, m_veil, i, 3);
    }
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        const u32 n = max(m_bodies[i].resolution, 1u);
        if (m_bodies[i].enabled) draw(context, m_pipeline, i, n * n * 6);
    }
    drawSheets(context); // over the sea, below whose level they are gone
}

} // namespace nt::render
