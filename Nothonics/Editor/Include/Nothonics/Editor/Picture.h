#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::editor {

// A texture that another engine draws into, for a part of the editor's window.
class Picture {
public:
    ~Picture() { destroy(); }
    // Another size is a new texture. Before anything draws the old one in this frame.
    void setSize(rhi::Device* device, platform::Extent2D size);
    rhi::TextureView* view() const { return m_texture ? rhi::textureView(m_texture) : nullptr; }
    bool empty() const { return m_texture == nullptr; }
    bool fresh() const { return m_fresh; } // nothing is in it yet
    void destroy();
    // Whoever shows it has to let go of it.
    Delegate<void()> beforeItGoes;
    // Around the drawing: it is ready to be read afterwards.
    rhi::Texture* begin(rhi::CommandList* commands);
    void end(rhi::CommandList* commands);

private:
    rhi::Device* m_device = nullptr;
    rhi::Texture* m_texture = nullptr;
    bool m_fresh = false;
};

} // namespace nt::editor
