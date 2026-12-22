#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/RHI/Reflection.h>

namespace nt::rhi {

namespace {

// SPIR-V opcodes, decorations, storage classes and execution models used here.
enum : u32 {
    OpName = 5,
    OpEntryPoint = 15,
    OpExecutionMode = 16,
    OpTypeVoid = 19,
    OpTypeBool = 20,
    OpTypeInt = 21,
    OpTypeFloat = 22,
    OpTypeVector = 23,
    OpTypeMatrix = 24,
    OpTypeImage = 25,
    OpTypeSampler = 26,
    OpTypeSampledImage = 27,
    OpTypeArray = 28,
    OpTypeRuntimeArray = 29,
    OpTypeStruct = 30,
    OpTypePointer = 32,
    OpConstant = 43,
    OpVariable = 59,
    OpDecorate = 71,
    OpMemberDecorate = 72,
    OpExecutionModeId = 331,
    OpTypeAccelerationStructureKHR = 5341,
};
enum : u32 {
    DecorationBlock = 2,
    DecorationBufferBlock = 3,
    DecorationArrayStride = 6,
    DecorationMatrixStride = 7,
    DecorationBuiltIn = 11,
    DecorationNonWritable = 24,
    DecorationLocation = 30,
    DecorationBinding = 33,
    DecorationDescriptorSet = 34,
    DecorationOffset = 35,
    DecorationInputAttachmentIndex = 43,
};
enum : u32 {
    StorageUniformConstant = 0,
    StorageInput = 1,
    StorageUniform = 2,
    StorageOutput = 3,
    StoragePushConstant = 9,
    StorageStorageBuffer = 12,
};
enum : u32 { ExecutionModeLocalSize = 17, ExecutionModeLocalSizeId = 38 };

struct TypeInfo {
    u32 op = 0;
    u32 operands[4] = {};   // op-specific (see collect)
    Array<u32> members;     // structs
    Array<u32> offsets;     // structs: member offsets
    Array<u32> matrixStrides;
    Array<bool> memberNonWritable;
    u32 arrayStride = 0;
    bool block = false;
    bool bufferBlock = false;
};

struct VariableInfo {
    u32 type = 0; // pointer type id
    u32 storage = 0;
    i32 set = -1;
    i32 binding = -1;
    i32 location = -1;
    bool builtin = false;
    bool nonWritable = false;
    u32 inputAttachmentIndex = 0;
};

struct Module {
    HashMap<u32, TypeInfo> types;
    HashMap<u32, VariableInfo> variables;
    HashMap<u32, u32> constants; // id -> 32-bit value
    HashMap<u32, String> names;
};

ShaderStage stageFromModel(u32 model) {
    switch (model) {
    case 0: return ShaderStage::Vertex;
    case 4: return ShaderStage::Fragment;
    case 5: return ShaderStage::Compute;
    case 5364: return ShaderStage::Task;
    case 5365: return ShaderStage::Mesh;
    case 5313: return ShaderStage::RayGen;
    case 5314: return ShaderStage::Intersection;
    case 5315: return ShaderStage::AnyHit;
    case 5316: return ShaderStage::ClosestHit;
    case 5317: return ShaderStage::Miss;
    case 5318: return ShaderStage::Callable;
    default: return ShaderStage::None;
    }
}

String literalString(const u32* words, u32 count) {
    String result;
    const char* chars = reinterpret_cast<const char*>(words);
    for (u32 i = 0; i < count * 4 && chars[i]; ++i) result.append(chars[i]);
    return result;
}
u32 literalWords(const u32* words, u32 count) {
    const char* chars = reinterpret_cast<const char*>(words);
    for (u32 i = 0; i < count * 4; ++i) {
        if (chars[i] == 0) return i / 4 + 1;
    }
    return count;
}

const TypeInfo* findType(const Module& m, u32 id) { return m.types.find(id); }

// Byte size of a type in a block (scalars, vectors, matrices, arrays, structs).
u32 typeSize(const Module& m, u32 id, u32 matrixStride = 0) {
    const TypeInfo* t = findType(m, id);
    if (!t) return 0;
    switch (t->op) {
    case OpTypeBool: return 4;
    case OpTypeInt:
    case OpTypeFloat: return t->operands[0] / 8;
    case OpTypeVector: return typeSize(m, t->operands[0]) * t->operands[1];
    case OpTypeMatrix: return (matrixStride ? matrixStride : typeSize(m, t->operands[0])) * t->operands[1];
    case OpTypeArray: {
        const u32* length = m.constants.find(t->operands[1]);
        const u32 stride = t->arrayStride ? t->arrayStride : typeSize(m, t->operands[0]);
        return stride * (length ? *length : 0);
    }
    case OpTypeStruct: {
        u32 size = 0;
        for (u32 i = 0; i < t->members.size(); ++i) {
            const u32 offset = i < t->offsets.size() ? t->offsets[i] : 0;
            const u32 stride = i < t->matrixStrides.size() ? t->matrixStrides[i] : 0;
            const u32 end = offset + typeSize(m, t->members[i], stride);
            if (end > size) size = end;
        }
        return size;
    }
    default: return 0;
    }
}

TypeInfo& typeEntry(Module& m, u32 id) {
    if (TypeInfo* t = m.types.find(id)) return *t;
    m.types.set(id, TypeInfo{});
    return *m.types.find(id);
}
VariableInfo& variableEntry(Module& m, u32 id) {
    if (VariableInfo* v = m.variables.find(id)) return *v;
    m.variables.set(id, VariableInfo{});
    return *m.variables.find(id);
}

void ensureMember(TypeInfo& t, u32 member) {
    while (t.offsets.size() <= member) t.offsets.push(0);
    while (t.matrixStrides.size() <= member) t.matrixStrides.push(0);
    while (t.memberNonWritable.size() <= member) t.memberNonWritable.push(false);
}

} // namespace

bool reflectSpirv(Span<const u32> words, const char* entryPoint, ShaderReflection& out) {
    out = ShaderReflection{};
    if (words.size() < 5 || words[0] != 0x07230203u) {
        return false;
    }
    const u32 version = words[1];
    Module m;
    u32 entryId = 0;
    bool entryFound = false;
    Array<u32> interface;
    u32 localSizeIds[3] = {0, 0, 0};

    for (usize at = 5; at < words.size();) {
        const u32 count = words[at] >> 16;
        const u32 op = words[at] & 0xFFFF;
        if (count == 0 || at + count > words.size()) return false;
        const u32* w = words.data() + at + 1; // operands
        const u32 n = count - 1;
        switch (op) {
        case OpName:
            if (n >= 2) m.names.set(w[0], literalString(w + 1, n - 1));
            break;
        case OpEntryPoint: {
            if (n < 3 || entryFound) break;
            const String name = literalString(w + 2, n - 2);
            if (entryPoint && StringView(name.view()) != StringView(entryPoint)) break;
            entryFound = true;
            out.stage = stageFromModel(w[0]);
            entryId = w[1];
            out.entryPoint = name;
            for (u32 i = 2 + literalWords(w + 2, n - 2); i < n; ++i) interface.push(w[i]);
            break;
        }
        case OpExecutionMode:
            if (n >= 5 && w[1] == ExecutionModeLocalSize && entryFound && w[0] == entryId) {
                out.workgroupSize[0] = w[2];
                out.workgroupSize[1] = w[3];
                out.workgroupSize[2] = w[4];
            }
            break;
        case OpExecutionModeId:
            if (n >= 5 && w[1] == ExecutionModeLocalSizeId && entryFound && w[0] == entryId) {
                localSizeIds[0] = w[2];
                localSizeIds[1] = w[3];
                localSizeIds[2] = w[4];
            }
            break;
        case OpTypeVoid:
        case OpTypeBool:
        case OpTypeSampler:
        case OpTypeAccelerationStructureKHR:
            typeEntry(m, w[0]).op = op;
            break;
        case OpTypeInt:
        case OpTypeFloat:
        case OpTypeVector:
        case OpTypeMatrix:
        case OpTypeSampledImage:
        case OpTypeArray:
        case OpTypeRuntimeArray:
        case OpTypePointer:
        case OpTypeImage: {
            TypeInfo& t = typeEntry(m, w[0]);
            t.op = op;
            for (u32 i = 0; i < 4 && i + 1 < n; ++i) t.operands[i] = w[i + 1];
            if (op == OpTypeImage && n >= 8) {
                // operands: sampled type, dim, depth, arrayed | ms, sampled packed below
                t.operands[0] = w[2];                           // dim
                t.operands[1] = w[4];                           // arrayed
                t.operands[2] = w[5];                           // multisampled
                t.operands[3] = w[6];                           // sampled (1 sampled, 2 storage)
            }
            break;
        }
        case OpTypeStruct: {
            TypeInfo& t = typeEntry(m, w[0]);
            t.op = op;
            t.members.clear();
            for (u32 i = 1; i < n; ++i) t.members.push(w[i]);
            ensureMember(t, t.members.empty() ? 0 : t.members.size() - 1);
            break;
        }
        case OpConstant:
            if (n >= 3) m.constants.set(w[1], w[2]);
            break;
        case OpVariable:
            if (n >= 3) {
                VariableInfo& v = variableEntry(m, w[1]);
                v.type = w[0];
                v.storage = w[2];
            }
            break;
        case OpDecorate:
            if (n >= 2) {
                const u32 target = w[0];
                switch (w[1]) {
                case DecorationDescriptorSet: variableEntry(m, target).set = static_cast<i32>(w[2]); break;
                case DecorationBinding: variableEntry(m, target).binding = static_cast<i32>(w[2]); break;
                case DecorationLocation: variableEntry(m, target).location = static_cast<i32>(w[2]); break;
                case DecorationBuiltIn: variableEntry(m, target).builtin = true; break;
                case DecorationNonWritable: variableEntry(m, target).nonWritable = true; break;
                case DecorationInputAttachmentIndex: variableEntry(m, target).inputAttachmentIndex = w[2]; break;
                case DecorationBlock: typeEntry(m, target).block = true; break;
                case DecorationBufferBlock: typeEntry(m, target).bufferBlock = true; break;
                case DecorationArrayStride: typeEntry(m, target).arrayStride = w[2]; break;
                default: break;
                }
            }
            break;
        case OpMemberDecorate:
            if (n >= 3) {
                TypeInfo& t = typeEntry(m, w[0]);
                ensureMember(t, w[1]);
                if (w[2] == DecorationOffset && n >= 4) t.offsets[w[1]] = w[3];
                if (w[2] == DecorationMatrixStride && n >= 4) t.matrixStrides[w[1]] = w[3];
                if (w[2] == DecorationNonWritable) t.memberNonWritable[w[1]] = true;
            }
            break;
        default: break;
        }
        at += count;
    }
    if (!entryFound) return false;
    for (u32 i = 0; i < 3; ++i) {
        if (localSizeIds[i]) {
            const u32* value = m.constants.find(localSizeIds[i]);
            out.workgroupSize[i] = value ? *value : 0;
        }
    }

    // SPIR-V 1.4+ lists every global the entry point uses in its interface.
    const bool useInterface = version >= 0x00010400u;
    auto inInterface = [&](u32 id) {
        if (!useInterface) return true;
        for (u32 v : interface) {
            if (v == id) return true;
        }
        return false;
    };

    for (const auto& entry : m.variables) {
        const u32 id = entry.key;
        const VariableInfo& v = entry.value;
        if (v.type == 0 || !inInterface(id)) continue;
        const TypeInfo* pointer = findType(m, v.type);
        if (!pointer || pointer->op != OpTypePointer) continue;
        u32 typeId = pointer->operands[1];
        const String* name = m.names.find(id);

        if (v.storage == StoragePushConstant) {
            const u32 size = typeSize(m, typeId);
            if (size > out.pushConstantSize) out.pushConstantSize = size;
            continue;
        }
        if (v.storage == StorageInput && out.stage == ShaderStage::Vertex && !v.builtin && v.location >= 0) {
            const TypeInfo* t = findType(m, typeId);
            ReflectedInput input;
            input.location = static_cast<u32>(v.location);
            input.components = t && t->op == OpTypeVector ? t->operands[1] : 1;
            const TypeInfo* scalar = t && t->op == OpTypeVector ? findType(m, t->operands[0]) : t;
            input.integer = scalar && scalar->op == OpTypeInt;
            if (name) input.name = *name;
            out.inputs.push(input);
            continue;
        }
        if (v.storage == StorageOutput && out.stage == ShaderStage::Fragment && !v.builtin && v.location >= 0) {
            if (static_cast<u32>(v.location) + 1 > out.outputCount) out.outputCount = static_cast<u32>(v.location) + 1;
            continue;
        }
        if (v.set < 0 || v.binding < 0) continue;
        if (v.storage != StorageUniformConstant && v.storage != StorageUniform && v.storage != StorageStorageBuffer) continue;

        ReflectedBinding binding;
        binding.set = static_cast<u32>(v.set);
        binding.binding = static_cast<u32>(v.binding);
        binding.inputAttachmentIndex = v.inputAttachmentIndex;
        if (name) binding.name = *name;

        // Unwrap arrays.
        const TypeInfo* t = findType(m, typeId);
        if (t && t->op == OpTypeArray) {
            const u32* length = m.constants.find(t->operands[1]);
            binding.count = length ? *length : 1;
            typeId = t->operands[0];
            t = findType(m, typeId);
        } else if (t && t->op == OpTypeRuntimeArray) {
            binding.count = 0;
            typeId = t->operands[0];
            t = findType(m, typeId);
        }
        if (!t) continue;

        if (t->op == OpTypeImage) {
            const u32 dim = t->operands[0];
            const bool arrayed = t->operands[1] != 0;
            binding.multisampled = t->operands[2] != 0;
            if (dim == 6) {
                binding.type = BindingType::InputAttachment;
            } else {
                binding.type = t->operands[3] == 2 ? BindingType::StorageTexture : BindingType::SampledTexture;
            }
            switch (dim) {
            case 2: binding.viewType = TextureType::Texture3D; break;
            case 3: binding.viewType = arrayed ? TextureType::TextureCubeArray : TextureType::TextureCube; break;
            default: binding.viewType = arrayed ? TextureType::Texture2DArray : TextureType::Texture2D; break;
            }
        } else if (t->op == OpTypeSampledImage) {
            binding.type = BindingType::SampledTexture;
        } else if (t->op == OpTypeSampler) {
            binding.type = BindingType::Sampler;
        } else if (t->op == OpTypeAccelerationStructureKHR) {
            binding.type = BindingType::AccelerationStructure;
        } else if (t->op == OpTypeStruct) {
            bool readOnly = v.nonWritable;
            if (!readOnly && !t->memberNonWritable.empty()) {
                readOnly = true;
                for (u32 i = 0; i < t->members.size(); ++i) readOnly = readOnly && i < t->memberNonWritable.size() && t->memberNonWritable[i];
            }
            if (v.storage == StorageStorageBuffer || t->bufferBlock) {
                binding.type = readOnly ? BindingType::ReadOnlyStorageBuffer : BindingType::StorageBuffer;
            } else {
                binding.type = BindingType::UniformBuffer;
            }
        } else {
            continue;
        }
        out.bindings.push(binding);
    }

    // Stable order: by set, then binding.
    for (u32 i = 1; i < out.bindings.size(); ++i) {
        for (u32 j = i; j > 0; --j) {
            ReflectedBinding& a = out.bindings[j - 1];
            ReflectedBinding& b = out.bindings[j];
            if (a.set < b.set || (a.set == b.set && a.binding <= b.binding)) break;
            ReflectedBinding tmp = static_cast<ReflectedBinding&&>(a);
            a = static_cast<ReflectedBinding&&>(b);
            b = static_cast<ReflectedBinding&&>(tmp);
        }
    }
    for (u32 i = 1; i < out.inputs.size(); ++i) {
        for (u32 j = i; j > 0 && out.inputs[j - 1].location > out.inputs[j].location; --j) {
            ReflectedInput tmp = static_cast<ReflectedInput&&>(out.inputs[j - 1]);
            out.inputs[j - 1] = static_cast<ReflectedInput&&>(out.inputs[j]);
            out.inputs[j] = static_cast<ReflectedInput&&>(tmp);
        }
    }
    return true;
}

void bindGroupLayoutFromReflection(Span<const ShaderReflection* const> shaders, u32 set, Array<BindGroupLayoutEntry>& out) {
    out.clear();
    for (const ShaderReflection* shader : shaders) {
        if (!shader) continue;
        for (const ReflectedBinding& b : shader->bindings) {
            if (b.set != set) continue;
            BindGroupLayoutEntry* existing = nullptr;
            for (BindGroupLayoutEntry& e : out) {
                if (e.binding == b.binding) existing = &e;
            }
            if (existing) {
                existing->stages |= shader->stage;
                continue;
            }
            BindGroupLayoutEntry entry;
            entry.binding = b.binding;
            entry.type = b.type;
            entry.stages = shader->stage;
            entry.count = b.count;
            entry.viewType = b.viewType;
            entry.multisampled = b.multisampled;
            entry.inputAttachmentIndex = b.inputAttachmentIndex;
            out.push(entry);
        }
    }
    for (u32 i = 1; i < out.size(); ++i) {
        for (u32 j = i; j > 0 && out[j - 1].binding > out[j].binding; --j) {
            const BindGroupLayoutEntry tmp = out[j - 1];
            out[j - 1] = out[j];
            out[j] = tmp;
        }
    }
}

} // namespace nt::rhi
