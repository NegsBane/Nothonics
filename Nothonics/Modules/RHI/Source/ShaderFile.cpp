#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/RHI/ShaderFile.h>

namespace nt::rhi {
namespace {

constexpr FileFormat kShaderFile{fileType("SHDR"), 1, 1, {}};

bool fail(String* error, const char* message) {
    if (error) *error = message;
    return false;
}

} // namespace

ShaderCode ShaderEntry::code() const {
#if defined(__wasm__)
    return {wgsl.empty() ? nullptr : wgsl.cStr(), wgsl.size(), entryPoint.cStr(), stage};
#else
    return {spirv.empty() ? nullptr : spirv.data(), spirv.size() * sizeof(u32), entryPoint.cStr(), stage, recipe.empty() ? nullptr : recipe.cStr()};
#endif
}

const ShaderEntry* ShaderLibrary::find(StringView name) const {
    for (const ShaderEntry& entry : entries) {
        if (entry.name == name) return &entry;
    }
    return nullptr;
}

ShaderCode ShaderLibrary::code(StringView name) const {
    const ShaderEntry* entry = find(name);
    return entry ? entry->code() : ShaderCode{};
}

u64 ShaderLibrary::sizeInBytes() const {
    u64 size = sizeof(ShaderLibrary);
    for (const ShaderEntry& e : entries) size += sizeof(ShaderEntry) + e.spirv.size() * 4ull + e.wgsl.size() + e.reflection.bindings.size() * sizeof(ReflectedBinding) + e.reflection.inputs.size() * sizeof(ReflectedInput);
    return size;
}

void encodeShaders(const ShaderLibrary& shaders, Array<u8>& file, ShaderTargets targets) {
    BinaryWriter out;
    out.writeVarU64(shaders.entries.size());
    for (const ShaderEntry& e : shaders.entries) {
        out.writeString(e.name.view());
        out.writeString(e.entryPoint.view());
        out.write(static_cast<u32>(e.stage));
        const u32 words = static_cast<u8>(targets) & static_cast<u8>(ShaderTargets::SpirV) ? e.spirv.size() : 0;
        out.writeVarU64(words);
        out.writeBytes(e.spirv.data(), words * sizeof(u32));
        out.writeString(static_cast<u8>(targets) & static_cast<u8>(ShaderTargets::Wgsl) ? e.wgsl.view() : StringView());
        const ShaderReflection& r = e.reflection;
        out.writeVarU64(r.bindings.size());
        for (const ReflectedBinding& b : r.bindings) {
            out.writeVarU64(b.set);
            out.writeVarU64(b.binding);
            out.writeVarU64(b.count);
            out.write(static_cast<u32>(b.type));
            out.write(static_cast<u32>(b.viewType));
            out.write(static_cast<u8>(b.multisampled));
            out.writeVarU64(b.inputAttachmentIndex);
            out.writeString(b.name.view());
        }
        out.writeVarU64(r.inputs.size());
        for (const ReflectedInput& i : r.inputs) {
            out.writeVarU64(i.location);
            out.writeVarU64(i.components);
            out.write(static_cast<u8>(i.integer));
            out.writeString(i.name.view());
        }
        out.writeVarU64(r.outputCount);
        out.writeVarU64(r.pushConstantSize);
        for (const u32 size : r.workgroupSize) out.writeVarU64(size);
    }
    writeVersionedFile(kShaderFile, out.bytes(), file);
}

bool loadShaders(Span<const u8> file, ShaderLibrary& out, String* error) {
    out = {};
    VersionedFile opened;
    if (!opened.open(kShaderFile, file, error)) return false;
    BinaryReader in(opened.content());
    const auto number = [&in] { return static_cast<u32>(in.readVarU64()); };
    const u64 count = in.readVarU64();
    for (u64 i = 0; i < count && !in.failed(); ++i) {
        ShaderEntry& e = out.entries.emplace();
        e.name = String(in.readString());
        e.entryPoint = String(in.readString());
        e.stage = static_cast<ShaderStage>(in.read<u32>());
        const u64 words = in.readVarU64();
        if (in.failed() || words > in.remaining() / 4) return fail(error, "damaged");
        e.spirv.resize(static_cast<u32>(words));
        in.readBytes(e.spirv.data(), e.spirv.size() * sizeof(u32));
        e.wgsl = String(in.readString());
        ShaderReflection& r = e.reflection;
        r.stage = e.stage;
        r.entryPoint = e.entryPoint;
        const u64 bindings = in.readVarU64();
        for (u64 b = 0; b < bindings && !in.failed(); ++b) {
            ReflectedBinding& binding = r.bindings.emplace();
            binding.set = number();
            binding.binding = number();
            binding.count = number();
            binding.type = static_cast<BindingType>(in.read<u32>());
            binding.viewType = static_cast<TextureType>(in.read<u32>());
            binding.multisampled = in.read<u8>() != 0;
            binding.inputAttachmentIndex = number();
            binding.name = String(in.readString());
        }
        const u64 inputs = in.readVarU64();
        for (u64 b = 0; b < inputs && !in.failed(); ++b) {
            ReflectedInput& input = r.inputs.emplace();
            input.location = number();
            input.components = number();
            input.integer = in.read<u8>() != 0;
            input.name = String(in.readString());
        }
        r.outputCount = number();
        r.pushConstantSize = number();
        for (u32& size : r.workgroupSize) size = number();
    }
    if (!in.failed() && in.atEnd()) return true;
    out = {};
    return fail(error, "damaged");
}

} // namespace nt::rhi
