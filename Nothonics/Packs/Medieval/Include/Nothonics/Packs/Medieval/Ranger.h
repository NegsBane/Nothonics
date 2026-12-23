#pragma once

#include <Nothonics/Characters/Archer.h>
#include <Nothonics/Packs/Medieval/Archery.h>

namespace nt::packs::medieval {

// A ranger of the deep forest: quilted cloth, tooled leather, bottles and herbs, and a right arm of living roots with mushrooms that
// glow. The figure is a model with a skin (NtModel --rig); what it is made of comes from here, by the names of its parts.
class Ranger {
public:
    // model: must outlive this. False: it is no figure that people can wear.
    bool make(runtime::Engine& engine, const runtime::Model& model);
    // How bright the mushrooms glow, in nits at most: they breathe slowly. Each frame.
    void glow(runtime::Engine& engine, f32 nits, f32 seconds) const;

    characters::PersonKit kit;
    // Where the quiver is, for the archer.
    static characters::Archer::Settings archer();

private:
    render::MaterialDesc m_shine[3];
    render::MaterialId m_shines[3] = {};
};

} // namespace nt::packs::medieval
