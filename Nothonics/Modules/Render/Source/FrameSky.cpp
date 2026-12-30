#include "FrameContext.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

void updateAtmosphere(FrameContext& f, CommandList* cmd) {
    Renderer::Internal& r = *f.r;
    const AtmosphereDesc& a = f.scene->atmosphere;
    const SkyLights& lights = f.scene->skyLights;
    const SunDesc& sun = lights.own ? lights.lights[0] : f.scene->sun;
    AtmosphereParams p;
    p.rayleighScattering = Vec4{a.rayleighScattering, a.rayleighScaleHeight};
    p.mieScattering = Vec4{a.mieScattering, a.mieScaleHeight};
    p.mieAbsorption = Vec4{a.mieAbsorption, a.mieAnisotropy};
    p.ozoneAbsorption = Vec4{a.ozoneAbsorption, a.ozoneCenter};
    p.groundAlbedo = Vec4{a.groundAlbedo.r, a.groundAlbedo.g, a.groundAlbedo.b, a.ozoneWidth};
    p.radii = Vec4{a.bottomRadius, a.topRadius, 0.0f, a.sunDiscIntensity * 1000.0f};
    p.sun = Vec4{normalize(sun.direction), sun.illuminance};
    p.sunColor = Vec4{sun.color.r, sun.color.g, sun.color.b, sun.angularRadius};
    p.other = lights.own ? Vec4{normalize(lights.lights[1].direction), lights.lights[1].illuminance} : Vec4{0, 1, 0, 0};
    p.otherColor = lights.own ? Vec4{lights.lights[1].color.r, lights.lights[1].color.g, lights.lights[1].color.b, lights.lights[1].angularRadius} : Vec4{};
    const SkyboxDesc& box = f.scene->skybox;
    rhi::Texture* skybox = f.scene->skyboxTexture();
    const f32 boxLevel = skybox ? max(log2(static_cast<f32>(textureDesc(skybox).width) / static_cast<f32>(kEnvironmentSize)), 0.0f) : 0.0f;
    p.skybox = Vec4{skybox ? max(box.intensity, 1e-6f) : 0.0f, sin(box.rotation), cos(box.rotation), boxLevel};
    p.skyboxTint = Vec4{box.tint.r, box.tint.g, box.tint.b, a.groundVisible ? 1.0f : 0.0f};
    TextureView* skyboxView = skybox ? textureView(skybox) : r.dummyCubeView;
    const TransientAllocation params = allocateTransient(r.device, sizeof(p), 256);
    __builtin_memcpy(params.cpu, &p, sizeof(p));

    TextureView* dummyArray = textureView(r.dummyStorageArray);
    TextureView* dummy2D = textureView(r.dummyStorage2D);
    auto group = [&](rhi::Texture* t1, rhi::Texture* t2, rhi::Texture* t3, rhi::Texture* out2d, TextureView* outArray) {
        const BindGroupEntry entries[] = {
            bufferEntry(0, params.buffer, params.offset, sizeof(p)),
            textureEntry(1, textureView(t1)),
            textureEntry(2, textureView(t2)),
            textureEntry(3, textureView(t3)),
            textureEntry(4, out2d ? textureView(out2d) : dummy2D),
            textureEntry(5, outArray),
            textureEntry(6, skyboxView),
        };
        return transientGroup(f, r.skyLayout, entries, "Atmosphere");
    };
    rhi::Texture* filler = r.brdfLut; // any sampled 2D texture not written by the pass

    const u64 staticKey = hash64(&a, sizeof(a));
    auto bindSky = [&](Pipeline* pipeline, BindGroup* g) {
        cmdBindPipeline(cmd, pipeline);
        cmdBindGroup(cmd, 0, f.frameGroup);
        cmdBindGroup(cmd, 1, f.sceneGroup);
        cmdBindGroup(cmd, 2, g);
    };
    if (!f.sceneState->atmosphereStatic || f.sceneState->atmosphereKey != staticKey) {
        ScopedMarker marker(cmd, "Atmosphere LUTs");
        cmdBarrier(cmd, TextureBarrier{f.sceneState->transmittanceLut, ResourceState::Undefined, ResourceState::ShaderReadWrite});
        bindSky(r.transmittancePipeline, group(filler, filler, filler, f.sceneState->transmittanceLut, dummyArray));
        cmdDispatch(cmd, 256 / 8, 64 / 8);
        const TextureBarrier toMulti[] = {{f.sceneState->transmittanceLut, ResourceState::ShaderReadWrite, ResourceState::ShaderRead},
                                          {f.sceneState->multiScatteringLut, ResourceState::Undefined, ResourceState::ShaderReadWrite}};
        cmdBarrier(cmd, toMulti);
        bindSky(r.multiScatteringPipeline, group(f.sceneState->transmittanceLut, filler, filler, f.sceneState->multiScatteringLut, dummyArray));
        cmdDispatch(cmd, 32 / 8, 32 / 8);
        cmdBarrier(cmd, TextureBarrier{f.sceneState->multiScatteringLut, ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
        f.sceneState->atmosphereStatic = true;
        f.sceneState->atmosphereKey = staticKey;
        f.sceneState->environmentValid = false;
    }
    {
        ScopedMarker marker(cmd, "Sky-view LUT");
        cmdBarrier(cmd, TextureBarrier{f.sceneState->skyViewLut, ResourceState::Undefined, ResourceState::ShaderReadWrite});
        bindSky(r.skyViewPipeline, group(f.sceneState->transmittanceLut, f.sceneState->multiScatteringLut, filler, f.sceneState->skyViewLut, dummyArray));
        cmdDispatch(cmd, (192 + 7) / 8, (108 + 7) / 8);
        cmdBarrier(cmd, TextureBarrier{f.sceneState->skyViewLut, ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
    }
    f.skyGroup = group(f.sceneState->transmittanceLut, f.sceneState->multiScatteringLut, f.sceneState->skyViewLut, nullptr, dummyArray);

    // The environment (sky capture, prefiltered mips, irradiance SH) when the sun or sky changes.
    // It is made again only for changes that somebody could see, not in each frame while a sun wanders: the first is a sixth
    // of a degree, the second three hundredths.
    const auto turned = [](Vec4 light) { return Vec3{floor(light.x * 340.0f + 0.5f), floor(light.y * 340.0f + 0.5f), floor(light.z * 340.0f + 0.5f)}; };
    const auto about = [](f32 much) { return much > 0.0f ? floor(log2(much) * 24.0f + 0.5f) : -1e6f; };
    struct EnvKey {
        Vec3 sun;
        f32 illuminance;
        Vec3 other;
        f32 otherIlluminance;
        u64 atmosphere;
        f32 intensity;
        u32 skyboxVersion;
        Vec4 skybox, skyboxTint; // no padding: hashed
    } key{turned(p.sun), about(p.sun.w), turned(p.other), about(p.other.w), staticKey, about(f.scene->environmentIntensity), f.scene->skyboxVersion(), Vec4{about(p.skybox.x), p.skybox.y, p.skybox.z, p.skybox.w}, Vec4{p.skyboxTint.xyz(), 1.0f}};
    const u64 envKey = hash64(&key, sizeof(key));
    if (!f.settings.ibl || (f.sceneState->environmentValid && f.sceneState->environmentKey == envKey)) return;
    ScopedMarker marker(cmd, "Environment");
    if (!r.brdfReady) {
        cmdBarrier(cmd, TextureBarrier{r.brdfLut, ResourceState::Undefined, ResourceState::ShaderReadWrite});
        const BindGroupEntry entries[] = {textureEntry(0, r.dummyCubeView), samplerEntry(1, r.linearClamp), textureEntry(2, dummyArray),
                                          bufferEntry(3, r.dummyItems), textureEntry(4, textureView(r.brdfLut))};
        // (slot 4 is the output here)
        cmdBindPipeline(cmd, r.brdfPipeline);
        cmdBindGroup(cmd, 0, transientGroup(f, r.iblLayout, entries, "BRDF LUT"));
        cmdPushConstants(cmd, IblPush{128, 0, 0, 0});
        cmdDispatch(cmd, 128 / 8, 128 / 8);
        cmdBarrier(cmd, TextureBarrier{r.brdfLut, ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
        r.brdfReady = true;
    }
    // Capture.
    cmdBarrier(cmd, TextureBarrier{f.sceneState->skyCapture, ResourceState::Undefined, ResourceState::ShaderReadWrite, 0, 1});
    {
        const BindGroupEntry entries[] = {
            bufferEntry(0, params.buffer, params.offset, sizeof(p)), textureEntry(1, textureView(f.sceneState->transmittanceLut)),
            textureEntry(2, textureView(f.sceneState->multiScatteringLut)),     textureEntry(3, textureView(f.sceneState->skyViewLut)),
            textureEntry(4, textureView(r.brdfLut)),                textureEntry(5, f.sceneState->skyCaptureArray),
        };
        // brdfLut is not written here; slot 4 just needs some storage-capable texture.
        const BindGroupEntry fixed[] = {entries[0], entries[1], entries[2], entries[3], textureEntry(4, dummy2D), entries[5],
                                          textureEntry(6, skyboxView)};
        bindSky(r.captureSkyPipeline, transientGroup(f, r.skyLayout, fixed, "Capture sky"));
        cmdPushConstants(cmd, CapturePush{kEnvironmentSize, {}});
        cmdDispatch(cmd, kEnvironmentSize / 8, kEnvironmentSize / 8, 6);
    }
    // Mips of the capture for filtered importance sampling.
    cmdBarrier(cmd, TextureBarrier{f.sceneState->skyCapture, ResourceState::ShaderReadWrite, ResourceState::CopyDest, 0, 1});
    cmdGenerateMips(cmd, f.sceneState->skyCapture, ResourceState::CopyDest);
    // Prefilter each mip; roughness = mip / (count - 1).
    const u32 mips = f.sceneState->environmentMipArrays.size();
    cmdBarrier(cmd, TextureBarrier{f.sceneState->environment, ResourceState::Undefined, ResourceState::ShaderReadWrite});
    cmdBindPipeline(cmd, r.prefilterPipeline);
    for (u32 mip = 0; mip < mips; ++mip) {
        const BindGroupEntry entries[] = {textureEntry(0, f.sceneState->skyCaptureCube), samplerEntry(1, r.linearClamp), textureEntry(2, f.sceneState->environmentMipArrays[mip]),
                                          bufferEntry(3, r.dummyItems), textureEntry(4, dummy2D)};
        cmdBindGroup(cmd, 0, transientGroup(f, r.iblLayout, entries, "Prefilter"));
        const u32 size = mipExtent(kEnvironmentSize, mip);
        cmdPushConstants(cmd, IblPush{size, static_cast<f32>(mip) / static_cast<f32>(max(mips - 1, 1u)), kEnvironmentSize, 64});
        cmdDispatch(cmd, (size + 7) / 8, (size + 7) / 8, 6);
    }
    cmdBarrier(cmd, TextureBarrier{f.sceneState->environment, ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
    // Irradiance.
    {
        const BindGroupEntry entries[] = {textureEntry(0, f.sceneState->skyCaptureCube), samplerEntry(1, r.linearClamp), textureEntry(2, dummyArray),
                                          bufferEntry(3, f.sceneState->irradianceSH), textureEntry(4, dummy2D)};
        cmdBindPipeline(cmd, r.irradiancePipeline);
        cmdBindGroup(cmd, 0, transientGroup(f, r.iblLayout, entries, "Irradiance"));
        cmdPushConstants(cmd, IblPush{0, 0, 0, 0});
        cmdDispatch(cmd, 1);
        cmdBarrier(cmd, BufferBarrier{f.sceneState->irradianceSH, ResourceState::ShaderReadWrite, ResourceState::UniformBuffer});
    }
    f.sceneState->environmentValid = true;
    f.sceneState->environmentKey = envKey;
}

} // namespace nt::render
