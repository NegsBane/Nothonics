#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Packs/Medieval/Capes.h>

namespace sandbox {

using namespace nt::characters;

// Somebody with a cape to walk, run and jump around in, or to stand in the wind with: many cuts, and many things painted on
// them, among them any picture that is dropped onto the window.
class CapesDemo final : public WorldDemo {
public:
    CapesDemo() : WorldDemo("Capes") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void clear() override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;

    void buildTerrace();
    void wear();  // another cut, or another wearer
    void repaint(); // the same one in other colors
    void choose(nt::u32 style, nt::u32 design);
    void enter(nt::u32 who);

    PersonKit m_kits[3];
    Person m_person;
    nt::packs::medieval::WornCape m_cape;
    nt::packs::medieval::CapeDesign m_design; // as it is worn, with the player's own colors
    nt::asset::Image m_picture;
    nt::String m_message;
    nt::gameplay::FollowCamera m_follow;
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_jump = nullptr, *m_crouch = nullptr, *m_nextStyle = nullptr, *m_lastStyle = nullptr, *m_nextDesign = nullptr, *m_lastDesign = nullptr, *m_again = nullptr;
    nt::u32 m_style = 0, m_chosen = 0, m_who = 0;
    nt::f32 m_wind = 0.0f, m_repaint = 0.0f, m_walked = 0.0f;
    bool m_wantsJump = false, m_bodies = false;
};

} // namespace sandbox
