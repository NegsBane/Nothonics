#pragma once

#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>

namespace nt::packs::medieval {

// Everything that people of old hold in their hands, for Fighter::create and equip.
enum class Weapon : u8 { Fists, Sword, Greatsword, Axe, Mace, Hammer, Dagger, Spear, Staff, LeafStaff, Bow, Claws, Orb, Torch, Lute, Count };
enum class OffHand : u8 { None, Shield, Tome, Dagger, Torch };
Weapon weaponNamed(StringView word); // "sword"; Fists if it is not one
OffHand offHandNamed(StringView word);
bool shoots(Weapon weapon);          // keeps its distance

// What somebody holds: how it is used, and which thing it is.
struct InHand {
    Weapon weapon = Weapon::Fists;
    OffHand other = OffHand::None;
    // Models of the group Arms by name, "Katana", "KiteShield". Empty, or none of that name: the usual one of its kind
    StringView model{}, otherModel{};
    u32 magic = 0, shield = 0, trim = 0; // colors, sRGB: of what glows, and of the front of a shield. 0: the usual ones
};

// Makes each only once, in each color.
//
//   armory.create(engine, &library);
//   fighter.create(engine, kit, armory.arms({.weapon = Weapon::Sword, .other = OffHand::Shield, .model = "Katana"}), ...);
//   each frame:  if (armory.update()) { Arms arms = fighter.arms(); if (armory.complete(arms)) fighter.equip(arms); }
//
// Files take a moment: until one has arrived, a simple shape is in the hand. How far a weapon reaches is known at once, and
// is that of its model: a pike reaches farther than a javelin.
class Armory {
public:
    void create(runtime::Engine& engine, models::ModelLibrary* library = nullptr);
    characters::Arms arms(const InHand& held);
    characters::Arms arms(Weapon weapon, OffHand other = OffHand::None, u32 magic = 0, u32 shield = 0) { return arms(InHand{.weapon = weapon, .other = other, .magic = magic, .shield = shield}); }
    bool update();                         // something has arrived since the last time
    bool complete(characters::Arms& arms); // puts what has arrived in the place of the simple shape. False: nothing to do
    static StringView usual(Weapon weapon);  // the model that stands for all of its kind; empty: there is none
    static StringView usual(OffHand other);
    render::MeshId arrow = render::kInvalidMesh; // along -z, 0.7 m
    render::MaterialId steel{}, dark{}, wood{}, leather{}, gold{};
    render::MaterialId color(u32 srgb, f32 roughness = 0.7f, f32 metallic = 0.0f, f32 nits = 0.0f);

private:
    struct Made {
        render::MeshId mesh = render::kInvalidMesh;
    };
    render::MeshId meshOf(Weapon weapon);
    render::MeshId meshOf(OffHand other);
    struct Paint {
        u32 srgb;
        f32 nits;
        render::MaterialId material;
    };
    // One thing from a file, in its colors
    struct Piece {
        u32 kind = 0, magic = 0, shield = 0, trim = 0;
        asset::AssetHandle<runtime::Model> file;
        render::MeshId mesh = render::kInvalidMesh;
        Array<render::MaterialId> looks;
        bool arrived = false;
    };
    u32 pieceOf(u32 kind, const InHand& held); // its number, from 1 on
    runtime::Engine* m_engine = nullptr;
    models::ModelLibrary* m_library = nullptr;
    Array<Piece> m_pieces;
    Made m_weapons[static_cast<u32>(Weapon::Count)], m_others[5];
    Array<Paint> m_paints;
};

} // namespace nt::packs::medieval
