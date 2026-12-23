#pragma once

#include <Game/Demo.h>
#include <Game/FreeCamera.h>

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/UI/Context.h>

namespace sandbox {

// What demos with a world in 3D have in common: an Engine with sun and sky, a camera that flies, simple things to build
// with, and a window. A demo adds what it is about.
class WorldDemo : public Demo {
public:
    explicit WorldDemo(const char* title) : m_title(title) {}

    bool onStart(DemoContext& context) final;
    void onStop(DemoContext& context) final;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) final;
    bool rendersScene() const final { return true; }
    void onRenderScene(DemoContext&, nt::rhi::CommandList* commands, nt::rhi::Texture* target) final { m_engine->render(commands, target); }
    void onRender(DemoContext&, nt::rhi::CommandList*) override {}
    void onUi(DemoContext& context, nt::ui::Context& ui) override;
    void setAutorun(nt::u32 seconds) final { m_unattended = seconds > 0; }

protected:
    using Entity = nt::ecs::Entity;

    // --- What a demo is made of. All but build() and widgets() may be left out.
    virtual bool flat() const { return false; }    // 2D: no sun and sky, and `center` and `viewHeight` instead of the camera
    virtual void describe(nt::runtime::EngineDesc&) {}
    virtual bool build() = 0;                      // the world, once
    virtual void frame(nt::f32) {}                 // real time, before the engine
    virtual void step(nt::f32) {}                  // each fixed step, before the physics
    virtual void follow(nt::f32) {}                // everything is where it will be drawn: for cameras
    virtual void widgets(nt::ui::Context& ui) = 0; // of its window
    virtual void overlay(nt::ui::Context&) {}      // besides that
    virtual bool framed() const { return true; }   // false: no window; games draw their own
    virtual void clear() {}                        // what must go before the engine

    nt::runtime::Engine& engine() { return *m_engine; }
    nt::ecs::World& world() { return m_engine->world(); }
    nt::physics::World& physics() { return m_engine->physics(); }
    nt::input::InputContext& controls() { return *m_controls; }
    nt::input::Action* button(const char* name, nt::platform::Key key, nt::platform::GamepadButton pad = nt::platform::GamepadButton::Count);
    void leaveDemo() { m_leaves = true; } // back to the selector
    bool unattended() const { return m_unattended; }
    nt::u32 frames() const { return m_frames; }
    nt::f32 seconds() const { return static_cast<nt::f32>(m_engine->time().elapsed); }

    // --- Things to build with. Materials and meshes that are the same are made once.
    nt::render::MaterialId paint(nt::u32 srgb, nt::f32 roughness = 0.6f, nt::f32 metallic = 0.0f);
    nt::render::MaterialId glow(nt::u32 srgb, nt::f32 nits);
    nt::render::MeshId cube(nt::Vec3 size) { return mesh(0, size); }
    nt::render::MeshId sphere(nt::f32 radius) { return mesh(1, {radius, 0, 0}); }
    nt::render::MeshId capsule(nt::f32 radius, nt::f32 halfHeight) { return mesh(2, {radius, halfHeight, 0}); }
    nt::render::MeshId cylinder(nt::f32 radius, nt::f32 height) { return mesh(3, {radius, height, 0}); }
    // Mass 0: does not move.
    Entity block(nt::Vec3 at, nt::Vec3 size, nt::render::MaterialId material, nt::f32 mass = 0.0f, nt::Quat turned = {});
    Entity ball(nt::Vec3 at, nt::f32 radius, nt::render::MaterialId material, nt::f32 mass = 0.0f);
    Entity pill(nt::Vec3 at, nt::f32 radius, nt::f32 halfHeight, nt::render::MaterialId material, nt::f32 mass = 0.0f, nt::Quat turned = {});
    Entity thing(nt::Vec3 at, nt::physics::Shape shape, nt::render::MeshId mesh, nt::render::MaterialId material, nt::f32 mass, nt::Quat turned = {});
    Entity decor(nt::Vec3 at, nt::render::MeshId mesh, nt::render::MaterialId material, nt::Quat turned = {}); // only to see
    Entity ground(nt::f32 size, nt::u32 light = 0x9AA3AD, nt::u32 dark = 0x7C8590); // tiles of 1 m, at height 0
    void setSun(nt::f32 elevation, nt::f32 azimuth, nt::f32 lux = 100000.0f, nt::u32 srgb = 0xFFFAF2);

    // --- The camera. While `free` is set, the player flies it; otherwise the demo sets `look`.
    FreeCamera camera;
    bool free = true;
    nt::Transform look;
    nt::render::Camera& lens();
    nt::Vec2 center{};          // 2D
    nt::f32 viewHeight = 12.0f; // world units
    nt::Vec2 mouse2D() const;   // where the mouse is in a 2D world
    Entity eye() const { return m_eye; }
    // The mouse turns the view, without a button, until Tab or the end of the demo gives it back.
    void captureMouse(bool capture);
    bool mouseCaptured() const { return m_captured; }
    nt::Vec2 lookInput(nt::f32 dt) const; // radians to turn by: mouse, right stick, finger
    bool rayFromMouse(nt::Ray& ray);

    // --- Words on the screen, over the picture. size: of the letters, in pixels of a screen that is 1080 high.
    nt::Vec2 screenSize() const;
    static constexpr nt::ui::Color kWhite = nt::ui::Color::hex(0xFFFFFF);
    void write(nt::ui::Context& ui, nt::Vec2 at, nt::f32 size, nt::StringView text, nt::ui::Color color = kWhite, nt::ui::TextAlign align = nt::ui::TextAlign::Center);
    void reticle(nt::ui::Context& ui); // in the middle, where fire() aims
    void writeAt(nt::ui::Context& ui, nt::Vec3 at, nt::f32 size, nt::StringView text, nt::ui::Color color = kWhite); // in the world
    bool onScreen(nt::Vec3 at, nt::Vec2& pixel);

    // --- For the small games
    // A title, some text and choices to click. True when one is taken; confirm takes the first.
    bool menu(nt::ui::Context& ui, nt::StringView title, nt::StringView text, nt::Span<const char* const> choices, nt::u32& chosen, bool confirm);
    void hearts(nt::ui::Context& ui, nt::u32 left, nt::u32 all); // at the top left
    static nt::String timeText(nt::f32 seconds);
    void showMouse(); // for menus: clicks do not take the mouse again

    nt::Vec2 panel{16, 16}; // where the window opens

    // --- Hands. The left mouse button takes loose bodies and drags them along, when `takes` is set.
    bool takes = false;
    nt::physics::RayHit pointed;  // what the mouse is over
    bool points = false;          // at something
    Entity fire(nt::f32 radius = 0.3f, nt::f32 mass = 60.0f, nt::f32 speed = 28.0f); // a ball from the camera; old ones go
    void blast(nt::Vec3 at, nt::f32 radius = 5.0f, nt::f32 speed = 11.0f);
    void forgetShots();

private:
    nt::render::MeshId mesh(nt::u32 kind, nt::Vec3 size);
    struct MeshKey {
        nt::u32 kind;
        nt::Vec3 size;
        nt::render::MeshId id;
    };
    struct PaintKey {
        nt::u32 color;
        nt::f32 roughness, metallic, nits;
        nt::render::MaterialId id;
    };
    const char* m_title;
    nt::UniquePtr<nt::runtime::Engine> m_engine;
    nt::platform::Window* m_window = nullptr;
    nt::input::InputContext* m_controls = nullptr;
    nt::input::Action* m_turn = nullptr;
    nt::Array<MeshKey> m_meshes;
    nt::Array<PaintKey> m_paints;
    Entity m_eye, m_sun;
    bool m_unattended = false, m_captured = false, m_wantsCapture = false, m_leaves = false;
    nt::u32 m_frames = 0;

    void drag();
    void pull();
    nt::input::Action* m_take = nullptr;
    nt::physics::BodyId m_held;
    nt::Vec3 m_grip{}, m_goal{}; // on the body, and where to
    nt::f32 m_reach = 0.0f;
    nt::Array<Entity> m_shots;
};

} // namespace sandbox
