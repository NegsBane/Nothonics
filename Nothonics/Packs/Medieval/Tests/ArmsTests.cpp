#include <Nothonics/Packs/Medieval/Arms.h>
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
