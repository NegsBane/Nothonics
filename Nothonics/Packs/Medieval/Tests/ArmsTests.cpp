#include <Nothonics/Core/Log.h>
#include <Nothonics/Packs/Medieval/Arms.h>
#include <Nothonics/Packs/Medieval/Armory.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::medieval;

namespace {
bool wears(const Array<String>& outfit, StringView part) {
    for (const String& name : outfit) {
        if (name.view().startsWith(part)) return true;
    }
    return false;
}
} // namespace

// The words of a knight are enough for the Wardrobe of the Models pack: armor with its plates, something of iron on the
// head, and cloth in the color that the knight is told by.
NT_TEST(Arms, KnightsAreDressedByTheirWords) {
    const Knight all[] = {Knight::Blue, Knight::Red, Knight::Crimson, Knight::Watchman};
    for (const Knight who : all) {
        const characters::FolkLook look = knightLook(who);
        NT_EXPECT(look.garment == characters::FolkLook::Garment::Armor && look.main == knightColor(who));
        NT_EXPECT(look.fists == (who != Knight::Watchman)); // a watchman carries nothing
        for (u32 luck = 1; luck < 20; ++luck) {
            const Array<String> outfit = packs::models::outfitOf(look, luck);
            NT_EXPECT(wears(outfit, "People/ArmorM_") && wears(outfit, "People/Greaves_") && wears(outfit, "People/Sabatons_") && wears(outfit, "People/BodyM_"));
            const bool helmet = wears(outfit, "People/Helmet_") || wears(outfit, "People/SkullCap_") || wears(outfit, "People/Sallet_") || wears(outfit, "People/CrestedHelm_") || wears(outfit, "People/KettleHat_");
            NT_EXPECT(helmet);
        }
    }
    // Two who fight each other can be told apart
    NT_EXPECT(knightLook(Knight::Blue).main != knightLook(Knight::Red).main);
}

// Everything that is held has a model of its own, lies in the hand as the files' rules say (Models/Blender/ArmsKit.py), and
// reaches as far as it is long
NT_TEST(Armory, EachThingHasAModelOfItsOwn) {
    runtime::Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    packs::models::ModelLibrary library;
    Armory armory;
    armory.create(engine, &library);
    const auto reaches = [&](Weapon weapon, StringView model) { const characters::Arms arms = armory.arms({.weapon = weapon, .model = model}); return arms.from + arms.reach; };
    NT_EXPECT(reaches(Weapon::Spear, "Pike") > reaches(Weapon::Spear, "Spear") + 0.2f && reaches(Weapon::Spear, "Spear") > reaches(Weapon::Spear, "Javelin") + 0.2f);
    NT_EXPECT(reaches(Weapon::Sword, "Longsword") > reaches(Weapon::Sword, "Gladius") + 0.1f);
    NT_EXPECT_NEAR(reaches(Weapon::Sword, "NobodyMadeThis"), reaches(Weapon::Sword, "Longsword"), 1e-4f); // the usual one of its kind
    NT_EXPECT(armory.arms({.other = OffHand::Shield, .otherModel = "TowerShield"}).upright && !armory.arms({.other = OffHand::Dagger, .otherModel = "Dirk"}).upright);
    u32 things = 0;
    for (u32 kind = 0; kind < packs::models::kinds(); ++kind) {
        const StringView name = packs::models::kindName(kind);
        if (!name.startsWith("Arms/")) continue;
        ++things;
        const Aabb box = packs::models::boundsOf(kind, 1);
        // Through the ground, or out of the house
        const bool fits = box.min.y > -0.85f && box.max.y < 0.85f && box.min.z > -1.95f && box.max.z < 0.9f && box.max.x - box.min.x < 0.9f;
        if (!NT_EXPECT(fits)) NT_LOG_ERROR("Armory", "%.*s: %.2f..%.2f, %.2f..%.2f, %.2f..%.2f", static_cast<int>(name.size()), name.data(), static_cast<f64>(box.min.x), static_cast<f64>(box.max.x), static_cast<f64>(box.min.y), static_cast<f64>(box.max.y), static_cast<f64>(box.min.z), static_cast<f64>(box.max.z));
    }
    NT_EXPECT(things > 150);
    for (u32 weapon = 0; weapon < static_cast<u32>(Weapon::Count); ++weapon) {
        const StringView usual = Armory::usual(static_cast<Weapon>(weapon));
        NT_EXPECT(usual.empty() || packs::models::findKind(String::format("Arms/%.*s", static_cast<int>(usual.size()), usual.data()).view()) != packs::models::kNoKind);
    }
    engine.shutdown();
}
