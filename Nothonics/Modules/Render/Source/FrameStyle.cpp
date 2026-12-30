#include "FrameContext.h"

namespace nt::render {

using namespace rhi;

// The lines of ArtStyle::Anime, from depth and normals onto the light of what is opaque.
void addInk(FrameContext& f) {
    if (f.settings.style != ArtStyle::Anime || f.settings.anime.lineWidth <= 0.0f || f.capture) return;
    Handles& h = f.h;
    FrameContext* fp = &f;
    f.r->graph->addPass(
        "Ink",
        [&](FrameGraph::Builder& b) {
            b.read(h.depth, ResourceState::ShaderRead);
            b.read(h.normals, ResourceState::ShaderRead);
            readFrameInputs(f, b);
            b.write(h.hdr, ResourceState::ColorAttachment);
        },
        [fp](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            CommandList* cmd = ctx.commands();
            const ColorAttachment color{ctx.view(fc.h.hdr), LoadOp::Load, StoreOp::Store, {}};
            RenderingDesc pass;
            pass.colors = {&color, 1};
            const BindGroupEntry entries[] = {textureEntry(0, ctx.view(fc.h.depth)), textureEntry(1, ctx.view(fc.h.normals))};
            cmdBeginRendering(cmd, pass);
            cmdBindPipeline(cmd, fc.r->inkPipeline);
            cmdBindGroup(cmd, 0, fc.frameGroup);
            cmdBindGroup(cmd, 1, fc.sceneGroup);
            cmdBindGroup(cmd, 2, transientGroup(fc, fc.r->inkLayout, entries, "Ink"));
            cmdDraw(cmd, 3);
            cmdEndRendering(cmd);
        });
}

} // namespace nt::render
