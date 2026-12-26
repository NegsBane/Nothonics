#include "FrameContext.h"

#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Projection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/ShadowVolume.h>

namespace nt::render {

using namespace rhi;

// The part, pushed towards the light without end. Its sides are the sides of the part that look away from the light,
// and a plane along the light through each edge where such a side meets one that looks at the light.
ShadowVolume shadowVolume(const Vec3 corners[8], Vec3 towardsLight, f32 margin) {
    ShadowVolume volume;
    for (Vec4& plane : volume.planes) plane = Vec4{0, 0, 0, 1};
    Vec3 middle{};
    for (u32 c = 0; c < 8; ++c) middle += corners[c] / 8.0f;
    u32 count = 0;
    const auto add = [&](Vec3 inward, Vec3 point) {
        if (count < kShadowVolumePlanes) volume.planes[count++] = Vec4{inward, margin - dot(inward, point)};
    };
    // Side `s` of direction `b`: the four corners whose bit b is s.
    bool away[3][2];
    for (u32 b = 0; b < 3; ++b) {
        const u32 u = 1u << ((b + 1) % 3), v = 1u << ((b + 2) % 3);
        for (u32 s = 0; s < 2; ++s) {
            const u32 first = s << b;
            Vec3 normal = cross(corners[first | u] - corners[first], corners[first | v] - corners[first]);
            if (lengthSquared(normal) < 1e-12f) normal = cross(corners[first | u | v] - corners[first | u], corners[first | u | v] - corners[first | v]); // a tip
            normal = normalize(normal);
            if (dot(normal, middle - corners[first]) > 0.0f) normal = -normal; // outwards
            away[b][s] = dot(normal, towardsLight) <= 0.0f;
            if (away[b][s]) add(-normal, corners[first]);
        }
    }
    for (u32 a = 0; a < 3; ++a) {
        const u32 b1 = (a + 1) % 3, b2 = (a + 2) % 3;
        for (u32 c = 0; c < 8; ++c) {
            if (c & (1u << a)) continue;
            if (away[b1][(c >> b1) & 1] == away[b2][(c >> b2) & 1]) continue;
            Vec3 normal = cross(corners[c | (1u << a)] - corners[c], towardsLight);
            if (lengthSquared(normal) < 1e-12f) continue; // the edge points at the light
            normal = normalize(normal);
            if (dot(normal, middle - corners[c]) < 0.0f) normal = -normal;
            add(normal, corners[c]);
        }
    }
    return volume;
}

namespace {

constexpr f32 kShadowCasterMargin = 200.0f;
constexpr u64 kUnusedFrames = 120;

// The shadow maps of a resolution, with room for `layers`.
rhi::Texture* shadowMapsOf(Renderer::Internal& r, u32 size, u32 layers, u64 frame) {
    ShadowMapSet* found = nullptr;
    for (u32 i = 0; i < r.shadowMapSets.size();) {
        ShadowMapSet& set = r.shadowMapSets[i];
        if (set.size != size && set.lastUsed + kUnusedFrames < frame) {
            destroyTexture(r.device, set.texture);
            set = r.shadowMapSets.back();
            r.shadowMapSets.pop();
        } else {
            ++i;
        }
    }
    for (ShadowMapSet& set : r.shadowMapSets) {
        if (set.size == size) found = &set;
    }
    if (!found) {
        r.shadowMapSets.push(ShadowMapSet{});
        found = &r.shadowMapSets.back();
        found->size = size;
    }
    found->lastUsed = frame;
    if (found->layers < layers) {
        if (found->texture) destroyTexture(r.device, found->texture);
        // At least the cascades, then room for one point light at a time.
        found->layers = layers <= kCascadeLayers ? kCascadeLayers : min(kCascadeLayers + roundUp(layers - kCascadeLayers, 6), kMaxShadowLayers);
        found->texture = makeTexture(r.device, TextureType::Texture2DArray, Format::D32Float, size, size, found->layers, 1,
                                     TextureUsage::DepthStencilAttachment | TextureUsage::Sampled, "Shadow maps");
    }
    return found->texture;
}

void setupCascades(FrameContext& f, const Camera& camera) {
    const u32 count = clamp(f.settings.cascades, 1u, gpu::kMaxCascades);
    const f32 nearPlane = camera.nearPlane;
    const f32 farPlane = min(f.settings.cascadeDistance, camera.effectiveFar(f.settings.cascadeDistance));
    const Vec3 sunDir = normalize(f.scene->sun.direction);
    const f32 aspect = static_cast<f32>(f.width) / static_cast<f32>(max(f.height, 1u));
    const bool perspective = camera.projection == Projection::Perspective;
    const f32 halfHeight = perspective ? tan(camera.fovY * 0.5f) : camera.orthoHeight * 0.5f; // perspective: at distance 1
    const f32 halfWidth = halfHeight * aspect;
    f32 previous = nearPlane;
    for (u32 i = 0; i < count; ++i) {
        const f32 t = static_cast<f32>(i + 1) / static_cast<f32>(count);
        const f32 logSplit = nearPlane * pow(farPlane / nearPlane, t);
        const f32 linearSplit = nearPlane + (farPlane - nearPlane) * t;
        const f32 split = 0.75f * logSplit + 0.25f * linearSplit;
        // Bounding sphere of the frustum slice [previous, split].
        Vec3 corners[8];
        for (u32 c = 0; c < 8; ++c) {
            const f32 z = (c & 4) ? split : previous;
            const f32 x = ((c & 1) ? 1.0f : -1.0f) * halfWidth * (perspective ? z : 1.0f);
            const f32 y = ((c & 2) ? 1.0f : -1.0f) * halfHeight * (perspective ? z : 1.0f);
            corners[c] = camera.position + camera.right() * x + camera.up() * y + camera.forward() * z;
        }
        Vec3 center{};
        for (const Vec3& c : corners) center += c;
        center = center / 8.0f;
        f32 radius = 0.0f;
        for (const Vec3& c : corners) radius = max(radius, length(c - center));
        radius = ceil(radius * 16.0f) / 16.0f; // stable size
        // Snap the center to shadow texels in light space (no shimmering when the camera moves).
        const Vec3 up = abs(sunDir.y) > 0.99f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        const Mat4 lightRotation = lookAt(Vec3{}, -sunDir, up);
        const f32 texel = 2.0f * radius / static_cast<f32>(f.settings.shadowMapSize);
        Vec3 lightCenter = (lightRotation * Vec4{center, 1.0f}).xyz();
        lightCenter.x = floor(lightCenter.x / texel) * texel;
        lightCenter.y = floor(lightCenter.y / texel) * texel;
        center = (inverse(lightRotation) * Vec4{lightCenter, 1.0f}).xyz();
        const f32 distance = radius + kShadowCasterMargin;
        const Mat4 lightView = lookAt(center + sunDir * distance, center, up);
        const Mat4 projection = orthographicReversedZ(-radius, radius, -radius, radius, 0.0f, distance + radius);
        const Mat4 m = projection * lightView;
        f.constants.cascades[i] = m;
        f.constants.cascadeSplits[i] = split;
        f.shadowViews.push(m);
        f.shadowLayers.push(i);
        f.shadowFractions.push(1.0f);
        // Who can throw a shadow where this cascade is looked up: a little before its part begins, the one before fades
        // into it; the filter and the offset along the normal reach a few texels to the side.
        const f32 from = i == 0 ? nearPlane : previous * 0.9f;
        for (u32 c = 0; c < 8; ++c) {
            const f32 z = perspective ? ((c & 4) ? split : from) : 1.0f;
            corners[c] = camera.position + camera.right() * (((c & 1) ? 1.02f : -1.02f) * halfWidth * z) + camera.up() * (((c & 2) ? 1.02f : -1.02f) * halfHeight * z) +
                         camera.forward() * ((c & 4) ? split : from);
        }
        const f32 reach = f.settings.shadowSoftness > 0.0f ? max(24.0f, f.settings.shadowSoftness * 16.0f) : f.settings.shadowFilterRadius;
        if (f.settings.shadowVolumes) f.cascadeVolumes[i] = shadowVolume(corners, sunDir, (reach * 1.25f + f.settings.shadowNormalBias + 2.0f) * texel);
        previous = split;
    }
    f.constants.shadow = Vec4{static_cast<f32>(count), f.settings.shadowFilterRadius, f.settings.shadowSoftness, f.settings.shadowNormalBias};
}

// What the camera sees: its place, and the directions to the corners of the picture.
struct Sight {
    Vec3 eye;
    Vec3 corners[4];
    bool cone; // false: parallel rays
};

// Can the picture show anything that is lit through this side of a point light? Rather yes than no.
bool sees(const FrameContext& f, const Sight& sight, const gpu::GpuLight& light, Vec3 axis, Vec3 up) {
    const Vec3 side = cross(axis, up);
    const Vec3 points[5] = {light.position, light.position + (axis + up + side) * light.range, light.position + (axis + up - side) * light.range,
                            light.position + (axis - up + side) * light.range, light.position + (axis - up - side) * light.range};
    for (const Plane& plane : f.view.frustum.planes) {
        bool outside = true;
        for (const Vec3 point : points) outside = outside && plane.signedDistance(point) < 0.0f;
        if (outside) return false;
    }
    if (!sight.cone) return true;
    const Vec3 inward[4] = {axis + up, axis - up, axis + side, axis - side};
    for (const Vec3 normal : inward) {
        bool outside = dot(normal, sight.eye - light.position) < 0.0f;
        for (const Vec3 corner : sight.corners) outside = outside && dot(normal, corner) <= 0.0f;
        if (outside) return false;
    }
    return true;
}

// The part of a layer that a lamp needs, so that a texel of its shadow is about as large as a pixel where it lights.
constexpr f32 kLeastFraction = 0.125f;
f32 fractionFor(const FrameContext& f, const gpu::GpuLight& light, f32 tangent) {
    const bool perspective = f.view.projection(3, 2) != 0.0f;
    const f32 pixelsPerUnit = abs(f.view.projection(1, 1)) * 0.5f * static_cast<f32>(f.height); // at distance 1
    const f32 lit = 0.35f * light.range; // from the lamp to most of what it lights
    const f32 away = perspective ? max(length(light.position - f.view.position), lit) : 1.0f;
    const f32 wanted = 1.5f * lit * tangent * pixelsPerUnit / away;
    f32 fraction = 1.0f;
    while (fraction > kLeastFraction && wanted < 0.75f * fraction * static_cast<f32>(f.settings.shadowMapSize)) fraction *= 0.5f;
    return fraction;
}

void setupLocalShadows(FrameContext& f, const Camera& camera) {
    Scene& scene = *f.scene;
    Sight sight;
    sight.eye = f.view.position;
    sight.cone = camera.projection == Projection::Perspective;
    const f32 halfHeight = tan(camera.fovY * 0.5f), halfWidth = halfHeight * static_cast<f32>(f.width) / static_cast<f32>(max(f.height, 1u));
    for (u32 i = 0; i < 4; ++i) sight.corners[i] = camera.forward() + camera.right() * (i & 1 ? halfWidth : -halfWidth) + camera.up() * (i & 2 ? halfHeight : -halfHeight);
    u32 layer = kCascadeLayers;
    u32 shadowed = 0;
    f.lightShadowLayers.resize(scene.gpuLightCount());
    for (i32& first : f.lightShadowLayers) first = -1;
    // Shadow-casting lights that light something in the picture, nearest first, then the others: reflections and the
    // light that surfaces pass on may still need them.
    const auto rank = [&](u32 index) {
        const gpu::GpuLight& light = scene.gpuLight(index);
        return lengthSquared(light.position - f.view.position) + (overlaps(f.view.frustum, Sphere{light.position, light.range}) ? 0.0f : 1e12f);
    };
    Array<u32> lights;
    for (u32 index : scene.shadowLights()) lights.push(index);
    for (u32 i = 1; i < lights.size(); ++i) {
        for (u32 j = i; j > 0; --j) {
            if (rank(lights[j - 1]) <= rank(lights[j])) break;
            const u32 t = lights[j - 1];
            lights[j - 1] = lights[j];
            lights[j] = t;
        }
    }
    for (u32 index : lights) {
        const gpu::GpuLight& light = scene.gpuLight(index);
        const bool spot = light.type == static_cast<u32>(gpu::LightType::Spot);
        const u32 layers = spot ? 1 : 6;
        if (shadowed >= f.settings.maxShadowedLights || layer + layers > kMaxShadowLayers) continue;
        f.lightShadowLayers[index] = static_cast<i32>(layer);
        if (spot) {
            const f32 outer = acos(clamp(-light.spotOffset / light.spotScale, -1.0f, 1.0f));
            const Vec3 up = abs(light.direction.y) > 0.99f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
            const Mat4 m = perspectiveReversedZ(min(outer * 2.0f + 0.05f, 3.0f), 1.0f, 0.05f, light.range) *
                           lookAt(light.position, light.position + light.direction, up);
            f.shadowViews.push(m);
            f.shadowLayers.push(layer);
            f.shadowFractions.push(overlaps(f.view.frustum, Sphere{light.position, light.range}) ? fractionFor(f, light, tan(min(outer, 1.5f))) : kLeastFraction);
        } else {
            const f32 fraction = fractionFor(f, light, 1.0f);
            const Vec3 axes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            const Vec3 ups[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
            for (u32 face = 0; face < 6; ++face) {
                const Mat4 m = perspectiveReversedZ(1.5708f + 0.02f, 1.0f, 0.05f, light.range) *
                               lookAt(light.position, light.position + axes[face], ups[face]);
                f.shadowViews.push(m);
                f.shadowLayers.push(layer + face);
                f.shadowFractions.push(sees(f, sight, light, axes[face], ups[face]) ? fraction : kLeastFraction);
            }
        }
        layer += layers;
        ++shadowed;
    }
}

} // namespace

void setupShadows(FrameContext& f, const Camera& camera) {
    if (f.settings.shadows != ShadowMode::Off) setupCascades(f, camera);
    setupLocalShadows(f, camera);
    u32 layers = 0;
    for (u32 layer : f.shadowLayers) layers = max(layers, layer + 1);
    if (layers > 0) f.shadowMaps = shadowMapsOf(*f.r, f.settings.shadowMapSize, layers, f.frame);
}

void addShadowMaps(FrameContext& f) {
    if (f.shadowViews.empty()) return;
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    graph.addPass(
        "Shadow culling",
        [&](FrameGraph::Builder& b) {
            b.write(h.args, ResourceState::ShaderReadWrite);
            b.write(h.counts, ResourceState::ShaderReadWrite);
            b.read(h.visibility, ResourceState::ShaderReadWrite);
            b.read(h.hiz, ResourceState::ShaderRead);
        },
        [fp](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            bindCull(fc, ctx, cullPipelineOf(fc));
            for (u32 v = 0; v < fc.shadowViews.size(); ++v) cullDispatch(fc, ctx.commands(), kCullShadow, 2 + v, fc.shadowLayers[v]);
        });
    graph.addPass(
        "Shadow maps",
        [&](FrameGraph::Builder& b) {
            b.read(h.args, ResourceState::IndirectArgument);
            b.read(h.counts, ResourceState::IndirectArgument);
            b.write(h.shadowMaps, ResourceState::DepthWrite);
        },
        [fp](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            for (u32 v = 0; v < fc.shadowViews.size(); ++v) {
                TextureViewDesc layerView;
                layerView.type = TextureType::Texture2D;
                layerView.baseLayer = fc.shadowLayers[v];
                layerView.layerCount = 1;
                TextureView* view = createTextureView(ri.device, fc.shadowMaps, layerView);
                RenderingDesc pass;
                pass.depth.view = view;
                pass.depth.load = LoadOp::Clear;
                cmdBeginRendering(cmd, pass);
                if (fc.shadowFractions[v] < 1.0f) {
                    const u32 across = static_cast<u32>(fc.shadowFractions[v] * static_cast<f32>(fc.settings.shadowMapSize));
                    cmdSetViewport(cmd, 0, 0, static_cast<f32>(across), static_cast<f32>(across));
                    cmdSetScissor(cmd, 0, 0, across, across);
                }
                drawInstances(fc, ctx, DrawPass::Shadow, 2 + v, 1, fc.shadowLayers[v]);
                for (RenderFeature* feature : fc.features) {
                    if (!feature->castsShadows()) continue;
                    FeatureContext context = featureContext(fc, cmd);
                    context.frameGroup = fc.shadowFrameGroup;
                    context.shadowLayer = fc.shadowLayers[v];
                    context.shadowMatrix = &fc.shadowViews[v];
                    feature->shadow(context);
                }
                cmdEndRendering(cmd);
                destroyTextureView(ri.device, view);
            }
        });
}

} // namespace nt::render
