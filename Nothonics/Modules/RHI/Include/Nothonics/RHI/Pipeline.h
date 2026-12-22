#pragma once

// Shader modules, pipeline layouts and graphics, mesh and compute pipelines.

#include <Nothonics/RHI/Reflection.h>
#include <Nothonics/RHI/Types.h>

namespace nt::rhi {

// Shader bytecode for the compiled backend: SPIR-V words (Vulkan) or WGSL text (WebGPU).
// nt_add_shaders generates one per entry point, k<Shader>_<entry>.
struct ShaderCode {
    const void* data = nullptr;
    usize size = 0; // bytes
    const char* entryPoint = "main";
    ShaderStage stage = ShaderStage::None;
    const char* recipe = nullptr; // how it was compiled, in development builds (ShaderReload.h)
};

struct ShaderModuleDesc {
    ShaderCode code;
    const char* debugName = nullptr;
    const char* entryPoint = nullptr;      // null: code.entryPoint
    ShaderStage stage = ShaderStage::None; // None: code.stage
};

// Shorthand: a module from generated shader code.
ShaderModule* createShaderModule(Device* device, const ShaderCode& code, const char* debugName = nullptr);

ShaderModule* createShaderModule(Device* device, const ShaderModuleDesc& desc);
void destroyShaderModule(Device* device, ShaderModule* module);
// Bindings, push constants and workgroup size read from the bytecode (null on the Web).
const ShaderReflection* shaderReflection(const ShaderModule* module);

struct PipelineLayoutDesc {
    Span<BindGroupLayout* const> bindGroupLayouts; // index = set / group
    u32 pushConstantSize = 0;                       // visible to every stage
    const char* debugName = nullptr;
};

PipelineLayout* createPipelineLayout(Device* device, const PipelineLayoutDesc& desc);
void destroyPipelineLayout(Device* device, PipelineLayout* layout);

// Specialization constants: shader permutations chosen at pipeline creation. In Slang,
//   [vk::constant_id(3)] const bool kNormalMap = false;
// (WGSL override constants on the Web).
struct SpecializationConstant {
    enum class Type : u8 { UInt, Int, Float, Bool };
    u32 id = 0;
    u32 bits = 0; // the value's bit pattern
    Type type = Type::UInt;

    static SpecializationConstant uintValue(u32 id, u32 value) { return {id, value, Type::UInt}; }
    static SpecializationConstant boolValue(u32 id, bool value) { return {id, value ? 1u : 0u, Type::Bool}; }
    static SpecializationConstant floatValue(u32 id, f32 value) {
        u32 bits;
        __builtin_memcpy(&bits, &value, 4);
        return {id, bits, Type::Float};
    }
};

// --- Graphics --------------------------------------------------------------------------------

struct VertexAttribute {
    u32 location = 0;
    Format format = Format::RGBA32Float;
    u32 offset = 0;
};

struct VertexBufferLayout {
    u32 stride = 0;
    bool perInstance = false;
    Span<const VertexAttribute> attributes;
};

enum class PrimitiveTopology : u8 { TriangleList, TriangleStrip, LineList, LineStrip, PointList };
enum class CullMode : u8 { None, Front, Back };
enum class FrontFace : u8 { CounterClockwise, Clockwise };

enum class BlendFactor : u8 {
    Zero,
    One,
    SrcColor,
    OneMinusSrcColor,
    DstColor,
    OneMinusDstColor,
    SrcAlpha,
    OneMinusSrcAlpha,
    DstAlpha,
    OneMinusDstAlpha,
};
enum class BlendOp : u8 { Add, Subtract, ReverseSubtract, Min, Max };

struct BlendState {
    bool enable = false;
    BlendFactor srcColor = BlendFactor::One;
    BlendFactor dstColor = BlendFactor::Zero;
    BlendOp colorOp = BlendOp::Add;
    BlendFactor srcAlpha = BlendFactor::One;
    BlendFactor dstAlpha = BlendFactor::Zero;
    BlendOp alphaOp = BlendOp::Add;
    u8 writeMask = 0xF; // RGBA bits

    static constexpr BlendState opaque() { return {}; }
    static constexpr BlendState alpha() {
        return {true, BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha, BlendOp::Add, BlendFactor::One,
                BlendFactor::OneMinusSrcAlpha, BlendOp::Add, 0xF};
    }
    static constexpr BlendState premultiplied() {
        return {true, BlendFactor::One, BlendFactor::OneMinusSrcAlpha, BlendOp::Add, BlendFactor::One,
                BlendFactor::OneMinusSrcAlpha, BlendOp::Add, 0xF};
    }
    static constexpr BlendState additive() {
        return {true, BlendFactor::One, BlendFactor::One, BlendOp::Add, BlendFactor::One, BlendFactor::One, BlendOp::Add, 0xF};
    }
};

struct ColorTargetState {
    Format format = Format::Undefined;
    BlendState blend;
};

struct DepthState {
    Format format = Format::Undefined; // Undefined: no depth attachment
    bool test = false;
    bool write = false;
    CompareOp compare = CompareOp::GreaterEqual; // the engine uses reversed Z (near = 1)
    f32 biasConstant = 0.0f;
    f32 biasSlope = 0.0f;
    f32 biasClamp = 0.0f;
    bool clamp = false; // depth clamping (Features::depthClamp); shadow pancaking
};

inline DepthState depthTest(Format format, bool write, CompareOp compare = CompareOp::GreaterEqual) {
    DepthState d;
    d.format = format;
    d.test = true;
    d.write = write;
    d.compare = compare;
    return d;
}

struct GraphicsPipelineDesc {
    PipelineLayout* layout = nullptr;
    // Either a vertex shader, or a mesh shader with an optional task shader.
    ShaderModule* vertex = nullptr;
    ShaderModule* task = nullptr;
    ShaderModule* mesh = nullptr;
    ShaderModule* fragment = nullptr; // optional (depth-only)
    Span<const VertexBufferLayout> vertexBuffers;
    PrimitiveTopology topology = PrimitiveTopology::TriangleList;
    CullMode cull = CullMode::None;
    FrontFace frontFace = FrontFace::CounterClockwise;
    bool wireframe = false;
    Span<const ColorTargetState> colorTargets;
    DepthState depth;
    u32 sampleCount = 1;
    bool alphaToCoverage = false;
    bool localRead = false; // reads color attachments as input attachments (Features::localRead)
    Span<const SpecializationConstant> constants;
    const char* debugName = nullptr;
};

Pipeline* createGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc);

// --- Compute ---------------------------------------------------------------------------------

struct ComputePipelineDesc {
    ComputePipelineDesc() = default;
    ComputePipelineDesc(PipelineLayout* pipelineLayout, ShaderModule* shader, const char* name = nullptr,
                        Span<const SpecializationConstant> specialization = {})
        : layout(pipelineLayout), compute(shader), debugName(name), constants(specialization) {}

    PipelineLayout* layout = nullptr;
    ShaderModule* compute = nullptr;
    const char* debugName = nullptr;
    Span<const SpecializationConstant> constants;
};

Pipeline* createComputePipeline(Device* device, const ComputePipelineDesc& desc);

void destroyPipeline(Device* device, Pipeline* pipeline);

} // namespace nt::rhi
