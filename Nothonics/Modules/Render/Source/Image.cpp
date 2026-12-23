#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Render/Image.h>

namespace nt::render {

namespace {

u8 toByte(f32 v) { return static_cast<u8>(clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

} // namespace

bool writePng(const char* path, const Image& image) {
    Array<u8> png;
    asset::encodePng(image, png);
    return platform::writeFile(path, png.data(), png.size()) == platform::FileError::None;
}

TextureCapture::~TextureCapture() {
    if (m_buffer) rhi::destroyBuffer(m_device, m_buffer);
}

void TextureCapture::start(rhi::Device* device, rhi::CommandList* commands, rhi::Texture* texture, rhi::ResourceState state) {
    if (m_buffer) rhi::destroyBuffer(m_device, m_buffer);
    const rhi::TextureDesc& desc = rhi::textureDesc(texture);
    m_device = device;
    m_value = 0;
    m_format = desc.format;
    m_width = desc.width;
    m_height = desc.height;
    m_pitch = (rhi::formatRowBytes(desc.format, desc.width) + 255) & ~255u;
    rhi::BufferDesc bufferDesc;
    bufferDesc.size = static_cast<u64>(m_pitch) * m_height;
    bufferDesc.usage = rhi::BufferUsage::CopyDest;
    bufferDesc.memory = rhi::MemoryType::Readback;
    bufferDesc.debugName = "Texture capture";
    m_buffer = rhi::createBuffer(device, bufferDesc);
    rhi::cmdBarrier(commands, rhi::TextureBarrier{texture, state, rhi::ResourceState::CopySource, 0, 1, 0, 1});
    rhi::TextureRegion region;
    rhi::cmdCopyTextureToBuffer(commands, texture, region, m_buffer, 0, m_pitch);
    rhi::cmdBarrier(commands, rhi::TextureBarrier{texture, rhi::ResourceState::CopySource, state, 0, 1, 0, 1});
}

bool TextureCapture::poll(Image& image) {
    if (!m_buffer) return false;
    if (m_value == 0) m_value = rhi::lastSubmittedValue(m_device, rhi::QueueType::Graphics);
    if (!rhi::isComplete(m_device, rhi::QueueType::Graphics, m_value)) return false;
    const u8* data = static_cast<const u8*>(rhi::readbackData(m_device, m_buffer));
    if (!data) return false;
    image = Image{}; // 8-bit RGBA
    image.width = m_width;
    image.height = m_height;
    image.pixels.resize(m_width * m_height * 4);
    for (u32 y = 0; y < m_height; ++y) {
        const u8* row = data + static_cast<u64>(y) * m_pitch;
        u8* out = image.pixels.data() + static_cast<u64>(y) * m_width * 4;
        for (u32 x = 0; x < m_width; ++x) {
            switch (m_format) {
            case rhi::Format::BGRA8Unorm:
            case rhi::Format::BGRA8Srgb:
                out[x * 4 + 0] = row[x * 4 + 2];
                out[x * 4 + 1] = row[x * 4 + 1];
                out[x * 4 + 2] = row[x * 4 + 0];
                out[x * 4 + 3] = row[x * 4 + 3];
                break;
            case rhi::Format::RGBA16Float: {
                const u16* h = reinterpret_cast<const u16*>(row) + x * 4;
                for (u32 c = 0; c < 4; ++c) out[x * 4 + c] = toByte(halfToFloat(h[c]));
                break;
            }
            case rhi::Format::RGBA32Float: {
                const f32* f = reinterpret_cast<const f32*>(row) + x * 4;
                for (u32 c = 0; c < 4; ++c) out[x * 4 + c] = toByte(f[c]);
                break;
            }
            case rhi::Format::R32Float:
            case rhi::Format::D32Float: {
                const f32 v = reinterpret_cast<const f32*>(row)[x];
                out[x * 4 + 0] = out[x * 4 + 1] = out[x * 4 + 2] = toByte(v);
                out[x * 4 + 3] = 255;
                break;
            }
            default:
                for (u32 c = 0; c < 4; ++c) out[x * 4 + c] = row[x * 4 + c];
                break;
            }
        }
    }
    rhi::destroyBuffer(m_device, m_buffer);
    m_buffer = nullptr;
    return true;
}

bool captureTexture(rhi::Device* device, rhi::Texture* texture, rhi::ResourceState state, Image& image) {
    TextureCapture capture;
    rhi::CommandList* commands = rhi::beginCommandList(device, rhi::QueueType::Graphics, "Capture");
    if (!commands) return false;
    capture.start(device, commands, texture, state);
    rhi::waitForValue(device, rhi::QueueType::Graphics, rhi::submit(device, commands));
    return capture.poll(image);
}

} // namespace nt::render
