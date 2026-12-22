#pragma once

// Flat pictures in the world that are drawn anew by the program, such as user interfaces on displays, signs and name
// tags. They glow by themselves in the colors they have, whatever the exposure, and can be transparent.
//
//   WorldPanels panels;  panels.initialize(renderer);  renderer.addFeature(&panels, &scene);
//   const PanelId sign = panels.add(800, 400);
//   panels.place(sign, {.center = {0, 2, -5}, .size = {2, 1}});
//   when it changes, outside of passes: panels.beginDrawing(commands, sign);  ...draw 800 x 400 pixels...  panels.endDrawing(commands, sign);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Render/RenderFeature.h>

namespace nt::render {

class Renderer;

using PanelId = u32;
inline constexpr PanelId kInvalidPanel = 0xFFFFFFFFu;

struct PanelPlace {
    Vec3 center{};
    Quat rotation{};  // the picture faces +z, with +x to the right
    Vec2 size{1, 1};  // meters
    f32 brightness = 1.0f;
    u32 layers = 1;   // see RenderView::layers
    bool visible = true;
    bool twoSided = false; // from behind it looks like glass: mirrored
    bool onTop = false;    // the scene does not hide it
};

class WorldPanels : public RenderFeature {
public:
    // Of the pictures. Colors are premultiplied by alpha, as BlendState::alpha() makes them over nothing.
    static constexpr rhi::Format kFormat = rhi::Format::RGBA8Srgb;

    WorldPanels();
    ~WorldPanels() override;
    bool initialize(Renderer& renderer);
    void shutdown();

    // The picture's size in pixels; nothing is to be seen before it was drawn once.
    PanelId add(u32 width, u32 height);
    void remove(PanelId id);
    void place(PanelId id, const PanelPlace& place);
    platform::Extent2D extent(PanelId id) const;
    // The pass in between draws on an empty, transparent picture of that size.
    void beginDrawing(rhi::CommandList* commands, PanelId id);
    void endDrawing(rhi::CommandList* commands, PanelId id);
    u32 count() const;

    void prepare(FeatureContext& context) override;
    void transparent(FeatureContext& context) override;
    void shiftOrigin(Vec3 offset) override;

private:
    struct Panel {
        rhi::Texture* texture = nullptr; // null: free
        rhi::TextureView* target = nullptr;
        PanelPlace place;
        PanelPlace shown, before; // in this frame and the last one
        bool drawn = false;
        bool known = false; // `before` is
    };
    struct Gpu;

    rhi::Device* m_device = nullptr;
    UniquePtr<Gpu> m_gpu;
    Array<Panel> m_panels;
    Array<u32> m_order;
    u64 m_frame = ~0ull;
};

} // namespace nt::render
