#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/Archer.h>
#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Characters/Mount.h>
#include <Nothonics/Packs/Medieval/Archery.h>
#include <Nothonics/Packs/Medieval/Armory.h>

namespace sandbox {

// People with a configuration of their own (Customization/Config.h), side by side: all races, or those of a file.
//
// For pictures (see Main.cpp: --smoke, --pictures): +sandbox.peopleFile=C:/x/people.json +sandbox.peopleView=face +sandbox.peopleYaw=30.
// The file: {"people": [{"custom": {"species": "elf", …}, "look": {"garment": "robe", …}, "yaw": 0, "arms": "greatsword"}, …]}. `look` is a FolkLook: what they
// wear; without it, nothing. Without `custom` it is somebody as they were before there were configurations.
class PeopleDemo final : public WorldDemo {
public:
    PeopleDemo() : WorldDemo("People") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void widgets(nt::ui::Context&) override {}
    bool framed() const override { return false; }
    void clear() override;

    struct Shown {
        nt::characters::PersonKit kit;
        nt::characters::Person alone;
        nt::characters::Fighter fighter; // when they hold something
        nt::characters::Archer archer;
        nt::characters::Creature horse;
        nt::characters::Mount mount;
        nt::characters::Person& person;
        explicit Shown(bool fights) : person(fights ? fighter.person : alone) {}
        nt::String arms; // the weapon's name
        nt::f32 size = 1.0f, x = 0.0f, lift = 0.0f, yaw = 0.0f;
    };
    nt::Array<nt::UniquePtr<Shown>> m_shown;
    nt::packs::medieval::Armory m_armory;
    nt::packs::medieval::RangerBow m_bow;
    nt::characters::CreatureKit m_horse;
    nt::f32 m_width = 1.0f, m_time = 0.0f;
    nt::u32 m_rows = 1;
};

} // namespace sandbox
