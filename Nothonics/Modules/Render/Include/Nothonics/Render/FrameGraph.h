#pragma once

// Frame graph: a frame's passes declare the resources they create, read and write; the graph
// then culls passes whose results nobody uses, gives transient textures and buffers physical
// memory (reusing it between resources whose lifetimes do not overlap), inserts every barrier,
// and runs async-compute passes on the compute queue with the cross-queue waits they need.
//
// Per frame:
//   graph.reset();
//   auto color = graph.createTexture(desc, "Scene color");
//   graph.addPass("Opaque", [&](FrameGraph::Builder& b) { b.write(color, ResourceState::ColorAttachment); },
//                 [=](FrameGraph::Context& ctx) { ... ctx.texture(color) ... });
//   graph.compile();
//   graph.execute(frameCommandList);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

class GpuProfiler;

struct FgTexture {
    u32 index = 0xFFFFFFFFu;
    bool valid() const { return index != 0xFFFFFFFFu; }
};
struct FgBuffer {
    u32 index = 0xFFFFFFFFu;
    bool valid() const { return index != 0xFFFFFFFFu; }
};

class FrameGraph {
public:
    class Context;
    class Builder;
    using Setup = FunctionRef<void(Builder&)>;
    using Execute = Delegate<void(Context&), 128>;

    struct Stats {
        u32 passes = 0;
        u32 culledPasses = 0;
        u32 asyncPasses = 0;
        u32 transientTextures = 0;   // logical
        u32 physicalTextures = 0;    // backing them this frame (aliasing makes this smaller)
        u32 transientBuffers = 0;
        u32 physicalBuffers = 0;
        u32 barriers = 0;
        u32 queueSyncs = 0;
    };

    class Builder {
    public:
        // Declares how the pass uses a resource. Writes make the pass a producer of it.
        FgTexture read(FgTexture texture, rhi::ResourceState state = rhi::ResourceState::ShaderRead);
        FgTexture write(FgTexture texture, rhi::ResourceState state);
        FgBuffer read(FgBuffer buffer, rhi::ResourceState state = rhi::ResourceState::ShaderRead);
        FgBuffer write(FgBuffer buffer, rhi::ResourceState state = rhi::ResourceState::ShaderReadWrite);
        // Runs on the compute queue when the device has one (graphics queue otherwise).
        void asyncCompute();
        // Never culled (writes to the screen, readbacks, persistent history).
        void sideEffect();

    private:
        friend class FrameGraph;
        FrameGraph* m_graph = nullptr;
        u32 m_pass = 0;
    };

    class Context {
    public:
        rhi::CommandList* commands() const { return m_commands; }
        rhi::Texture* texture(FgTexture texture) const;
        rhi::TextureView* view(FgTexture texture) const;
        rhi::Buffer* buffer(FgBuffer buffer) const;
        rhi::Device* device() const { return m_device; }

    private:
        friend class FrameGraph;
        const FrameGraph* m_graph = nullptr;
        rhi::Device* m_device = nullptr;
        rhi::CommandList* m_commands = nullptr;
    };

    explicit FrameGraph(rhi::Device* device) : m_device(device) {}
    ~FrameGraph();
    FrameGraph(const FrameGraph&) = delete;
    FrameGraph& operator=(const FrameGraph&) = delete;

    // Starts a new frame's graph (physical resources stay pooled).
    void reset();

    // Transient resources: alive for this frame only, pooled and aliased.
    FgTexture createTexture(const rhi::TextureDesc& desc, const char* name);
    FgBuffer createBuffer(const rhi::BufferDesc& desc, const char* name);
    // External resources in `state`; finalState is what they are left in after the graph.
    FgTexture importTexture(rhi::Texture* texture, rhi::ResourceState state, rhi::ResourceState finalState, const char* name);
    FgBuffer importBuffer(rhi::Buffer* buffer, rhi::ResourceState state, rhi::ResourceState finalState, const char* name);
    const rhi::TextureDesc& textureDesc(FgTexture texture) const { return m_textures[texture.index].desc; }

    void addPass(const char* name, Setup setup, Execute execute);

    void compile();
    // Records the passes. Graphics work goes into `frameCommands` (the frame's command list) or,
    // around async compute, into lists submitted in order before it.
    void execute(rhi::CommandList* frameCommands);

    const Stats& stats() const { return m_stats; }
    // Passes in execution order with their queue and whether they were culled (for tools/tests).
    void describe(String& out) const;

    // With one, each pass on the frame's command list is a zone of it, by the name it was added with: these must be
    // literals then, as the profiler asks.
    GpuProfiler* profiler = nullptr;

    // Pooled physical resources unused for this many frames are freed.
    u32 poolRetention = 8;

private:
    struct Access {
        u32 resource;
        bool texture;
        bool write;
        rhi::ResourceState state;
    };
    struct Pass {
        String name;
        const char* label = nullptr; // as given
        Execute execute;
        Array<Access> accesses;
        bool async = false;
        bool sideEffect = false;
        bool culled = false;
        u32 references = 0;
    };
    struct TextureResource {
        String name;
        rhi::TextureDesc desc;
        rhi::Texture* external = nullptr;
        rhi::ResourceState initialState = rhi::ResourceState::Undefined;
        rhi::ResourceState finalState = rhi::ResourceState::Undefined;
        i32 physical = -1;
        u32 firstPass = 0xFFFFFFFFu;
        u32 lastPass = 0;
        u32 producers = 0;
        rhi::ResourceState state = rhi::ResourceState::Undefined; // tracked while executing
        i32 lastWriterQueue = -1;
        u32 lastWriterSegment = 0;
    };
    struct BufferResource {
        String name;
        rhi::BufferDesc desc;
        rhi::Buffer* external = nullptr;
        rhi::ResourceState initialState = rhi::ResourceState::General;
        rhi::ResourceState finalState = rhi::ResourceState::General;
        i32 physical = -1;
        u32 firstPass = 0xFFFFFFFFu;
        u32 lastPass = 0;
        u32 producers = 0;
        rhi::ResourceState state = rhi::ResourceState::General;
        i32 lastWriterQueue = -1;
        u32 lastWriterSegment = 0;
    };
    struct PooledTexture {
        rhi::Texture* texture = nullptr;
        rhi::TextureDesc desc;
        u32 busyUntilPass = 0; // this frame: free after this pass
        bool usedThisFrame = false;
        u64 lastFrame = 0;
    };
    struct PooledBuffer {
        rhi::Buffer* buffer = nullptr;
        rhi::BufferDesc desc;
        u32 busyUntilPass = 0;
        bool usedThisFrame = false;
        u64 lastFrame = 0;
    };

    void allocatePhysical();
    void transition(rhi::CommandList* commands, Pass& pass, u32 passIndex);

    rhi::Device* m_device;
    Array<Pass> m_passes;
    Array<TextureResource> m_textures;
    Array<BufferResource> m_buffers;
    Array<PooledTexture> m_texturePool;
    Array<PooledBuffer> m_bufferPool;
    Stats m_stats;
    u64 m_frame = 0;
    bool m_compiled = false;
    u32 m_segment = 0; // increments whenever a command list is submitted
};

} // namespace nt::render
