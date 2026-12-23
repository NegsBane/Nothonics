#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/EditableModel.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Optimize.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::geometry;

namespace {

// Something of everything: a sphere with levels of detail, a skinned and morphed strip, two materials, an embedded texture.
ModelData testModel(u32 detail) {
    ModelData model;
    Mesh sphere = makeUvSphere(1.7f, detail, detail).toMesh();
    generateTangents(sphere);
    for (const Vec3& p : sphere.positions) sphere.colors.push(Vec4{abs(p.x) / 2.0f, 0.25f, 1.0f, 0.5f});
    model.meshes.push(move(sphere));
    Mesh strip;
    for (u32 i = 0; i < 8; ++i) {
        strip.positions.push(Vec3{static_cast<f32>(i & 1), static_cast<f32>(i / 2), 0.0f});
        strip.normals.push(Vec3{0, 0, 1});
        strip.joints.push(JointIndices{{static_cast<u16>(i / 4), 1, 0, 0}});
        strip.weights.push(Vec4{0.7f, 0.3f, 0, 0});
        if (i >= 2) strip.indices.pushAll(i - 2, i - 1, i);
    }
    model.meshes.push(move(strip));
    model.morphs.resize(2);
    MorphShape& shape = model.morphs[1].shapes.emplace();
    shape.name = "Smile";
    for (u32 i = 0; i < 8; ++i) shape.positions.push(Vec3{0.0f, 0.01f * static_cast<f32>(i), 0.0f});
    model.morphs[1].weights.push(0.25f);
    for (u32 i = 0; i < 2; ++i) {
        MaterialInfo& material = model.materials.emplace();
        material.name = i ? "Skin" : "Stone";
        material.baseColor = LinearColor{0.1f, 0.2f, 0.3f, 1.0f};
        material.roughness = 0.4f;
        material.baseColorTexture = static_cast<i32>(i) - 1;
        material.alphaMode = i ? AlphaMode::Mask : AlphaMode::Opaque;
        material.doubleSided = i == 1;
    }
    TextureInfo& texture = model.textures.emplace();
    texture.name = "Checker";
    texture.mimeType = "image/png";
    for (u8 i = 0; i < 100; ++i) texture.data.push(i);
    for (u32 i = 0; i < 4; ++i) {
        NodeInfo& node = model.nodes.emplace();
        node.name = String::format("Node %u", i);
        node.parent = i == 0 ? -1 : 0;
        node.local = Mat4::translation({static_cast<f32>(i), 0, 0});
        node.mesh = i < 2 ? static_cast<i32>(i) : -1;
        node.skin = i == 1 ? 0 : -1;
        if (i > 0) model.nodes[0].children.push(static_cast<i32>(i));
    }
    model.roots.push(0);
    SkinInfo& skin = model.skins.emplace();
    for (i32 j = 2; j < 4; ++j) skin.joints.push(j), skin.inverseBindMatrices.push(Mat4::identity());
    AnimationInfo& walk = model.animations.emplace();
    walk.name = "Walk";
    AnimationChannel& move = walk.channels.emplace();
    move.node = 2;
    for (u32 k = 0; k < 41; ++k) { // up and down, in straight lines
        move.times.push(static_cast<f32>(k) / 30.0f);
        move.values.pushAll(1.0f, k <= 20 ? static_cast<f32>(k) * 0.1f : static_cast<f32>(40 - k) * 0.1f, 0.0f);
    }
    return model;
}

template <typename T>
bool equal(const Array<T>& a, const Array<T>& b) { return a.size() == b.size() && (a.empty() || __builtin_memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0); }

f32 largestGap(const Array<Vec3>& a, const Array<Vec3>& b) {
    f32 worst = a.size() == b.size() ? 0.0f : 1e9f;
    for (u32 i = 0; i < min(a.size(), b.size()); ++i) worst = max(worst, length(a[i] - b[i]));
    return worst;
}

} // namespace

NT_TEST(ModelFile, KeepsEverything) {
    ModelData model = testModel(48), back;
    optimizeModel(model);
    NT_EXPECT(model.lods.size() == 2 && model.lods[0].size() >= 2 && model.lods[1].empty());
    Array<u8> plain, file;
    encodeModel(model, plain, {.rounded = false});
    encodeModel(model, file);
    NT_EXPECT(file.size() < plain.size() && isModelFile(file.span()) && !isModelFile(plain.span().subspan(1)));
    String error;
    NT_REQUIRE(decodeModel(plain.span(), back, &error));
    NT_EXPECT_EQ(largestGap(model.meshes[0].positions, back.meshes[0].positions), 0.0f);
    NT_EXPECT_EQ(largestGap(model.meshes[0].normals, back.meshes[0].normals), 0.0f);

    NT_REQUIRE(decodeModel(file.span(), back, &error));
    const Mesh &a = model.meshes[0], &b = back.meshes[0];
    NT_EXPECT(largestGap(a.positions, b.positions) < 0.0005f && largestGap(a.normals, b.normals) < 0.0002f);
    NT_EXPECT(equal(a.indices, b.indices) && b.uvs.size() == a.uvs.size() && b.tangents.size() == a.tangents.size() && b.uvs2.empty());
    for (u32 i = 0; i < a.vertexCount(); ++i) {
        NT_EXPECT(length(a.uvs[i] - b.uvs[i]) < 0.0001f && a.tangents[i].w == b.tangents[i].w && length(a.colors[i] - b.colors[i]) < 0.0001f);
    }
    for (u32 l = 0; l < model.lods[0].size(); ++l) NT_EXPECT(equal(model.lods[0][l].indices, back.lods[0][l].indices) && model.lods[0][l].error == back.lods[0][l].error);
    NT_EXPECT(largestGap(model.meshes[1].positions, back.meshes[1].positions) == 0.0f); // whole numbers stay exact
    const Vec4 w = back.meshes[1].weights[3];
    NT_EXPECT(abs(w.x + w.y - 1.0f) < 1e-6f && back.meshes[1].joints[7].index[0] == 1);
    NT_EXPECT(back.morphs[1].shapes[0].name == "Smile" && largestGap(model.morphs[1].shapes[0].positions, back.morphs[1].shapes[0].positions) < 0.0001f && back.morphs[1].weights[0] == 0.25f);
    NT_EXPECT(back.materials[1].name == "Skin" && back.materials[1].alphaMode == AlphaMode::Mask && back.materials[1].doubleSided && back.materials[1].baseColorTexture == 0);
    NT_EXPECT(equal(back.textures[0].data, model.textures[0].data) && back.textures[0].mimeType == "image/png");
    NT_EXPECT(back.nodes[1].skin == 0 && back.nodes[0].children.size() == 3 && back.nodes[3].local.columns[3].x == 3.0f && back.roots.size() == 1);
    NT_EXPECT(back.skins[0].joints[1] == 3 && back.animations[0].name == "Walk");
    // Of 41 keys on two lines, 3 are enough.
    NT_EXPECT_EQ(back.animations[0].channels[0].times.size(), 3u);
    NT_EXPECT(abs(back.animations[0].channels[0].values[4] - 2.0f) < 1e-5f);

    Array<u8> glb, small, smallGlb;
    exportGltf(testModel(48), GltfFormat::Binary, glb);
    lzCompress(file.span(), small, CompressionLevel::Best);
    lzCompress(glb.span(), smallGlb, CompressionLevel::Best);
    if (!NT_EXPECT(small.size() * 2 < smallGlb.size())) NT_LOG_ERROR("GeometryTests", "%u bytes, as .glb %u", small.size(), smallGlb.size());
}

NT_TEST(ModelFile, PartsThatFitStillDo) {
    // Two pieces of a wall, whose corners are at the same odd places, in models of different size.
    ModelData left, right, back[2];
    const f32 edge = 1.23456f;
    const auto wall = [&](f32 from, f32 to, f32 height) {
        Mesh mesh;
        mesh.positions.pushAll(Vec3{from, 0, 0}, Vec3{to, 0, 0}, Vec3{edge, 2.71828f, 0}, Vec3{0, height, 0});
        mesh.indices.pushAll(0u, 1u, 2u, 0u, 2u, 3u);
        return mesh;
    };
    left.meshes.push(wall(-0.5f, edge, 3.0f));
    right.meshes.push(wall(edge, 70.0f, 300.0f));
    Array<u8> file;
    encodeModel(left, file);
    NT_REQUIRE(decodeModel(file.span(), back[0]));
    encodeModel(right, file);
    NT_REQUIRE(decodeModel(file.span(), back[1]));
    const Vec3 a = back[0].meshes[0].positions[1], b = back[1].meshes[0].positions[0];
    if (!NT_EXPECT(a == b)) NT_LOG_ERROR("GeometryTests", "%.7f and %.7f", static_cast<f64>(a.x), static_cast<f64>(b.x));
}

NT_TEST(ModelFile, DamagedFiles) {
    ModelData model = testModel(12);
    optimizeModel(model);
    Array<u8> file;
    encodeModel(model, file);
    // The checksum catches almost all damage; with a new one, the reader itself has to be careful.
    bool valid = true;
    test::fuzz(file.span().subspan(24), [&](Span<const u8> damaged) {
        Array<u8> whole;
        writeVersionedFile({fileType("MODL"), 2, 2, {}}, damaged, whole);
        ModelData loaded;
        if (!decodeModel(whole.span(), loaded)) return;
        for (const Mesh& mesh : loaded.meshes) valid &= mesh.validate();
    });
    NT_EXPECT(valid);
}

static Span<const u8> bytesOf(const String& text) { return {reinterpret_cast<const u8*>(text.cStr()), text.size()}; }

NT_TEST(ModelFile, MadeInTheEditor) {
    EditableModel model;
    model.mesh = makeCube({2, 1, 3});
    model.mesh.setFaceMaterial(2, 1);
    for (u32 f = 0; f < 6; ++f) model.mesh.setFaceSmooth(f, f != 3);
    model.smoothing = 30.0f;
    model.materials.emplace().name = "Wood";
    model.materials.emplace().file = "Materials/Iron.material";
    model.materials[1].metallic = 0.25f;
    const String text = writeEditableModel(model);
    EditableModel back;
    String error;
    NT_REQUIRE(isEditableModel(bytesOf(text)) && readEditableModel(bytesOf(text), back, &error));
    NT_EXPECT(writeEditableModel(back) == text);
    NT_EXPECT(back.mesh.faceCount() == 6 && back.mesh.isClosed() && back.mesh.faceMaterial(2) == 1 && back.mesh.faceMaterial(1) == 0 && !back.mesh.faceSmooth(3) && back.mesh.faceSmooth(2));
    NT_EXPECT(back.mesh.uv(5) == model.mesh.uv(5) && back.materials[1].file == "Materials/Iron.material" && back.materials[1].metallic == 0.25f);

    // Everything that reads models reads it; the engine's own files keep the names of the materials
    ModelData data, cooked;
    NT_REQUIRE(readModel("Box.model", bytesOf(text), noResources, data, &error));
    NT_EXPECT(data.meshes.size() == 1 && data.meshes[0].indices.size() == 36 && data.meshes[0].submeshes.size() == 2 && data.materials.size() == 2);
    Array<u8> file;
    encodeModel(data, file);
    NT_REQUIRE(decodeModel(file.span(), cooked, &error));
    NT_EXPECT(cooked.materials[0].file.empty() && cooked.materials[1].file == "Materials/Iron.material");

    model.subdivisions = 2;
    makeModelData(model, data);
    NT_EXPECT(data.meshes[0].indices.size() == 36 * 16);
    NT_EXPECT(data.meshes[0].validate());

    // Damaged texts are refused or give a sound mesh
    bool sound = true;
    test::fuzz(bytesOf(text), [&](Span<const u8> damaged) {
        EditableModel loaded;
        if (!readEditableModel(damaged, loaded)) return;
        loaded.subdivisions = min(loaded.subdivisions, 1u);
        ModelData made;
        makeModelData(loaded, made);
        sound = sound && made.meshes[0].validate();
    });
    NT_EXPECT(sound);
    const char* const wrong[] = {"{\"corners\": []}", "{\"points\": [0, 0], \"faces\": [], \"corners\": []}", "{\"points\": [0,0,0, 1,0,0, 0,1,0], \"faces\": [3], \"corners\": [0, 1, 3]}",
                                 "{\"points\": [0,0,0, 1,0,0, 0,1,0], \"faces\": [3], \"corners\": [0, 1]}", "{\"points\": [0,0,0, 1,0,0, 0,1,0], \"faces\": [3], \"corners\": [0, 1, 1]}"};
    for (const char* const w : wrong) {
        error.clear();
        NT_EXPECT(!readEditableModel(bytesOf(String(w)), back, &error) && !error.empty());
    }
}

NT_TEST(ModelFile, OlderVersion) {
    // Files of version 1 end before the names of the materials' files
    ModelData model = testModel(6);
    Array<u8> file, old;
    encodeModel(model, file);
    VersionedFile opened;
    NT_REQUIRE(opened.open({fileType("MODL"), 2, 2, {}}, file.span()));
    writeVersionedFile({fileType("MODL"), 1, 1, {}}, opened.content().first(opened.content().size() - 1), old);
    ModelData back;
    NT_REQUIRE(decodeModel(old.span(), back));
    NT_EXPECT(back.materials.size() == model.materials.size() && back.meshes.size() == model.meshes.size());
}
