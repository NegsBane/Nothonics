#pragma once

#include <Game/Demo.h>

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/FlyCamera.h>

namespace sandbox {

// A level that is made of files alone (Sandbox/Assets): a scene with prefabs, models, materials, a material shader, terrain
// and collision shapes. While the Sandbox is developed it reads them as they are and shows changes at once; for release and
// on the Web they come from Sandbox.ntpak, as NtCook has converted them.
//
// Space or gamepad A throws a crate, R starts over; the camera flies as in the Rendering demo.
class IslandDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onStop(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    bool rendersScene() const override { return true; }
    void onRenderScene(DemoContext& context, nt::rhi::CommandList* commands, nt::rhi::Texture* target) override;
    void onRender(DemoContext&, nt::rhi::CommandList*) override {}
    void onUi(DemoContext& context, nt::ui::Context& ui) override;
    void setAutorun(nt::u32 seconds) override { m_autorun = seconds > 0; }
    bool loading() const override;

private:
    void start();
    void throwCrate();

    nt::UniquePtr<nt::runtime::Engine> m_engine;
    nt::runtime::FlyCamera m_camera;
    nt::input::Action* m_throw = nullptr;
    nt::input::Action* m_restart = nullptr;
    nt::asset::AssetHandle<nt::runtime::SceneData> m_level, m_crate;
    nt::ecs::Entity m_eye, m_root;
    nt::Array<nt::ecs::Entity> m_thrown;
    nt::StringView m_message;
    bool m_fromFiles = false, m_autorun = false;
    nt::u32 m_frames = 0;
};

} // namespace sandbox
