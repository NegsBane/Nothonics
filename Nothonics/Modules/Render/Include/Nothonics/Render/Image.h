#pragma once

// Reading textures back from the GPU, for screenshots and captures.

#include <Nothonics/Asset/Image.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

using asset::Image;

bool writePng(const char* path, const Image& image);

// Asynchronous texture readback: start() records a copy of mip 0 (layer 0); poll() returns true
// once the pixels are in `image`; call it only after the commands were submitted (a later frame). RGBA8, BGRA8 (swizzled), RGBA16F and RGBA32F (tonemapped by
// clamping) are converted to 8-bit RGBA.
class TextureCapture {
public:
    void start(rhi::Device* device, rhi::CommandList* commands, rhi::Texture* texture, rhi::ResourceState state);
    bool poll(Image& image);
    bool pending() const { return m_buffer != nullptr; }
    ~TextureCapture();

private:
    rhi::Device* m_device = nullptr;
    rhi::Buffer* m_buffer = nullptr;
    rhi::Format m_format = rhi::Format::Undefined;
    u32 m_width = 0;
    u32 m_height = 0;
    u32 m_pitch = 0;
    u64 m_value = 0; // of the graphics queue: the copy is done
};

// Blocking capture for tests and tools on the desktop (the Web must use TextureCapture).
bool captureTexture(rhi::Device* device, rhi::Texture* texture, rhi::ResourceState state, Image& image);

} // namespace nt::render
