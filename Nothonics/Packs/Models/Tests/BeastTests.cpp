#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Test/Test.h>

// What only some people have: horns, tails, wings, claws, feet, fur, feathers, plates, auras and jewelry (Source/People/Beast*.cpp)
using namespace nt;
using namespace nt::characters;
using namespace nt::packs;
using namespace nt::runtime;

#if defined(NT_PACK_FOLDER) // there are no files on the Web
namespace {

template <typename T, u32 N>
struct Few {
    T values[N];
    const T* begin() const { return values; }
    const T* end() const { return values + N; }
};
template <typename T, typename... More>
constexpr Few<T, 1 + sizeof...(More)> few(T first, More... more) { return {{first, static_cast<T>(more)...}}; }

struct Tailor {
    Engine engine;
    models::Wardrobe wardrobe;
    bool ready = false;

    Tailor() {
        ready = static_cast<bool>(engine.initialize(nullptr));
        wardrobe.create(engine);
        engine.assets().finishLoading();
        ready = ready && wardrobe.catalog() != nullptr;
    }
    ~Tailor() { engine.shutdown(); }

    // `set` as in a file: "species.horns": "ram", …
    bool dress(PersonKit& kit, const char* species, const char* set, const FolkLook* wears = nullptr, const char* sex = "female") {
        FolkLook look;
        look.garment = FolkLook::Garment::None, look.footwear = FolkLook::Footwear::Bare, look.undressed = true, look.fists = false;
        if (wears) look = *wears;
        wardrobe.dress(look, 5, kit, String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"seed\": 3, \"set\": {%s}}", species, sex, set).view());
        for (u32 i = 0; i < 12 && wardrobe.waiting(); ++i) engine.assets().finishLoading(), wardrobe.update(), engine.update(1.0 / 60.0);
        return wardrobe.waiting() == 0;
    }
};

bool sound(const PersonKit& kit, const char* what) {
    String problem;
    bool good = kit.mesh.validate(&problem) && kit.mesh.joints.size() == kit.mesh.positions.size() && kit.mesh.weights.size() == kit.mesh.positions.size();
    const Aabb box = kit.mesh.bounds();
    const Vec3 size = box.max - box.min;
    good = good && size.y > 1.2f && size.y < 3.2f && size.x < 4.5f && size.z < 2.6f && box.min.y > -0.06f;
    for (u32 i = 0; good && i < kit.mesh.positions.size(); ++i) {
        const Vec3 p = kit.mesh.positions[i];
        const Vec4 w = kit.mesh.weights[i];
        good = p.x == p.x && p.y == p.y && p.z == p.z && abs(w.x + w.y + w.z + w.w - 1.0f) < 0.02f && abs(length(kit.mesh.normals[i]) - 1.0f) < 0.05f;
        for (u32 k = 0; k < 4; ++k) good = good && kit.mesh.joints[i].index[k] < kit.skeleton.jointCount();
        if (!good) NT_LOG_WARNING("Test", "%s: vertex %u at %.2f %.2f %.2f, weights %.3f, normal %.3f", what, i, static_cast<f64>(p.x), static_cast<f64>(p.y), static_cast<f64>(p.z), static_cast<f64>(w.x + w.y + w.z + w.w), static_cast<f64>(length(kit.mesh.normals[i])));
    }
    if (!good) NT_LOG_WARNING("Test", "%s: %s, %.2f x %.2f x %.2f m from %.3f, %u triangles", what, problem.cStr(), static_cast<f64>(size.x), static_cast<f64>(size.y), static_cast<f64>(size.z), static_cast<f64>(box.min.y), kit.mesh.triangleCount());
    return good;
}
u32 chainsNamed(const PersonKit& kit, const char* name) {
    u32 count = 0;
    for (const SwayChain& chain : kit.chains) count += kit.skeleton.names[chain.first].view().startsWith(name);
    return count;
}
// How many vertices hang on joints of a chain
u32 onChains(const PersonKit& kit) {
    u32 count = 0;
    for (u32 i = 0; i < kit.mesh.joints.size(); ++i) {
        bool on = false;
        for (u32 k = 0; k < 4; ++k) on |= kit.mesh.joints[i].index[k] >= kJointCount && kit.mesh.weights[i][k] > 0.01f;
        count += on;
    }
    return count;
}
} // namespace

// Each choice and both ends of each slider make somebody who is whole
NT_TEST(Beast, EveryChoiceMakesAWholePerson) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    const custom::Catalog& catalog = *tailor.wardrobe.catalog();
    for (const char* const species : few("cinderscale", "fenhorn")) {
        const custom::Sheet& sheet = *catalog.sheet(Name(species), Name("female"));
        for (const char* const id : few("species.horns", "species.hornCount", "species.hornJewelry", "species.tail", "species.tailShape", "species.wings", "species.wingPose", "species.claws", "species.feet", "species.furPlace", "species.featherPlace", "species.shell", "species.aura", "species.element", "species.elementPlace", "species.energy", "eyes.effect")) {
            const u32 at = catalog.find(Name(id));
            NT_REQUIRE(at != custom::kNoFeature);
            for (const custom::Option& choice : sheet.features[at].options) {
                PersonKit kit;
                const String set = String::format("\"species.fur\": 0.5, \"species.feathers\": 0.3, \"species.wings\": \"bat\", \"species.tail\": \"smooth\", \"species.element\": \"ice\", \"%s\": \"%s\"", id, choice.id.cStr());
                const String what = String::format("%s %s = %s", species, id, choice.id.cStr());
                NT_EXPECT(tailor.dress(kit, species, set.cStr()) && sound(kit, what.cStr()));
                tailor.wardrobe.release(kit);
            }
        }
        for (const char* const end : few("-1", "1")) {
            PersonKit kit;
            String set("\"species.fur\": 1, \"species.feathers\": 1, \"species.wings\": \"dragon\", \"species.wingPose\": \"folded\", \"species.shell\": \"shoulders\", \"species.shellSpikes\": 1, \"species.hornCount\": \"three\", \"species.hornWorn\": 1, \"species.hornRings\": 1");
            for (const char* const id : few("species.hornSize", "species.hornWidth", "species.hornCurve", "species.hornHeight", "species.hornSpread", "species.hornAngle", "species.tailLength", "species.tailWidth", "species.wingSize", "species.wingShape", "species.clawSize", "species.furLength", "species.featherLength", "species.shellSize"))
                set.appendFormat(", \"%s\": %s", id, end);
            NT_EXPECT(tailor.dress(kit, species, set.cStr()) && sound(kit, end));
            tailor.wardrobe.release(kit);
        }
    }
}

NT_TEST(Beast, OthersHaveNoneOfIt) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    PersonKit usual, wishing;
    NT_REQUIRE(tailor.dress(usual, "human", ""));
    NT_REQUIRE(tailor.dress(wishing, "human", "\"species.horns\": \"ram\", \"species.tail\": \"spade\", \"species.wings\": \"bat\", \"species.claws\": \"long\", \"species.fur\": 1, \"species.aura\": \"flames\", \"eyes.effect\": \"flames\""));
    NT_EXPECT(usual.mesh.positions.size() == wishing.mesh.positions.size() && wishing.auras.empty() && chainsNamed(wishing, "tail") == 0 && chainsNamed(wishing, "wing") == 0);
    // What belongs to those two only is not even offered to others
    const custom::Catalog& catalog = *tailor.wardrobe.catalog();
    for (const custom::Species& species : catalog.species()) {
        const bool beastly = species.id == Name("cinderscale") || species.id == Name("fenhorn");
        u32 offered = 0;
        for (const custom::Feature& feature : catalog.sheet(species.id, Name("male"))->features) offered += feature.available && feature.id.view().startsWith("species.");
        NT_EXPECT(beastly ? offered > 45 : offered == 0);
    }
    // And who can have it may do without
    PersonKit plain;
    NT_REQUIRE(tailor.dress(plain, "fenhorn", "\"species.horns\": \"none\", \"species.tail\": \"none\""));
    NT_EXPECT(chainsNamed(plain, "tail") == 0 && plain.auras.empty());
}

NT_TEST(Beast, HornsAreAPairOnBothSides) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    PersonKit none, one, three; // without hair, which would make room for the horns
    NT_REQUIRE(tailor.dress(none, "fenhorn", "\"species.horns\": \"none\", \"species.tail\": \"none\", \"hair.style\": \"none\"") && tailor.dress(one, "fenhorn", "\"species.horns\": \"straight\", \"species.tail\": \"none\", \"hair.style\": \"none\"") && tailor.dress(three, "fenhorn", "\"species.horns\": \"straight\", \"species.hornCount\": \"three\", \"species.tail\": \"none\", \"hair.style\": \"none\""));
    const u32 each = one.mesh.positions.size() - none.mesh.positions.size();
    NT_EXPECT(each > 300 && each % 2 == 0 && three.mesh.positions.size() - none.mesh.positions.size() == each * 3);
    // The highest places are the two tips, about as far from the middle
    Vec3 left{0, -1, 0}, right{0, -1, 0};
    for (const Vec3& p : one.mesh.positions) (p.x < 0.0f ? left : right) = p.y > (p.x < 0.0f ? left : right).y ? p : (p.x < 0.0f ? left : right);
    NT_EXPECT(left.y > none.mesh.bounds().max.y + 0.1f && abs(left.y - right.y) < 0.02f && abs(left.x + right.x) < 0.02f && right.x > 0.04f);
}

NT_TEST(Beast, TailsHangOnTheirChainAndLeaveClothes) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    PersonKit bare, robed;
    FolkLook robe;
    robe.garment = FolkLook::Garment::Robe;
    NT_REQUIRE(tailor.dress(bare, "cinderscale", "") && tailor.dress(robed, "cinderscale", "\"species.tailShape\": \"low\"", &robe));
    for (const PersonKit* const kit : few(&bare, &robed)) {
        NT_EXPECT(chainsNamed(*kit, "tail") == 1 && onChains(*kit) > 300);
        const SwayChain& chain = kit->chains[0];
        NT_EXPECT(chain.count == 8 && static_cast<u32>(kit->skeleton.parents[chain.first]) == static_cast<u32>(kHips));
        // The joints lie in the tail: in the pose of the mesh, one behind the other
        Array<Transform> model;
        model.resize(kit->skeleton.jointCount());
        animation::localToModel(kit->skeleton, kit->skeleton.rest.span(), model.span());
        for (u32 i = 0; i < chain.count; ++i) {
            const Vec3 at = inverse(kit->skeleton.inverseBind[chain.first + i]).transformPoint({});
            NT_EXPECT(distance(at, model[chain.first + i].translation) < 0.02f && at.y > 0.02f && at.z > 0.05f && (i == 0 || at.z > inverse(kit->skeleton.inverseBind[chain.first + i - 1]).transformPoint({}).z - 0.05f));
        }
    }
    // Under a robe that reaches the ground it goes behind the cloth
    f32 cloth[4] = {}, tail[4] = {1e9f, 1e9f, 1e9f, 1e9f};
    for (u32 i = 0; i < robed.mesh.positions.size(); ++i) {
        const Vec3 p = robed.mesh.positions[i];
        if (abs(p.x) > 0.03f || p.y < 0.2f || p.y > 0.8f) continue;
        const u32 shelf = min(static_cast<u32>((p.y - 0.2f) / 0.15f), 3u);
        const u32 joint = robed.mesh.joints[i].index[0];
        const bool on = joint >= robed.chains[0].first && joint < robed.chains[0].first + robed.chains[0].count; // (the robe swings on joints of its own)
        if (on) tail[shelf] = min(tail[shelf], p.z);
        else cloth[shelf] = max(cloth[shelf], p.z);
    }
    for (u32 i = 0; i < 4; ++i) NT_EXPECT(tail[i] > cloth[i] - 0.02f);
}

NT_TEST(Beast, WingsHaveAChainEachAndStayOffTheGround) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    for (const char* const pose : few("folded", "half", "open")) {
        PersonKit kit;
        NT_REQUIRE(tailor.dress(kit, "fenhorn", String::format("\"species.wings\": \"bat\", \"species.wingSize\": 1, \"species.tail\": \"none\", \"species.wingPose\": \"%s\"", pose).cStr()));
        NT_EXPECT(chainsNamed(kit, "wing.l") == 1 && chainsNamed(kit, "wing.r") == 1);
        f32 lowest = 1e9f, widest = 0.0f;
        for (u32 i = 0; i < kit.mesh.positions.size(); ++i) {
            if (kit.mesh.joints[i].index[0] >= kJointCount) lowest = min(lowest, kit.mesh.positions[i].y), widest = max(widest, abs(kit.mesh.positions[i].x));
        }
        NT_EXPECT(lowest > 0.05f && (StringView(pose) == "open" ? widest > 1.0f : StringView(pose) == "folded" ? widest < 0.75f : widest > 0.5f));
        tailor.wardrobe.release(kit);
    }
    // A cape has no room beside them
    FolkLook caped;
    caped.garment = FolkLook::Garment::Tunic, caped.wears.back = Name("ShadowCloak");
    PersonKit with, without, bare;
    FolkLook plain = caped;
    plain.wears.back = {};
    NT_REQUIRE(tailor.dress(with, "fenhorn", "\"species.wings\": \"bat\"", &caped) && tailor.dress(without, "fenhorn", "\"species.wings\": \"bat\"", &plain) && tailor.dress(bare, "fenhorn", "", &caped));
    NT_EXPECT(with.mesh.positions.size() == without.mesh.positions.size());
}

NT_TEST(Beast, FeetStandOnTheGroundAndShoesFit) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    FolkLook booted;
    booted.garment = FolkLook::Garment::Tunic, booted.footwear = FolkLook::Footwear::Boots;
    for (const char* const feet : few("clawed", "talons", "hooves", "horseHooves", "paws")) {
        const String set = String::format("\"species.tail\": \"none\", \"species.feet\": \"%s\"", feet);
        for (const FolkLook* const look : few(static_cast<const FolkLook*>(nullptr), static_cast<const FolkLook*>(&booted))) {
            PersonKit kit;
            NT_REQUIRE(tailor.dress(kit, "fenhorn", set.cStr(), look));
            // In the space of the ankles, where the ground is that far below them
            Array<Transform> model;
            model.resize(kit.skeleton.jointCount());
            animation::localToModel(kit.skeleton, kit.skeleton.rest.span(), model.span());
            f32 low = 1e9f, front = 1e9f;
            for (u32 i = 0; i < kit.mesh.positions.size(); ++i) {
                if (kit.mesh.joints[i].index[0] != kAnkleR || kit.mesh.weights[i].x < 0.9f) continue;
                const Vec3 p = kit.skeleton.inverseBind[kAnkleR].transformPoint(kit.mesh.positions[i]);
                low = min(low, p.y), front = min(front, p.z);
            }
            NT_EXPECT(abs(low + model[kAnkleR].translation.y) < 0.02f && front < -0.08f && front > -0.32f);
            NT_EXPECT(sound(kit, feet));
            tailor.wardrobe.release(kit);
        }
    }
}

NT_TEST(Beast, FurAndPlatesGiveWayUnderClothes) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    FolkLook covered;
    covered.garment = FolkLook::Garment::Armor, covered.handwear = FolkLook::Handwear::Gauntlets;
    for (const char* const set : few("\"species.shell\": \"carapace\"", "\"species.shell\": \"back\"", "\"species.fur\": 1, \"species.furPlace\": \"chest\"", "\"species.claws\": \"long\"")) {
        PersonKit bare, plain, under, without;
        NT_REQUIRE(tailor.dress(bare, "fenhorn", set) && tailor.dress(plain, "fenhorn", "") && tailor.dress(under, "fenhorn", set, &covered) && tailor.dress(without, "fenhorn", "", &covered));
        NT_EXPECT(bare.mesh.positions.size() > plain.mesh.positions.size() + 200);
        NT_EXPECT(under.mesh.positions.size() == without.mesh.positions.size());
    }
}

NT_TEST(Beast, ScutesAreManyAndSmall) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    PersonKit plain;
    NT_REQUIRE(tailor.dress(plain, "fenhorn", "", nullptr, "male"));
    struct Sort {
        const char* id;
        u32 least, most; // triangles
    };
    for (const Sort& sort : few(Sort{"back", 3000u, 9000u}, Sort{"shoulders", 2000u, 7000u}, Sort{"spine", 1500u, 7000u}, Sort{"carapace", 6000u, 13000u}, Sort{"exoskeleton", 9000u, 15000u})) {
        PersonKit kit;
        NT_REQUIRE(tailor.dress(kit, "fenhorn", String::format("\"species.shell\": \"%s\", \"species.shellSize\": 1", sort.id).cStr(), nullptr, "male") && sound(kit, sort.id));
        const u32 largest = kit.mesh.triangleCount() - plain.mesh.triangleCount();
        tailor.wardrobe.release(kit);
        PersonKit usual;
        NT_REQUIRE(tailor.dress(usual, "fenhorn", String::format("\"species.shell\": \"%s\"", sort.id).cStr(), nullptr, "male"));
        const u32 more = usual.mesh.triangleCount() - plain.mesh.triangleCount();
        if (more < sort.least || more > sort.most) NT_LOG_WARNING("Test", "%s: %u triangles", sort.id, more);
        NT_EXPECT(more >= sort.least && more <= sort.most && largest < sort.most);
        // Close to the body: nobody is much deeper than without them
        const Aabb before = plain.mesh.bounds(), after = usual.mesh.bounds();
        NT_EXPECT(after.max.z - before.max.z < 0.02f && before.min.z - after.min.z < 0.02f && after.max.x - before.max.x < 0.03f);
        tailor.wardrobe.release(usual);
    }
}

NT_TEST(Beast, JewelryIsAtItsPlace) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    const custom::Catalog& catalog = *tailor.wardrobe.catalog();
    const custom::Feature& feature = catalog.sheet(Name("fenhorn"), Name("female"))->features[catalog.find(Name("deco.piercings"))];
    const custom::Feature *const place = feature.field(Name("place")), *const jewelry = feature.field(Name("jewelry"));
    NT_REQUIRE(place && jewelry);
    for (const char* const species : few("fenhorn", "cinderscale", "human", "elf", "dwarf", "orc", "gnome", "halfling")) {
        PersonKit plain;
        NT_REQUIRE(tailor.dress(plain, species, ""));
        const bool horned = StringView(species) == "fenhorn" || StringView(species) == "cinderscale", pointed = StringView(species) == "fenhorn" || StringView(species) == "elf" || StringView(species) == "gnome" || StringView(species) == "orc";
        for (const custom::Option& where : place->options) {
            const StringView id = where.id.view();
            const bool only = id.startsWith("horn") || id == "tail", mouth = id == "tongue";
            if ((only && !horned) || (id.startsWith("tip") && !pointed)) continue;
            PersonKit kit;
            NT_REQUIRE(tailor.dress(kit, species, String::format("%s\"deco.piercings\": [{\"place\": \"%s\", \"jewelry\": \"ring\"}]", mouth ? "\"expression.rest\": \"laugh\", \"expression.strength\": 1, " : "", where.id.cStr()).cStr()));
            const bool two = id == "lobes" || id == "helices" || id == "tips" || id == "cheeks" || id == "collar" || id == "horns";
            const u32 more = kit.mesh.positions.size() - plain.mesh.positions.size();
            if (!(more > 100 && (more % 2 == 0 || !two))) NT_LOG_WARNING("Test", "%s has nothing at %s", species, where.id.cStr());
            NT_EXPECT(more > 100 && sound(kit, where.id.cStr()));
            tailor.wardrobe.release(kit);
        }
    }
    for (const custom::Option& what : jewelry->options) {
        PersonKit kit;
        NT_REQUIRE(tailor.dress(kit, "elf", String::format("\"deco.piercings\": [{\"place\": \"lobes\", \"jewelry\": \"%s\"}, {\"place\": \"septum\", \"jewelry\": \"%s\"}]", what.id.cStr(), what.id.cStr()).cStr()) && sound(kit, what.id.cStr()));
        tailor.wardrobe.release(kit);
    }
}

NT_TEST(Beast, AurasAreFew) {
    Tailor tailor;
    NT_REQUIRE(tailor.ready);
    for (const char* const set : few("\"species.aura\": \"flames\"", "\"species.aura\": \"frost\"", "\"species.aura\": \"shadow\"", "\"species.aura\": \"stars\"", "\"species.aura\": \"nature\"", "\"species.element\": \"ice\"", "\"species.element\": \"water\"", "\"species.energy\": \"runes\"", "\"eyes.effect\": \"smoke\"")) {
        PersonKit kit;
        NT_REQUIRE(tailor.dress(kit, "fenhorn", set));
        f32 particles = 0.0f;
        for (const Aura& aura : kit.auras) {
            NT_EXPECT(aura.joint < kJointCount && aura.effect.loops && aura.count <= aura.effect.emitters.size());
            for (const render::EffectEmitter& e : aura.effect.emitters) particles += min(e.rate * 0.5f * (e.lifetime.low + e.lifetime.high), static_cast<f32>(e.capacity));
        }
        if (particles > 62.0f) NT_LOG_WARNING("Test", "%s: %.0f particles", set, static_cast<f64>(particles));
        NT_EXPECT(!kit.auras.empty() && particles <= 62.0f);
        tailor.wardrobe.release(kit);
        NT_EXPECT(kit.auras.size() > 0);
    }
}

#endif
