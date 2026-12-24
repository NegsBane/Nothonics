#pragma once

#include <Nothonics/Characters/Fighter.h>

namespace nt::packs::medieval {

// Everything that people of old hold in their hands, for Fighter::create and equip.
enum class Weapon : u8 { Fists, Sword, Greatsword, Axe, Mace, Hammer, Dagger, Spear, Staff, LeafStaff, Bow, Claws, Orb, Torch, Lute, Count };
enum class OffHand : u8 { None, Shield, Tome, Dagger, Torch };
Weapon weaponNamed(StringView word); // "sword"; Fists if it is not one
OffHand offHandNamed(StringView word);
bool shoots(Weapon weapon);          // keeps its distance

// Makes each only once, in each color.
class Armory {
public:
    void create(runtime::Engine& engine);
    // metal, wood and magic: sRGB. 0: the usual ones.
    characters::Arms arms(Weapon weapon, OffHand other = OffHand::None, u32 magic = 0, u32 shield = 0);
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
    runtime::Engine* m_engine = nullptr;
    Made m_weapons[static_cast<u32>(Weapon::Count)], m_others[5];
    Array<Paint> m_paints;
};

} // namespace nt::packs::medieval
