#pragma once

#include <Nothonics/Gameplay/Localization.h>
#include "EntityTable.h"

#include <Nothonics/Physics/World.h>
#include <Nothonics/Render/WorldPanels.h>
#include <Nothonics/Runtime/Components.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/UiRenderer.h>
#include <Nothonics/UI/View.h>

namespace nt::runtime {

// The user interfaces of UiPanel entities: their frames, pictures and pointer.
// From the camera of the screen through a pixel of it. False where none draws.
bool cameraRay(const ecs::World& world, ecs::Query& cameras, Vec2 screen, Vec2 pixel, Ray& out);
// The other way. False: behind the camera, or none draws to the screen.
bool cameraPixel(const ecs::World& world, ecs::Query& cameras, Vec2 screen, Vec3 point, Vec2& out);

class PanelSync {
public:
    // Without a GPU (null): unseen, but working.
    PanelSync(ecs::World& world, ui::Context& screen, const physics::World& physics, render::WorldPanels* panels, ui::UiRenderer* renderer, const gameplay::Localization& texts);
    ~PanelSync();

    // After the screen's Context::beginFrame, before its endFrame.
    void beginFrames(Vec2 screen, f64 dt, bool centerPointer);
    void endFrames();
    void place(); // after the transforms of the frame
    void draw(rhi::CommandList* commands);
    void updateWindow(platform::Window* window);

    // Like Context::handleEvent, for those that the screen's did not take.
    bool handleEvent(const platform::Event& event);
    void pointerGone(); // it is over something on the screen
    bool ray(Vec2 pixel, Ray& out) const; // through a pixel, from the camera that shows it

    ui::Context* contextOf(Entity entity);
    Entity pointedAt() const { return m_over; }
    Vec2 pointer() const { return m_overAt; }

private:
    struct Record {
        Entity entity;
        UniquePtr<ui::Context> ui;
        render::PanelId panel = render::kInvalidPanel;
        platform::Extent2D size;
        bool open = false; // between beginFrame and endFrame
        u64 drawn = 0;     // hash of what the picture shows
    };
    static platform::Extent2D pixelsOf(const UiPanel& panel);
    void release(Record& record);
    // The nearest one in the way of the ray. With `only`, where the ray meets its plane, also beside the panel.
    bool pick(Vec2 pixel, Entity only, Entity& entity, Vec2& at) const;
    bool send(Entity entity, const platform::Event& event);
    bool point(Vec2 pixel); // moves the pointer there
    void unfocus();

    ecs::World& m_world;
    const gameplay::Localization& m_texts;
    ui::Context& m_screenUi;
    const physics::World& m_physics;
    render::WorldPanels* m_panels;
    ui::UiRenderer* m_renderer;
    EntityTable<Record> m_records;
    mutable ecs::Query m_all;
    mutable ecs::Query m_cameras;
    Vec2 m_screen{1, 1};
    Vec2 m_pixel{};       // of the pointer
    bool m_hasPointer = false;
    bool m_center = false; // the pointer is the middle of the screen
    Entity m_over;  // the panel under the pointer
    Vec2 m_overAt{};
    Entity m_held;  // that took the press
    Entity m_focus; // that took the last press: gets the keys
};

} // namespace nt::runtime
