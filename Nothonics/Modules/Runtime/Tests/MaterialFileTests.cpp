#include <Nothonics/Runtime/MaterialFile.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

} // namespace

NT_TEST(MaterialFile, ReadsAndWrites) {
    const StringView text = R"({"_note": {"by": ["me", 1]}, "baseColor": [1, 0.5, 0.25], "roughness": 0.8, "metallic": 1, "baseColorTexture": "@Textures/Wall.png",
        "normalTexture": "Wall_n.png", "tuftTexture": "Wall_t.png", "plant": true, "ground": true, "drawn": "skin", "alphaTest": true, "alphaCutoff": 0.3, "emissive": [1, 1, 0, 0.5], "emissiveIntensity": 200, "shader": "@Shaders/Lava.shader",
        "custom": [[1, 2], [0, 0, 3, 0]], "customTextures": [null, {"texture": "@Textures/Noise.png", "data": true}], "displacement": 0.5, "shiny": 3})";
    MaterialFile first, second;
    String error;
    NT_REQUIRE(readMaterialFile(bytesOf(text), first, &error));
    String written, again;
    writeMaterialFile(first, written);
    NT_REQUIRE(readMaterialFile(bytesOf(written), second, &error));
    writeMaterialFile(second, again);
    NT_EXPECT(written == again);
    const render::MaterialDesc& d = second.desc;
    NT_EXPECT(d.baseColor.g == 0.5f && d.baseColor.a == 1.0f && d.roughness == 0.8f && d.metallic == 1.0f && d.alphaTest && d.alphaCutoff == 0.3f);
    NT_EXPECT(d.emissive.a == 0.5f && d.emissiveIntensity == 200.0f && d.displacement == 0.5f);
    NT_EXPECT(d.custom[0].x == 1.0f && d.custom[0].y == 2.0f && d.custom[0].z == 0.0f && d.custom[1].z == 3.0f);
    NT_EXPECT(second.baseColor == "@Textures/Wall.png" && second.normal == "Wall_n.png" && second.tufts == "Wall_t.png" && d.plant && d.ground && second.desc.drawn == render::Drawn::Skin && second.shader == "@Shaders/Lava.shader" && second.metalRough.empty());
    NT_EXPECT(second.custom[0].texture.empty() && second.custom[1].texture == "@Textures/Noise.png" && second.custom[1].data);
    // What belongs to others stays.
    NT_REQUIRE(second.others.size() == 2);
    NT_EXPECT(second.others[0].key == "_note" && second.others[0].json == R"({"by":["me",1]})" && second.others[1].key == "shiny");
    // Only what differs is written.
    String plain;
    writeMaterialFile({}, plain);
    NT_EXPECT(plain == "{}\n");
}

NT_TEST(MaterialFile, SaysWhatIsWrong) {
    const StringView wrong[] = {R"({"baseColor": 3})", R"({"roughness": "high"})", R"({"shader": ""})", R"({"custom": [1, 2]})", R"({"customTextures": [{"data": true}]})", R"({"unlit": 1})", "{"};
    for (const StringView& text : wrong) {
        MaterialFile file;
        String error;
        NT_EXPECT(!readMaterialFile(bytesOf(text), file, &error) && !error.empty());
    }
}

NT_TEST(MaterialFile, InputsOfShaders) {
    ShaderInputs inputs;
    NT_EXPECT(!readShaderInputs(bytesOf(R"({"source": "@Sea.slang", "material": true})"), inputs));
    NT_EXPECT(readShaderInputs(bytesOf(R"({"source": "@Sea.slang", "inputs": {"numbers": ["Waves", "", "Speed"], "textures": ["Foam"]}})"), inputs));
    NT_EXPECT(inputs.numbers[0] == "Waves" && inputs.numbers[1].empty() && inputs.numbers[2] == "Speed" && inputs.numbers[3].empty() && inputs.textures[0] == "Foam" && inputs.textures[1].empty());
}
