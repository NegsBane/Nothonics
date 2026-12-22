#include "WebGpuInternal.h"

namespace nt::rhi {

void recordMarker(Device* device, const char* name);

// WebGPU tracks resource states itself.
void cmdBarrier(CommandList*, Span<const TextureBarrier>, Span<const BufferBarrier>) {}
void cmdLocalReadBarrier(CommandList*) {}

void cmdBeginRendering(CommandList* commands, const RenderingDesc& desc) {
    NT_ASSERT(!commands->rendering, "cmdBeginRendering inside a render pass");
    Words& w = commands->words;
    if (desc.debugName) {
        w.op(Op::PushGroup);
        w.string(desc.debugName);
    }
    w.op(Op::BeginRenderPass);
    w.u(desc.colors.size());
    for (const ColorAttachment& c : desc.colors) {
        w.u(c.view->handle);
        w.u(c.load == LoadOp::Load ? 0 : 1); // WebGPU has no "don't care" load: clear is as cheap
        w.u(c.store == StoreOp::Store ? 0 : 1);
        w.f(c.clear.r);
        w.f(c.clear.g);
        w.f(c.clear.b);
        w.f(c.clear.a);
        w.u(c.resolve ? c.resolve->handle : 0);
    }
    const DepthAttachment& d = desc.depth;
    w.u(d.view ? d.view->handle : 0);
    w.u(d.load == LoadOp::Load ? 0 : 1);
    w.u(d.store == StoreOp::Store ? 0 : 1);
    w.f(d.clearDepth);
    w.u(d.clearStencil);
    w.u(d.readOnly ? 1 : 0);
    w.u(d.view && hasStencil(d.view->desc.format) ? 1 : 0);
    w.u(desc.occlusionQueries ? desc.occlusionQueries->handle : 0);
    w.u(desc.timestamps ? desc.timestamps->handle : 0);
    w.u(desc.timestampBegin);
    w.u(desc.timestampEnd);
    commands->rendering = true;
    commands->renderingMarker = desc.debugName != nullptr;
}

void cmdEndRendering(CommandList* commands) {
    NT_ASSERT(commands->rendering, "cmdEndRendering without cmdBeginRendering");
    commands->words.op(Op::EndRenderPass);
    commands->rendering = false;
    if (commands->renderingMarker) commands->words.op(Op::PopGroup);
    commands->renderingMarker = false;
}

void cmdBeginSwapchainPass(CommandList* commands, LinearColor clearColor) {
    TextureView* view = swapchainView(commands->device);
    NT_ASSERT(view, "cmdBeginSwapchainPass needs a swapchain image");
    ColorAttachment color;
    color.view = view;
    color.clear = clearColor;
    RenderingDesc desc;
    desc.colors = Span<const ColorAttachment>(&color, 1);
    cmdBeginRendering(commands, desc);
}

void cmdEndPass(CommandList* commands) { cmdEndRendering(commands); }

void cmdSetViewport(CommandList* commands, f32 x, f32 y, f32 width, f32 height, f32 minDepth, f32 maxDepth) {
    Words& w = commands->words;
    w.op(Op::SetViewport);
    w.f(x);
    w.f(y);
    w.f(width);
    w.f(height);
    w.f(minDepth);
    w.f(maxDepth);
}

void cmdSetScissor(CommandList* commands, i32 x, i32 y, u32 width, u32 height) {
    Words& w = commands->words;
    w.op(Op::SetScissor);
    w.u(static_cast<u32>(x));
    w.u(static_cast<u32>(y));
    w.u(width);
    w.u(height);
}

void cmdBindPipeline(CommandList* commands, Pipeline* pipeline) {
    commands->pipeline = pipeline;
    commands->words.op(Op::SetPipeline);
    commands->words.u(pipeline->handle);
    commands->words.u(pipeline->compute ? 1 : 0);
}

void cmdBindGroup(CommandList* commands, u32 index, BindGroup* group, Span<const u32> dynamicOffsets) {
    Words& w = commands->words;
    w.op(Op::SetBindGroup);
    w.u(index);
    w.u(group->handle);
    w.u(dynamicOffsets.size());
    for (u32 offset : dynamicOffsets) w.u(offset);
}

void cmdPushConstants(CommandList* commands, const void* data, u32 size, u32 offset) {
    NT_ASSERT(commands->pipeline && offset + size <= commands->pipeline->layout->pushConstantSize, "Push constants exceed the pipeline layout");
    commands->words.op(Op::SetImmediates);
    commands->words.u(offset);
    commands->words.bytes(data, size);
}

void cmdBindVertexBuffer(CommandList* commands, u32 slot, Buffer* buffer, u64 offset) {
    Words& w = commands->words;
    w.op(Op::SetVertexBuffer);
    w.u(slot);
    w.u(buffer->handle);
    w.u64(offset);
}

void cmdBindIndexBuffer(CommandList* commands, Buffer* buffer, u64 offset, IndexType type) {
    Words& w = commands->words;
    w.op(Op::SetIndexBuffer);
    w.u(buffer->handle);
    w.u(type == IndexType::UInt16 ? 0 : 1);
    w.u64(offset);
}

void cmdDraw(CommandList* commands, u32 vertexCount, u32 instanceCount, u32 firstVertex, u32 firstInstance) {
    Words& w = commands->words;
    w.op(Op::Draw);
    w.u(vertexCount);
    w.u(instanceCount);
    w.u(firstVertex);
    w.u(firstInstance);
}

void cmdDrawIndexed(CommandList* commands, u32 indexCount, u32 instanceCount, u32 firstIndex, i32 vertexOffset, u32 firstInstance) {
    Words& w = commands->words;
    w.op(Op::DrawIndexed);
    w.u(indexCount);
    w.u(instanceCount);
    w.u(firstIndex);
    w.i(vertexOffset);
    w.u(firstInstance);
}

static void indirect(CommandList* commands, Op op, Buffer* args, u64 offset, u32 count, u32 stride) {
    Words& w = commands->words;
    w.op(op);
    w.u(args->handle);
    w.u64(offset);
    w.u(count);
    w.u(stride);
}

void cmdDrawIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount, u32 stride) {
    indirect(commands, Op::DrawIndirect, args, offset, drawCount, stride);
}
void cmdDrawIndexedIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount, u32 stride) {
    indirect(commands, Op::DrawIndexedIndirect, args, offset, drawCount, stride);
}
void cmdDrawIndexedIndirectCount(CommandList*, Buffer*, u64, Buffer*, u64, u32, u32) {
    NT_ASSERT(false, "GPU draw counts are not supported on the Web tier (Features::drawIndirectCount)");
}
void cmdDrawMeshTasks(CommandList*, u32, u32, u32) { NT_ASSERT(false, "No mesh shaders on the Web tier"); }
void cmdDrawMeshTasksIndirect(CommandList*, Buffer*, u64, u32, u32) { NT_ASSERT(false, "No mesh shaders on the Web tier"); }

void cmdDispatch(CommandList* commands, u32 x, u32 y, u32 z) {
    Words& w = commands->words;
    w.op(Op::Dispatch);
    w.u(x);
    w.u(y);
    w.u(z);
}

void cmdDispatchIndirect(CommandList* commands, Buffer* args, u64 offset) {
    Words& w = commands->words;
    w.op(Op::DispatchIndirect);
    w.u(args->handle);
    w.u64(offset);
}

void cmdCopyBuffer(CommandList* commands, Buffer* source, u64 sourceOffset, Buffer* dest, u64 destOffset, u64 size) {
    Words& w = commands->words;
    w.op(Op::CopyBuffer);
    w.u(source->handle);
    w.u64(sourceOffset);
    w.u(dest->handle);
    w.u64(destOffset);
    w.u64(size);
}

static void textureCopy(CommandList* commands, Op op, Buffer* buffer, u64 offset, u32 bytesPerRow, Texture* texture, const TextureRegion& region) {
    const TextureDesc& t = texture->desc;
    const bool volume = t.type == TextureType::Texture3D;
    const u32 width = region.width ? region.width : mipExtent(t.width, region.mip) - region.x;
    const u32 height = region.height ? region.height : mipExtent(t.height, region.mip) - region.y;
    const u32 depth = volume ? (region.depth ? region.depth : mipExtent(t.depth, region.mip) - region.z) : region.layerCount;
    const FormatInfo& info = formatInfo(t.format);
    Words& w = commands->words;
    w.op(op);
    w.u(buffer->handle);
    w.u64(offset);
    w.u(bytesPerRow ? bytesPerRow : formatRowBytes(t.format, width));
    w.u((height + info.blockHeight - 1) / info.blockHeight);
    w.u(texture->handle);
    w.u(region.mip);
    w.u(region.x);
    w.u(region.y);
    w.u(volume ? region.z : region.baseLayer);
    w.u(width);
    w.u(height);
    w.u(depth);
    w.u(isDepthFormat(t.format) ? 1 : 0);
}

void cmdCopyBufferToTexture(CommandList* commands, Buffer* source, u64 offset, u32 bytesPerRow, Texture* dest, const TextureRegion& region) {
    textureCopy(commands, Op::CopyBufferToTexture, source, offset, bytesPerRow, dest, region);
}

void cmdCopyTextureToBuffer(CommandList* commands, Texture* source, const TextureRegion& region, Buffer* dest, u64 offset, u32 bytesPerRow) {
    textureCopy(commands, Op::CopyTextureToBuffer, dest, offset, bytesPerRow, source, region);
}

void cmdCopyTexture(CommandList* commands, Texture* source, const TextureRegion& s, Texture* dest, const TextureRegion& d) {
    const TextureDesc& t = source->desc;
    const bool volume = t.type == TextureType::Texture3D;
    Words& w = commands->words;
    w.op(Op::CopyTextureToTexture);
    w.u(source->handle);
    w.u(s.mip);
    w.u(s.x);
    w.u(s.y);
    w.u(volume ? s.z : s.baseLayer);
    w.u(dest->handle);
    w.u(d.mip);
    w.u(d.x);
    w.u(d.y);
    w.u(dest->desc.type == TextureType::Texture3D ? d.z : d.baseLayer);
    w.u(s.width ? s.width : mipExtent(t.width, s.mip) - s.x);
    w.u(s.height ? s.height : mipExtent(t.height, s.mip) - s.y);
    w.u(volume ? (s.depth ? s.depth : mipExtent(t.depth, s.mip) - s.z) : s.layerCount);
}

void cmdFillBuffer(CommandList* commands, Buffer* buffer, u64 offset, u64 size, u32 value) {
    NT_ASSERT(value == 0, "The WebGPU backend fills buffers only with zero");
    (void)value;
    Words& w = commands->words;
    w.op(Op::ClearBuffer);
    w.u(buffer->handle);
    w.u64(offset);
    w.u64(size == ~0ull ? buffer->size - offset : size);
}

void cmdGenerateMips(CommandList* commands, Texture* texture, ResourceState) {
    commands->words.op(Op::GenerateMips);
    commands->words.u(texture->handle);
}

void cmdResetQueries(CommandList*, QueryPool*, u32, u32) {}

void cmdWriteTimestamp(CommandList* commands, QueryPool* pool, u32 index) {
    commands->words.op(Op::WriteTimestamp);
    commands->words.u(pool->handle);
    commands->words.u(index);
}

void cmdBeginQuery(CommandList* commands, QueryPool*, u32 index) {
    commands->words.op(Op::BeginOcclusion);
    commands->words.u(index);
}

void cmdEndQuery(CommandList* commands, QueryPool*, u32) { commands->words.op(Op::EndOcclusion); }

void cmdResolveQueries(CommandList* commands, QueryPool* pool, u32 first, u32 count) {
    commands->words.op(Op::ResolveQueries);
    commands->words.u(pool->handle);
    commands->words.u(first);
    commands->words.u(count);
}

void cmdBeginMarker(CommandList* commands, const char* name, LinearColor) {
    commands->words.op(Op::PushGroup);
    commands->words.string(name);
    ++commands->markerDepth;
    recordMarker(commands->device, name);
}

void cmdEndMarker(CommandList* commands) {
    NT_ASSERT(commands->markerDepth > 0, "cmdEndMarker without cmdBeginMarker");
    commands->words.op(Op::PopGroup);
    --commands->markerDepth;
}

void cmdInsertMarker(CommandList* commands, const char* name, LinearColor) {
    commands->words.op(Op::InsertMarker);
    commands->words.string(name);
}

} // namespace nt::rhi
