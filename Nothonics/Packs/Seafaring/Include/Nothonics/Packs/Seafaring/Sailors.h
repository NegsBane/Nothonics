#pragma once

#include <Nothonics/Characters/Person.h>

namespace nt::packs::seafaring {

// People of the sea, for characters::Person.
enum class Sailor : u8 {
    Pirate,  // a captain: long coat, tricorn with a skull and a feather, eye patch, beard, cutlass and pistol
    Officer, // blue coat and white trousers, a tricorn with gold
    Deckhand, // shirt, sash and a scarf around the head
};
void makeSailor(runtime::Engine& engine, Sailor who, characters::PersonKit& kit);

} // namespace nt::packs::seafaring
