#include "RendererInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

namespace {

constexpr u64 kUnusedSceneFrames = 600;

Buffer* storage(Device* device, u64 size, const char* name, BufferUsage more = BufferUsage::None) {
    BufferDesc desc;
    desc.size = size;
    desc.usage = BufferUsage::Storage | more;
    desc.debugName = name;
    return createBuffer(device, desc);
}

void release(Device* device, rhi::Texture*& texture) {
    if (texture) destroyTexture(device, texture);
    texture = nullptr;
}
void release(Device* device, Buffer*& buffer) {
    if (buffer) destroyBuffer(device, buffer);
    buffer = nullptr;
}
void release(Device* device, Array<TextureView*>& views) {
    for (TextureView* view : views) destroyTextureView(device, view);
    views.clear();
}

void releaseGi(Device* device, ViewState& v) {
    release(device, v.giAtlas);
    release(device, v.giScratch);
    release(device, v.giRays);
    release(device, v.rayTop);
    release(device, v.rayInstances);
    v.rayCapacity = 0;
    v.rayLast.clear();
    v.giValid = false;
    v.giAge = 0;
}

void releaseDenoiser(Device* device, ViewState& v) {
    for (rhi::Texture*& t : v.denoised) release(device, t);
    release(device, v.denoiseGeometry);
    for (bool& valid : v.denoisedValid) valid = false;
    v.denoiseGeometryValid = false;
}

} // namespace

// --- Views --------------------------------------------------------------------------------------------------

ViewState* createViewState(Renderer::Internal& r) {
    ViewState* v = newObject<ViewState>(heapAllocator());
    v->exposure = storage(r.device, 16, "Exposure");
    v->histogram = storage(r.device, 256 * 4, "Luminance histogram");
    const f32 one[4] = {1, 0, 0, 0};
    uploadBuffer(r.device, v->exposure, 0, one, sizeof(one));
    const u32 zeros[256] = {};
    uploadBuffer(r.device, v->histogram, 0, zeros, sizeof(zeros));
    return v;
}

void destroyViewState(Renderer::Internal& r, ViewState* v) {
    Device* d = r.device;
    releaseGi(d, *v);
    releaseDenoiser(d, *v);
    release(d, v->hizMips);
    rhi::Texture** const textures[] = {&v->hiz, &v->ambientOcclusion, &v->shadowMask, &v->reflections, &v->history[0], &v->history[1]};
    for (rhi::Texture** t : textures) release(d, *t);
    release(d, v->visibility);
    release(d, v->exposure);
    release(d, v->histogram);
    deleteObject(heapAllocator(), v);
}

void resetView(Renderer::Internal& r, ViewState& v) {
    v.historyValid = false;
    v.hasPrevious = false;
    v.exposureAuto = false; // measured anew
    releaseDenoiser(r.device, v);
    release(r.device, v.visibility);
    v.visibilityCapacity = 0;
    releaseGi(r.device, v);
}

void prepareView(Renderer::Internal& r, ViewState& v, const ViewNeeds& needs) {
    Device* d = r.device;
    if (v.width != needs.width || v.height != needs.height) {
        release(d, v.hizMips);
        releaseDenoiser(d, v);
        rhi::Texture** const old[] = {&v.hiz, &v.ambientOcclusion, &v.shadowMask, &v.reflections};
        for (rhi::Texture** t : old) release(d, *t);
        v.width = needs.width;
        v.height = needs.height;
        v.hizMipCount = fullMipCount(needs.width, needs.height);
        v.hiz = makeTexture(d, TextureType::Texture2D, Format::R32Float, needs.width, needs.height, 1, v.hizMipCount,
                            TextureUsage::Sampled | TextureUsage::Storage, "Hi-Z");
        for (u32 mip = 0; mip < v.hizMipCount; ++mip) {
            TextureViewDesc view;
            view.baseMip = mip;
            view.mipCount = 1;
            view.debugName = "Hi-Z mip";
            v.hizMips.push(createTextureView(d, v.hiz, view));
        }
        const TextureUsage effect = TextureUsage::Sampled | TextureUsage::Storage | TextureUsage::ColorAttachment | TextureUsage::CopyDest;
        v.ambientOcclusion = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, v.width, v.height, 1, 1, effect, "Ambient occlusion");
        v.shadowMask = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, v.width, v.height, 1, 1, effect, "Shadow mask");
        v.reflections = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, v.width, v.height, 1, 1, effect, "Reflections");
    }
    for (u32 i = 0; i < 3; ++i) {
        if (!needs.denoise[i]) {
            v.denoisedValid[i] = false;
            continue;
        }
        const TextureUsage usage = TextureUsage::Sampled | TextureUsage::Storage | TextureUsage::CopyDest;
        if (!v.denoised[i]) v.denoised[i] = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, v.width, v.height, 1, 1, usage, "Denoised effect");
        if (!v.denoiseGeometry) v.denoiseGeometry = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, v.width, v.height, 1, 1, usage, "Last surfaces");
    }
    if (needs.history && (v.outputWidth != needs.outputWidth || v.outputHeight != needs.outputHeight)) {
        for (rhi::Texture*& t : v.history) {
            release(d, t);
            t = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, needs.outputWidth, needs.outputHeight, 1, 1,
                            TextureUsage::Sampled | TextureUsage::Storage, "Temporal history");
        }
        v.outputWidth = needs.outputWidth;
        v.outputHeight = needs.outputHeight;
        v.historyValid = false;
    }
    if (!v.visibility || v.visibilityCapacity < needs.instances) {
        release(d, v.visibility);
        v.visibilityCapacity = max(needs.instances, 1024u) * 2;
        v.visibility = storage(d, static_cast<u64>(v.visibilityCapacity) * 4, "Instance visibility");
        // Start "visible": the first frame draws everything in phase 1, then learns.
        Array<u32> ones;
        ones.resize(v.visibilityCapacity);
        for (u32& one : ones) one = 1;
        uploadBuffer(d, v.visibility, 0, ones.data(), ones.size() * 4);
    }
    if (needs.globalIllumination && !v.giAtlas) {
        // GI probe atlas (8x8 texels per probe) and its ray buffer.
        const u32 probeCount = kGiProbes[0] * kGiProbes[1] * kGiProbes[2];
        const u32 width = kGiProbesPerRow * 8, height = (probeCount + kGiProbesPerRow - 1) / kGiProbesPerRow * 8;
        const TextureUsage usage = TextureUsage::Sampled | TextureUsage::Storage | TextureUsage::CopySource | TextureUsage::CopyDest;
        v.giAtlas = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, width, height, 1, 1, usage | TextureUsage::ColorAttachment, "GI probes");
        v.giScratch = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, width, height, 1, 1, usage, "GI probes (update)");
        v.giRays = storage(d, static_cast<u64>(probeCount) * kGiRaysPerProbe * 16, "GI probe rays");
        // Probes start black (lighting samples the atlas before the first update).
        Array<u16> black;
        black.resize(width * height * 4);
        for (u16& texel : black) texel = 0;
        uploadTexture(d, v.giAtlas, 0, 0, 1, black.data());
    }
}

ViewId Renderer::createView() {
    Internal& r = *m_internal;
    ViewState* state = createViewState(r);
    for (u32 i = 1; i < r.views.size(); ++i) {
        if (!r.views[i]) {
            r.views[i] = state;
            return i;
        }
    }
    r.views.push(state);
    return r.views.size() - 1;
}

void Renderer::destroyView(ViewId id) {
    Internal& r = *m_internal;
    if (id == kMainView || id >= r.views.size() || !r.views[id]) return;
    destroyViewState(r, r.views[id]);
    r.views[id] = nullptr;
}

const ViewMatrices& Renderer::view(ViewId id) const { return m_internal->views[id]->matrices; }
const RenderStats& Renderer::stats(ViewId id) const { return m_internal->views[id]->stats; }

// --- Scenes -------------------------------------------------------------------------------------------------

SceneState& sceneStateOf(Renderer::Internal& r, const Scene& scene) {
    for (SceneState* s : r.scenes) {
        if (s->id == scene.id()) return *s;
    }
    Device* d = r.device;
    SceneState* s = newObject<SceneState>(heapAllocator());
    s->id = scene.id();
    r.scenes.push(s);
    s->irradianceSH = storage(d, 9 * 16, "Irradiance SH", BufferUsage::Uniform);
    const Vec4 dark[9] = {};
    uploadBuffer(d, s->irradianceSH, 0, dark, sizeof(dark));
    const TextureUsage usage = TextureUsage::Sampled | TextureUsage::Storage;
    s->transmittanceLut = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, 256, 64, 1, 1, usage, "Transmittance LUT");
    s->multiScatteringLut = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, 32, 32, 1, 1, usage, "Multi-scattering LUT");
    s->skyViewLut = makeTexture(d, TextureType::Texture2D, Format::RGBA16Float, 192, 108, 1, 1, usage, "Sky-view LUT");
    const u32 mips = fullMipCount(kEnvironmentSize, kEnvironmentSize) - 2; // stop at 8x8
    s->environment =
        makeTexture(d, TextureType::TextureCube, Format::RGBA16Float, kEnvironmentSize, kEnvironmentSize, 6, mips, usage, "Environment (prefiltered)");
    s->environmentCube = textureView(s->environment);
    for (u32 mip = 0; mip < mips; ++mip) {
        TextureViewDesc view;
        view.type = TextureType::Texture2DArray;
        view.baseMip = mip;
        view.mipCount = 1;
        view.debugName = "Environment mip";
        s->environmentMipArrays.push(createTextureView(d, s->environment, view));
    }
    s->skyCapture = makeTexture(d, TextureType::TextureCube, Format::RGBA16Float, kEnvironmentSize, kEnvironmentSize, 6,
                                fullMipCount(kEnvironmentSize, kEnvironmentSize), usage | TextureUsage::CopyDest | TextureUsage::CopySource, "Sky capture");
    s->skyCaptureCube = textureView(s->skyCapture);
    TextureViewDesc array;
    array.type = TextureType::Texture2DArray;
    array.mipCount = 1;
    array.debugName = "Sky capture (array)";
    s->skyCaptureArray = createTextureView(d, s->skyCapture, array);
    return *s;
}

void destroySceneState(Renderer::Internal& r, SceneState* s) {
    Device* d = r.device;
    release(d, s->environmentMipArrays);
    if (s->skyCaptureArray) destroyTextureView(d, s->skyCaptureArray);
    for (ReflectionProbe& p : s->probes) {
        release(d, p.filteredMips);
        release(d, p.capture);
        release(d, p.filtered);
    }
    rhi::Texture** const textures[] = {&s->environment, &s->skyCapture, &s->transmittanceLut, &s->multiScatteringLut, &s->skyViewLut};
    for (rhi::Texture** t : textures) release(d, *t);
    release(d, s->irradianceSH);
    release(d, s->tlasScratch);
    for (Buffer*& b : s->tlasInstances) release(d, b);
    for (const auto& entry : s->blases) destroyAccelerationStructure(d, entry.value.structure);
    if (s->tlas) destroyAccelerationStructure(d, s->tlas);
    deleteObject(heapAllocator(), s);
}

void dropUnusedSceneStates(Renderer::Internal& r, u64 frame) {
    for (u32 i = 0; i < r.scenes.size();) {
        if (r.scenes[i]->lastUsed + kUnusedSceneFrames < frame) {
            destroySceneState(r, r.scenes[i]);
            r.scenes[i] = r.scenes.back();
            r.scenes.pop();
        } else {
            ++i;
        }
    }
}

} // namespace nt::render
