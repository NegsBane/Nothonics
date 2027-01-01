// Entities on the screen, on the desktop and on the Web: one stage in flat colors, photographed twice.

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Golden.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using namespace nt::render;

namespace {

constexpr u32 kWidth = 320, kHeight = 200;
constexpr f32 kPixelsPerUnit = 20.0f; // the camera shows 16 x 10 units around the origin

enum Color : u32 { Black, Red, Green, Blue, Yellow, Magenta, Cyan, White, Mixed };

Color colorAt(const Image& image, Vec2 world) {
    const Vec2 p{160.0f + world.x * kPixelsPerUnit, 100.0f - world.y * kPixelsPerUnit};
    const u8* c = image.at(static_cast<u32>(p.x), static_cast<u32>(p.y));
    u32 bits = 0;
    for (u32 k = 0; k < 3; ++k) {
        if (c[k] > 150) bits |= 1u << k;
        else if (c[k] > 60) return Mixed;
    }
    const Color colors[] = {Black, Red, Green, Yellow, Blue, Magenta, Cyan, White};
    return colors[bits];
}

// A bar of two bones, from y = 0 to 3; the animation bends its upper half to the left.
void makeBar(geometry::ModelData& data) {
    geometry::Mesh bar = geometry::makeCube(Vec3{0.8f, 1.5f, 0.8f}).toMesh();
    const geometry::Mesh half = bar;
    bar.append(half, Mat4::translation({0, 1.5f, 0}));
    bar.transform(Mat4::translation({0, 0.75f, 0}));
    // Joints in the wrong order on purpose: the first is the upper bone.
    for (u32 v = 0; v < bar.vertexCount(); ++v) {
        bar.joints.push(geometry::JointIndices{{static_cast<u16>(v < half.vertexCount() ? 1 : 0), 0, 0, 0}});
        bar.weights.push(Vec4{1, 0, 0, 0});
    }
    data.meshes.push(move(bar));
    geometry::MaterialInfo blue;
    blue.baseColor = {0, 0, 0, 1};
    blue.emissive = {0, 0, 1, 1};
    data.materials.push(move(blue));
    geometry::NodeInfo body, lower, upper;
    body.mesh = body.skin = 0;
    lower.children.push(2);
    upper.parent = 1;
    upper.local = Mat4::translation({0, 1.5f, 0});
    data.nodes.push(move(body));
    data.nodes.push(move(lower));
    data.nodes.push(move(upper));
    data.roots.pushAll(0, 1);
    geometry::SkinInfo skin;
    skin.joints.pushAll(2, 1);
    skin.inverseBindMatrices.pushAll(Mat4::translation({0, -1.5f, 0}), Mat4::identity());
    data.skins.push(move(skin));
    geometry::AnimationInfo bend;
    bend.name = String("bend");
    geometry::AnimationChannel channel;
    channel.node = 2;
    channel.path = geometry::AnimationChannel::Path::Rotation;
    channel.times.pushAll(0.0f, 0.5f);
    channel.values.pushAll(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.70710678f, 0.70710678f);
    bend.channels.push(move(channel));
    data.animations.push(move(bend));
}

// A glowing cube in files: Cube.gltf, and Paint.png with its color.
String assetFolder() {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsRenderedTests");
    platform::createDirectory(folder.cStr());
    return folder;
}
// `cooked`: a compressed texture under the image's name, as in a cooked package.
void writePaint(u8 red, u8 green, u8 blue, bool cooked) {
    Image paint;
    paint.width = paint.height = 8;
    for (u32 i = 0; i < 64; ++i) paint.pixels.pushAll(red, green, blue, u8{255});
    const String path = platform::pathJoin(assetFolder(), "Paint.png");
    if (!cooked) {
        writePng(path.cStr(), paint);
        return;
    }
    asset::Texture texture;
    asset::buildTexture(paint, {}, texture);
    Array<u8> file;
    asset::encodeDds(texture, file);
    platform::writeFile(path.cStr(), file.data(), file.size());
}
void writeCube() {
    geometry::ModelData data;
    data.meshes.push(geometry::makeCube(Vec3{1.0f}).toMesh()); // 2 units wide
    geometry::MaterialInfo material;
    material.baseColor = {0, 0, 0, 1};
    material.emissive = {1, 1, 1, 1};
    material.emissiveTexture = 0;
    data.materials.push(move(material));
    geometry::TextureInfo texture;
    texture.uri = String("Paint.png");
    data.textures.push(move(texture));
    Array<u8> file;
    geometry::exportGltf(data, geometry::GltfFormat::Embedded, file);
    platform::writeFile(platform::pathJoin(assetFolder(), "Cube.gltf").cStr(), file.data(), file.size());
}

struct Stage {
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    TextureCapture capture;
    Image images[2];
    Model bar;
    Engine engine; // stops before the model it draws
    MeshId cube = kInvalidMesh;
    Entity parent, hidden, sprite, flying, lamp, second, barRoot, cameraEntity;
    u32 frame = 0;
    f32 flownTo[2] = {};

    static constexpr u32 kFrames[] = {8, 70}; // when the pictures are taken

    MaterialId flat(LinearColor color) {
        MaterialDesc desc;
        desc.baseColor = color;
        desc.unlit = true;
        return engine.scene().addMaterial(desc);
    }
    static LocalTransform at(Vec3 p) { return LocalTransform{Transform::fromTranslation(p)}; }

    bool start() {
        rhi::DeviceDesc desc;
        desc.applicationName = "RuntimeTests";
        desc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(desc);
        if (!created) return false;
        device = created.value();
        return true;
    }

    bool build() {
        rhi::TextureDesc texture;
        texture.format = rhi::Format::RGBA8Srgb;
        texture.width = kWidth;
        texture.height = kHeight;
        texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
        target = rhi::createTexture(device, texture);
        EngineDesc desc;
        desc.renderer.outputFormat = rhi::Format::RGBA8Srgb;
        desc.scene.maxInstances = 1024;
        desc.maxParticles = 4096;
        if (!engine.initialize(device, desc)) return false;
        RenderSettings& s = engine.renderer().settings;
        s.shadows = ShadowMode::Off;
        s.ibl = s.taa = s.bloom = s.autoExposure = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.tonemapper = Tonemapper::None;
        s.manualEv100 = 0.0f;
        engine.scene().ambient = {0, 0, 0, 1};
        ecs::World& world = engine.world();

        SunLight night;
        night.sun.illuminance = 0.0f;
        world.create(LocalTransform{}, move(night));
        CameraView camera;
        camera.lens.projection = Projection::Orthographic;
        camera.lens.orthoHeight = static_cast<f32>(kHeight) / kPixelsPerUnit;
        camera.lens.farPlane = 100.0f;
        camera.layers = 1;
        cameraEntity = world.create(at({0, 0, 20}), CameraView(camera));

        cube = engine.scene().addMesh(geometry::makeCube(Vec3{2.0f}).toMesh());
        parent = world.create(at({-6, 0, 0}));
        const Entity red = world.create(at({0, 3, 0}), MeshRenderer(cube, flat({1, 0, 0, 1})));
        ecs::setParent(world, red, parent);
        hidden = world.create(at({6, 0, 0}), MeshRenderer(cube, flat({1, 1, 0, 1})));
        world.getMut<MeshRenderer>(hidden)->visible = false;
        RigidBody body;
        body.gravityScale = 0.0f;
        body.velocity = {4, 0, 0};
        flying = world.create(at({-6, -3, 0}), MeshRenderer(cube, flat({1, 0, 1, 1})), Collider{physics::Shape::makeBox(Vec3{1.0f}), {}, {}, false}, move(body));

        // Lit by a lamp in front of it
        MaterialDesc white;
        white.roughness = 1.0f;
        world.create(at({3, 3, 0}), MeshRenderer(cube, engine.scene().addMaterial(white)));
        LightSource light;
        light.light.intensity = 60.0f;
        lamp = world.create(at({3, 3, 4}), move(light));

        // A screen that shows what a second camera sees elsewhere, in another layer
        const TextureId screen = engine.scene().textures().addTarget(128, 128);
        MaterialDesc display;
        display.unlit = true;
        display.baseColorTexture = screen;
        world.create(at({6, -3, 0}), MeshRenderer(cube, engine.scene().addMaterial(display)));
        MeshRenderer cyan(cube, flat({0, 1, 1, 1}));
        cyan.layers = 2;
        world.create(at({100, 0, 0}), move(cyan));
        camera.texture = screen;
        camera.lens.orthoHeight = 1.0f;
        camera.layers = 2;
        second = world.create(at({100, 0, 20}), CameraView(camera));

        Image pixel;
        pixel.width = pixel.height = 4;
        pixel.pixels.resize(64);
        for (u32 i = 0; i < 64; ++i) pixel.pixels[i] = i % 4 == 1 || i % 4 == 3 ? 255 : 0; // green
        SpriteRenderer green;
        green.texture = engine.sprites().addTexture(pixel, true);
        green.sprite.size = {1, 1};
        Transform wide = Transform::fromTranslation({6, 3, 0});
        wide.scale = {2, 2, 1};
        sprite = world.create(LocalTransform{wide}, move(green));
        world.create(LocalTransform{}, Camera2DView{});

        geometry::ModelData data;
        makeBar(data);
        ModelSettings settings;
        settings.emissiveIntensity = 1.2f;
        if (!bar.create(data, &engine.scene(), &geometry::noResources, settings)) return false;
        barRoot = bar.spawn(world, Transform::fromTranslation({0, -1, 0}));

        writePaint(255, 255, 0, false);
        writeCube();
        asset::AssetManager& assets = engine.assets();
        if (!assets.mountDirectory(assetFolder())) return false;
        world.create(at({3, -3.5f, 0}), ModelAsset(assets.load<Model>("Cube.gltf")));
        return target != nullptr;
    }

    // One step; true once both pictures are there.
    bool step() {
        const u32 shot = images[0].pixels.empty() ? 0 : 1;
        // The pictures show finished models; the last steps before a picture put them on the screen.
        if (frame == kFrames[shot] - 4 && engine.assets().loadingCount() > 0) {
            engine.assets().update();
            return false;
        }
        if (frame == kFrames[shot]) {
#if !defined(__wasm__)
            rhi::waitIdle(device);
#endif
            if (!capture.poll(images[shot])) return false;
            if (shot == 1) return true;
            change();
        }
        rhi::CommandList* commands = rhi::beginFrame(device);
        if (!commands) return false;
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        engine.update(1.0 / 60.0);
        // Over the picture, in its lower left corner
        engine.ui().foreground().fill({{0, 180}, {40, 200}}, ui::Color::hex(0xFFFF00));
        engine.render(commands, target);
        if (++frame == kFrames[shot]) {
            capture.start(device, commands, target, rhi::ResourceState::ColorAttachment);
            flownTo[shot] = engine.world().get<WorldTransform>(flying)->matrix.translation().x;
        }
        rhi::endFrame(device);
        return false;
    }

    void change() {
        ecs::World& world = engine.world();
        world.destroyRecursive(parent);
        world.getMut<MeshRenderer>(hidden)->visible = true;
        world.destroy(lamp);
        world.getMut<LocalTransform>(sprite)->value.translation.x = -3.0f;
        bar.play(world, barRoot, bar.findAnimation("bend"), false);
        world.destroy(second);
        writePaint(255, 0, 0, true);
        engine.assets().reload("Paint.png");
    }

    void finish() {
        engine.world().destroyRecursive(barRoot);
        engine.update(0.0);
        bar.destroy();
        engine.shutdown();
        if (target) rhi::destroyTexture(device, target);
        rhi::destroyDevice(device);
        device = nullptr;
    }
};

} // namespace

NT_ASYNC_TEST(RuntimeRendered, EntitiesAppearMoveAndGo) {
    static Stage* stage = nullptr;
    if (step == 0) {
        stage = newObject<Stage>(heapAllocator());
        if (!stage->start()) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), stage);
            return true;
        }
        NT_REQUIRE_ASYNC(stage->build());
        return false;
    }
    if (!stage->step()) {
        if (test::hasPatience()) return false;
        NT_EXPECT(!"the pictures did not arrive");
        return true;
    }
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    writePng("RenderTestOutput/entities_before.png", stage->images[0]);
    writePng("RenderTestOutput/entities_after.png", stage->images[1]);
#endif
    const Image &before = stage->images[0], &after = stage->images[1];
    NT_EXPECT_GOLDEN(before, "entities_before");
    NT_EXPECT_GOLDEN(after, "entities_after");
    NT_EXPECT_EQ(colorAt(before, {-6, 3}), Red); // placed by its parent
    NT_EXPECT_EQ(colorAt(after, {-6, 3}), Black);
    NT_EXPECT_EQ(colorAt(before, {6, 0}), Black);
    NT_EXPECT_EQ(colorAt(after, {6, 0}), Yellow);
    NT_EXPECT_EQ(colorAt(before, {3, 3}), White); // by lamplight
    NT_EXPECT_EQ(colorAt(after, {3, 3}), Black);
    NT_EXPECT_EQ(colorAt(before, {6, 3.8f}), Green);
    NT_EXPECT_EQ(colorAt(after, {6, 3.8f}), Black);
    NT_EXPECT_EQ(colorAt(after, {-3, 3.8f}), Green);
    NT_EXPECT_EQ(colorAt(before, {-7, -4.5f}), Yellow); // user interface
    NT_EXPECT_EQ(colorAt(before, {6, -3}), Cyan); // through the second camera
    // The flying body is where its transform says, and has flown.
    NT_EXPECT_EQ(colorAt(before, {stage->flownTo[0], -3}), Magenta);
    NT_EXPECT_EQ(colorAt(after, {stage->flownTo[1], -3}), Magenta);
    NT_EXPECT_NEAR(stage->flownTo[1] - stage->flownTo[0], 4.0f * 62.0f / 60.0f, 0.1f);
    // The cube from a file, painted over between the pictures.
    NT_EXPECT_EQ(colorAt(before, {3, -3.5f}), Yellow);
    NT_EXPECT_EQ(colorAt(after, {3, -3.5f}), Red);
    // The bar stands straight, then bends.
    NT_EXPECT_EQ(colorAt(before, {0, -0.5f}), Blue);
    NT_EXPECT_EQ(colorAt(before, {0, 1.5f}), Blue);
    NT_EXPECT_EQ(colorAt(before, {-1, 0.5f}), Black);
    NT_EXPECT_EQ(colorAt(after, {0, -0.5f}), Blue);
    NT_EXPECT_EQ(colorAt(after, {0, 1.5f}), Black);
    NT_EXPECT_EQ(colorAt(after, {-1, 0.5f}), Blue);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(stage->device), 0u);
    stage->finish();
    deleteObject(heapAllocator(), stage);
    return true;
}

namespace {

// Tiles, sprites, 2D light and an effect.
struct Flat {
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    TextureCapture capture;
    Image image;
    TileMap map{16, 10};
    TileSet set;
    EffectDesc effect;
    Engine engine;
    u32 frame = 0;

    bool build() {
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "RuntimeTests";
        deviceDesc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(deviceDesc);
        if (!created) return false;
        device = created.value();
        rhi::TextureDesc texture;
        texture.format = rhi::Format::RGBA8Srgb;
        texture.width = kWidth;
        texture.height = kHeight;
        texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
        target = rhi::createTexture(device, texture);
        EngineDesc desc;
        desc.renderer.outputFormat = rhi::Format::RGBA8Srgb;
        desc.scene.maxInstances = 64;
        desc.maxParticles = 1024;
        if (!target || !engine.initialize(device, desc)) return false;
        RenderSettings& s = engine.renderer().settings;
        s.shadows = ShadowMode::Off;
        s.ibl = s.taa = s.bloom = s.autoExposure = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.tonemapper = Tonemapper::None;
        s.manualEv100 = 0.0f;
        engine.scene().ambient = {0, 0, 0, 1};
        ecs::World& world = engine.world();
        const auto at = [](Vec3 p) { return LocalTransform{Transform::fromTranslation(p)}; };
        SunLight night;
        night.sun.illuminance = 0.0f;
        world.create(LocalTransform{}, move(night));
        CameraView camera;
        camera.lens.projection = Projection::Orthographic;
        camera.lens.orthoHeight = 10.0f;
        camera.lens.farPlane = 100.0f;
        world.create(at({0, 0, 20}), move(camera));

        // Two pictures: red and green. The lower half of the map is red, but for one tile.
        Image picture;
        picture.width = 8;
        picture.height = 4;
        picture.pixels.resize(8 * 4 * 4);
        for (u32 i = 0; i < 32; ++i) {
            u8* p = &picture.pixels[i * 4];
            p[0] = i % 8 < 4 ? 255 : 0;
            p[1] = i % 8 < 4 ? 0 : 255;
            p[2] = 0;
            p[3] = 255;
        }
        set.texture = engine.sprites().addTexture(picture, true);
        set.tileWidth = set.tileHeight = 4;
        map.fill({0, 5, 16, 5}, tile(0));
        map.set(2, 6, tile(1));
        TileMapRenderer tiles;
        tiles.map = &map;
        tiles.set = &set;
        world.create(at({-8, 5, 0}), move(tiles));
        world.create(LocalTransform{}, Camera2DView{10.0f, {0, 0, 0, 1}});
        LightSource2D light;
        light.light.radius = 20.0f;
        light.light.intensity = 1.6f;
        world.create(at({-4, -2.5f, 0}), move(light));
        world.create(at({0, -2.5f, 0}), LightBlocker2D{{0.5f, 1.0f}});
        SpriteRenderer sign;
        Image white;
        white.width = white.height = 1;
        white.pixels.resize(4);
        for (u8& p : white.pixels) p = 255;
        sign.texture = engine.sprites().addTexture(white, true);
        sign.sprite.size = {1, 1};
        SpriteRenderer dark = sign;
        sign.unlit = true;
        world.create(at({4, -2.0f, 0}), move(sign));
        world.create(at({4, -3.4f, 0}), move(dark));

        EffectEmitter& glow = effect.emitters.emplace();
        glow.bursts.push({0.0f, 40});
        glow.lifetime = {100.0f};
        glow.speed = {0.0f};
        glow.gravity = {};
        glow.size = {2.0f};
        glow.color = {LinearColor{0, 0, 1, 1}};
        glow.intensity = 4.0f;
        world.create(at({-4, 2, 0}), EffectPlayer{&effect});
        return true;
    }

    bool step() {
        constexpr u32 kFrames = 8;
        if (frame == kFrames) {
#if !defined(__wasm__)
            rhi::waitIdle(device);
#endif
            return capture.poll(image);
        }
        rhi::CommandList* commands = rhi::beginFrame(device);
        if (!commands) return false;
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        if (frame == 4) map.set(4, 9, tile(1));
        engine.update(1.0 / 60.0);
        engine.render(commands, target);
        if (++frame == kFrames) capture.start(device, commands, target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(device);
        return false;
    }

    void finish() {
        engine.shutdown();
        if (target) rhi::destroyTexture(device, target);
        if (device) rhi::destroyDevice(device);
    }
};

} // namespace

NT_ASYNC_TEST(RuntimeRendered, TilesLightsAndEffects) {
    static Flat* flat = nullptr;
    if (step == 0) {
        flat = newObject<Flat>(heapAllocator());
        const bool built = flat->build();
        if (!flat->device) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), flat);
            return true;
        }
        NT_REQUIRE_ASYNC(built);
        return false;
    }
    if (!flat->step()) {
        if (test::hasPatience()) return false;
        NT_EXPECT(!"the picture did not arrive");
        return true;
    }
    const Image& image = flat->image;
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    writePng("RenderTestOutput/flat.png", image);
#endif
    NT_EXPECT_GOLDEN(image, "flat");
    NT_EXPECT_EQ(colorAt(image, {-4, -2.4f}), Red);
    NT_EXPECT_EQ(colorAt(image, {-5.5f, -1.5f}), Green);
    NT_EXPECT_EQ(colorAt(image, {-3.5f, -4.5f}), Green); // changed later
    NT_EXPECT_EQ(colorAt(image, {-0.2f, -2.5f}), Red);   // the thing that casts the shadow
    NT_EXPECT_EQ(colorAt(image, {2, -2.5f}), Black);     // its shadow
    NT_EXPECT_EQ(colorAt(image, {4, -2.0f}), White);     // shines by itself
    NT_EXPECT_EQ(colorAt(image, {4, -3.4f}), Black);
    NT_EXPECT_EQ(colorAt(image, {-4, 2}), Blue);         // the effect
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(flat->device), 0u);
    flat->finish();
    deleteObject(heapAllocator(), flat);
    return true;
}

namespace {

// Displays in a dark room, by day in bright light, then for people who cannot tell red from green.
struct Displays {
    static constexpr u32 kPictures = 2;
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    TextureCapture capture;
    Image images[kPictures];
    Engine engine;
    Entity flat, turned, hiddenOne;
    u32 frame = 0;

    bool build() {
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "RuntimeTests";
        deviceDesc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(deviceDesc);
        if (!created) return false;
        device = created.value();
        rhi::TextureDesc texture;
        texture.format = rhi::Format::RGBA8Srgb;
        texture.width = kWidth;
        texture.height = kHeight;
        texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
        target = rhi::createTexture(device, texture);
        EngineDesc desc;
        desc.renderer.outputFormat = rhi::Format::RGBA8Srgb;
        desc.scene.maxInstances = 64;
        desc.maxParticles = 1024;
        if (!target || !engine.initialize(device, desc)) return false;
        RenderSettings& s = engine.renderer().settings;
        s.shadows = ShadowMode::Off;
        s.ibl = s.taa = s.bloom = s.autoExposure = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.tonemapper = Tonemapper::None;
        s.manualEv100 = 8.0f; // the displays do not care
        engine.scene().ambient = {0, 0, 0, 1};
        ecs::World& world = engine.world();
        const auto at = [](Vec3 p) { return LocalTransform{Transform::fromTranslation(p)}; };
        SunLight night;
        night.sun.illuminance = 0.0f;
        world.create(LocalTransform{}, move(night));
        CameraView camera;
        camera.lens.projection = Projection::Orthographic;
        camera.lens.orthoHeight = 10.0f;
        camera.lens.farPlane = 100.0f;
        world.create(at({0, 0, 20}), move(camera));
        MaterialDesc black;
        black.baseColor = {0, 0, 0, 1};
        const MeshId cube = engine.scene().addMesh(geometry::makeCube(Vec3{2.0f}).toMesh());
        world.create(at({-3, 3, 5}), MeshRenderer(cube, engine.scene().addMaterial(black))); // before the first
        UiPanel panel;
        panel.size = {6, 4};
        panel.pixelsPerMeter = 100.0f;
        flat = world.create(at({-4, 2, 0}), UiPanel(panel));
        Transform side = Transform::fromTranslation({4, 2, 0});
        side.rotation = Quat::fromAxisAngle({0, 1, 0}, kPi / 3.0f); // half as wide
        turned = world.create(LocalTransform{side}, UiPanel(panel));
        Transform back = Transform::fromTranslation({0, -3, 0});
        back.rotation = Quat::fromAxisAngle({0, 1, 0}, kPi);
        hiddenOne = world.create(LocalTransform{back}, UiPanel(panel));
        return true;
    }

    bool step() {
        const u32 shot = images[0].pixels.empty() ? 0 : 1;
        if (frame == (shot + 1) * 6) {
#if !defined(__wasm__)
            rhi::waitIdle(device);
#endif
            if (!capture.poll(images[shot])) return false;
            if (shot == 1) return true;
            engine.colorFilter().vision = ColorVision::Deuteranopia;
            engine.colorFilter().simulate = true;
        }
        rhi::CommandList* commands = rhi::beginFrame(device);
        if (!commands) return false;
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        engine.update(1.0 / 60.0);
        const ui::Color red = ui::Color::hex(0xFF0000), green = ui::Color::hex(0x00FF00), blue = ui::Color::hex(0x0000FF);
        const Entity all[] = {flat, turned, hiddenOne};
        for (const Entity entity : all) {
            if (ui::Context* ui = engine.uiOf(entity)) {
                // Left and right halves; the lowest quarter stays clear.
                ui->background().fill({{0, 0}, {300, 300}}, red);
                ui->background().fill({{300, 0}, {600, 300}}, entity == flat ? green : blue);
                ui->background().text({20, 20}, ui::TextStyle{ui->fontFamily(), 60.0f}, "Text", ui::Color::hex(0xFFFFFF));
            }
        }
        engine.render(commands, target);
        if (++frame == (shot + 1) * 6) capture.start(device, commands, target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(device);
        return false;
    }

    void finish() {
        engine.shutdown();
        if (target) rhi::destroyTexture(device, target);
        if (device) rhi::destroyDevice(device);
    }
};

} // namespace

NT_ASYNC_TEST(RuntimeRendered, PanelsInTheWorldAndColorVision) {
    static Displays* stage = nullptr;
    if (step == 0) {
        stage = newObject<Displays>(heapAllocator());
        const bool built = stage->build();
        if (!stage->device) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), stage);
            return true;
        }
        NT_REQUIRE_ASYNC(built);
        return false;
    }
    if (!stage->step()) {
        if (test::hasPatience()) return false;
        NT_EXPECT(!"the pictures did not arrive");
        return true;
    }
    const Image &image = stage->images[0], &seen = stage->images[1];
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    writePng("RenderTestOutput/panels.png", image);
    writePng("RenderTestOutput/panels_deuteranopia.png", seen);
#endif
    // GPUs make smaller versions of a panel in their own ways: small text is a little sharper on some.
    constexpr test::GoldenTolerance kEdges{.changed = 0.012f};
    NT_EXPECT_GOLDEN(image, "panels", kEdges);
    NT_EXPECT_GOLDEN(seen, "panels_deuteranopia", kEdges);
    NT_EXPECT_EQ(colorAt(image, {-6, 2}), Red);
    NT_EXPECT_EQ(colorAt(image, {-1.5f, 2}), Green);
    NT_EXPECT_EQ(colorAt(image, {-3, 3}), Black);  // the box in front
    NT_EXPECT_EQ(colorAt(image, {-6, 0.5f}), Black); // clear
    NT_EXPECT_EQ(colorAt(image, {3, 2}), Red);
    NT_EXPECT_EQ(colorAt(image, {5, 2}), Blue);
    NT_EXPECT_EQ(colorAt(image, {6, 2}), Black);   // it is turned
    NT_EXPECT_EQ(colorAt(image, {1, -2.5f}), Black); // from behind
    // What is pure on the panel is as bright on the screen, in spite of the exposure.
    const u8* pure = image.at(160 - 120, 100 - 40);
    NT_EXPECT(pure[0] > 250 && pure[1] < 6 && pure[2] < 6);
    // Red and green are both yellowish now.
    const u8 *a = seen.at(160 - 120, 100 - 40), *b = seen.at(160 - 30, 100 - 40);
    const Mat3 matrix = simulateColorVision(ColorVision::Deuteranopia);
    const Vec3 expectedA = matrix * Vec3{1, 0, 0}, expectedB = matrix * Vec3{0, 1, 0};
    for (u32 c = 0; c < 3; ++c) {
        NT_EXPECT_NEAR(static_cast<f32>(a[c]), linearToSrgb(saturate(expectedA[c])) * 255.0f, 3.0f);
        NT_EXPECT_NEAR(static_cast<f32>(b[c]), linearToSrgb(saturate(expectedB[c])) * 255.0f, 3.0f);
    }
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(stage->device), 0u);
    stage->finish();
    deleteObject(heapAllocator(), stage);
    return true;
}

namespace {

// A level of files: primitives, materials, a material shader, sprites, terrain and a model, then changed files.
struct Files {
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    TextureCapture capture;
    Image images[2];
    Engine engine;
    u32 frame = 0;
    static constexpr u32 kFrames[] = {12, 40};

    static void write(const char* name, StringView text) { platform::writeFile(platform::pathJoin(assetFolder(), name).cStr(), text.data(), text.size()); }

    static void writeLevel(bool ball) {
        String text(R"({"entities": [
            {"name": "Camera", "position": [0, 0, 20], "components": {"Camera": {"projection": "Orthographic", "orthoHeight": 10, "farPlane": 100}, "Camera2D": {}}},
            {"name": "Night", "components": {"Sun": {"illuminance": 0}}},
            {"name": "Lamp", "position": [0, -2, 8], "components": {"Light": {"intensity": 600, "range": 60}}},
            {"name": "Box", "position": [-6, 3, 0], "components": {"Primitive": {"size": [2, 2, 2], "material": "@Paint.material"}}},
            {"name": "Sign", "position": [0, 3, 0], "components": {"Sprite": {"pixelArt": "@Sign.png", "size": [2, 2]}}},
            {"name": "Model", "position": [3, 3, 0], "components": {"Model": {"model": "@Cube.gltf", "materials": ["@Paint.material"]}}},
            {"name": "Shader", "position": [6, 3, 0], "components": {"Primitive": {"size": [2, 2, 2], "material": "@Stripes.material"}}},
            {"name": "Display", "components": {"Layout": {"layout": "@Display.ui", "scale": 1}}},
            {"name": "Land", "position": [0, -10, 0], "components": {"Terrain": {"terrain": "@Ramp.terrain", "castShadows": false}}})");
        if (ball) text += R"(, {"name": "Ball", "position": [-3, 3, 0], "components": {"Primitive": {"shape": "Sphere", "size": [2, 2, 2], "material": "@Paint.material"}}})";
        text += "]}";
        write("Level.scene", text.view());
    }

    bool build() {
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "RuntimeTests";
        deviceDesc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(deviceDesc);
        if (!created) return false;
        device = created.value();
        rhi::TextureDesc texture;
        texture.format = rhi::Format::RGBA8Srgb;
        texture.width = kWidth;
        texture.height = kHeight;
        texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
        target = rhi::createTexture(device, texture);
        EngineDesc desc;
        desc.renderer.outputFormat = rhi::Format::RGBA8Srgb;
        desc.scene.maxInstances = 64;
        desc.maxParticles = 1024;
        if (!target || !engine.initialize(device, desc)) return false;
        RenderSettings& s = engine.renderer().settings;
        s.shadows = ShadowMode::Off;
        s.ibl = s.taa = s.bloom = s.autoExposure = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.tonemapper = Tonemapper::None;
        s.manualEv100 = 0.0f;
        engine.scene().ambient = {0, 0, 0, 1};

        writePaint(255, 255, 0, false);
        writeCube();
        write("Paint.material", R"({"baseColor": [1, 0, 0], "unlit": true})");
#if NT_PLATFORM_WINDOWS && !NT_BUILD_SHIPPING
        write("Stripes.slang", "#define NT_MATERIAL_SURFACE 1\n#include \"Render/Material.slang\"\nvoid materialPixel(inout Surface s, MaterialInput input) { s.albedo = input.material.custom0.rgb; }\n");
        write("Stripes.shader", R"({"source": "@Stripes.slang", "material": true})");
        write("Stripes.material", R"({"baseColor": [1, 0, 0], "unlit": true, "shader": "@Stripes.shader", "custom": [[0, 1, 1, 0]]})");
#else
        write("Stripes.material", R"({"baseColor": [0, 1, 1], "unlit": true})"); // shaders cannot be compiled here
#endif
        Image sign;
        sign.width = sign.height = 4;
        for (u32 i = 0; i < 16; ++i) sign.pixels.pushAll(u8{0}, u8{255}, u8{0}, u8{255});
        Array<u8> file;
        asset::encodePng(sign, file);
        write("Sign.png", {reinterpret_cast<const char*>(file.data()), file.size()});
        // It rises away from the camera, 1 m for each.
        Array<f32> heights;
        for (u32 z = 0; z < 17; ++z) {
            for (u32 x = 0; x < 17; ++x) heights.push(8.0f - static_cast<f32>(z));
        }
        write("Ramp.r32", {reinterpret_cast<const char*>(heights.data()), heights.size() * sizeof(f32)});
        write("Ramp.terrain", R"({"heights": "@Ramp.r32", "layers": [{"name": "Grass", "color": [0, 1, 0, 1], "roughness": 1}]})");
        write("Display.ui", R"({"images": {"paint": "@Paint.png"}, "root": {"padding": [30, 150, 0, 0], "across": "start", "children": [{"image": "paint", "width": 20, "height": 20}]}})");
        writeLevel(true);
        asset::AssetManager& assets = engine.assets();
        if (!assets.mountDirectory(assetFolder())) return false;
        engine.world().create(LocalTransform{}, SceneAsset{assets.load<SceneData>("Level.scene")});
        return true;
    }

    bool step() {
        const u32 shot = images[0].pixels.empty() ? 0 : 1;
        if (frame == kFrames[shot] - 6 && engine.assets().loadingCount() > 0) {
            engine.assets().update();
            return false;
        }
        if (frame == kFrames[shot]) {
#if !defined(__wasm__)
            rhi::waitIdle(device);
#endif
            if (!capture.poll(images[shot])) return false;
            if (shot == 1) return true;
            write("Paint.material", R"({"baseColor": [1, 0, 1], "unlit": true})");
            engine.assets().reload("Paint.material");
            writeLevel(false);
            engine.assets().reload("Level.scene");
        }
        rhi::CommandList* commands = rhi::beginFrame(device);
        if (!commands) return false;
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        engine.update(1.0 / 60.0);
        engine.render(commands, target);
        if (++frame == kFrames[shot]) capture.start(device, commands, target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(device);
        return false;
    }

    void finish() {
        engine.shutdown();
        if (target) rhi::destroyTexture(device, target);
        if (device) rhi::destroyDevice(device);
    }
};

} // namespace

NT_ASYNC_TEST(RuntimeRendered, LevelsOfFiles) {
    static Files* files = nullptr;
    if (step == 0) {
        files = newObject<Files>(heapAllocator());
        const bool built = files->build();
        if (!files->device) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), files);
            return true;
        }
        NT_REQUIRE_ASYNC(built);
        return false;
    }
    if (!files->step()) {
        if (test::hasPatience()) return false;
        NT_EXPECT(!"the pictures did not arrive");
        return true;
    }
    const Image &before = files->images[0], &after = files->images[1];
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    writePng("RenderTestOutput/files_before.png", before);
    writePng("RenderTestOutput/files_after.png", after);
#endif
    NT_EXPECT_GOLDEN(before, "files_before");
    NT_EXPECT_GOLDEN(after, "files_after");
    NT_EXPECT_EQ(colorAt(before, {-6, 3}), Red);
    NT_EXPECT_EQ(colorAt(before, {-3, 3}), Red);
    NT_EXPECT_EQ(colorAt(before, {-3.9f, 3.9f}), Black); // it is round
    NT_EXPECT_EQ(colorAt(before, {0, 3}), Green);        // the sprite
    NT_EXPECT_EQ(colorAt(before, {3, 3}), Red);          // a model with another material
    NT_EXPECT_EQ(colorAt(before, {6, 3}), Cyan);         // the shader
    NT_EXPECT_EQ(colorAt(before, {0, -3}), Green);       // the terrain
    NT_EXPECT_EQ(colorAt(before, {-6, -3}), Yellow);     // the interface
    // Another color, and no ball
    NT_EXPECT_EQ(colorAt(after, {-6, 3}), Magenta);
    NT_EXPECT_EQ(colorAt(after, {-3, 3}), Black);
    NT_EXPECT_EQ(colorAt(after, {0, 3}), Green);
    NT_EXPECT_EQ(colorAt(after, {3, 3}), Magenta);
    NT_EXPECT_EQ(colorAt(after, {6, 3}), Cyan);
    NT_EXPECT_EQ(colorAt(after, {0, -3}), Green);
    NT_EXPECT_EQ(colorAt(after, {-6, -3}), Yellow);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(files->device), 0u);
    files->finish();
    deleteObject(heapAllocator(), files);
    return true;
}

namespace {

// Land with trees (boxes), grass, a road and a river, from files.
struct Meadow {
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    TextureCapture capture;
    Image image;
    Engine engine;
    Entity camera;
    u32 frame = 0, ready = 0, near = 0, far = 0;

    u32 shown() {
        u32 count = 0;
        for (u32 i = 0; i < engine.scene().instanceHighWater(); ++i) count += engine.scene().instanceAlive(i);
        return count;
    }

    static void write(const char* name, StringView text) { platform::writeFile(platform::pathJoin(assetFolder(), name).cStr(), text.data(), text.size()); }

    bool build() {
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "RuntimeTests";
        deviceDesc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(deviceDesc);
        if (!created) return false;
        device = created.value();
        rhi::TextureDesc texture;
        texture.format = rhi::Format::RGBA8Srgb;
        texture.width = kWidth * 2;
        texture.height = kHeight * 2;
        texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
        target = rhi::createTexture(device, texture);
        EngineDesc desc;
        desc.renderer.outputFormat = rhi::Format::RGBA8Srgb;
        desc.scene.maxInstances = 4096;
        desc.maxParticles = 1024;
        if (!target || !engine.initialize(device, desc)) return false;
        RenderSettings& s = engine.renderer().settings;
        s = qualitySettings(QualityPreset::Low, rhi::deviceInfo(device));
        s.taa = s.bloom = s.autoExposure = false;
        s.renderScale = 1.0f;
        s.manualEv100 = 14.5f;

        geometry::ModelData tree;
        tree.meshes.push(geometry::makeCube(Vec3{0.3f, 1.5f, 0.3f}).toMesh());
        tree.meshes.push(geometry::makeCube(Vec3{1.4f, 1.6f, 1.4f}).toMesh());
        tree.materials.emplace().baseColor = {0.2f, 0.1f, 0.05f, 1};
        tree.materials.emplace().baseColor = {0.05f, 0.25f, 0.05f, 1};
        for (geometry::Submesh& part : tree.meshes[1].submeshes) part.material = 1;
        if (tree.meshes[1].submeshes.empty()) tree.meshes[1].submeshes.push({0, tree.meshes[1].indices.size(), 1});
        for (u32 i = 0; i < 2; ++i) {
            geometry::NodeInfo& node = tree.nodes.emplace();
            node.mesh = static_cast<i32>(i);
            node.parent = static_cast<i32>(i) - 1; // the crown is part of the trunk
            node.local = Mat4::translation({0, i ? 1.8f : 0.75f, 0});
        }
        tree.nodes[0].children.push(1);
        tree.roots.push(0);
        Array<u8> file;
        geometry::exportGltf(tree, geometry::GltfFormat::Embedded, file);
        write("Tree.gltf", {reinterpret_cast<const char*>(file.data()), file.size()});
        write("Tree.collider", R"({"parts": [{"shape": "capsule", "radius": 0.4, "halfHeight": 1, "position": [0, 1.4, 0]}]})");
        write("Asphalt.material", R"({"baseColor": [0.4, 0.05, 0.05], "roughness": 0.9})");
        Array<f32> heights;
        for (u32 z = 0; z < 129; ++z) {
            for (u32 x = 0; x < 129; ++x) heights.push(2.0f * sin(static_cast<f32>(x) * 0.09f) + 0.03f * static_cast<f32>(128 - z));
        }
        write("Meadow.r32", {reinterpret_cast<const char*>(heights.data()), heights.size() * sizeof(f32)});
        write("Meadow.terrain", R"({"heights": "@Meadow.r32", "lowest": -10, "highest": 20,
            "layers": [{"name": "Grass", "color": [0.12, 0.2, 0.05, 1]}, {"name": "Dirt", "color": [0.3, 0.2, 0.12, 1], "strength": 0}],
            "plants": [
                {"name": "Tree", "model": "@Tree.gltf", "collider": "@Tree.collider", "rule": {"density": 0.03, "minSpacing": 4, "layer": 0}, "distance": 60},
                {"name": "Grass", "rule": {"density": 12, "minSpacing": 0.1, "layer": 0}, "grass": {"height": 0.5, "wind": 0}, "distance": 40}
            ],
            "paths": [
                {"kind": "Road", "width": 4, "side": 4, "layer": 1, "material": "@Asphalt.material", "points": [[45, 0, 128], [58, 0, 100], [52, 0, 70], [70, 0, 30]]},
                {"kind": "River", "width": 6, "side": 5, "layer": 1, "points": [[110, 0, 20], [90, 0, 70], [80, 0, 128]]}
            ]})");
        write("Meadow.scene", R"({"entities": [
            {"name": "Sun", "rotation": [-0.45, 0.35, 0.15, 0.8], "components": {"Sun": {"illuminance": 60000}}},
            {"name": "Land", "position": [0, 0, 0], "components": {"Terrain": {"terrain": "@Meadow.terrain", "castShadows": false}}}]})");
        ecs::World& world = engine.world();
        engine.assets().mountDirectory(assetFolder().cStr());
        world.create(LocalTransform{}, SceneAsset{engine.assets().load<SceneData>("Meadow.scene")});
        CameraView view;
        view.lens.farPlane = 500.0f;
        Transform at;
        at.translation = {4, 9, 58};
        at.rotation = Quat::fromAxisAngle({1, 0, 0}, -0.25f);
        camera = world.create(LocalTransform{at}, move(view));
        return true;
    }

    bool step() {
        if (image.width == 0 && ready == 12) {
#if !defined(__wasm__)
            rhi::waitIdle(device);
#endif
            if (!capture.poll(image)) return false;
            near = shown();
            engine.world().getMut<LocalTransform>(camera)->value.translation = {2000, 9, 0};
        }
        rhi::CommandList* commands = rhi::beginFrame(device);
        if (!commands) return false;
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        engine.update(1.0 / 60.0);
        engine.render(commands, target);
        ++frame;
        if (ready > 0 || shown() > 0) ++ready;
        if (ready == 12) capture.start(device, commands, target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(device);
        far = shown();
        return ready == 16;
    }

    void finish() {
        engine.shutdown();
        if (target) rhi::destroyTexture(device, target);
        if (device) rhi::destroyDevice(device);
    }
};

} // namespace

NT_ASYNC_TEST(RuntimeRendered, PlantsRoadsAndRivers) {
    static Meadow* meadow = nullptr;
    if (step == 0) {
        meadow = newObject<Meadow>(heapAllocator());
        const bool built = meadow->build();
        if (!meadow->device) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), meadow);
            return true;
        }
        NT_REQUIRE_ASYNC(built);
        return false;
    }
    if (!meadow->step()) {
        if (test::hasPatience()) return false;
        NT_EXPECT(!"the picture did not arrive");
        return true;
    }
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    writePng("RenderTestOutput/meadow.png", meadow->image);
#endif
    NT_EXPECT_GOLDEN(meadow->image, "meadow");
    // Two parts for each tree, the road and the water; only the last two are left when the camera is far.
    NT_EXPECT(meadow->near > 100 && meadow->near % 2 == 0);
    NT_EXPECT_EQ(meadow->far, 2u);
    // One can run into the trees, near and far, and they belong to the land.
    const physics::World& physics = meadow->engine.physics();
    NT_EXPECT(physics.bodyCount() > 200 && physics.bodyCount() * 2 > meadow->near);
    u32 trees = 0;
    for (i32 z = -64; z < 64; ++z) {
        for (i32 x = -64; x < 64; ++x) {
            physics::RayHit hit;
            if (!physics.raycast({static_cast<f32>(x), 100.0f, static_cast<f32>(z)}, {0, -1, 0}, 200.0f, hit)) continue;
            NT_EXPECT(meadow->engine.world().has<TerrainDetails>(meadow->engine.entityOf(hit.body)));
            trees += hit.position.y > meadow->engine.world().get<TerrainSurface>(meadow->engine.entityOf(hit.body))->field->sample(static_cast<f32>(x), static_cast<f32>(z)) + 1.0f;
        }
    }
    NT_EXPECT(trees > 50);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(meadow->device), 0u);
    meadow->finish();
    deleteObject(heapAllocator(), meadow);
    return true;
}

namespace {

// Somebody who is dressed anew: the mesh at the same address becomes another one, with other parts and other materials.
struct Dressed {
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    TextureCapture capture;
    Image images[2];
    geometry::Mesh worn, reddish, greenish; // the last two differ in their colors only
    animation::Skeleton skeleton;
    Engine engine;
    MaterialId red = 0, green = 0, blue = 0, yellow = 0, white = 0;
    ecs::Entity wearers[2];
    MeshPool::Usage used[2] = {};
    u32 frame = 0;

    static constexpr u32 kFrames[] = {8, 320}; // when the pictures are taken

    // Cubes side by side, each a part of its own
    static void parts(geometry::Mesh& mesh, u32 count, f32 half, Vec4 color = {1, 1, 1, 1}) {
        mesh.clear();
        for (u32 i = 0; i < count; ++i) {
            geometry::Mesh cube = geometry::makeCube(Vec3{half}).toMesh();
            cube.submeshes.clear(), cube.submeshes.push(geometry::Submesh{0, cube.indices.size(), i});
            for (u32 v = 0; v < cube.vertexCount(); ++v) cube.joints.push({}), cube.weights.push(Vec4{1, 0, 0, 0}), cube.colors.push(color);
            mesh.append(cube, Mat4::translation({static_cast<f32>(i) * 2.0f, 0, 0}));
        }
    }
    MaterialId flat(LinearColor color) {
        MaterialDesc desc;
        desc.baseColor = color, desc.unlit = true;
        return engine.scene().addMaterial(desc);
    }
    ecs::Entity show(const geometry::Mesh& mesh, Vec3 at, Span<const MaterialId> materials) {
        SkinnedMeshRenderer shown;
        shown.mesh = &mesh;
        for (const MaterialId one : materials) shown.materials.push(one);
        AnimationPlayer player;
        player.skeleton = &skeleton;
        return engine.world().create(LocalTransform{Transform::fromTranslation(at)}, move(shown), move(player));
    }

    bool build() {
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "RuntimeTests", deviceDesc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(deviceDesc);
        if (!created) return false;
        device = created.value();
        rhi::TextureDesc texture;
        texture.format = rhi::Format::RGBA8Srgb, texture.width = kWidth, texture.height = kHeight;
        texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource | rhi::TextureUsage::Sampled;
        target = rhi::createTexture(device, texture);
        EngineDesc desc;
        desc.renderer.outputFormat = rhi::Format::RGBA8Srgb;
        desc.scene.maxInstances = 64;
        if (!target || !engine.initialize(device, desc)) return false;
        RenderSettings& s = engine.renderer().settings;
        s.shadows = ShadowMode::Off, s.ibl = s.taa = s.bloom = s.autoExposure = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off, s.reflections = ReflectionMode::Off, s.tonemapper = Tonemapper::None, s.manualEv100 = 0.0f;
        engine.scene().ambient = {0, 0, 0, 1};
        SunLight night;
        night.sun.illuminance = 0.0f;
        engine.world().create(LocalTransform{}, move(night));
        CameraView camera;
        camera.lens.projection = Projection::Orthographic, camera.lens.orthoHeight = static_cast<f32>(kHeight) / kPixelsPerUnit, camera.lens.farPlane = 100.0f;
        engine.world().create(LocalTransform{Transform::fromTranslation({0, 0, 20})}, move(camera));

        red = flat({1, 0, 0, 1}), green = flat({0, 1, 0, 1}), blue = flat({0, 0, 1, 1}), yellow = flat({1, 1, 0, 1}), white = flat({1, 1, 1, 1});
        skeleton.addJoint(Name("root"), -1, {});
        skeleton.bindToRest();
        parts(worn, 2, 0.8f);
        const MaterialId first[] = {red, green};
        wearers[0] = show(worn, {-6, 2, 0}, first), wearers[1] = show(worn, {-6, -2, 0}, first);
        parts(reddish, 1, 0.8f, {1, 0, 0, 1}), parts(greenish, 1, 0.8f, {0, 1, 0, 1});
        show(reddish, {3, 0, 0}, {&white, 1}), show(greenish, {5, 0, 0}, {&white, 1});
        return true;
    }

    void dress(u32 round) {
        parts(worn, 2 + round % 3, 0.8f - 0.002f * static_cast<f32>(round % 7));
        const MaterialId all[] = {blue, yellow, red, green};
        for (const ecs::Entity wearer : wearers) {
            SkinnedMeshRenderer& shown = *engine.world().getMut<SkinnedMeshRenderer>(wearer);
            shown.materials.clear();
            for (u32 i = 0; i < 2 + round % 3; ++i) shown.materials.push(all[i]);
            ++shown.revision;
        }
    }

    bool step() {
        const u32 shot = images[0].pixels.empty() ? 0 : 1;
        if (frame == kFrames[shot]) {
#if !defined(__wasm__)
            rhi::waitIdle(device);
#endif
            if (!capture.poll(images[shot])) return false;
            used[shot] = engine.scene().meshes().used();
            if (shot == 1) return true;
        }
        rhi::CommandList* commands = rhi::beginFrame(device);
        if (!commands) return false;
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        // As fast as a slider is dragged and faster; the picture is of the very frame of the last change
        if (shot == 1 && frame + 1 < kFrames[1] - 8) dress(frame);
        if (frame + 1 == kFrames[1]) dress(1);
        engine.update(1.0 / 60.0);
        engine.render(commands, target);
        if (++frame == kFrames[shot]) capture.start(device, commands, target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(device);
        return false;
    }

    void finish() {
        engine.shutdown();
        if (target) rhi::destroyTexture(device, target);
        if (device) rhi::destroyDevice(device);
    }
};

} // namespace

NT_ASYNC_TEST(RuntimeRendered, WhoIsDressedAnewIsDrawnAnew) {
    static Dressed* dressed = nullptr;
    if (step == 0) {
        dressed = newObject<Dressed>(heapAllocator());
        const bool built = dressed->build();
        if (!dressed->device) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), dressed);
            return true;
        }
        NT_REQUIRE_ASYNC(built);
        return false;
    }
    if (!dressed->step()) {
        if (test::hasPatience()) return false;
        NT_EXPECT(!"the pictures did not arrive");
        return true;
    }
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    writePng("RenderTestOutput/dressed_before.png", dressed->images[0]);
    writePng("RenderTestOutput/dressed_after.png", dressed->images[1]);
#endif
    const Image &before = dressed->images[0], &after = dressed->images[1];
    for (f32 y = -2.0f; y < 3.0f; y += 4.0f) {
        NT_EXPECT(colorAt(before, {-6, y}) == Red && colorAt(before, {-4, y}) == Green && colorAt(before, {-2, y}) == Black);
        NT_EXPECT(colorAt(after, {-6, y}) == Blue && colorAt(after, {-4, y}) == Yellow && colorAt(after, {-2, y}) == Red); // three parts now
    }
    // Two of one shape, painted differently, are not taken for one
    NT_EXPECT(colorAt(before, {3, 0}) == Red && colorAt(before, {5, 0}) == Green);
    // Three hundred changes leave nothing behind, but for the few whose frames are being drawn: 96 vertices of a rest pose and two copies
    NT_EXPECT(dressed->used[1].vertices <= dressed->used[0].vertices + 3 * 4 * 24 * 4 && dressed->used[1].meshes <= dressed->used[0].meshes + 3 * 4 * 4);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(dressed->device), 0u);
    dressed->finish();
    deleteObject(heapAllocator(), dressed);
    return true;
}
