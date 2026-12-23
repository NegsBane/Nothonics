#include <Nothonics/Editor/Picture.h>

namespace nt::editor {

void Picture::destroy() {
    if (!m_texture) return;
    if (beforeItGoes) beforeItGoes();
    rhi::destroyTexture(m_device, m_texture); // once the GPU is done with it
    m_texture = nullptr;
}

void Picture::setSize(rhi::Device* device, platform::Extent2D size) {
    if (!device || size.width == 0 || size.height == 0) return;
    if (m_texture && rhi::textureDesc(m_texture).width == size.width && rhi::textureDesc(m_texture).height == size.height) return;
    destroy();
    m_device = device;
    rhi::TextureDesc desc;
    desc.format = rhi::swapchainFormat(device);
    desc.width = size.width;
    desc.height = size.height;
    desc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled | rhi::TextureUsage::CopySource;
    desc.debugName = "Picture";
    m_texture = rhi::createTexture(device, desc);
    m_fresh = true;
}

rhi::Texture* Picture::begin(rhi::CommandList* commands) {
    rhi::cmdBarrier(commands, rhi::TextureBarrier{m_texture, m_fresh ? rhi::ResourceState::Undefined : rhi::ResourceState::ShaderRead, rhi::ResourceState::ColorAttachment});
    m_fresh = false;
    return m_texture;
}

void Picture::end(rhi::CommandList* commands) {
    rhi::cmdBarrier(commands, rhi::TextureBarrier{m_texture, rhi::ResourceState::ColorAttachment, rhi::ResourceState::ShaderRead});
}

} // namespace nt::editor
