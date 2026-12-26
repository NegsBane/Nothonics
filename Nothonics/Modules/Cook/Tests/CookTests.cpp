#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Cook/Cook.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Navigation/NavMeshFile.h>
#include <Nothonics/Physics/ShapeFile.h>
#include <Nothonics/RHI/ShaderFile.h>
#include <Nothonics/Terrain/TerrainFile.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::asset;
using namespace nt::cook;

namespace {

String makeTestDirectory(const char* name) {
    String temp;
    platform::knownFolderPath(platform::KnownFolder::Temp, temp);
    const String directory = platform::pathJoin(platform::pathJoin(temp, "NothonicsCookTests"), name);
    platform::deleteDirectory(directory.cStr(), true);
    platform::createDirectory(directory.cStr(), true);
    return directory;
}

void write(const String& directory, const char* name, const void* data, usize size) {
    const String path = platform::pathJoin(directory, name);
    platform::createDirectory(String(platform::pathParent(path)).cStr());
    platform::writeFile(path.cStr(), data, size);
}

void writePicture(const String& directory, const char* name, u8 shade) {
    Image image;
    image.width = image.height = 16;
    for (u32 i = 0; i < 256; ++i) image.pixels.pushAll(shade, static_cast<u8>(i), u8{128}, u8{255});
    Array<u8> file;
    encodePng(image, file);
    write(directory, name, file.data(), file.size());
}

// A cube whose material uses A.png as color, B.png for normals and C.png for roughness.
void writeModel(const String& directory, const char* name) {
    geometry::ModelData data;
    data.meshes.push(geometry::makeCube(Vec3{1.0f}).toMesh());
    const char* const uris[] = {"A.png", "B.png", "C.png"};
    for (const char* uri : uris) {
        geometry::TextureInfo texture;
        texture.uri = String(uri);
        data.textures.push(move(texture));
    }
    geometry::MaterialInfo material;
    material.baseColorTexture = 0;
    material.normalTexture = 1;
    material.metallicRoughnessTexture = 2;
    data.materials.push(move(material));
    Array<u8> file;
    geometry::exportGltf(data, geometry::GltfFormat::Embedded, file);
    write(directory, name, file.data(), file.size());
}

bool readTexture(const Package& package, const char* name, Texture& out) {
    Array<u8> data;
    return package.read(package.find(assetId(name)), data) && decodeTexture(data.span(), out);
}

} // namespace

NT_TEST(Cook, ConvertsAndPacks) {
    const String root = makeTestDirectory("Converts");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(settings.source, "Game.ntpak"); // inside the folder, and yet not packed into itself
    settings.cache = platform::pathJoin(settings.source, "Cache");
    writePicture(settings.source, "Models/A.png", 1);
    writePicture(settings.source, "Models/B.png", 2);
    writePicture(settings.source, "Models/C.png", 3);
    writeModel(settings.source, "Models/Cube.gltf");
    writePicture(settings.source, "Wall_N.png", 4);
    writePicture(settings.source, "Wall_mask.png", 5);
    write(settings.source, "Levels/One.txt", "level", 5);
    write(settings.source, ".hidden/File.txt", "no", 2);

    CookReport report;
    const bool cooked = cookAssets(settings, report);
    for (const String& problem : report.problems) NT_LOG_ERROR("CookTests", "%s", problem.cStr());
    NT_REQUIRE(cooked);
    NT_EXPECT(report.files == 7 && report.converted == 6 && report.cached == 0);
    Package package;
    NT_REQUIRE(package.open(settings.package.cStr()));
    NT_EXPECT_EQ(package.count(), 7u);
    Texture t;
    NT_EXPECT(readTexture(package, "Models/A.png", t) && t.format == TextureFormat::BC7 && t.srgb && t.mips == 5);
    NT_EXPECT(readTexture(package, "Models/B.png", t) && t.format == TextureFormat::BC5); // the model says so
    NT_EXPECT(readTexture(package, "Models/C.png", t) && t.format == TextureFormat::BC7 && !t.srgb);
    NT_EXPECT(readTexture(package, "Wall_N.png", t) && t.format == TextureFormat::BC5); // the name says so
    NT_EXPECT(readTexture(package, "Wall_mask.png", t) && !t.srgb);
    package.close();

    // Again: nothing to do. After a change: only that file.
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT(report.files == 7 && report.cached == 6);
    writePicture(settings.source, "Models/C.png", 33);
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT_EQ(report.cached, 5u); // (of a model, only the geometry is built in)

    // The game loads it under the same name.
    AssetManager assets;
    registerLoaders(assets);
    NT_REQUIRE(assets.mountPackage(settings.package));
    const AssetHandle<Image> image = assets.load<Image>("Models/A.png");
    NT_REQUIRE(assets.finishLoading());
    NT_REQUIRE(image.ready());
    NT_EXPECT(image.get()->width == 16 && abs(static_cast<i32>(image.get()->at(0, 8)[1]) - 128) < 4);
    assets.shutdown();

    settings.target = CookTarget::Web;
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT_EQ(report.converted, 1u); // the model
    NT_REQUIRE(package.open(settings.package.cStr()));
    Array<u8> data;
    NT_EXPECT(package.read(package.find(assetId("Models/A.png")), data) && imageFormat(data.span()) == ImageFormat::Png);
}

// Large levels go into files of their own; images made of such textures are complete again.
NT_TEST(Cook, StreamedTextures) {
    const String root = makeTestDirectory("Streamed");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    settings.cache = platform::pathJoin(root, "Cache");
    settings.streamedTextureSize = 4;
    writePicture(settings.source, "Walls/A.png", 1); // 16 x 16
    CookReport report;
    for (u32 run = 0; run < 2; ++run) { // the second from the cache
        NT_REQUIRE(cookAssets(settings, report));
        NT_EXPECT(report.files == 1 && report.cached == run);
        Package package;
        NT_REQUIRE(package.open(settings.package.cStr()));
        NT_EXPECT_EQ(package.count(), 3u);
        Texture t;
        NT_REQUIRE(readTexture(package, "Walls/A.png", t));
        NT_EXPECT(t.width == 4 && t.height == 4 && t.mips == 3 && t.streamedMips == 2 && t.fullWidth == 16);
        NT_EXPECT_EQ(package.size(package.find(assetId("Walls/A.png.mip0"))), 256u);
        NT_EXPECT_EQ(package.size(package.find(assetId("Walls/A.png.mip1"))), 64u);
    }
    AssetManager assets;
    registerLoaders(assets);
    NT_REQUIRE(assets.mountPackage(settings.package));
    const AssetHandle<Image> image = assets.load<Image>("Walls/A.png");
    NT_REQUIRE(assets.finishLoading() && image.ready());
    NT_EXPECT_EQ(image.get()->width, 16u);
}

// For the Web: textures for phones, whole, and a package in parts.
NT_TEST(Cook, ForPhonesAndInParts) {
    const String root = makeTestDirectory("Phones");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    settings.cache = platform::pathJoin(root, "Cache");
    settings.target = CookTarget::Web;
    settings.streamedTextureSize = 4;
    settings.partSize = 512;
    writePicture(settings.source, "A.png", 1);
    writePicture(settings.source, "A_n.png", 2);
    CookReport report;
    const CookTextures kinds[] = {CookTextures::ASTC, CookTextures::ETC2, CookTextures::BC};
    const TextureFormat colors[] = {TextureFormat::ASTC4x4, TextureFormat::ETC2, TextureFormat::BC7}, normals[] = {TextureFormat::EACRG, TextureFormat::EACRG, TextureFormat::BC5};
    for (u32 i = 0; i < 3; ++i) {
        settings.textures = kinds[i];
        NT_REQUIRE(cookAssets(settings, report));
        NT_EXPECT(report.converted == 2 && report.cached == 0);
        AssetManager assets;
        registerLoaders(assets);
        NT_REQUIRE(assets.mountPackage(settings.package));
        const AssetHandle<Blob> color = assets.load<Blob>("A.png"), normal = assets.load<Blob>("A_n.png");
        NT_REQUIRE(assets.finishLoading() && color.ready() && normal.ready());
        Texture c, n;
        NT_REQUIRE(decodeTexture(color.get()->data.span(), c) && decodeTexture(normal.get()->data.span(), n));
        NT_EXPECT(c.format == colors[i] && n.format == normals[i]);
        NT_EXPECT(c.width == 16 && c.streamedMips == 0);
    }
}

NT_TEST(Cook, Sounds) {
    const String root = makeTestDirectory("Sounds");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    Array<i16> samples;
    for (u32 i = 0; i < 20000; ++i) samples.push(static_cast<i16>((i % 200) * 100));
    Array<u8> wav;
    audio::encodeWav(samples, 1, 44100, wav);
    write(settings.source, "Hum.wav", wav.data(), wav.size());
    CookReport report;
    const CookTarget targets[] = {CookTarget::Windows, CookTarget::Web};
    for (const CookTarget target : targets) {
        settings.target = target;
        NT_REQUIRE(cookAssets(settings, report));
        NT_EXPECT_EQ(report.converted, 1u);
        NT_EXPECT(report.packageBytes < wav.size() / 3);
        AssetManager assets;
        audio::registerLoaders(assets);
        NT_REQUIRE(assets.mountPackage(settings.package));
        const AssetHandle<audio::Sound> sound = assets.load<audio::Sound>("Hum.wav");
        NT_REQUIRE(assets.finishLoading() && sound.ready());
        NT_EXPECT(sound.get()->info().frames == 20000 && sound.get()->info().sampleRate == 44100);
        assets.shutdown();
    }
    // The loop survives
    audio::Sound back;
    Array<u8> file;
    NT_EXPECT(audio::compressSound(audio::Sound::fromSamples(Span<const i16>(samples.data(), samples.size()), 1, 44100).withLoop(100, 9000), file));
    NT_EXPECT(audio::Sound::load(file, back) && back.info().loopStart == 100 && back.info().loopEnd == 9000);
    write(settings.source, "Broken.wav", "RIFF", 4);
    NT_EXPECT(!cookAssets(settings, report) && report.problems.size() == 1);
}

NT_TEST(Cook, HeadData) {
    const String root = makeTestDirectory("Head");
    const char* names[] = {"H0e000a.wav", "H0e090a.wav", "H0e180a.wav", "H90e000a.wav", "H-40e000a.wav"};
    for (u32 n = 0; n < 5; ++n) {
        Array<i16> samples;
        for (u32 i = 0; i < 128; ++i) samples.push(i == (n == 1 ? 50u : 20u) ? i16{8000} : i16{0}), samples.push(i == 20 ? i16{16000} : i16{0});
        Array<u8> wav;
        audio::encodeWav(samples, 2, 44100, wav);
        write(platform::pathJoin(root, "elev"), names[n], wav.data(), wav.size());
    }
    Array<u8> file;
    String problem;
    audio::HeadData head;
    NT_REQUIRE(cookHeadData(root.cStr(), file, problem));
    NT_REQUIRE(audio::HeadData::load(file, head));
    const u32 middle = audio::HeadData::kElevations / 2 * audio::HeadData::kAzimuths, quarter = audio::HeadData::kAzimuths / 4;
    NT_EXPECT_NEAR(head.delays[(middle + quarter) * 2], 30.0f, 0.2f);
    NT_EXPECT_NEAR(head.delays[(middle + 3 * quarter) * 2 + 1], 30.0f, 0.2f); // mirrored
    write(root, "Nameless.wav", "RIFF", 4);
    NT_EXPECT(!cookHeadData(root.cStr(), file, problem) && problem.view().startsWith("Nameless.wav"));
    NT_EXPECT(!cookHeadData("no such folder", file, problem) && !problem.empty());
}

namespace {

void writeText(const String& directory, const char* name, StringView text) { write(directory, name, text.data(), text.size()); }

const CookedAsset* findAsset(const CookReport& report, StringView path) {
    for (const CookedAsset& asset : report.assets) {
        if (asset.path == path) return &asset;
    }
    return nullptr;
}

bool noFiles(StringView, Array<u8>&) { return false; }

} // namespace

// Everything that is made from other files: the package has the results, not the sources.
NT_TEST(Cook, MadeFromOthers) {
    const String root = makeTestDirectory("Made");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    settings.cache = platform::pathJoin(root, "Cache");
    geometry::ModelData model;
    model.meshes.push(geometry::makeUvSphere(1.0f, 32, 16).toMesh());
    geometry::NodeInfo& node = model.nodes.emplace();
    node.name = "Ball";
    node.mesh = 0;
    model.roots.push(0);
    geometry::AnimationInfo& animation = model.animations.emplace();
    animation.name = "Up";
    geometry::AnimationChannel& channel = animation.channels.emplace();
    channel.node = 0;
    channel.path = geometry::AnimationChannel::Path::Translation;
    channel.times.pushAll(0.0f, 1.0f);
    channel.values.pushAll(0.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f);
    Array<u8> file;
    geometry::exportGltf(model, geometry::GltfFormat::Embedded, file);
    write(settings.source, "_Source/Ball.gltf", file.data(), file.size());
    writeText(settings.source, "Ball.collider", R"({"model": "@_Source/Ball.gltf", "shape": "hull"})");
    writeText(settings.source, "Ball.skeleton", R"({"model": "@_Source/Ball.gltf"})");
    writeText(settings.source, "Up.clip", R"({"model": "@_Source/Ball.gltf", "animation": "Up"})");
    writeText(settings.source, "Ball.navmesh", R"({"model": "@_Source/Ball.gltf"})");
    writePicture(settings.source, "_Source/Heights.png", 9);
    writeText(settings.source, "Land.terrain", R"({"heights": "@_Source/Heights.png", "lowest": 0, "highest": 50, "layers": [{"normalTexture": "@Bumps.png"}]})");
    writePicture(settings.source, "Bumps.png", 7);
    writePicture(settings.source, "Icon.png", 8);
    writePicture(settings.source, "Smoke.png", 6);
    writeText(settings.source, "Puff.effect", R"({"emitters": [{"name": "Puff", "texture": "@Smoke.png"}]})");
    writeText(settings.source, "Intro.cutscene", R"({"editScene": "Level.scene", "actors": [{"name": "Door", "position": [[0, [0, 0, 0]]]}], "events": [{"time": 1, "name": "open"}]})");
    writeText(settings.source, "Wall.material", R"({ "normalTexture": "@Bumps.png",   "roughness": 0.5 })");
    writeText(settings.source, "Box.prefab", R"({"entities": [{"components": {"Primitive": {"material": "@Wall.material"}}}]})");
    writeText(settings.source, "Level.scene", R"({"entities": [{"prefab": "@Box.prefab"}, {"components": {"Sprite": {"image": "@Icon.png"}}}]})");
#if NT_PLATFORM_WINDOWS
    writeText(settings.source, "Common.slang", "static const uint kTimes = 2;\n");
    writeText(settings.source, "Twice.slang", "#include \"Common.slang\"\n[[vk::binding(0, 0)]] RWStructuredBuffer<uint> values;\n[shader(\"compute\")] [numthreads(1, 1, 1)] void twice(uint3 id : SV_DispatchThreadID) { values[id.x] *= kTimes; }\n");
    writeText(settings.source, "Twice.shader", R"({"source": "@Twice.slang", "entries": [{"name": "twice", "stage": "compute"}]})");
    constexpr u32 kShaders = 1;
#else
    constexpr u32 kShaders = 0;
#endif

    CookReport report;
    const bool cooked = cookAssets(settings, report);
    for (const String& problem : report.problems) NT_LOG_ERROR("CookTests", "%s", problem.cStr());
    NT_REQUIRE(cooked);
    NT_EXPECT_EQ(report.files, 13u + kShaders);
    NT_EXPECT_EQ(report.converted, 11u + kShaders); // not the pictures of a sprite and of particles
    Package package;
    NT_REQUIRE(package.open(settings.package.cStr()));
    NT_EXPECT_EQ(package.count(), report.files);
    const auto readFrom = [&](const char* name) {
        Array<u8> data;
        package.read(package.find(assetId(name)), data);
        return data;
    };
    physics::ShapeData shape;
    animation::Skeleton skeleton;
    animation::CompressedClip clip;
    terrain::TerrainData land;
    navigation::NavMesh paths;
    const Array<u8> collider = readFrom("Ball.collider"), bones = readFrom("Ball.skeleton"), up = readFrom("Up.clip"), field = readFrom("Land.terrain"), mesh = readFrom("Ball.navmesh");
    NT_EXPECT(!isAssetText(collider.span()) && physics::loadShape(collider.span(), noFiles, shape));
    NT_EXPECT(!isAssetText(bones.span()) && animation::loadSkeleton(bones.span(), noFiles, skeleton));
    NT_EXPECT(!isAssetText(up.span()) && animation::loadClip(up.span(), noFiles, clip) && abs(clip.duration - 1.0f) < 0.01f);
    NT_EXPECT(!isAssetText(field.span()) && terrain::loadTerrain(field.span(), noFiles, land) && land.field.columns() == 16);
    const CookedAsset* const ground = findAsset(report, "Land.terrain");
    NT_EXPECT(ground && ground->uses.size() == 2 && land.layers.size() == 1 && land.layers[0].normalTexture == "@Bumps.png");
    NT_EXPECT(!isAssetText(mesh.span()) && navigation::loadNavMesh(mesh.span(), noFiles, paths));
    Texture t;
    NT_EXPECT(readTexture(package, "Bumps.png", t) && t.format == TextureFormat::BC5); // the material says so
    NT_EXPECT(imageFormat(readFrom("Icon.png").span()) == ImageFormat::Png && imageFormat(readFrom("Smoke.png").span()) == ImageFormat::Png);
    NT_EXPECT(readFrom("Puff.effect").size() == StringView(R"({"emitters":[{"name":"Puff","texture":"@Smoke.png"}]})").size());
    NT_EXPECT_EQ(readFrom("Wall.material").size(), StringView(R"({"normalTexture":"@Bumps.png","roughness":0.5})").size());
    const CookedAsset* const intro = findAsset(report, "Intro.cutscene");
    NT_EXPECT(intro && intro->packed && intro->kind == CookedKind::Scene && !readFrom("Intro.cutscene").empty());
    const CookedAsset* const level = findAsset(report, "Level.scene");
    const CookedAsset* const source = findAsset(report, "_Source/Ball.gltf");
    NT_REQUIRE(level && source);
    NT_EXPECT(level->uses.size() == 2 && level->usedBy == 0 && level->packed && level->kind == CookedKind::Scene);
    NT_EXPECT(source->usedBy == 4 && !source->packed);

    // What a change makes necessary: all that was made from it, and nothing else.
    package.close(); // (an open one cannot be replaced)
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT_EQ(report.cached, report.converted);
    writePicture(settings.source, "_Source/Heights.png", 10);
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT_EQ(report.cached + 1, report.converted);
    model.nodes[0].name = "Bowl";
    geometry::exportGltf(model, geometry::GltfFormat::Embedded, file);
    write(settings.source, "_Source/Ball.gltf", file.data(), file.size());
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT_EQ(report.cached + 4, report.converted);
#if NT_PLATFORM_WINDOWS
    NT_REQUIRE(package.open(settings.package.cStr()));
    const Array<u8> code = readFrom("Twice.shader");
    package.close();
    rhi::ShaderLibrary shaders;
    NT_REQUIRE(rhi::loadShaders(code.span(), shaders) && shaders.find("twice"));
    NT_EXPECT(!shaders.find("twice")->spirv.empty() && shaders.find("twice")->wgsl.empty());
    writeText(settings.source, "Common.slang", "static const uint kTimes = 3;\n");
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT_EQ(report.cached + 1, report.converted);
    settings.target = CookTarget::Web;
    NT_REQUIRE(cookAssets(settings, report));
    NT_REQUIRE(package.open(settings.package.cStr()));
    const Array<u8> web = readFrom("Twice.shader");
    NT_REQUIRE(rhi::loadShaders(web.span(), shaders) && shaders.find("twice"));
    NT_EXPECT(shaders.find("twice")->spirv.empty() && !shaders.find("twice")->wgsl.empty());
#endif
}

NT_TEST(Cook, Models) {
    const String root = makeTestDirectory("Models");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    // An .obj with its .mtl, and a model with a picture inside
    writeText(settings.source, "Tri.obj", "mtllib Tri.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl Red\nf 1 2 3\n");
    writeText(settings.source, "Tri.mtl", "newmtl Red\nKd 1 0 0\n");
    geometry::ModelData model;
    model.meshes.push(geometry::makeUvSphere(1.0f, 64, 32).toMesh());
    Image image;
    image.width = image.height = 16;
    for (u32 i = 0; i < 256; ++i) image.pixels.pushAll(u8{128}, u8{128}, u8{255}, u8{255});
    geometry::TextureInfo& texture = model.textures.emplace();
    encodePng(image, texture.data);
    texture.mimeType = "image/png";
    model.materials.emplace().normalTexture = 0;
    Array<u8> file;
    geometry::exportGltf(model, geometry::GltfFormat::Binary, file);
    write(settings.source, "Ball.glb", file.data(), file.size());
    // One made in the editor, with a material in a file
    writeText(settings.source, "Leaf.model", R"({"materials": [{"file": "@Green.material"}], "points": [0,0,0, 1,0,0, 0,1,0], "faces": [3], "corners": [0,1,2]})");
    writeText(settings.source, "Green.material", R"({"baseColor": [0, 1, 0]})");
    CookReport report;
    NT_REQUIRE(cookAssets(settings, report));
    NT_EXPECT(report.files == 4 && report.converted >= 3); // not the .mtl
    Package package;
    NT_REQUIRE(package.open(settings.package.cStr()));
    Array<u8> data;
    geometry::ModelData back;
    NT_REQUIRE(package.read(package.find(assetId("Ball.glb")), data) && geometry::isModelFile(data.span()));
    NT_REQUIRE(geometry::readModel("Ball.glb", data.span(), noFiles, back));
    NT_EXPECT(back.meshes.size() == 1 && back.meshes[0].indices.size() == model.meshes[0].indices.size() && !back.lods.empty());
    Texture t;
    NT_EXPECT(back.textures.size() == 1 && decodeTexture(back.textures[0].data.span(), t) && t.format == TextureFormat::BC5 && t.mips == 5);
    NT_REQUIRE(package.read(package.find(assetId("Tri.obj")), data) && geometry::readModel("Tri.obj", data.span(), noFiles, back));
    NT_EXPECT(back.materials.size() == 1 && back.materials[0].baseColor.g == 0.0f);
    NT_REQUIRE(package.read(package.find(assetId("Leaf.model")), data) && geometry::isModelFile(data.span()) && geometry::readModel("Leaf.model", data.span(), noFiles, back));
    NT_EXPECT(back.materials.size() == 1 && back.materials[0].file == "Green.material");
    platform::deleteFile(platform::pathJoin(settings.source, "Green.material").cStr());
    CookReport missing;
    NT_EXPECT(!cookAssets(settings, missing) && missing.problems.size() == 1);
}

NT_TEST(Cook, FindsWrongReferences) {
    const String root = makeTestDirectory("References");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    CookReport report;
    const auto problems = [&](StringView expected) {
        const bool ok = cookAssets(settings, report);
        for (const String& problem : report.problems) {
            if (problem == expected) return !ok;
            NT_LOG_INFO("CookTests", "%s", problem.cStr());
        }
        return false;
    };
    writeText(settings.source, "A.prefab", R"({"entities": [{"prefab": "@B.prefab"}]})");
    NT_EXPECT(problems("A.prefab: '@B.prefab' is missing"));
    writeText(settings.source, "B.prefab", R"({"entities": [{"prefab": "@A.prefab"}]})");
    NT_EXPECT(problems("A.prefab > B.prefab > A.prefab: they contain each other"));
    writeText(settings.source, "B.prefab", R"({"entities": []})");
    NT_EXPECT(cookAssets(settings, report));
    writeText(settings.source, "C.material", R"({"shader": "No.shader"})");
    NT_EXPECT(problems("C.material: 'No.shader' is missing"));
    writeText(settings.source, "C.material", "{\"roughness\": 1,\n oops}");
    NT_EXPECT(!cookAssets(settings, report) && report.problems.size() == 1 && report.problems[0].view().startsWith("C.material: line 2"));
    writePicture(settings.source, "_Drafts/Wall.png", 1);
    writeText(settings.source, "C.material", R"({"baseColorTexture": "@_Drafts/Wall.png"})");
    NT_EXPECT(!cookAssets(settings, report) && report.problems.size() == 1 && report.problems[0].view().contains("is not for the game"));
    writeText(settings.source, "C.material", "{}");
    writeText(settings.source, "Menu.ui", R"({"images": {"logo": "@Logo.png"}, "root": {"image": "logo"}})");
    NT_EXPECT(problems("Menu.ui: '@Logo.png' is missing"));
    writePicture(settings.source, "Logo.png", 1);
    NT_EXPECT(cookAssets(settings, report));
    writeText(settings.source, "Door.script", "let sound = \"@Creak.ogg\"\nfn start() { spawn(\"@B.prefab\") }");
    NT_EXPECT(problems("Door.script: '@Creak.ogg' is missing"));
    writeText(settings.source, "Door.script", "import \"Tools.script\" as tools\nfn start() { spawn(\"@B.prefab\") }");
    NT_EXPECT(problems("Door.script: '@Tools.script' is missing"));
    writeText(settings.source, "Tools.script", "fn open(door {}");
    NT_EXPECT(!cookAssets(settings, report) && report.problems.size() == 1 && report.problems[0].view().startsWith("Tools.script: line 1"));
    writeText(settings.source, "Tools.script", "fn open(door) {}");
    writeText(settings.source, "B.prefab", R"({"entities": [{"components": {"Script": {"script": "@Door.script"}}}]})"); // it makes itself: fine
    NT_EXPECT(cookAssets(settings, report));
    for (const CookedAsset& asset : report.assets) NT_EXPECT(asset.path != "Door.script" || (asset.kind == CookedKind::Script && asset.uses.size() == 2));
    for (const CookedAsset& asset : report.assets) NT_EXPECT(asset.path != "Menu.ui" || (asset.kind == CookedKind::Layout && asset.uses.size() == 1));
}

// Pictures for browsers stay pictures, but not larger than allowed.
NT_TEST(Cook, SmallerPictures) {
    const String root = makeTestDirectory("Smaller");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    settings.cache = platform::pathJoin(root, "Cache");
    settings.target = CookTarget::Web;
    writePicture(settings.source, "A.png", 1);
    writePicture(settings.source, "B.png", 2);
    writeText(settings.source, "B.material", R"({"baseColorTexture": "B.png", "_atlas": true})");
    const u32 sizes[] = {4096, 8, 8};
    for (u32 i = 0; i < 3; ++i) { // the last time from the cache
        CookReport report;
        settings.maxTextureSize = sizes[i];
        NT_REQUIRE(cookAssets(settings, report));
        AssetManager assets;
        registerLoaders(assets);
        NT_REQUIRE(assets.mountPackage(settings.package));
        const AssetHandle<Blob> a = assets.load<Blob>("A.png"), b = assets.load<Blob>("B.png");
        NT_REQUIRE(assets.finishLoading() && a.ready() && b.ready());
        Image one, two;
        NT_REQUIRE(decodeImage(a.get()->data.span(), one) && decodeImage(b.get()->data.span(), two));
        NT_EXPECT(one.width == min(sizes[i], 16u) && two.width == 16);
        NT_EXPECT_EQ(report.converted, i ? 2u : 1u); // the material, always
    }
}

NT_TEST(Cook, ReportsProblems) {
    const String root = makeTestDirectory("Problems");
    CookSettings settings;
    settings.source = platform::pathJoin(root, "Assets");
    settings.package = platform::pathJoin(root, "Game.ntpak");
    CookReport report;
    NT_EXPECT(!cookAssets(settings, report)); // no folder
    writeModel(settings.source, "Cube.gltf");
    writePicture(settings.source, "A.png", 1);
    writePicture(settings.source, "B.png", 1);
    NT_EXPECT(!cookAssets(settings, report));
    NT_REQUIRE(report.problems.size() == 1);
    NT_EXPECT(report.problems[0] == "Cube.gltf: 'C.png' is missing");
    writePicture(settings.source, "C.png", 1);
    NT_REQUIRE(cookAssets(settings, report));
    // A damaged file leaves the older package.
    platform::FileInfo before, after;
    platform::fileInfo(settings.package.cStr(), before);
    write(settings.source, "D.png", "broken", 6);
    NT_EXPECT(!cookAssets(settings, report));
    NT_EXPECT_EQ(report.problems.size(), 1u);
    platform::fileInfo(settings.package.cStr(), after);
    NT_EXPECT(before.size == after.size && before.size > 0);
}
