#pragma once

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Characters/Person.h>

namespace nt::packs::seafaring {

// People of the sea, for characters::Person.
enum class Sailor : u8 {
    Pirate,  // a captain: long coat, tricorn with a skull and a feather, eye patch, beard, cutlass and pistol
    Officer, // blue coat and white trousers, a tricorn with gold
    Deckhand, // shirt, sash and a scarf around the head
};
void makeSailor(runtime::Engine& engine, Sailor who, characters::PersonKit& kit);

// The same people for the Wardrobe of the Models pack, which dresses them in its coats and gives them recorded motion:
//   wardrobe.dress(sailorLook(who), luck, kit);  addSailorGear(engine, who, kit);
// sailorLook: their words. The deckhand's scarf is among them.
characters::FolkLook sailorLook(Sailor who);
// What the captain and the officer wear besides, as PersonKit::extras: the tricorn, the cutlass at the hip, and the
// captain's patch and pistol. Takes away the extras that the kit had.
void addSailorGear(runtime::Engine& engine, Sailor who, characters::PersonKit& kit);

} // namespace nt::packs::seafaring
