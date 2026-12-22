#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/RHI/ShaderFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::rhi;

NT_TEST(ShaderFile, BackAndForth) {
    ShaderLibrary shaders, same;
    ShaderEntry& entry = shaders.entries.emplace();
    entry.name = "Bindless.main";
    entry.entryPoint = "main";
    entry.stage = ShaderStage::Fragment;
    entry.spirv.pushAll(1u, 2u, 3u);
    entry.wgsl = "fn main() {}";
    entry.reflection.pushConstantSize = 16;
    ReflectedBinding& binding = entry.reflection.bindings.emplace();
    binding.set = 1, binding.binding = 4, binding.type = BindingType::SampledTexture, binding.name = "picture";
    entry.reflection.inputs.emplace().name = "position";
    Array<u8> file;
    encodeShaders(shaders, file);
    NT_REQUIRE(loadShaders(file.span(), same));
    const ShaderEntry* found = same.find("Bindless.main");
    NT_REQUIRE(found && !same.find("main"));
    NT_EXPECT(found->spirv.size() == 3 && found->spirv[2] == 3 && found->wgsl == "fn main() {}" && found->reflection.stage == ShaderStage::Fragment);
    NT_EXPECT(found->reflection.bindings[0].binding == 4 && found->reflection.bindings[0].name == "picture" && found->reflection.inputs[0].name == "position" && found->reflection.pushConstantSize == 16);
    NT_EXPECT(found->code().data != nullptr && found->code().stage == ShaderStage::Fragment && !same.code("other").data);
    encodeShaders(shaders, file, ShaderTargets::Wgsl);
    NT_EXPECT(loadShaders(file.span(), same) && same.entries[0].spirv.empty() && !same.entries[0].wgsl.empty());
    test::fuzz(file.span().subspan(24), [&](Span<const u8> damaged) {
        Array<u8> whole;
        writeVersionedFile({fileType("SHDR"), 1, 1, {}}, damaged, whole);
        ShaderLibrary s;
        loadShaders(whole.span(), s);
    });
}

#if !defined(__wasm__)
namespace {
Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

struct Compile { // on a thread of its own
    ShaderCompilerSettings settings;
    ShaderLibrary shaders;
    String text, error;
    platform::Thread thread;
    bool ok = false;
};
} // namespace

NT_TEST(ShaderFile, Compiled) {
    String base;
    NT_REQUIRE(platform::knownFolderPath(platform::KnownFolder::Temp, base) == platform::FileError::None);
    const String folder = platform::pathJoin(base, "NothonicsShaderFileTest");
    platform::createDirectory(folder.cStr(), false);
    const String source = platform::pathJoin(folder, "Double.slang"), shared = platform::pathJoin(folder, "Shared.slang");
    const StringView sourceText = "import Shared;\n[[vk::binding(2, 0)]] RWStructuredBuffer<float> values;\n"
                                  "[shader(\"compute\")] [numthreads(8, 1, 1)] void doubleMain(uint3 id : SV_DispatchThreadID) { values[id.x] *= factor() * SCALE; }\n";
    const StringView sharedText = "public float factor() { return 2.0; }\n";
    NT_REQUIRE(platform::writeFile(source.cStr(), sourceText.data(), sourceText.size()) == platform::FileError::None && platform::writeFile(shared.cStr(), sharedText.data(), sharedText.size()) == platform::FileError::None);
    ShaderLibrary shaders;
    String error;
    Array<String> sources;
    ShaderCompilerSettings settings;
    settings.folder = folder;
    const char* const text = R"({"source": "@Double.slang", "entries": [{"name": "doubleMain", "stage": "compute"}], "defines": {"SCALE": 1.5}})";
    if (!NT_EXPECT(compileShaders(bytesOf(text), settings, shaders, &error, &sources))) {
        NT_LOG_ERROR("RhiTests", "%s", error.cStr());
    } else {
        const ShaderEntry& entry = shaders.entries[0];
        NT_EXPECT(entry.spirv.size() > 20 && entry.spirv[0] == 0x07230203 && entry.wgsl.view().contains("fn doubleMain") && !entry.recipe.empty());
        NT_EXPECT(entry.reflection.workgroupSize[0] == 8 && entry.reflection.bindings.size() == 1 && entry.reflection.bindings[0].binding == 2);
        bool included = false;
        for (const String& s : sources) included = included || s.view().contains("hared.slang");
        NT_EXPECT(included && sources.size() >= 2);
    }
    const char* const wrong[] = {R"({"source": "@Double.slang", "entries": [{"name": "doubleMain", "stage": "compute"}]})", R"({"source": "@Triple.slang"})", R"({"source": "@Double.slang"})",
                                 R"({"source": "@Double.slang", "entries": [{"name": "doubleMain", "stage": "oven"}]})"};
    for (const char* bad : wrong) {
        error.clear();
        NT_EXPECT(!compileShaders(bytesOf(bad), settings, shaders, &error) && !error.empty() && shaders.entries.empty());
    }
    NT_EXPECT(error.view().contains("stage"));
    // Several at once stay out of each other's way.
    Compile several[4];
    for (u32 i = 0; i < 4; ++i) {
        several[i].settings = settings;
        several[i].text = String::format(R"({"source": "@Double.slang", "entries": [{"name": "doubleMain", "stage": "compute"}], "defines": {"SCALE": %u.25}})", i + 3);
        const auto run = [](void* user) {
            Compile& c = *static_cast<Compile*>(user);
            c.ok = compileShaders(bytesOf(c.text), c.settings, c.shaders, &c.error);
        };
        NT_EXPECT(several[i].thread.start(run, &several[i]));
    }
    for (u32 i = 0; i < 4; ++i) {
        several[i].thread.join();
        if (!NT_EXPECT(several[i].ok)) {
            NT_LOG_ERROR("RhiTests", "%s", several[i].error.cStr());
            continue;
        }
        NT_EXPECT(several[i].shaders.entries[0].wgsl.view().contains(String::format("%u.25", i + 3)));
    }
    platform::deleteFile(source.cStr());
    platform::deleteFile(shared.cStr());
    platform::deleteDirectory(folder.cStr());
}
#endif
