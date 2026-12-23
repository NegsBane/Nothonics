#pragma once

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Editor/Picture.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::editor {

// A small world of its own in which one asset is seen, with a sun, a sky and an eye. Its time passes, unlike that of the scene.
class Stage {
public:
    ~Stage() { stop(); }
    bool start(rhi::Device* device, StringView assetFolder, String* error = nullptr); // null: without pictures
    void stop();
    bool running() const { return m_engine.get() != nullptr; }
    runtime::Engine& engine() { return *m_engine; }
    ecs::World& world() { return m_engine->world(); }
    bool headless() const { return !m_engine || m_engine->headless(); }

    void clear(); // all that was put there
    void look(const render::Camera& from);
    void turnSun(f32 yaw, f32 pitch); // radians
    void setBackdrop(bool sky, LinearColor color = {0, 0, 0, 1}); // without the sky, the world is not drawn either
    void showSun(bool on); // off: for scenes with one of their own
    void update(f64 deltaSeconds);

    Picture picture;
    void setSize(platform::Extent2D size) { picture.setSize(m_device, size); }
    void render(rhi::CommandList* commands); // outside a pass

private:
    rhi::Device* m_device = nullptr;
    UniquePtr<runtime::Engine> m_engine;
    ecs::Entity m_sun, m_eye;
};

} // namespace nt::editor
