#include "ScreenSync.h"

#include <Nothonics/Core/Algorithm.h>

namespace nt::runtime {

ScreenSync::ScreenSync(ecs::World& world) : m_world(world) { m_all = world.query(ecs::QueryDesc().read<UiScreen>()); }

ui::View* ScreenSync::viewOf(Entity entity) const {
    const UiScreen* screen = m_world.get<UiScreen>(entity);
    return screen && screen->visible ? screen->view : nullptr;
}

bool ScreenSync::handleEvent(const platform::Event& event) {
    using platform::EventType;
    const bool move = event.type == EventType::MouseMove;
    if (move || event.type == EventType::MouseLeave) m_covered = false;
    bool taken = false;
    for (u32 i = m_shown.size(); i-- > 0;) {
        ui::View* const view = viewOf(m_shown[i].entity);
        if (!view || !m_world.get<UiScreen>(m_shown[i].entity)->takesInput) continue;
        if (move && m_covered) { // by one that is in front of it
            platform::Event leave{};
            leave.type = EventType::MouseLeave;
            view->handleEvent(leave);
            continue;
        }
        const bool took = view->handleEvent(event);
        if (move) {
            taken = taken || took;
            m_covered = took || view->covers({static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)});
        } else if (took && event.type != EventType::FocusLost && event.type != EventType::MouseLeave) { // those are for all
            return true;
        }
    }
    return taken;
}

void ScreenSync::pointerGone() {
    m_covered = false;
    platform::Event leave{};
    leave.type = platform::EventType::MouseLeave;
    for (const Shown& shown : m_shown) {
        if (ui::View* view = viewOf(shown.entity)) view->handleEvent(leave);
    }
}

void ScreenSync::update(Vec2 screen, f32 scale, f64 dt) {
    m_shown.clear();
    m_all.each<const UiScreen>([&](Entity entity, const UiScreen& s) {
        if (s.view && s.visible) m_shown.push({entity, s.order});
    });
    sort(m_shown.span(), [](const Shown& a, const Shown& b) { return a.order != b.order ? a.order < b.order : a.entity.bits() < b.entity.bits(); });
    for (const Shown& shown : m_shown) {
        const UiScreen& s = *m_world.get<UiScreen>(shown.entity);
        s.view->update(screen, s.scale > 0.0f ? s.scale : scale, dt);
    }
}

void ScreenSync::draw(ui::DrawList& list) {
    for (const Shown& shown : m_shown) {
        if (ui::View* view = viewOf(shown.entity)) view->draw(list);
    }
}

} // namespace nt::runtime
