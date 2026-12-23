#pragma once

#include <Game/Demo.h>

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/AudioPanel.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/FlyCamera.h>

namespace sandbox {

// A courtyard that shows what the renderer does: metal/roughness materials from smooth to rough, textures with
// relief, glass, glowing things, sun and lamps with shadows, a reflection probe, sparks, and falling crates.
//
// 1 to 4 (gamepad D-pad left and right): quality; T: time of day; L: lamps; F: forward or deferred; G: drops the
// crates again; Space: pause; N: single step; H: hides the panel. See nt::runtime::FlyCamera for moving around.
class RenderingDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onStop(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    bool rendersScene() const override { return true; }
    void onRenderScene(DemoContext& context, nt::rhi::CommandList* commands, nt::rhi::Texture* target) override;
    void onRender(DemoContext&, nt::rhi::CommandList*) override {}
    void onUi(DemoContext& context, nt::ui::Context& ui) override;

    // Runs unattended: every quality and time of day, with a moving camera.
    void setAutorun(nt::u32 seconds) override;

private:
    static constexpr nt::u32 kLamps = 3;
    static constexpr nt::u32 kCrates = 12;

    void buildScene();
    void setupInput();
    void update(); // a system of the engine, after input and physics
    void setQuality(nt::u32 preset);
    void setTime(nt::u32 time);
    void dropCrates();
    nt::runtime::Entity add(nt::Vec3 position, nt::render::MeshId mesh, nt::render::MaterialId material);

    nt::UniquePtr<nt::runtime::Engine> m_engine;
    nt::runtime::FlyCamera m_camera;
    nt::audio::SoundEvent m_knocks; // of the crates
    nt::runtime::AudioPanel m_audioPanel;
    nt::ecs::EventCursor<nt::runtime::CollisionEvent> m_collisions;
    nt::input::Action* m_quality[4] = {};
    nt::input::Action* m_nextQuality = nullptr;
    nt::input::Action* m_nextTime = nullptr;
    nt::input::Action* m_toggleLamps = nullptr;
    nt::input::Action* m_togglePath = nullptr;
    nt::input::Action* m_drop = nullptr;
    nt::input::Action* m_pause = nullptr;
    nt::input::Action* m_singleStep = nullptr;
    nt::input::Action* m_togglePanel = nullptr;

    nt::runtime::Entity m_view, m_sun, m_probe;
    nt::runtime::Entity m_lamps[kLamps], m_bulbs[kLamps], m_crates[kCrates];
    nt::u32 m_preset = 2;
    nt::u32 m_time = 0;
    bool m_lampsOn = true;
    bool m_panel = true;
    bool m_deferred = false;
    nt::f64 m_smoothedFrame = 1.0 / 60.0; // seconds
    nt::f64 m_autorun = 0.0;              // planned length, 0: interactive
    nt::f64 m_autorunTime = 0.0;
};

} // namespace sandbox
