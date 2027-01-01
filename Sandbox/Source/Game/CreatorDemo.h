#pragma once

#include <Game/OrbitCamera.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Creator/CreatorPanel.h>
#include <Nothonics/Render/ArtStyle.h>

namespace sandbox {

// A character creator: one person who is changed with the panel of the module Creator. The camera goes to what is being changed.
// The left mouse button turns it, the right one moves it, the wheel comes closer. Save writes Character.json into the folder for
// saved games, Load reads it.
//
// For pictures (see Main.cpp: --smoke, --pictures): +sandbox.creatorFile=C:/x/person.json, or creatorSpecies, creatorSex and
// creatorSeed (not 0: somebody by chance) with creatorStrength; creatorShow=species/horns opens the panel there, creatorPreset=look.ember,
// creatorWears=robe, creatorYaw (degrees from what the panel wants), creatorPanel=0 for the person alone, creatorStyle.
class CreatorDemo final : public WorldDemo {
public:
    CreatorDemo() : WorldDemo("Creator") {}
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    bool loading() const override { return WorldDemo::loading() || !m_person.exists(); }

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context&) override {}
    void overlay(nt::ui::Context& ui) override;
    bool framed() const override { return false; }
    void clear() override;

    void begin(); // the catalog is there
    void dress();
    void aim(bool atOnce, nt::f32 dt);
    nt::custom::Config read(nt::StringView text) const;
    static nt::String savedPath();

    nt::UniquePtr<nt::custom::Editor> m_editor;
    nt::custom::CreatorPanel m_panel;
    nt::characters::PersonKit m_kit;
    nt::characters::Person m_person;
    nt::u32 m_revision = 0;              // of the kit that the person was made of
    nt::u32 m_looks = 0, m_dressed = 0;  // what the kit shows
    nt::Name m_expression;       // that it was dressed with
    nt::u32 m_wears = 0, m_wore = 0;
    nt::f32 m_shuffled = 0.0f;
    bool m_walks = false, m_turns = false;
    nt::render::ArtStyle m_style = nt::render::ArtStyle::Realistic;

    OrbitCamera m_goal, m_camera; // the camera goes after the goal
    nt::Name m_focus;
    bool m_aimed = false;
    nt::f32 m_size = 1.8f; // of the person that it was aimed at
    nt::f32 m_room = 0.0f; // pixels that the panel takes at the left
    enum class Drag : nt::u8 { None, Turn, Move };
    Drag m_drag = Drag::None;
    nt::Vec2 m_mouse{};
    nt::String m_said;
};

} // namespace sandbox
