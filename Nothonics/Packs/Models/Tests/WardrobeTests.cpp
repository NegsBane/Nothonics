#include <Nothonics/Core/Log.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;
using namespace nt::packs;
using namespace nt::runtime;

namespace {
bool wears(const Array<String>& outfit, StringView part) {
    for (const String& name : outfit) {
        if (name.view().startsWith(part)) return true;
    }
    return false;
}
} // namespace

NT_TEST(Wardrobe, ClothesFollowTheWords) {
    FolkLook look;
    look.garment = FolkLook::Garment::Robe, look.headgear = FolkLook::Headgear::Hood, look.hair = FolkLook::Hair::Long, look.kin = FolkLook::Kin::Dwarf, look.female = true;
    for (u32 luck = 0; luck < 24; ++luck) {
        const Array<String> outfit = models::outfitOf(look, luck);
        NT_EXPECT(wears(outfit, "People/RobeF_") && wears(outfit, "People/Hood_") && wears(outfit, "People/HeadDwarfF_") && wears(outfit, "People/BodyF_"));
        NT_EXPECT(!wears(outfit, "People/Hair") && !wears(outfit, "People/Trousers")); // under the hood, and under the robe
    }
    look = {};
    look.face = FolkLook::Face::Skull, look.garment = FolkLook::Garment::None;
    NT_EXPECT(wears(models::outfitOf(look, 1), "People/BodyBones_") && !wears(models::outfitOf(look, 1), "People/Hands"));
    // Not all of a crowd look the same
    look = {};
    const Array<String> first = models::outfitOf(look, 0);
    u32 others = 0;
    for (u32 luck = 1; luck < 9; ++luck) {
        const Array<String> outfit = models::outfitOf(look, luck);
        bool same = outfit.size() == first.size();
        for (u32 i = 0; same && i < outfit.size(); ++i) same = outfit[i] == first[i];
        others += !same;
    }
    NT_EXPECT(others >= 7);
}

// A breastplate is steel on everybody who wears one
NT_TEST(Wardrobe, ArmorIsMadeOfWhatItIsSaidToBe) {
    static constexpr const char* kSuits[] = {"", "ArmorF_1", "ArmorF_2", "ArmorF_3", "ArmorF_4"};
    FolkLook look;
    look.garment = FolkLook::Garment::Armor, look.female = true;
    for (u32 suit = 1; suit <= 4; ++suit) {
        look.suit = static_cast<FolkLook::Suit>(suit);
        for (u32 luck = 0; luck < 12; ++luck) NT_EXPECT(wears(models::outfitOf(look, luck), String::format("People/%s", kSuits[suit]).view()));
    }
    NT_EXPECT(!wears(models::outfitOf([&] { FolkLook leather = look; return leather.suit = FolkLook::Suit::Leather, leather; }(), 3), "People/ShoulderPlates_"));
}

// Whoever is said to wear a thing by its name wears that one, whatever luck says; what has no such model is worn as the words say
NT_TEST(Wardrobe, WhatIsWornByNameIsWorn) {
    FolkLook look;
    look.garment = FolkLook::Garment::Armor, look.headgear = FolkLook::Headgear::Helmet, look.legPlates = FolkLook::LegPlates::Greaves, look.handwear = FolkLook::Handwear::Bracers, look.footwear = FolkLook::Footwear::Sabatons;
    look.wears = {.chest = Name("ScaleMail"), .head = Name("Sallet_2"), .hands = {}, .arms = Name("Couters"), .legs = Name("Schynbalds"), .feet = Name("Sollerets"), .back = Name("ShadowCloak")};
    for (u32 luck = 0; luck < 12; ++luck) {
        look.female = luck % 2 != 0;
        const Array<String> outfit = models::outfitOf(look, luck);
        NT_EXPECT(wears(outfit, look.female ? "People/ScaleMailF_1" : "People/ScaleMailM_1") && wears(outfit, "People/Sallet_2") && wears(outfit, "People/Couters_1") && wears(outfit, "People/Schynbalds_1") && wears(outfit, "People/Sollerets_1") && wears(outfit, "People/ShadowCloak_1"));
        NT_EXPECT(!wears(outfit, "People/Armor") && !wears(outfit, "People/ShoulderPlates") && !wears(outfit, "People/Bracers") && !wears(outfit, "People/Greaves") && !wears(outfit, "People/Cuisses") && !wears(outfit, "People/Sabatons"));
        NT_EXPECT(!wears(outfit, "People/Hair")); // inside the helmet
    }
    // Under wide sleeves there is no room for what lies around an arm
    look.wears.chest = Name("WardedRobes");
    NT_EXPECT(!wears(models::outfitOf(look, 1), "People/Couters_") && !wears(models::outfitOf(look, 1), "People/Trousers"));
    look.wears.chest = Name("NoSuchThing"), look.wears.head = Name("Sallet_77");
    NT_EXPECT(wears(models::outfitOf(look, 3), "People/Armor") && wears(models::outfitOf(look, 3), "People/Sallet_1"));
}

NT_TEST(Wardrobe, HelmetsFitWhoWearsThem) {
    static constexpr const char* kHelmets[] = {"People/SkullCap_", "People/Helmet_", "People/Sallet_", "People/CrestedHelm_"};
    const auto helmetOf = [&](const Array<String>& outfit) {
        i32 found = -1;
        for (i32 i = 0; i < 4; ++i) {
            if (wears(outfit, kHelmets[i])) found = found < 0 ? i : 9; // only one of them
        }
        return found;
    };
    // The one word is many helmets: light caps with light clothes, closed ones only with armor, and a few for those who lead
    FolkLook look;
    look.headgear = FolkLook::Headgear::Helmet, look.hair = FolkLook::Hair::Wild, look.ears = FolkLook::Ears::Long;
    u32 light[4] = {}, heavy[4] = {};
    for (u32 luck = 0; luck < 400; ++luck) {
        look.garment = FolkLook::Garment::Tunic;
        Array<String> outfit = models::outfitOf(look, luck);
        NT_REQUIRE(helmetOf(outfit) >= 0 && helmetOf(outfit) < 4);
        ++light[helmetOf(outfit)];
        NT_EXPECT(!wears(outfit, "People/Hair") && !wears(outfit, "People/Ears")); // nothing pokes through the plate
        look.garment = FolkLook::Garment::Armor;
        outfit = models::outfitOf(look, luck);
        NT_REQUIRE(helmetOf(outfit) >= 0 && helmetOf(outfit) < 4);
        ++heavy[helmetOf(outfit)];
    }
    NT_EXPECT(light[2] == 0 && light[0] > light[1] && light[1] > light[3] && light[3] > 0);
    NT_EXPECT(heavy[0] > 0 && heavy[1] > 100 && heavy[2] > 100 && heavy[3] > 20 && heavy[3] < 100);
    // Among a few dozen fighters with the same words many helmets differ
    u32 seen = 0;
    look.garment = FolkLook::Garment::Armor;
    Array<String> names;
    for (u32 luck = 0; luck < 40; ++luck) {
        for (const String& name : models::outfitOf(look, luck)) {
            bool is = false, known = false;
            for (const char* kind : kHelmets) is |= name.view().startsWith(kind);
            for (const String& other : names) known |= other == name;
            if (is && !known) names.push(name), ++seen;
        }
    }
    NT_EXPECT(seen >= 8);
    // What is closed around the jaw is not for beards
    look.beard = FolkLook::Beard::Full;
    for (u32 luck = 0; luck < 64; ++luck) NT_EXPECT(helmetOf(models::outfitOf(look, luck)) != 2 && wears(models::outfitOf(look, luck), "People/Beard"));
    look.beard = FolkLook::Beard::None;
    // Bars and cheek plates are not for long noses, single eyes or horns
    look.kin = FolkLook::Kin::Goblin;
    for (u32 luck = 0; luck < 24; ++luck) NT_EXPECT(helmetOf(models::outfitOf(look, luck)) == 0);
    look = {}, look.headgear = FolkLook::Headgear::Helmet, look.garment = FolkLook::Garment::Armor, look.horns = FolkLook::Horns::Swept;
    for (u32 luck = 0; luck < 24; ++luck) NT_EXPECT(helmetOf(models::outfitOf(look, luck)) == 0 && wears(models::outfitOf(look, luck), "People/HornsSwept_"));
    look.horns = FolkLook::Horns::None, look.face = FolkLook::Face::Cyclops;
    for (u32 luck = 0; luck < 24; ++luck) NT_EXPECT(helmetOf(models::outfitOf(look, luck)) == 0);
    // A muzzle does not go into a helmet at all
    look.face = FolkLook::Face::Human, look.snout = FolkLook::Snout::Bull;
    for (u32 luck = 0; luck < 24; ++luck) NT_EXPECT(helmetOf(models::outfitOf(look, luck)) < 0);
    look.headgear = FolkLook::Headgear::KettleHat;
    NT_EXPECT(!wears(models::outfitOf(look, 3), "People/KettleHat_"));
    // Under a kettle hat hair lies down, and the ears stay free
    look = {}, look.headgear = FolkLook::Headgear::KettleHat, look.hair = FolkLook::Hair::Wild;
    for (u32 luck = 0; luck < 24; ++luck) {
        const Array<String> outfit = models::outfitOf(look, luck);
        NT_EXPECT(wears(outfit, "People/KettleHat_") && wears(outfit, "People/HairShort_") && !wears(outfit, "People/HairWild_") && wears(outfit, "People/EarsRound_"));
    }
    look.hair = FolkLook::Hair::Long;
    NT_EXPECT(wears(models::outfitOf(look, 5), "People/HairLong_"));
    look.hair = FolkLook::Hair::Mohawk;
    NT_EXPECT(!wears(models::outfitOf(look, 5), "People/Hair"));
    // A great helm has the whole head inside
    look = {}, look.headgear = FolkLook::Headgear::GreatHelm, look.beard = FolkLook::Beard::Full;
    const Array<String> closed = models::outfitOf(look, 2);
    NT_EXPECT(wears(closed, "People/GreatHelm_") && !wears(closed, "People/Head") && !wears(closed, "People/Beard") && !wears(closed, "People/Hair"));
}

NT_TEST(Wardrobe, BodiesAreFoundForWords) {
    CreatureLook look, rig;
    look.head = CreatureLook::Head::Lizard, look.wings = 0x802020, look.heads = 1;
    NT_EXPECT(models::breedOf(look, 1, rig) == "Beasts/Dragon" && rig.tail == CreatureLook::Tail::Spiked);
    look = {}, look.plan = CreatureLook::Plan::Swarm, look.form = CreatureLook::Form::Bat;
    NT_EXPECT(models::breedOf(look, 1, rig) == "Creatures/BatSwarm");
    look = {}, look.plan = CreatureLook::Plan::Bird, look.model = Name("Phoenix");
    NT_EXPECT(models::breedOf(look, 1, rig) == "Creatures/Phoenix" && rig.plan == CreatureLook::Plan::Bird);
}

#if defined(NT_PACK_FOLDER) // there are no files on the Web
NT_TEST(Wardrobe, EveryBodyFitsItsBones) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::ModelLibrary library;
        NT_REQUIRE(library.create(engine));
        models::forEachBreed([&](StringView name, const CreatureLook& rig) {
            const u32 kind = models::findKind(name);
            NT_REQUIRE(kind != models::kNoKind);
            CreatureKit kit;
            makeCreatureRig(rig, kit);
            for (u32 version = 1; version <= models::versionsOf(kind); ++version) {
                const asset::AssetHandle<Model> model = library.load(kind, version);
                engine.assets().finishLoading();
                NT_REQUIRE(model.get() && model.get()->skinCount() > 0);
                const animation::Skeleton& bones = model.get()->skeleton(0);
                bool fits = bones.jointCount() == kit.skeleton.jointCount();
                f32 most = 0.0f;
                for (u32 i = 0; fits && i < bones.jointCount(); ++i) {
                    fits = bones.names[i] == kit.skeleton.names[i] && bones.parents[i] == kit.skeleton.parents[i];
                    most = max(most, distance(bones.rest[i].translation, kit.skeleton.rest[i].translation));
                }
                if (!fits || most > 0.02f) NT_LOG_ERROR("Test", "%s_%u: %u bones and not %u, off by %.3f", String(name).cStr(), version, bones.jointCount(), kit.skeleton.jointCount(), static_cast<f64>(most));
                NT_EXPECT(fits && most <= 0.02f);
            }
        });
    }
    engine.shutdown();
}

NT_TEST(Wardrobe, EachRaceHasABodyOfItsOwn) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::Wardrobe wardrobe;
        wardrobe.create(engine);
        engine.assets().finishLoading();
        const custom::Catalog* const catalog = wardrobe.catalog();
        NT_REQUIRE(catalog != nullptr);
        for (const String& problem : catalog->problems()) NT_LOG_WARNING("Test", "%s", problem.cStr());
        NT_EXPECT(catalog->problems().empty() && catalog->species().size() == 8 && catalog->features() > 390);
        for (const custom::Species& species : catalog->species()) {
            for (const Name sex : species.sexes) {
                PersonKit kit;
                FolkLook look;
                look.garment = FolkLook::Garment::None, look.undressed = true;
                wardrobe.dress(look, 5, kit, String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"seed\": 3}", species.id.cStr(), sex.cStr()).view());
                for (u32 i = 0; i < 12 && wardrobe.waiting(); ++i) engine.assets().finishLoading(), wardrobe.update(), engine.update(1.0 / 60.0);
                String problem;
                NT_EXPECT(wardrobe.waiting() == 0 && kit.revision == 1 && kit.mesh.validate(&problem) && kit.mesh.joints.size() == kit.mesh.positions.size() && !kit.mesh.positions.empty());
                wardrobe.release(kit);
            }
        }
    }
    engine.shutdown();
}

NT_TEST(Wardrobe, PeopleAreSewnTogether) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        models::Wardrobe wardrobe;
        wardrobe.create(engine);
        FolkLook look;
        look.width = 1.2f, look.belly = 0.5f;
        PersonKit kit;
        CreatureKit wolf;
        wardrobe.dress(look, 5, kit), wardrobe.dress(CreatureLook{}, 5, wolf);
        NT_EXPECT(wardrobe.waiting() == 2 && kit.skeleton.jointCount() == kJointCount && kit.mesh.positions.empty());
        Person person;
        person.create(engine, kit, {}, 0.0f); // before anything has arrived
        for (u32 i = 0; i < 8; ++i) engine.assets().finishLoading(), wardrobe.update(), engine.update(1.0 / 60.0);
        NT_EXPECT_EQ(wardrobe.waiting(), 0u);
        String problem;
        NT_EXPECT(kit.mesh.validate(&problem) && wolf.mesh.validate(&problem));
        NT_EXPECT(kit.mesh.bounds().max.y > 1.7f && kit.mesh.bounds().min.y > -0.05f && kit.mesh.joints.size() == kit.mesh.positions.size());
        NT_EXPECT(!wolf.mesh.positions.empty());
        person.destroy();
        // Somebody who changes their mind before the clothes are there
        wardrobe.dress(look, 6, kit), wardrobe.forget(&kit);
        NT_EXPECT_EQ(wardrobe.waiting(), 0u);
    }
    engine.shutdown();
}
#endif
