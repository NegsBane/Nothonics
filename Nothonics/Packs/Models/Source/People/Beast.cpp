#include "BeastKit.h"

namespace nt::packs::models::beast {

// Which joints there are is said first, before anything is known about the body. What is remembered of the one before goes.
void joints(const custom::Traits& traits, characters::PersonKit& kit) {
    forgetSeen();
    tailJoints(traits, kit), wingJoints(traits, kit);
}

void chooseHead(const custom::Traits&, const characters::FolkLook&, u32, Outfit&) {}
void chooseBody(const custom::Traits& traits, const characters::FolkLook& look, Outfit& outfit) {
    // Capes and packs have no room beside wings and plates on the back
    if (!look.wears.back.isEmpty() && (hasWings(traits) || traits.is("species.shell", "back") || traits.is("species.shell", "carapace"))) {
        for (u32 i = outfit.parts.size(); i-- > 0;) {
            if (look.wears.back.view().startsWith(outfit.parts[i].name.view())) outfit.parts.removeAt(i);
        }
    }
    // Gloves without fingers show those of the hand
    for (u32 i = 0; i < outfit.parts.size(); ++i) {
        if (outfit.parts[i].name.view() == "Gloves" && outfit.parts[i].version == 3) {
            const bool female = traits.female();
            outfit.add(look.fists ? female ? "HandsFistF" : "HandsFistM" : female ? "HandsOpenF" : "HandsOpenM", 0);
            break;
        }
    }
}

bool shown(const Making& making, const Part& part) { return !(part.node.startsWith("BodyFeet") && ownFeet(making.traits)); }

// Most people have nothing of all this, and it costs them nothing
static bool concerned(const custom::Traits& traits) { return traits.isSpecies("cinderscale") || traits.isSpecies("fenhorn") || !traits.layers("deco.piercings").empty(); }

void apply(const Making& making, const Part& part, geometry::Mesh& mesh) {
    if (!concerned(making.traits)) return;
    Seen& all = seen();
    cutShoes(making, part, mesh), cutLegs(making, part, mesh);
    if (part.kind.startsWith("Head") && part.body) {
        if (part.node == "Head") {
            all.head.add(mesh);
            swellHead(making, mesh);
        }
    } else if (part.kind.startsWith("Body")) {
        if (part.node.startsWith("BodyTorso")) {
            // Its underclothes are a part of it that is of another material
            geometry::Mesh skin = mesh, linen = mesh;
            const auto only = [&](geometry::Mesh& of, bool first) {
                of.indices.clear();
                for (u32 i = 0; i < mesh.submeshes.size(); ++i) {
                    for (u32 k = 0; (mesh.submeshes[i].material == mesh.submeshes[0].material) == first && k < mesh.submeshes[i].indexCount; ++k) of.indices.push(mesh.indices[mesh.submeshes[i].firstIndex + k]);
                }
            };
            only(skin, true), only(linen, false);
            all.trunk.add(skin), all.under.add(linen);
        } else if (part.node.startsWith("BodyArms") || part.node.startsWith("BodyLegs")) all.limbs.add(mesh);
        else if (part.node.startsWith("BodyFeet")) all.feet.add(mesh);
    } else if (part.kind.startsWith("Hands")) return;
    else if (part.head) all.hat.add(mesh);
    else if (!part.kind.startsWith("Hair") && !part.kind.startsWith("Beard")) all.over.add(mesh), all.clothed = true;
}

void grow(const Making& making, Array<Grown>& grown) {
    if (!concerned(making.traits)) return;
    const u32 first = grown.size();
    growHorns(making, grown);
    growTail(making, grown), growLimbs(making, grown), growWings(making, grown), growCover(making, grown), growJewels(making, grown);
    for (u32 i = first; i < grown.size(); ++i) {
        if (!grown[i].shaped) settle(making, grown[i], true);
    }
}

render::MaterialId material(const Making&, const Part&, StringView) { return kNotMine; }

void finish(const Making& making) {
    light(making);
    forgetSeen();
}

} // namespace nt::packs::models::beast
