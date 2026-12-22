#pragma once

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// The views of UiScreens: over the picture, under the windows of Engine::ui().
class ScreenSync {
public:
    explicit ScreenSync(ecs::World& world);

    // True if one took it. The ones in front come first.
    bool handleEvent(const platform::Event& event);
    // The mouse is over one of them.
    bool covered() const { return m_covered; }
    void pointerGone(); // to something in front of them
    void update(Vec2 screen, f32 scale, f64 dt);
    void draw(ui::DrawList& list);

private:
    struct Shown {
        Entity entity;
        i32 order = 0;
    };
    ui::View* viewOf(Entity entity) const; // if it is there and visible

    ecs::World& m_world;
    ecs::Query m_all;
    bool m_covered = false;
    Array<Shown> m_shown; // from back to front
};

} // namespace nt::runtime
