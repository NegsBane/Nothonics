#pragma once

#include <Nothonics/Characters/Person.h>
#include <Nothonics/Core/Name.h>

namespace nt { class JsonValue; }

// People of any kind, from what is said about them: elves and dwarves, women and men, orcs, skeletons and folk with the head
// of a bull, in whatever they wear. The same words make the same body, so that a change of clothes is a change of one word.
//
//   FolkLook look;
//   look.female = true, look.ears = FolkLook::Ears::Long, look.garment = FolkLook::Garment::Robe, look.main = 0x2F5AA8;
//   PersonKit kit;
//   makeFolk(engine, look, kit);
//   person.create(engine, kit, feet, yaw, look.height);
namespace nt::characters {

struct FolkLook {
    enum class Ears : u8 { Round, Pointed, Long, Fin, None };
    enum class Hair : u8 { None, Short, Long, Bob, Braids, Bun, Curly, Ponytail, Mohawk, Wild };
    enum class Beard : u8 { None, Small, Full };
    enum class Horns : u8 { None, Swept, Bull, Single };
    enum class Snout : u8 { None, Dog, Lizard, Bull, Fish, Ape, Beak, Horse, Cat, Bat };
    enum class Face : u8 { Human, Skull, Wraps, Helm, Sack, Stitches, Stone, Cyclops, Blank, ManyEyes };
    enum class Garment : u8 { None, Tunic, Robe, Armor, Furs, Shroud, Dress, Apron, Vest, Coat };
    enum class Suit : u8 { Any, Plate, Mail, Leather, Brigandine }; // of what armor is made. Any: by luck, where there are models of it
    enum class Kin : u8 { Any, Human, Elf, Dwarf, Halfling, Orc, Goblin, Giantkin, Dragonfolk }; // the shape of the face, for modeled heads
    enum class Headgear : u8 { None, Circlet, WizardHat, Hood, Cap, Headband, LeafCrown, Helmet, TallHat, Straw, Scarf, FlatCap, GreatHelm, KettleHat };
    enum class Footwear : u8 { Boots, Sabatons, Slippers, Bare };
    enum class LegPlates : u8 { None, Greaves, Cuisses, Poleyns };
    enum class Handwear : u8 { None, Gauntlets, Gloves, Bracers };

    Kin kin = Kin::Any; // Any: told by ears, eyes and teeth
    bool female = false;
    f32 height = 1.0f; // of a grown human: for Person::create, since the mesh is always as large as one
    f32 width = 1.0f;
    f32 belly = 0.0f;  // 0 to 1
    bool fists = true; // closed around something

    // Colors are sRGB, as in 0xF1C7A5
    u32 skin = 0xF1C7A5, eyes = 0x2A1B3D, hairColor = 0x4A3020, beardColor = 0x4A3020, hornColor = 0xE0D4B8, faceColor = 0xC8C0B0;
    u32 scales = 0; // not 0: skin of scales, with a belly of this color
    Ears ears = Ears::Round;
    Hair hair = Hair::Short;
    Beard beard = Beard::None;
    Horns horns = Horns::None;
    Snout snout = Snout::None;
    Face face = Face::Human;
    bool glowing = false; // the eyes
    bool bigEyes = false, tusks = false, fangs = false, brow = false;

    Garment garment = Garment::Tunic;
    Suit suit = Suit::Any; // for Garment::Armor
    u32 main = 0xECE6DA, trim = 0xBDB4A0, belt = 0x5B3A24, boots = 0x3E2A1C, legs = 0x6B4A2E, plates = 0xA9B1BA, hands = 0x5C3C22;
    Headgear headgear = Headgear::None;
    u32 hat = 0x6B4A2E, hatTrim = 0xE3B341;
    Footwear footwear = Footwear::Boots;
    LegPlates legPlates = LegPlates::None;
    Handwear handwear = Handwear::None;
    // What is worn, by the name of its model where bodies are put together from models: `ScaleMail`, or `Sallet_2` for that version
    // of it. The words above say how it is fastened and what is worn where there is no such model.
    struct Wears { Name chest, head, hands, arms, legs, feet, back; } wears;
    u32 cape = 0x4A3A5A; // the color of what is worn on the back
    u32 tail = 0, wings = 0, shell = 0; // colors; 0: none
    bool feathered = false; // the wings
    bool headless = false, noLegs = false;
    bool undressed = false; // with Garment::None: in underclothes, without trousers, as a character creator shows them

    // See Sculptor. And how finely the skin of somebody with a configuration is painted (packs Models): 2 for the hero and a character
    // creator, 1 for people one talks to, below 1 for a crowd
    f32 detail = 1.0f;
};

// Words as in the enums, in small letters ("greatHelm"), colors as "#f1c7a5". What is not there stays as it is.
void readFolk(const JsonValue& json, FolkLook& look);

// The mesh for makeHumanSkeleton(), with a submesh for each FolkPart that is there.
enum class FolkPart : u32 { Skin, Hair, Beard, Eyes, EyeWhites, Cloth, Trim, Belt, Boots, Legs, Plates, Hands, Hat, HatTrim, Horns, Scales, Face, Wings, Tail, Shell, Bone, Count };
void makeFolkMesh(const animation::Skeleton& skeleton, const FolkLook& look, geometry::Mesh& mesh);
// Skeleton, bones and what else a kit has besides a mesh and materials: for bodies that come from somewhere else.
void makeFolkBones(const FolkLook& look, PersonKit& kit);
// All that a Person needs. One kit serves all who look the same.
void makeFolk(runtime::Engine& engine, const FolkLook& look, PersonKit& kit);

} // namespace nt::characters
