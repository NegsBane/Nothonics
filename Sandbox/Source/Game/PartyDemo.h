#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Characters/Leader.h>
#include <Nothonics/Packs/Medieval/Armory.h>
#include <Nothonics/Packs/Medieval/Kit.h>
#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Packs/Places/Wildlife.h>
#include <Nothonics/Packs/Seafaring/Voyage.h>

namespace sandbox {

// Four friends against whatever comes: the player leads one of them, the others fight by themselves, and a horse waits.
class PartyDemo : public WorldDemo, private nt::characters::FrayRules {
public:
    enum class Where : nt::u8 { Field, Halls, Town, Land };
    PartyDemo() : WorldDemo("Party") {}

protected:
    PartyDemo(const char* name, Where where) : WorldDemo(name), m_where(where) {}

private:
    void describe(nt::runtime::EngineDesc& desc) override { desc.scene.meshes.maxIndices = 3u << 22; } // many kinds of trees
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;

    nt::f32 worth(const nt::characters::Strike& strike) override;
    void falls(nt::characters::FrayMember& who, const nt::characters::Strike& strike) override;
    void stopped(const nt::characters::Strike& strike, bool parried) override;
    void shoots(nt::characters::FrayMember& by, nt::characters::FrayMember* to) override;
    void ends(const nt::characters::Shot& shot, nt::Vec3 at) override;

    bool sees(nt::Vec3 from, nt::Vec3 to) const override;
    nt::Vec3 way(const nt::characters::FrayMember& who, nt::Vec3 from, nt::Vec3 to) override;

    void buildPlace();
    void nextWave();
    void sendAway();

    struct Friend {
        nt::characters::PersonKit kit;
        nt::characters::Fighter fighter;
        nt::u32 id = 0;
    };
    struct Foe {
        nt::characters::Fighter fighter;
        nt::characters::Creature creature;
        nt::u32 id = 0;
        bool human = false;
        nt::f32 since = 0.0f;
    };
    Where m_where = Where::Field;
    nt::packs::places::PlaceKit m_placeKit;
    nt::packs::places::Place m_place;
    void sail(bool out);

    nt::packs::places::Land m_land;
    nt::packs::places::Wildlife m_wildlife; // of the open country: birds, deer, hares, and fish that leap
    nt::UniquePtr<nt::packs::seafaring::ShipKit> m_shipKit; // made for the first voyage
    bool m_embarks = false;
    nt::packs::seafaring::Voyage m_voyage;
    nt::Vec3 m_start{};
    nt::Array<nt::Vec3> m_lairs; // where foes wait
    nt::characters::Fray m_fray;
    nt::characters::Leader m_leader;
    nt::packs::medieval::Armory m_armory;
    nt::packs::medieval::MedievalKit m_things;
    Friend m_friends[4];
    nt::u32 m_party[4] = {};
    nt::characters::PersonKit m_goblin, m_skeleton;
    nt::characters::CreatureKit m_wolf, m_spider, m_dragon, m_horse;
    nt::characters::Creature m_steed;
    nt::characters::Mount m_mount;
    nt::Array<nt::UniquePtr<Foe>> m_foes;
    nt::render::EffectDesc m_bolt, m_burst, m_blood, m_clash;
    nt::audio::Sound m_swing, m_thud, m_clang, m_twang;
    nt::input::Action* m_move = nullptr;
    nt::input::Action* m_buttons[14] = {};
    nt::input::Action* m_sail = nullptr;
    nt::Vec2 m_helm{};
    nt::u32 m_wave = 0, m_fallen = 0;
    nt::f32 m_quiet = 0.0f;
    bool m_crouches = false;
};

// The same friends in rooms and corridors, and in a town
class HallsDemo final : public PartyDemo {
public:
    HallsDemo() : PartyDemo("Halls", Where::Halls) {}
};
class TownDemo final : public PartyDemo {
public:
    TownDemo() : PartyDemo("Town", Where::Town) {}
};
// And under the open sky: land that goes on as far as they go
class LandDemo final : public PartyDemo {
public:
    LandDemo() : PartyDemo("Land", Where::Land) {}
};

} // namespace sandbox
