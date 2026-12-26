#include <Nothonics/Core/Log.h>
#include <Nothonics/Render/FrameGraph.h>
#include <Nothonics/Render/GpuProfiler.h>

namespace nt::render {

using rhi::ResourceState;

namespace {

bool readOnly(ResourceState s) {
    switch (s) {
    case ResourceState::CopySource:
    case ResourceState::VertexBuffer:
    case ResourceState::IndexBuffer:
    case ResourceState::IndirectArgument:
    case ResourceState::UniformBuffer:
    case ResourceState::ShaderRead:
    case ResourceState::DepthRead:
    case ResourceState::AccelerationStructureRead: return true;
    default: return false;
    }
}

rhi::TextureUsage usageFor(ResourceState s, rhi::Format format) {
    using U = rhi::TextureUsage;
    switch (s) {
    case ResourceState::CopySource: return U::CopySource;
    case ResourceState::CopyDest: return U::CopyDest;
    case ResourceState::ShaderRead: return U::Sampled;
    case ResourceState::ShaderReadWrite: return U::Storage;
    case ResourceState::ColorAttachment: return U::ColorAttachment;
    case ResourceState::DepthWrite: return U::DepthStencilAttachment;
    case ResourceState::DepthRead: return U::DepthStencilAttachment | U::Sampled;
    case ResourceState::InputAttachment: return U::InputAttachment | U::ColorAttachment;
    case ResourceState::General: return rhi::isDepthFormat(format) ? U::DepthStencilAttachment | U::Sampled : U::Storage | U::Sampled;
    default: return U::None;
    }
}

rhi::BufferUsage bufferUsageFor(ResourceState s) {
    using U = rhi::BufferUsage;
    switch (s) {
    case ResourceState::CopySource: return U::CopySource;
    case ResourceState::CopyDest: return U::CopyDest;
    case ResourceState::VertexBuffer: return U::Vertex;
    case ResourceState::IndexBuffer: return U::Index;
    case ResourceState::IndirectArgument: return U::Indirect;
    case ResourceState::UniformBuffer: return U::Uniform;
    case ResourceState::ShaderRead:
    case ResourceState::ShaderReadWrite:
    case ResourceState::General: return U::Storage;
    default: return U::None;
    }
}

bool sameTextureDesc(const rhi::TextureDesc& a, const rhi::TextureDesc& b) {
    return a.type == b.type && a.format == b.format && a.width == b.width && a.height == b.height && a.depth == b.depth && a.layers == b.layers &&
           a.mipLevels == b.mipLevels && a.samples == b.samples && a.usage == b.usage;
}

} // namespace

// --- Builder / Context ---------------------------------------------------------------------------

FgTexture FrameGraph::Builder::read(FgTexture texture, ResourceState state) {
    m_graph->m_passes[m_pass].accesses.push({texture.index, true, false, state});
    return texture;
}
FgTexture FrameGraph::Builder::write(FgTexture texture, ResourceState state) {
    m_graph->m_passes[m_pass].accesses.push({texture.index, true, true, state});
    return texture;
}
FgBuffer FrameGraph::Builder::read(FgBuffer buffer, ResourceState state) {
    m_graph->m_passes[m_pass].accesses.push({buffer.index, false, false, state});
    return buffer;
}
FgBuffer FrameGraph::Builder::write(FgBuffer buffer, ResourceState state) {
    m_graph->m_passes[m_pass].accesses.push({buffer.index, false, true, state});
    return buffer;
}
void FrameGraph::Builder::asyncCompute() { m_graph->m_passes[m_pass].async = true; }
void FrameGraph::Builder::sideEffect() { m_graph->m_passes[m_pass].sideEffect = true; }

rhi::Texture* FrameGraph::Context::texture(FgTexture texture) const {
    const TextureResource& t = m_graph->m_textures[texture.index];
    return t.external ? t.external : m_graph->m_texturePool[static_cast<u32>(t.physical)].texture;
}
rhi::TextureView* FrameGraph::Context::view(FgTexture texture) const { return rhi::textureView(this->texture(texture)); }
rhi::Buffer* FrameGraph::Context::buffer(FgBuffer buffer) const {
    const BufferResource& b = m_graph->m_buffers[buffer.index];
    return b.external ? b.external : m_graph->m_bufferPool[static_cast<u32>(b.physical)].buffer;
}

// --- Setup ---------------------------------------------------------------------------------------

FrameGraph::~FrameGraph() {
    for (PooledTexture& p : m_texturePool) rhi::destroyTexture(m_device, p.texture);
    for (PooledBuffer& p : m_bufferPool) rhi::destroyBuffer(m_device, p.buffer);
}

void FrameGraph::reset() {
    m_frame = rhi::frameNumber(m_device); // several graphs may run in a frame
    m_passes.clear();
    m_textures.clear();
    m_buffers.clear();
    m_compiled = false;
    // Free pooled resources that went unused for a while.
    for (u32 i = 0; i < m_texturePool.size();) {
        if (m_frame - m_texturePool[i].lastFrame > poolRetention) {
            rhi::destroyTexture(m_device, m_texturePool[i].texture);
            m_texturePool[i] = m_texturePool.back();
            m_texturePool.pop();
        } else {
            m_texturePool[i].usedThisFrame = false;
            ++i;
        }
    }
    for (u32 i = 0; i < m_bufferPool.size();) {
        if (m_frame - m_bufferPool[i].lastFrame > poolRetention) {
            rhi::destroyBuffer(m_device, m_bufferPool[i].buffer);
            m_bufferPool[i] = m_bufferPool.back();
            m_bufferPool.pop();
        } else {
            m_bufferPool[i].usedThisFrame = false;
            ++i;
        }
    }
}

FgTexture FrameGraph::createTexture(const rhi::TextureDesc& desc, const char* name) {
    TextureResource t;
    t.name = name ? name : "texture";
    t.desc = desc;
    t.desc.usage = rhi::TextureUsage::None;
    t.desc.debugName = nullptr;
    m_textures.push(static_cast<TextureResource&&>(t));
    return FgTexture{m_textures.size() - 1};
}

FgBuffer FrameGraph::createBuffer(const rhi::BufferDesc& desc, const char* name) {
    BufferResource b;
    b.name = name ? name : "buffer";
    b.desc = desc;
    b.desc.memory = rhi::MemoryType::GpuOnly;
    b.desc.debugName = nullptr;
    m_buffers.push(static_cast<BufferResource&&>(b));
    return FgBuffer{m_buffers.size() - 1};
}

FgTexture FrameGraph::importTexture(rhi::Texture* texture, ResourceState state, ResourceState finalState, const char* name) {
    TextureResource t;
    t.name = name ? name : "imported";
    t.desc = rhi::textureDesc(texture);
    t.external = texture;
    t.initialState = state;
    t.finalState = finalState;
    m_textures.push(static_cast<TextureResource&&>(t));
    return FgTexture{m_textures.size() - 1};
}

FgBuffer FrameGraph::importBuffer(rhi::Buffer* buffer, ResourceState state, ResourceState finalState, const char* name) {
    BufferResource b;
    b.name = name ? name : "imported";
    b.desc.size = rhi::bufferSize(buffer);
    b.external = buffer;
    b.initialState = state;
    b.finalState = finalState;
    m_buffers.push(static_cast<BufferResource&&>(b));
    return FgBuffer{m_buffers.size() - 1};
}

void FrameGraph::addPass(const char* name, Setup setup, Execute execute) {
    Pass pass;
    pass.name = name;
    pass.label = name;
    pass.execute = static_cast<Execute&&>(execute);
    m_passes.push(static_cast<Pass&&>(pass));
    Builder builder;
    builder.m_graph = this;
    builder.m_pass = m_passes.size() - 1;
    setup(builder);
}

// --- Compile -------------------------------------------------------------------------------------

void FrameGraph::compile() {
    m_stats = Stats{};
    m_stats.passes = m_passes.size();
    const bool async = rhi::deviceFeatures(m_device).asyncCompute;

    // Culling: a pass survives if it has side effects, writes an imported resource, or writes
    // something a surviving pass reads. Iterate to a fixed point from the back.
    for (Pass& pass : m_passes) pass.culled = true;
    Array<bool> textureNeeded;
    Array<bool> bufferNeeded;
    textureNeeded.resize(m_textures.size());
    bufferNeeded.resize(m_buffers.size());
    for (u32 i = 0; i < m_textures.size(); ++i) textureNeeded[i] = m_textures[i].external != nullptr;
    for (u32 i = 0; i < m_buffers.size(); ++i) bufferNeeded[i] = m_buffers[i].external != nullptr;
    for (i32 p = static_cast<i32>(m_passes.size()) - 1; p >= 0; --p) {
        Pass& pass = m_passes[static_cast<u32>(p)];
        bool keep = pass.sideEffect;
        for (const Access& a : pass.accesses) {
            if (a.write && (a.texture ? textureNeeded[a.resource] : bufferNeeded[a.resource])) keep = true;
        }
        if (!keep) continue;
        pass.culled = false;
        for (const Access& a : pass.accesses) {
            if (!a.write || readOnly(a.state) || a.state == ResourceState::ShaderReadWrite || a.state == ResourceState::ColorAttachment ||
                a.state == ResourceState::DepthWrite) {
                // Anything a kept pass touches must have its earlier producers kept too.
                (a.texture ? textureNeeded[a.resource] : bufferNeeded[a.resource]) = true;
            }
        }
    }

    for (u32 p = 0; p < m_passes.size(); ++p) {
        Pass& pass = m_passes[p];
        if (pass.culled) {
            ++m_stats.culledPasses;
            continue;
        }
        if (pass.async && async) ++m_stats.asyncPasses;
        if (!async) pass.async = false;
        for (const Access& a : pass.accesses) {
            if (a.texture) {
                TextureResource& t = m_textures[a.resource];
                if (t.firstPass == 0xFFFFFFFFu) t.firstPass = p;
                t.lastPass = p;
                if (!t.external) t.desc.usage |= usageFor(a.state, t.desc.format);
            } else {
                BufferResource& b = m_buffers[a.resource];
                if (b.firstPass == 0xFFFFFFFFu) b.firstPass = p;
                b.lastPass = p;
                if (!b.external) b.desc.usage |= bufferUsageFor(a.state);
            }
        }
    }
    allocatePhysical();
    m_compiled = true;
}

void FrameGraph::allocatePhysical() {
    for (PooledTexture& p : m_texturePool) p.busyUntilPass = 0;
    for (PooledBuffer& p : m_bufferPool) p.busyUntilPass = 0;
    // Transient resources in order of first use; a pooled resource is reusable once the last
    // pass of its previous owner has run.
    Array<u32> order;
    for (u32 i = 0; i < m_textures.size(); ++i) {
        if (!m_textures[i].external && m_textures[i].firstPass != 0xFFFFFFFFu) order.push(i);
    }
    for (u32 i = 1; i < order.size(); ++i) {
        for (u32 j = i; j > 0 && m_textures[order[j - 1]].firstPass > m_textures[order[j]].firstPass; --j) {
            const u32 tmp = order[j - 1];
            order[j - 1] = order[j];
            order[j] = tmp;
        }
    }
    for (u32 index : order) {
        TextureResource& t = m_textures[index];
        ++m_stats.transientTextures;
        i32 found = -1;
        for (u32 p = 0; p < m_texturePool.size(); ++p) {
            PooledTexture& pooled = m_texturePool[p];
            const bool free = !pooled.usedThisFrame || pooled.busyUntilPass < t.firstPass;
            if (free && sameTextureDesc(pooled.desc, t.desc)) {
                found = static_cast<i32>(p);
                break;
            }
        }
        if (found < 0) {
            PooledTexture pooled;
            pooled.desc = t.desc;
            rhi::TextureDesc desc = t.desc;
            desc.debugName = t.name.cStr();
            pooled.texture = rhi::createTexture(m_device, desc);
            m_texturePool.push(pooled);
            found = static_cast<i32>(m_texturePool.size() - 1);
        }
        PooledTexture& pooled = m_texturePool[static_cast<u32>(found)];
        if (!pooled.usedThisFrame) ++m_stats.physicalTextures;
        pooled.usedThisFrame = true;
        pooled.busyUntilPass = t.lastPass;
        pooled.lastFrame = m_frame;
        t.physical = found;
    }
    for (u32 index = 0; index < m_buffers.size(); ++index) {
        BufferResource& b = m_buffers[index];
        if (b.external || b.firstPass == 0xFFFFFFFFu) continue;
        ++m_stats.transientBuffers;
        i32 found = -1;
        for (u32 p = 0; p < m_bufferPool.size(); ++p) {
            PooledBuffer& pooled = m_bufferPool[p];
            const bool free = !pooled.usedThisFrame || pooled.busyUntilPass < b.firstPass;
            if (free && pooled.desc.size >= b.desc.size && pooled.desc.size <= b.desc.size * 2 && pooled.desc.usage == b.desc.usage) {
                found = static_cast<i32>(p);
                break;
            }
        }
        if (found < 0) {
            PooledBuffer pooled;
            pooled.desc = b.desc;
            rhi::BufferDesc desc = b.desc;
            desc.debugName = b.name.cStr();
            pooled.buffer = rhi::createBuffer(m_device, desc);
            m_bufferPool.push(pooled);
            found = static_cast<i32>(m_bufferPool.size() - 1);
        }
        PooledBuffer& pooled = m_bufferPool[static_cast<u32>(found)];
        if (!pooled.usedThisFrame) ++m_stats.physicalBuffers;
        pooled.usedThisFrame = true;
        pooled.busyUntilPass = b.lastPass;
        pooled.lastFrame = m_frame;
        b.physical = found;
    }
}

// --- Execute -------------------------------------------------------------------------------------

void FrameGraph::transition(rhi::CommandList* commands, Pass& pass, u32 passIndex) {
    rhi::TextureBarrier textureBarriers[32];
    rhi::BufferBarrier bufferBarriers[32];
    u32 textureCount = 0;
    u32 bufferCount = 0;
    for (const Access& a : pass.accesses) {
        if (a.texture) {
            TextureResource& t = m_textures[a.resource];
            const ResourceState before = t.firstPass == passIndex && !t.external && t.state == ResourceState::Undefined
                                             ? ResourceState::Undefined
                                             : t.state;
            const bool hazard = before != a.state || a.state == ResourceState::ShaderReadWrite;
            if (hazard && textureCount < 32) {
                Context ctx;
                ctx.m_graph = this;
                textureBarriers[textureCount++] = rhi::TextureBarrier{ctx.texture(FgTexture{a.resource}), before, a.state};
            }
            t.state = a.state;
        } else {
            BufferResource& b = m_buffers[a.resource];
            const ResourceState before = b.state;
            const bool hazard = before != a.state || a.state == ResourceState::ShaderReadWrite || !readOnly(a.state);
            if (hazard && bufferCount < 32) {
                Context ctx;
                ctx.m_graph = this;
                bufferBarriers[bufferCount++] = rhi::BufferBarrier{ctx.buffer(FgBuffer{a.resource}), before, a.state};
            }
            b.state = a.state;
        }
    }
    if (textureCount || bufferCount) {
        rhi::cmdBarrier(commands, Span<const rhi::TextureBarrier>(textureBarriers, textureCount),
                        Span<const rhi::BufferBarrier>(bufferBarriers, bufferCount));
        m_stats.barriers += textureCount + bufferCount;
    }
}

void FrameGraph::execute(rhi::CommandList* frameCommands) {
    if (!m_compiled) compile();
    for (TextureResource& t : m_textures) t.state = t.external ? t.initialState : ResourceState::Undefined;
    for (BufferResource& b : m_buffers) b.state = b.external ? b.initialState : ResourceState::General;

    // Plan the queue segments: a segment ends when the other queue needs its results.
    constexpr u32 G = 0, C = 1;
    struct Segment {
        u32 queue;
        Array<rhi::QueueWait> waits;
        u64 value = 0;
    };
    Array<Segment> segments;
    Array<u32> passSegment;
    passSegment.resize(m_passes.size());
    i32 open[2] = {-1, -1};
    Array<i32> textureWriter; // segment index of the last writer
    Array<i32> bufferWriter;
    textureWriter.resize(m_textures.size());
    bufferWriter.resize(m_buffers.size());
    for (i32& w : textureWriter) w = -1;
    for (i32& w : bufferWriter) w = -1;
    Array<Array<u32>> segmentWaitsOn; // segment -> segments it waits for
    Array<Array<u32>> passNeeds;      // pass -> other-queue segments that must be submitted before it records
    passNeeds.resize(m_passes.size());
    auto openSegment = [&](u32 queue) {
        if (open[queue] < 0) {
            segments.push(Segment{queue, {}, 0});
            segmentWaitsOn.push(Array<u32>());
            open[queue] = static_cast<i32>(segments.size() - 1);
        }
        return static_cast<u32>(open[queue]);
    };
    for (u32 p = 0; p < m_passes.size(); ++p) {
        Pass& pass = m_passes[p];
        if (pass.culled) continue;
        const u32 queue = pass.async ? C : G;
        // Close the other queue's open segment if this pass touches its output.
        for (const Access& a : pass.accesses) {
            const i32 writer = a.texture ? textureWriter[a.resource] : bufferWriter[a.resource];
            if (writer < 0 || segments[static_cast<u32>(writer)].queue == queue) continue;
            if (open[segments[static_cast<u32>(writer)].queue] == writer) open[segments[static_cast<u32>(writer)].queue] = -1;
            const u32 segment = openSegment(queue);
            bool known = false;
            for (u32 s : segmentWaitsOn[segment]) known = known || s == static_cast<u32>(writer);
            if (!known) segmentWaitsOn[segment].push(static_cast<u32>(writer));
            passNeeds[p].push(static_cast<u32>(writer));
        }
        const u32 segment = openSegment(queue);
        passSegment[p] = segment;
        for (const Access& a : pass.accesses) {
            if (a.write) (a.texture ? textureWriter[a.resource] : bufferWriter[a.resource]) = static_cast<i32>(segment);
        }
    }
    // The last graphics segment is the frame's command list (it holds the swapchain image), so async
    // compute must not consume what it produces.
    // The last graphics segment is the frame's command list; it waits for every compute segment.
    i32 lastGraphics = -1;
    for (u32 s = 0; s < segments.size(); ++s) {
        if (segments[s].queue == G) lastGraphics = static_cast<i32>(s);
    }
    if (lastGraphics < 0) {
        segments.push(Segment{G, {}, 0});
        segmentWaitsOn.push(Array<u32>());
        lastGraphics = static_cast<i32>(segments.size() - 1);
    }
    for (u32 s = 0; s < segments.size(); ++s) {
        if (segments[s].queue == C) {
            bool known = false;
            for (u32 w : segmentWaitsOn[static_cast<u32>(lastGraphics)]) known = known || w == s;
            if (!known) segmentWaitsOn[static_cast<u32>(lastGraphics)].push(s);
        }
    }

    // Record: segments are recorded in order of their first pass and submitted when the next
    // segment of the same queue starts (or at the end); waits refer to already-submitted values.
    Array<rhi::CommandList*> lists;
    lists.resize(segments.size());
    for (u32 s = 0; s < segments.size(); ++s) lists[s] = nullptr;
    lists[static_cast<u32>(lastGraphics)] = frameCommands;
    Array<bool> submitted;
    submitted.resize(segments.size());
    for (u32 s = 0; s < segments.size(); ++s) submitted[s] = false;
    auto submitSegment = [&](u32 s) {
        if (submitted[s] || static_cast<i32>(s) == lastGraphics) return;
        // Everything it waits for goes first.
        Array<rhi::QueueWait> waits;
        for (u32 w : segmentWaitsOn[s]) waits.push({segments[w].queue == C ? rhi::QueueType::Compute : rhi::QueueType::Graphics, segments[w].value});
        if (!lists[s]) lists[s] = rhi::beginCommandList(m_device, segments[s].queue == C ? rhi::QueueType::Compute : rhi::QueueType::Graphics);
        segments[s].value = rhi::submit(m_device, segments[s].queue == C ? rhi::QueueType::Compute : rhi::QueueType::Graphics,
                                        Span<rhi::CommandList* const>(&lists[s], 1), waits);
        submitted[s] = true;
        ++m_segment;
    };
    auto listFor = [&](u32 s) {
        if (!lists[s]) {
            const bool compute = segments[s].queue == C;
            lists[s] = rhi::beginCommandList(m_device, compute ? rhi::QueueType::Compute : rhi::QueueType::Graphics,
                                             compute ? "Frame graph (async compute)" : "Frame graph");
        }
        return lists[s];
    };
    Context context;
    context.m_graph = this;
    context.m_device = m_device;
    for (u32 p = 0; p < m_passes.size(); ++p) {
        Pass& pass = m_passes[p];
        if (pass.culled) continue;
        const u32 s = passSegment[p];
        // Producers on the other queue go to the GPU now that their passes are recorded.
        for (u32 w : passNeeds[p]) submitSegment(w);
        // Earlier segments of the same queue are complete once a later one starts.
        for (u32 earlier = 0; earlier < s; ++earlier) {
            if (segments[earlier].queue == segments[s].queue && !submitted[earlier] && lists[earlier]) submitSegment(earlier);
        }
        rhi::CommandList* commands = listFor(s);
        // The profiler's queries are reset on the frame's list: only there can they be written.
        const bool timed = profiler && commands == frameCommands;
        if (timed) profiler->begin(commands, pass.label);
        rhi::cmdBeginMarker(commands, pass.name.cStr());
        transition(commands, pass, p);
        context.m_commands = commands;
        pass.execute(context);
        rhi::cmdEndMarker(commands);
        if (timed) profiler->end(commands);
    }
    // Imported resources leave in their final states (recorded on the frame's list).
    {
        rhi::TextureBarrier textureBarriers[32];
        rhi::BufferBarrier bufferBarriers[32];
        u32 textureCount = 0;
        u32 bufferCount = 0;
        for (u32 i = 0; i < m_textures.size(); ++i) {
            TextureResource& t = m_textures[i];
            if (t.external && t.state != t.finalState && t.finalState != ResourceState::Undefined && textureCount < 32) {
                textureBarriers[textureCount++] = rhi::TextureBarrier{t.external, t.state, t.finalState};
            }
        }
        for (u32 i = 0; i < m_buffers.size(); ++i) {
            BufferResource& b = m_buffers[i];
            if (b.external && b.state != b.finalState && bufferCount < 32) {
                bufferBarriers[bufferCount++] = rhi::BufferBarrier{b.external, b.state, b.finalState};
            }
        }
        for (u32 s = 0; s < segments.size(); ++s) submitSegment(s);
        if (textureCount || bufferCount) {
            rhi::cmdBarrier(frameCommands, Span<const rhi::TextureBarrier>(textureBarriers, textureCount),
                            Span<const rhi::BufferBarrier>(bufferBarriers, bufferCount));
        }
    }
    for (u32 w : segmentWaitsOn[static_cast<u32>(lastGraphics)]) {
        rhi::addFrameWait(m_device, {segments[w].queue == C ? rhi::QueueType::Compute : rhi::QueueType::Graphics, segments[w].value});
        ++m_stats.queueSyncs;
    }
    for (u32 s = 0; s < segments.size(); ++s) m_stats.queueSyncs += static_cast<i32>(s) == lastGraphics ? 0 : segmentWaitsOn[s].size();
}

void FrameGraph::describe(String& out) const {
    for (const Pass& pass : m_passes) {
        out.appendFormat("%s%s%s\n", pass.name.cStr(), pass.culled ? " (culled)" : "", pass.async ? " [async compute]" : "");
    }
    out.appendFormat("textures %u -> %u physical, buffers %u -> %u physical, %u barriers\n", m_stats.transientTextures, m_stats.physicalTextures,
                     m_stats.transientBuffers, m_stats.physicalBuffers, m_stats.barriers);
}

} // namespace nt::render
