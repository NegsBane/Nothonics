#include <Nothonics/RHI/ShaderFile.h>

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Platform/SystemInfo.h>

#include "ShaderDependencies.h"

namespace nt::rhi {

#if defined(NT_SLANGC_PATH)

namespace {

struct StageName {
    const char* name;
    ShaderStage stage;
    bool web;
};
constexpr StageName kStages[] = {
    {"vertex", ShaderStage::Vertex, true},        {"fragment", ShaderStage::Fragment, true},      {"compute", ShaderStage::Compute, true},
    {"amplification", ShaderStage::Task, false},  {"mesh", ShaderStage::Mesh, false},             {"raygeneration", ShaderStage::RayGen, false},
    {"miss", ShaderStage::Miss, false},           {"closesthit", ShaderStage::ClosestHit, false}, {"anyhit", ShaderStage::AnyHit, false},
    {"intersection", ShaderStage::Intersection, false}, {"callable", ShaderStage::Callable, false},
};

// As nt_add_material_shader compiles them
struct MaterialEntry {
    const char* name;
    u32 stage; // in kStages
    bool bindless;
    bool web;
};
constexpr MaterialEntry kMaterialEntries[] = {
    {"meshVertex", 0, false, true},          {"shadowVertex", 0, false, true},       {"meshletTask", 3, false, false},      {"meshletMesh", 4, false, false},
    {"depthFragment", 1, true, true},        {"depthNormalFragment", 1, true, true}, {"forwardFragment", 1, true, true},    {"gbufferFragment", 1, true, true},
    {"tiledGbufferFragment", 1, true, false}, {"markFragment", 1, true, true},
};

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

struct Job {
    u32 entry = 0;
    bool wgsl = false;
    platform::Process process;
    String output, file;
};

struct Folder { // for the compiler's output; gone afterwards
    String path;
    bool make() {
        String base;
        if (platform::knownFolderPath(platform::KnownFolder::Temp, base) != platform::FileError::None) return false;
        for (u32 i = 0; i < 1000; ++i) {
            path = String::format("%s/NothonicsCompile%u", base.cStr(), i);
            if (platform::createDirectory(path.cStr(), false) == platform::FileError::None) return true;
        }
        path.clear();
        return false;
    }
    ~Folder() {
        if (!path.empty()) platform::deleteDirectory(path.cStr());
    }
};

} // namespace

StringView engineShaderFolder() { return NT_SHADER_FOLDER; }

bool compileShaders(Span<const u8> file, const ShaderCompilerSettings& settings, ShaderLibrary& out, String* error, Array<String>* sources) {
    out = {};
    JsonDocument document;
    if (!parseAssetText(file, document, error)) return false;
    const JsonValue& text = document.root();
    const StringView path = assetReference(text["source"]);
    if (path.empty()) return fail(error, "\"source\" must be the path of a shader: \"@Shaders/Lava.slang\"");
    const String source = settings.folder.empty() ? String(path) : platform::pathJoin(settings.folder, path);
    if (!platform::fileExists(source.cStr())) return fail(error, String::format("'%s' does not exist", source.cStr()));
    if (sources) sources->push(source);

    Array<bool> web;
    const auto add = [&](StringView name, u32 stage, bool onWeb, bool bindless) {
        ShaderEntry& entry = out.entries.emplace();
        entry.entryPoint = name;
        entry.name = bindless ? String("Bindless.") + name : String(name);
        entry.stage = kStages[stage].stage;
        web.push(onWeb && kStages[stage].web && !bindless);
    };
    if (text["material"].asBool()) {
        for (const MaterialEntry& e : kMaterialEntries) add(e.name, e.stage, e.web, false);
        for (const MaterialEntry& e : kMaterialEntries) {
            if (e.bindless) add(e.name, e.stage, false, true);
        }
    }
    for (const JsonValue& item : text["entries"].items()) {
        const StringView name = item["name"].asString(), stage = item["stage"].asString();
        u32 found = 0;
        while (found < sizeof(kStages) / sizeof(kStages[0]) && !(stage == kStages[found].name)) ++found;
        if (name.empty() || found == sizeof(kStages) / sizeof(kStages[0])) return fail(error, "an entry needs a \"name\", and a \"stage\" such as \"compute\"");
        add(name, found, true, false);
    }
    if (out.entries.empty()) return fail(error, "a shader needs \"entries\", or \"material\": true");

    String compiler(settings.compiler);
    if (compiler.empty()) compiler = platform::fileExists(NT_SLANGC_PATH) ? NT_SLANGC_PATH : "slangc";
    const StringView include = settings.include.empty() ? StringView(NT_SHADER_FOLDER) : settings.include;
    Array<String> shared;
    shared.pushAll(String("-I"), String(include), String("-matrix-layout-column-major"), String("-fvk-use-entrypoint-name"), String("-warnings-disable"), String("39001,41012"));
    for (const JsonMember& define : text["defines"].members()) {
        const JsonValue& v = define.value;
        String value(v.asString());
        if (v.isBool()) value = v.asBool() ? "1" : "0";
        if (v.isNumber()) value = String::format("%.9g", v.asNumber());
        shared.push(String("-D") + define.key + "=" + value.view());
    }

    Folder folder;
    if (!folder.make()) return fail(error, "no folder for compiled shaders in the folder for temporary files");
    struct Work {
        u32 entry;
        bool wgsl;
    };
    Array<Work> work;
    for (u32 i = 0; i < out.entries.size(); ++i) {
        // Reflection comes from the SPIR-V, so that is always made.
        work.push({i, false});
        if (web[i] && static_cast<u8>(settings.targets) & static_cast<u8>(ShaderTargets::Wgsl)) work.push({i, true});
    }
    Array<UniquePtr<Job>> jobs;
    const u32 maxJobs = max(platform::cpuInfo().logicalProcessors / 2, 1u);
    String failures;
    Array<String> files;
    for (u32 next = 0; next < work.size() || !jobs.empty();) {
        while (next < work.size() && jobs.size() < maxJobs && failures.empty()) {
            ShaderEntry& entry = out.entries[work[next].entry];
            UniquePtr<Job> job = makeUnique<Job>();
            job->entry = work[next].entry;
            job->wgsl = work[next].wgsl;
            job->file = String::format("%s/%u.%s", folder.path.cStr(), next, job->wgsl ? "wgsl" : "spv");
            const String dependencies = job->file + ".d";
            const char* stage = "";
            for (const StageName& s : kStages) {
                if (s.stage == entry.stage) stage = s.name;
            }
            Array<String> own;
            own.pushAll(String("-target"), String(job->wgsl ? "wgsl" : "spirv"));
            if (!job->wgsl) own.pushAll(String("-profile"), String("spirv_1_6"));
            own.pushAll(String("-entry"), entry.entryPoint, String("-stage"), String(stage));
            for (const String& s : shared) own.push(s);
            own.pushAll(String(job->wgsl ? "-DNT_SHADER_WGSL=1" : "-DNT_SHADER_SPIRV=1"), String(job->wgsl ? "-DNT_SHADER_SPIRV=0" : "-DNT_SHADER_WGSL=0"));
            if (entry.name.view().startsWith("Bindless.")) own.push(String("-DNT_BINDLESS=1"));
            if (!job->wgsl) {
                entry.recipe = compiler + "\n" + dependencies.view() + "\n" + source.view();
                for (const String& s : own) entry.recipe += "\n", entry.recipe += s;
            }
            Array<StringView> arguments;
            arguments.push(source.view());
            for (const String& s : own) arguments.push(s.view());
            arguments.pushAll(StringView("-o"), job->file.view(), StringView("-depfile"), dependencies.view());
            platform::ProcessDesc desc;
            desc.program = compiler;
            desc.arguments = arguments;
            desc.capture = true;
            if (!job->process.start(desc)) {
                failures = String::format("the shader compiler '%s' could not be started: is the Vulkan SDK installed?", compiler.cStr());
                break;
            }
            jobs.push(move(job));
            ++next;
        }
        if (!failures.empty()) next = work.size();
        bool ended = false;
        for (u32 j = 0; j < jobs.size();) {
            Job& job = *jobs[j];
            job.process.readOutput(job.output);
            if (job.process.running()) {
                ++j;
                continue;
            }
            ended = true;
            job.process.readOutput(job.output);
            Array<u8> code;
            const bool ok = job.process.exitCode() == 0 && platform::readFile(job.file.cStr(), code) == platform::FileError::None;
            ShaderEntry& entry = out.entries[job.entry];
            if (!ok) {
                if (!failures.view().contains(job.output.view())) failures += job.output;
                if (failures.empty()) failures = "the shader compiler failed";
            } else if (job.wgsl) {
                entry.wgsl = String(StringView(reinterpret_cast<const char*>(code.data()), code.size()));
            } else {
                entry.spirv.resize(code.size() / 4);
                if (!code.empty()) __builtin_memcpy(entry.spirv.data(), code.data(), entry.spirv.size() * 4ull);
                if (!reflectSpirv(entry.spirv.span(), entry.entryPoint.cStr(), entry.reflection)) failures = "the compiler's SPIR-V cannot be read";
            }
            String list;
            if (sources && platform::readTextFile((job.file + ".d").cStr(), list) == platform::FileError::None) {
                parseDependencies(list, files);
                for (const String& f : files) {
                    bool known = false;
                    for (const String& s : *sources) known = known || s == f || shaderFileKey(s) == f;
                    if (!known) sources->push(f);
                }
            }
            platform::deleteFile(job.file.cStr());
            platform::deleteFile((job.file + ".d").cStr());
            jobs.removeAt(j);
        }
        if (!ended && !jobs.empty()) (void)jobs[0]->process.wait(0.005);
    }
    if (failures.empty()) return true;
    out = {};
    return fail(error, move(failures));
}

#else

StringView engineShaderFolder() { return {}; }

bool compileShaders(Span<const u8>, const ShaderCompilerSettings&, ShaderLibrary& out, String* error, Array<String>*) {
    out = {};
    if (error) *error = "this program cannot compile shaders: they must be cooked";
    return false;
}

#endif

} // namespace nt::rhi
