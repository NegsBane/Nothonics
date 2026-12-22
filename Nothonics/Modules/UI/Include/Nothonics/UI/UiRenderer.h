#pragma once

#include <Nothonics/Core/Result.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::ui {

// Draws DrawLists: every frame prepare() outside a pass, then render() in one.
class UiRenderer {
public:
    // colorFormat: the target's (Undefined: the swapchain's). For sRGB it has to convert from linear when written.
    Result<void> initialize(rhi::Device* device, rhi::Format colorFormat = rhi::Format::Undefined,
                            rhi::ColorSpace colorSpace = rhi::ColorSpace::SrgbNonLinear);
    void shutdown(); // the device must be idle

    // The texture must be in ShaderRead when the UI is drawn, and outlive the image. Its alpha is not premultiplied.
    ImageId addImage(rhi::TextureView* view, bool pixelArt = false);
    void removeImage(ImageId image);

    // Copies new glyphs to the GPU. With one atlas for all calls.
    void prepare(rhi::CommandList* commands, GlyphAtlas& atlas);
    // Leaves the scissor at the whole target, whose size this is.
    void render(rhi::CommandList* commands, const DrawList& list, platform::Extent2D target);
    // The same into an RGBA8Srgb texture, whatever the format above. Over a transparent one, colors get premultiplied.
    void renderToTexture(rhi::CommandList* commands, const DrawList& list, platform::Extent2D target);

    f32 paperWhite = 200.0f; // nits of white on HDR displays

private:
    void createAtlas(u32 height);
    rhi::Pipeline* createPipeline(rhi::Format format);
    void draw(rhi::CommandList* commands, const DrawList& list, platform::Extent2D target, rhi::Pipeline* pipeline, rhi::ColorSpace space);
    rhi::BindGroup* createImageGroup(rhi::TextureView* view, bool pixelArt);

    rhi::Device* m_device = nullptr;
    rhi::ColorSpace m_colorSpace = rhi::ColorSpace::SrgbNonLinear;
    rhi::ShaderModule* m_vertex = nullptr;
    rhi::ShaderModule* m_fragment = nullptr;
    rhi::BindGroupLayout* m_groupLayout = nullptr;
    rhi::PipelineLayout* m_layout = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    rhi::Pipeline* m_texturePipeline = nullptr; // once it is needed
    rhi::Sampler* m_linear = nullptr;
    rhi::Sampler* m_nearest = nullptr;
    rhi::Texture* m_atlas = nullptr;
    rhi::BindGroup* m_atlasGroup = nullptr;
    u32 m_atlasHeight = 0;
    bool m_atlasNew = false; // no contents yet
    rhi::Texture* m_white = nullptr;
    Array<rhi::BindGroup*> m_images; // by id; 0 is white
};

} // namespace nt::ui
