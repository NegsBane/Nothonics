#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Core/Time.h>

namespace sandbox {

// People of many kinds and clothes, and animals and monsters, each from a few words: dressed and shaped from the models of
// the Models pack, or grown by the engine from the same words.
class BestiaryDemo final : public WorldDemo {
public:
    BestiaryDemo() : WorldDemo("Bestiary") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    bool framed() const override;
    void clear() override;
    void show(nt::u32 page);

    struct Shown {
        const char* name = "";
        nt::characters::PersonKit folk;
        nt::characters::Person person;
        nt::characters::CreatureKit kit;
        nt::characters::Creature creature;
        nt::Vec3 home{};
        bool human = false;
    };
    nt::Array<nt::UniquePtr<Shown>> m_shown;
    nt::u32 m_page = 0, m_acts = 0;
    nt::f32 m_clock = 0.0f, m_grew = 0.0f, m_next = 0.0f;
    bool m_walks = false, m_fights = false;
    bool m_modeled = true, m_arriving = false; // from the Models pack; and some are still on their way
    nt::Stopwatch m_since;                     // show()
};

} // namespace sandbox
