#pragma once

// Shared helpers of the Render tests: a headless device with validation, a standard test scene,
// rendering N frames offscreen and saving the result as a PNG (in the working directory's
// RenderTestOutput folder) for inspection.

#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/Skinning.h>
#include <Nothonics/Test/Golden.h>
#include <Nothonics/Test/Test.h>

namespace rendertest {

using namespace nt;
using namespace nt::render;

struct Gpu {
    rhi::Device* device = nullptr;
    explicit Gpu(rhi::Tier maxTier = rhi::Tier::Desktop) {
        // A crash in a driver or on another thread says where it was.
        static const bool handled = (platform::installCrashHandler({.onCrash = [](const char* report, void*) { consolePrint(ConsoleStream::Output, "%s\n", report); }}), true);
        NT_UNUSED(handled);
        rhi::DeviceDesc desc;
        desc.applicationName = "RenderTests";
        desc.enableValidation = true;
        desc.maxTier = maxTier;
        Result<rhi::Device*> result = rhi::createDevice(desc);
        if (result) device = result.value();
        else test::skipTest(String("no GPU: ") + result.error().message);
    }
    ~Gpu() {
        if (device) rhi::destroyDevice(device);
    }
    explicit operator bool() const { return device != nullptr; }
};

inline Mat4 trs(Vec3 position, f32 scale = 1.0f, Quat rotation = Quat{}) {
    Transform t;
    t.translation = position;
    t.rotation = rotation;
    t.scale = Vec3{scale};
    return t.toMat4();
}

inline geometry::Mesh plane(f32 size, u32 divisions = 1) { return geometry::makePlane({size, size}, divisions, divisions).toMesh(); }
inline geometry::Mesh cube(f32 size) { return geometry::makeCube(Vec3{size}).toMesh(0.6f); }

struct TestScene {
    Scene scene;
    Camera camera;
    MeshId plane = kInvalidMesh, sphere = kInvalidMesh, cube = kInvalidMesh;
    bool build(rhi::Device* device, u32 spheres = 7, bool meshlets = false) {
        Scene::Desc desc;
        desc.meshes.meshlets = meshlets;
        desc.maxInstances = 4096;
        desc.meshes.maxRayTriangles = 65536;
        if (!scene.initialize(device, desc)) return false;
        plane = scene.addMesh(rendertest::plane(40.0f, 4), "Plane");
        sphere = scene.addMesh(geometry::makeUvSphere(0.5f, 48, 24).toMesh(), "Sphere");
        cube = scene.addMesh(rendertest::cube(1.0f), "Cube");
        MaterialDesc ground;
        ground.baseColor = {0.55f, 0.55f, 0.52f, 1};
        ground.roughness = 0.85f;
        scene.addInstance(plane, scene.addMaterial(ground), Mat4::identity());
        for (u32 i = 0; i < spheres; ++i) {
            MaterialDesc m;
            const f32 t = spheres > 1 ? static_cast<f32>(i) / static_cast<f32>(spheres - 1) : 0.0f;
            m.baseColor = i % 2 ? LinearColor{0.9f, 0.6f, 0.2f, 1} : LinearColor{0.7f, 0.1f, 0.1f, 1};
            m.metallic = t > 0.5f ? 1.0f : 0.0f;
            m.roughness = 0.1f + t * 0.8f;
            scene.addInstance(sphere, scene.addMaterial(m), trs({(static_cast<f32>(i) - (spheres - 1) * 0.5f) * 1.3f, 0.5f, 0.0f}));
        }
        MaterialDesc blue;
        blue.baseColor = {0.1f, 0.25f, 0.8f, 1};
        blue.roughness = 0.4f;
        scene.addInstance(cube, scene.addMaterial(blue), trs({-2.5f, 0.75f, -2.5f}, 1.5f, Quat::fromAxisAngle({0, 1, 0}, 0.6f)));
        MaterialDesc emissive;
        emissive.baseColor = {0, 0, 0, 1};
        emissive.emissive = {1.0f, 0.4f, 0.1f, 1};
        emissive.emissiveIntensity = 20000.0f; // nits: visible at a daylight exposure
        scene.addInstance(sphere, scene.addMaterial(emissive), trs({3.0f, 0.3f, -2.0f}, 0.6f));
        scene.sun.direction = normalize(Vec3{-0.5f, 0.6f, 0.4f});
        LightDesc point;
        point.type = gpu::LightType::Point;
        point.position = {2.0f, 1.5f, 1.5f};
        point.color = {1.0f, 0.5f, 0.2f, 1};
        point.intensity = 80.0f;
        point.range = 8.0f;
        point.castShadows = true;
        scene.addLight(point);
        LightDesc spot;
        spot.type = gpu::LightType::Spot;
        spot.position = {-3.0f, 4.0f, 2.0f};
        spot.direction = normalize(Vec3{0.5f, -1.0f, -0.4f});
        spot.color = {0.3f, 0.6f, 1.0f, 1};
        spot.intensity = 600.0f;
        spot.range = 12.0f;
        spot.castShadows = true;
        scene.addLight(spot);
        camera.position = {0.0f, 3.0f, 8.0f};
        camera.lookAt({0.0f, 0.5f, 0.0f});
        return true;
    }
    ~TestScene() { scene.shutdown(); }
};

inline rhi::Texture* makeTarget(rhi::Device* device, u32 width, u32 height) {
    rhi::TextureDesc desc;
    desc.format = rhi::Format::RGBA8Srgb;
    desc.width = width;
    desc.height = height;
    desc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
    desc.debugName = "Test target";
    return rhi::createTexture(device, desc);
}

// Renders `frames` frames into `target`; the target ends in ColorAttachment.
inline void renderFrames(rhi::Device* device, Renderer& renderer, Scene& scene, const Camera& camera, rhi::Texture* target, u32 frames) {
    for (u32 i = 0; i < frames; ++i) {
        rhi::CommandList* cmd = rhi::beginFrame(device);
        if (i == 0) rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        renderer.render(cmd, scene, camera, target, rhi::ResourceState::ColorAttachment, 1.0 / 60.0);
        rhi::endFrame(device);
    }
    rhi::waitIdle(device);
}

// A round bar (radius 0.4, y in [-1, 1]) of many rings, so that its middle belongs to both joints.
inline void makeRoundBar(geometry::Mesh& bar) {
    constexpr u32 kRings = 33, kSides = 48;
    for (u32 ring = 0; ring < kRings; ++ring) {
        const f32 y = static_cast<f32>(ring) / static_cast<f32>(kRings - 1) * 2.0f - 1.0f, w = clamp(y * 0.5f + 0.5f, 0.0f, 1.0f);
        for (u32 k = 0; k < kSides; ++k) {
            const f32 a = static_cast<f32>(k) / static_cast<f32>(kSides) * kTwoPi;
            bar.positions.push(Vec3{cos(a) * 0.4f, y, sin(a) * 0.4f});
            bar.normals.push(Vec3{cos(a), 0.0f, sin(a)});
            bar.tangents.push(Vec4{-sin(a), 0.0f, cos(a), 1.0f});
            bar.joints.push(geometry::JointIndices{{0, 1, 0, 0}});
            bar.weights.push(Vec4{1.0f - w, w, 0.0f, 0.0f});
            if (ring + 1 == kRings) continue;
            const u32 next = (k + 1) % kSides, i = ring * kSides;
            bar.indices.pushAll(i + k, i + k + kSides, i + next, i + next, i + k + kSides, i + next + kSides);
        }
    }
}

// 100 unlit tiles seen from above, each with its own texture of a different size, shape and format. The left
// half of a texture has one primary color, the right half another, and no two neighbors are alike.
struct TextureGrid {
    static constexpr u32 kSide = 10, kCount = kSide * kSide;
    static constexpr f32 kHeight = 50.0f; // well above the rest of the test scene
    TextureId textures[kCount];
    MaterialId materials[kCount];
    u32 colors[kCount][2];

    static Vec3 center(u32 tile) { return {static_cast<f32>(tile % kSide) - 4.5f, kHeight, static_cast<f32>(tile / kSide) - 4.5f}; }

    bool setTexture(Scene& scene, u32 tile, u32 variant) {
        const u32 sizes[] = {1, 33, 64, 100, 256, 300, 512, 700};
        Image image;
        image.width = max(sizes[(tile + variant) % 8], 2u);
        image.height = sizes[(tile * 5 + variant * 3) % 8];
        image.channels = tile % 3 == 0 ? 3 : 4;
        image.pixels.resize(image.width * image.height * image.channels);
        colors[tile][0] = (tile + variant) % 3;
        colors[tile][1] = (tile / kSide + tile + variant + 1) % 3;
        for (u32 y = 0; y < image.height; ++y) {
            for (u32 x = 0; x < image.width; ++x) {
                for (u32 c = 0; c < image.channels; ++c) image.at(x, y)[c] = c == 3 || c == colors[tile][x * 2 / image.width] ? 255 : 0;
            }
        }
        // As an image, and as textures with mips: small ones compressed (encoding takes long in debug builds)
        if (tile % 4 == 0) {
            textures[tile] = scene.addTexture(image, true);
        } else {
            asset::Texture texture;
            asset::buildTexture(image, {.use = asset::TextureUse::Color, .mips = true, .compress = image.width * image.height <= 10000, .quality = asset::BlockQuality::Fast}, texture);
            textures[tile] = scene.addTexture(texture);
        }
        MaterialDesc material;
        material.unlit = true;
        material.baseColorTexture = textures[tile];
        scene.setMaterial(materials[tile], material);
        return textures[tile] != kNoTexture;
    }
    bool build(TestScene& t) {
        const MeshId tile = t.scene.addMesh(rendertest::plane(0.9f), "Tile");
        for (u32 i = 0; i < kCount; ++i) {
            materials[i] = t.scene.addMaterial(MaterialDesc{});
            if (!setTexture(t.scene, i, 0)) return false;
            t.scene.addInstance(tile, materials[i], trs(center(i)));
        }
        t.camera.position = {0.0f, kHeight + 10.0f, 0.5f};
        t.camera.lookAt({0.0f, kHeight, 0.0f});
        return true;
    }
    // Tiles whose halves do not show their colors.
    u32 wrongTiles(const Image& image, const Camera& camera) const {
        const ViewMatrices view = makeViewMatrices(camera, image.width, image.height, 0, false, nullptr);
        u32 wrong = 0;
        for (u32 i = 0; i < kCount; ++i) {
            bool right = true;
            for (u32 half = 0; half < 2; ++half) {
                const Vec3 at = center(i) + Vec3{half ? 0.22f : -0.22f, 0.0f, 0.0f};
                const Vec4 clip = view.viewProjection * Vec4{at, 1.0f};
                const u8* p = image.at(static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * static_cast<f32>(image.width)),
                                       static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * static_cast<f32>(image.height)));
                const u32 c = colors[i][half];
                const bool shown = p[c] > p[(c + 1) % 3] + 60 && p[c] > p[(c + 2) % 3] + 60;
                if (!shown) NT_LOG_WARNING("RenderTests", "Tile %u half %u: color %u,%u,%u instead of channel %u", i, half, p[0], p[1], p[2], c);
                right = right && shown;
            }
            wrong += right ? 0 : 1;
        }
        return wrong;
    }
};

// Four views of two scenes of flat colored tiles seen from above, in one target: the left half shows a tile
// with a camera picture on it (green and blue), the right half also shows the magenta tile of layer 1, and a small
// picture at the bottom shows the other scene (yellow).
struct ViewStage {
    static constexpr u32 kWidth = 640, kHeight = 180;
    static constexpr ViewRect kLeft{0, 0, 320, 180}, kRight{320, 0, 320, 180}, kInset{280, 135, 80, 45};
    Scene scenes[2];
    TextureId screen = kNoTexture;
    Camera onScreen, main;
    ViewId ids[3] = {};
    RenderSettings settings;

    static Camera above(Vec3 at, f32 distance) {
        Camera camera;
        camera.position = at + Vec3{0.0f, distance, 0.01f};
        camera.lookAt(at);
        return camera;
    }
    bool build(rhi::Device* device, Renderer& renderer) {
        Scene::Desc desc;
        desc.maxInstances = 64;
        for (Scene& scene : scenes) {
            if (!scene.initialize(device, desc)) return false;
        }
        auto tile = [](Scene& scene, f32 size, Vec3 at, LinearColor color, TextureId texture) {
            MaterialDesc material;
            material.unlit = true;
            material.baseColor = color;
            material.baseColorTexture = texture;
            return scene.addInstance(scene.addMesh(rendertest::plane(size)), scene.addMaterial(material), trs(at));
        };
        screen = scenes[0].textures().addTarget(300, 150, "Screen"); // no size of a texture array
        if (screen == kNoTexture) return false;
        tile(scenes[0], 1.0f, {0, 0, 0}, {1, 1, 1, 1}, screen);
        const InstanceId hidden = tile(scenes[0], 0.6f, {1.0f, 0, 0}, {1, 0, 1, 1}, kNoTexture);
        scenes[0].setInstanceLayers(hidden, 1u << 1);
        tile(scenes[0], 4.0f, {98, 0, 0}, {0, 1, 0, 1}, kNoTexture);
        tile(scenes[0], 4.0f, {102, 0, 0}, {0, 0, 1, 1}, kNoTexture);
        tile(scenes[1], 4.0f, {0, 0, 0}, {1, 1, 0, 1}, kNoTexture);
        onScreen = above({100, 0, 0}, 1.5f);
        main = above({0, 0, 0}, 2.0f);
        for (ViewId& id : ids) id = renderer.createView();
        settings = renderer.settings;
        settings.autoExposure = settings.bloom = settings.taa = false;
        settings.manualEv100 = 0.0f;
        return true;
    }
    void render(rhi::CommandList* cmd, Renderer& renderer, rhi::Texture* target) {
        RenderView views[4];
        for (RenderView& view : views) {
            view.scene = &scenes[0];
            view.camera = main;
            view.target = target;
            view.settings = &settings;
        }
        views[0].camera = onScreen;
        views[0].target = scenes[0].textures().target(screen);
        views[0].targetState = rhi::ResourceState::ShaderRead;
        views[0].id = ids[0];
        views[1].rect = kLeft;
        views[1].layers = 1;
        views[2].rect = kRight;
        views[2].id = ids[1];
        views[3].scene = &scenes[1];
        views[3].rect = kInset;
        views[3].id = ids[2];
        renderer.render(cmd, views, 1.0 / 60.0);
    }
    // Whether the pixel where `at` is in a view has exactly these primary colors (1 red, 2 green, 4 blue).
    static bool shows(const Image& image, const Camera& camera, ViewRect rect, Vec3 at, u32 channels) {
        const ViewMatrices view = makeViewMatrices(camera, rect.width, rect.height, 0, false, nullptr);
        const Vec4 clip = view.viewProjection * Vec4{at, 1.0f};
        const u32 x = rect.x + static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * static_cast<f32>(rect.width));
        const u32 y = rect.y + static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * static_cast<f32>(rect.height));
        const u8* p = image.at(x, y);
        u32 lowestOn = 255, highestOff = 0;
        for (u32 c = 0; c < 3; ++c) {
            if (channels >> c & 1) lowestOn = min(lowestOn, static_cast<u32>(p[c]));
            else highestOff = max(highestOff, static_cast<u32>(p[c]));
        }
        const bool ok = lowestOn > highestOff + 60;
        if (!ok) NT_LOG_INFO("RenderTests", "Pixel %u,%u is %u,%u,%u (asked for channels %u)", x, y, p[0], p[1], p[2], channels);
        return ok;
    }
    void shutdown() {
        for (Scene& scene : scenes) scene.shutdown();
    }
};

inline void savePng(const Image& image, const char* name) {
    platform::createDirectory("RenderTestOutput");
    String path;
    path.appendFormat("RenderTestOutput/%s.png", name);
    writePng(path.cStr(), image);
}

inline f32 brightness(const Image& image, u32 x, u32 y) {
    const u8* p = image.at(x, y);
    return (p[0] + p[1] + p[2]) / (3.0f * 255.0f);
}

// A stage high above the test scene, with exact colors.
struct Stage {
    static constexpr u32 kWidth = 320, kHeight = 180;
    static constexpr Vec3 kCenter{0.0f, 50.0f, 0.0f};
    Gpu gpu;
    TestScene t;
    Renderer renderer;
    rhi::Texture* target = nullptr;
    Image image;

    explicit Stage(rhi::Tier tier = rhi::Tier::Desktop, bool meshlets = false) : gpu(tier) {
        if (!gpu || !t.build(gpu.device, 0, meshlets) || !renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})) return;
        renderer.settings.autoExposure = renderer.settings.bloom = renderer.settings.taa = false;
        renderer.settings.manualEv100 = 0.0f;
        target = makeTarget(gpu.device, kWidth, kHeight);
    }
    ~Stage() {
        if (target) rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
    }
    explicit operator bool() const { return target != nullptr; }

    MaterialDesc flat(LinearColor color) const {
        MaterialDesc m;
        m.unlit = true;
        m.baseColor = color;
        return m;
    }
    bool draw(Vec3 from, Vec3 at = kCenter, u32 frames = 3) {
        t.camera.position = at + from;
        t.camera.lookAt(at);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, frames);
        return captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image);
    }
    // Which channels are lit where a point is seen: 1 red, 2 green, 4 blue; 0 also outside of the picture.
    u32 channels(Vec3 point) const {
        const ViewMatrices view = makeViewMatrices(t.camera, kWidth, kHeight, 0, false, nullptr);
        const Vec4 clip = view.viewProjection * Vec4{point, 1.0f};
        const f32 x = (clip.x / clip.w * 0.5f + 0.5f) * kWidth, y = (0.5f - clip.y / clip.w * 0.5f) * kHeight;
        if (x < 0.0f || y < 0.0f || x >= kWidth || y >= kHeight) return 0;
        const u8* p = image.at(static_cast<u32>(x), static_cast<u32>(y));
        // The sky is blue to white: what counts is a channel far below the others.
        const u32 most = max(p[0], max(p[1], p[2]));
        return (p[0] + 80 > most ? 1u : 0u) | (p[1] + 80 > most ? 2u : 0u) | (p[2] + 80 > most ? 4u : 0u);
    }
};

// A square that faces +z.
inline geometry::Mesh square(f32 size) {
    geometry::Mesh mesh;
    const f32 h = size * 0.5f;
    mesh.positions.pushAll(Vec3{-h, -h, 0.0f}, Vec3{h, -h, 0.0f}, Vec3{h, h, 0.0f}, Vec3{-h, h, 0.0f});
    mesh.normals.pushAll(Vec3{0, 0, 1}, Vec3{0, 0, 1}, Vec3{0, 0, 1}, Vec3{0, 0, 1});
    mesh.uvs.pushAll(Vec2{0, 1}, Vec2{1, 1}, Vec2{1, 0}, Vec2{0, 0});
    mesh.indices.pushAll(0u, 1u, 2u, 0u, 2u, 3u);
    return mesh;
}

} // namespace rendertest
