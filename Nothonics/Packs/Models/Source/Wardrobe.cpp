#include <Nothonics/Packs/Models/Wardrobe.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models {

using namespace runtime;
using namespace characters;
using Look = FolkLook;

namespace {

// What Parts.json says about the parts
enum Wear : u32 {
    HidesTorso = 1, HidesArms = 2, HidesLegs = 4, HidesFeet = 8, HidesHands = 16, HidesHair = 32, HidesFace = 64,
    NoHair = 128, NoEars = 256, Long = 512, Wide = 1024, Floating = 2048, HidesEars = 4096, FlatHair = 8192,
};
struct WearRow {
    const char* name;
    u32 bits;
};
#include "Wear.inl"

struct Choice {
    String name; // without the group
    u32 kind, version, bits;
};

u32 bitsOf(StringView named) {
    for (const WearRow& row : kWear) {
        if (named == row.name) return row.bits;
    }
    return 0;
}

struct Outfit {
    Array<Choice> parts;
    u32 bits = 0;

    u32 add(const char* name, u32 luck) {
        const u32 kind = findKind(String::format("People/%s", name).view());
        return kind == kNoKind ? 0u : put(name, kind, 1 + luck % versionsOf(kind));
    }
    u32 put(const char* name, u32 kind, u32 version) {
        const u32 has = bitsOf(String::format("%s_%u", name, version).view());
        parts.push(Choice{String(name), kind, version, has});
        bits |= has;
        return has;
    }
};

// A thing by its own name (FolkLook::Wears): it looks the same on everybody, luck has no say. kind: kNoKind if there is no such model
struct Named {
    String name;
    u32 kind = kNoKind, version = 1;

    explicit Named(Name said, const char* sex = "") {
        if (said.isEmpty()) return;
        StringView base = said.view();
        if (const usize at = base.findLast('_'); at != StringView::kNotFound && at + 1 < base.size()) {
            u32 number = 0;
            for (usize i = at + 1; i < base.size(); ++i) number = base[i] >= '0' && base[i] <= '9' && number < 1000 ? number * 10 + static_cast<u32>(base[i] - '0') : 1000;
            if (number >= 1 && number < 1000) version = number, base = base.substr(0, at);
        }
        name = String::format("%s%s", String(base).cStr(), sex);
        kind = findKind(String::format("People/%s", name.cStr()).view());
        if (kind != kNoKind && version > versionsOf(kind)) version = 1;
    }
    explicit operator bool() const { return kind != kNoKind; }
    u32 on(Outfit& outfit) const { return outfit.put(name.cStr(), kind, version); }
};

Look::Kin kinOf(const Look& look) {
    if (look.kin != Look::Kin::Any) return look.kin;
    if (look.snout == Look::Snout::Lizard && look.scales && look.horns != Look::Horns::None) return Look::Kin::Dragonfolk;
    if (look.bigEyes && look.ears == Look::Ears::Long) return Look::Kin::Goblin;
    if (look.tusks) return Look::Kin::Orc;
    if (look.ears == Look::Ears::Long) return Look::Kin::Elf;
    return Look::Kin::Human;
}

const char* headOf(const Look& look, Look::Kin kin) {
    switch (look.face) {
        case Look::Face::Skull: return "HeadSkull";
        case Look::Face::Wraps: return "HeadWraps";
        case Look::Face::Sack: return "HeadSack";
        case Look::Face::Stitches: return "HeadStitched";
        case Look::Face::Stone: return "HeadStone";
        case Look::Face::Cyclops: return "HeadCyclops";
        case Look::Face::Blank: return "HeadBlank";
        case Look::Face::ManyEyes: return "HeadManyEyes";
        case Look::Face::Human:
        case Look::Face::Helm: break;
    }
    switch (look.snout) {
        case Look::Snout::Dog: return "HeadDog";
        case Look::Snout::Lizard: return kin == Look::Kin::Dragonfolk ? "HeadDragonfolk" : "HeadLizard";
        case Look::Snout::Bull: return "HeadBull";
        case Look::Snout::Fish: return "HeadFish";
        case Look::Snout::Ape: return "HeadApe";
        case Look::Snout::Beak: return "HeadBeak";
        case Look::Snout::Horse: return "HeadHorse";
        case Look::Snout::Cat: return "HeadCat";
        case Look::Snout::Bat: return "HeadBat";
        case Look::Snout::None: break;
    }
    switch (kin) {
        case Look::Kin::Elf: return look.female ? "HeadElfF" : "HeadElfM";
        case Look::Kin::Dwarf: return look.female ? "HeadDwarfF" : "HeadDwarfM";
        case Look::Kin::Orc: return look.female ? "HeadOrcF" : "HeadOrcM";
        case Look::Kin::Halfling: return "HeadHalfling";
        case Look::Kin::Goblin: return "HeadGoblin";
        case Look::Kin::Giantkin: return "HeadGiantkin";
        case Look::Kin::Dragonfolk: return "HeadDragonfolk";
        case Look::Kin::Any:
        case Look::Kin::Human: break;
    }
    return look.female ? "HeadF" : "HeadM";
}

// Helmets and kettle hats are made for the skull that people share: a muzzle, horns of the head itself or a sack do not go into them.
bool fitsHelmet(const Look& look) {
    return look.snout == Look::Snout::None && look.face != Look::Face::Sack && look.face != Look::Face::Wraps;
}

// The word `helmet` is one of four kinds of them: light caps with light clothes, closed ones with armor, and now and then one that
// marks who leads. Bars over the nose and plates at the cheeks need a face with two eyes, a short nose and no horns, and what is
// closed around the jaw has no room for a beard.
const char* helmetOf(const Look& look, Look::Kin kin, u32 luck) {
    const bool plain = (look.face != Look::Face::Human && look.face != Look::Face::Skull) || kin == Look::Kin::Goblin || look.horns != Look::Horns::None;
    if (plain) return "SkullCap";
    const bool rough = kin == Look::Kin::Orc || kin == Look::Kin::Giantkin; // no fine plate for them
    const u32 roll = luck % 16;
    if (look.garment != Look::Garment::Armor) return roll < 9 ? "SkullCap" : roll < 15 ? "Helmet" : "CrestedHelm";
    if (rough) return roll < 4 ? "SkullCap" : roll < 13 ? "Helmet" : "CrestedHelm";
    return roll < 2 ? "SkullCap" : roll < 8 || (roll < 14 && look.beard != Look::Beard::None) ? "Helmet" : roll < 14 ? "Sallet" : "CrestedHelm";
}

// Under a hat that leaves the hair but sits close, hair lies down: what stands up or is tied up high is worn another way.
Look::Hair flatHair(Look::Hair hair) {
    switch (hair) {
        case Look::Hair::Curly:
        case Look::Hair::Wild: return Look::Hair::Short;
        case Look::Hair::Bun: return Look::Hair::Braids;
        case Look::Hair::Bob:
        case Look::Hair::Ponytail: return Look::Hair::Long;
        case Look::Hair::Mohawk: return Look::Hair::None;
        case Look::Hair::None:
        case Look::Hair::Short:
        case Look::Hair::Long:
        case Look::Hair::Braids: break;
    }
    return hair;
}

Outfit choose(const Look& look, u32 luck) {
    static constexpr const char* kEars[] = {"EarsRound", "EarsPointed", "EarsLong", "EarsFin", nullptr};
    static constexpr const char* kHair[] = {nullptr, "HairShort", "HairLong", "HairBob", "HairBraids", "HairBun", "HairCurly", "HairPonytail", "HairMohawk", "HairWild"};
    static constexpr const char* kHorns[] = {nullptr, "HornsSwept", "HornsBull", "HornsSingle"};
    static constexpr const char* kHats[] = {nullptr, "Circlet", "WizardHat", "Hood", "Cap", "Headband", "LeafCrown", "Helmet", "TallHat", "Straw", "Scarf", "FlatCap", "GreatHelm", "KettleHat"};
    const Look::Kin kin = kinOf(look);
    const auto chance = [&](u32 of) { return mixLuck(luck, of); };
    Outfit outfit;
    u32 hides = 0;

    // The head, and what sits on it
    const bool helm = look.face == Look::Face::Helm;
    const char* hat = helm ? "GreatHelm" : kHats[static_cast<u32>(look.headgear)];
    if (!helm && (look.headgear == Look::Headgear::Helmet || look.headgear == Look::Headgear::KettleHat)) {
        hat = !fitsHelmet(look) ? nullptr : look.headgear == Look::Headgear::Helmet ? helmetOf(look, kin, chance(25)) : hat;
    }
    const Named itsHat(hat ? look.wears.head : Name());
    if (!look.headless) {
        const u32 worn = itsHat ? itsHat.on(outfit) : hat ? outfit.add(hat, chance(1)) : 0u;
        if (!(worn & HidesFace)) {
            const u32 head = outfit.add(headOf(look, kin), chance(2));
            const bool beastly = look.snout != Look::Snout::None && look.face == Look::Face::Human;
            const char* const hair = kHair[static_cast<u32>((worn & FlatHair) ? flatHair(look.hair) : look.hair)];
            if (!(head & NoHair) && !(worn & HidesHair) && kin != Look::Kin::Goblin && hair) outfit.add(hair, chance(3));
            // Long ears find their way out of a hood, but not out of a helmet
            if (!(head & NoEars) && !(worn & HidesEars) && kEars[static_cast<u32>(look.ears)] && (!(worn & HidesHair) || look.ears == Look::Ears::Long)) outfit.add(kEars[static_cast<u32>(look.ears)], chance(4));
            if (look.beard != Look::Beard::None && !(head & NoHair)) outfit.add(look.beard == Look::Beard::Small ? "BeardSmall" : kin == Look::Kin::Dwarf && chance(5) % 3 != 0 ? "BeardBraided" : "BeardFull", chance(6));
            if (!beastly && look.face == Look::Face::Human) {
                if (look.tusks && kin != Look::Kin::Orc) outfit.add("Tusks", chance(7));
                if (look.fangs && kin != Look::Kin::Goblin) outfit.add("Fangs", chance(8));
            }
            // These heads have their own
            if (const char* const horns = kHorns[static_cast<u32>(look.horns)]; horns && look.snout != Look::Snout::Bull && kin != Look::Kin::Dragonfolk) outfit.add(horns, chance(9));
        }
    }

    // Clothes. What belongs together has the same number: a cuirass and its greaves
    const bool female = look.female, armor = look.garment == Look::Garment::Armor;
    const auto fitted = [&](const char* name, u32 number) { return outfit.add(String::format("%s%s", name, female ? "F" : "M").cStr(), number); };
    const u32 set = armor && look.suit != Look::Suit::Any ? static_cast<u32>(look.suit) - 1 : chance(10); // the four of ArmorM and ArmorF, in this order
    u32 worn = 0;
    const Named suit(look.wears.chest, female ? "F" : "M");
    if (suit) worn = suit.on(outfit);
    else switch (look.garment) {
        case Look::Garment::None: break;
        case Look::Garment::Tunic: worn = fitted(chance(11) % 4 == 0 ? "Vest" : "Tunic", set); break;
        case Look::Garment::Robe: worn = fitted("Robe", set); break;
        case Look::Garment::Armor: worn = fitted("Armor", set); break;
        case Look::Garment::Furs: worn = fitted("Furs", set); break;
        case Look::Garment::Shroud: worn = fitted("Shroud", set); break;
        case Look::Garment::Dress: worn = female ? outfit.add("DressF", set) : fitted("Robe", set); break;
        case Look::Garment::Apron: worn = fitted("Apron", set); break;
        case Look::Garment::Vest: worn = fitted("Vest", set); break;
        case Look::Garment::Coat: worn = fitted("Coat", set); break;
    }
    hides |= worn;
    if (!suit && ((armor && look.suit != Look::Suit::Leather) || (look.garment == Look::Garment::Furs && chance(12) % 3 == 0))) outfit.add("ShoulderPlates", set);
    const bool bones = look.face == Look::Face::Skull;
    if (!look.noLegs) {
        // Under a long garment stockings are enough, and nothing can poke through it
        if (!(worn & Long) && !(bones && look.garment == Look::Garment::None)) hides |= fitted("Trousers", chance(13));
        const bool plated = look.legPlates != Look::LegPlates::None;
        const Named plates(plated ? look.wears.legs : Name());
        if (plates) plates.on(outfit);
        else {
            if (look.legPlates == Look::LegPlates::Cuisses || (armor && plated)) outfit.add("Cuisses", set);
            if (look.legPlates == Look::LegPlates::Poleyns || (armor && plated)) outfit.add("Poleyns", set);
            if (plated) outfit.add("Greaves", set);
        }
        const Named shoes((worn & Long) && look.footwear == Look::Footwear::Boots ? Name() : look.wears.feet);
        if (shoes) hides |= shoes.on(outfit);
        else switch (look.footwear) {
            case Look::Footwear::Boots: hides |= outfit.add((worn & Long) ? "Slippers" : "Boots", chance(14)); break; // shafts would poke through
            case Look::Footwear::Sabatons: hides |= outfit.add("Sabatons", set); break;
            case Look::Footwear::Slippers: hides |= outfit.add("Slippers", chance(14)); break;
            case Look::Footwear::Bare:
                if (kin == Look::Kin::Goblin && chance(15) % 2) outfit.add("Sandals", chance(14));
                break;
        }
    } else hides |= HidesLegs | HidesFeet;
    const bool wide = (worn & Wide) != 0;
    const Named bracers(wide ? Name() : look.wears.arms), gloves(wide ? Name() : look.wears.hands);
    if (bracers) bracers.on(outfit);
    if (gloves) hides |= gloves.on(outfit);
    else switch (look.handwear) {
        case Look::Handwear::None: break;
        case Look::Handwear::Gauntlets: hides |= outfit.add(wide ? "Gloves" : "Gauntlets", set); break; // they do not go under wide sleeves
        case Look::Handwear::Gloves: hides |= outfit.add("Gloves", chance(16)); break;
        case Look::Handwear::Bracers:
            if (!wide && !bracers) outfit.add("Bracers", chance(16));
            break;
    }
    if (!(hides & HidesHands) && !bones) outfit.add(look.fists ? female ? "HandsFistF" : "HandsFistM" : female ? "HandsOpenF" : "HandsOpenM", 0);

    // On the belt and around the neck, for those who have a use for it
    const bool civil = look.face == Look::Face::Human && look.snout == Look::Snout::None && !look.noLegs;
    if (civil && look.garment != Look::Garment::None && look.garment != Look::Garment::Shroud) {
        if (look.garment == Look::Garment::Robe && chance(17) % 3 == 0) outfit.add("BeltBottles", chance(18));
        else if (look.garment != Look::Garment::Dress && chance(17) % 5 < 2) outfit.add("Pouches", chance(18));
        if (look.garment == Look::Garment::Dress && chance(19) % 2 && !(outfit.bits & HidesHair)) outfit.add("Jewelry", chance(20));
    }
    if (const Named cape(look.wears.back); cape && !look.wings) cape.on(outfit); // there is no room for both
    if (look.tail) outfit.add("Tail", kin == Look::Kin::Dragonfolk || look.scales ? 0 : chance(21));
    if (look.wings) outfit.add(look.feathered || (look.wings >> 16 & 255u) + (look.wings >> 8 & 255u) + (look.wings & 255u) > 480u ? "WingsFeathered" : "WingsBat", chance(22));
    if (look.shell) outfit.add("Shell", chance(23));
    outfit.add(bones ? "BodyBones" : female ? "BodyF" : "BodyM", bones ? chance(24) : 0u);
    outfit.bits = hides;
    return outfit;
}

// Broad people and round bellies: the same for the body and all that it wears. As fatten() in Blender/PeopleKit.py.
Vec3 fattened(Vec3 p, f32 wide, f32 belly) {
    const f32 more = wide - 1.0f, trunk = smoothstep(0.55f, 0.9f, p.y) * (1.0f - smoothstep(1.42f, 1.53f, p.y)), from = (p.y - 1.1f) / 0.17f, mid = exp(-from * from);
    const f32 front = smoothstep(-0.06f, 0.1f, -p.z), near = 1.0f - smoothstep(0.16f, 0.3f, abs(p.x)), aside = min(abs(p.x), 0.14f);
    const f32 z = p.z * (1.0f + more * trunk * near * 0.9f) - belly * mid * front * near * (0.13f - 0.9f * aside * aside * 4.0f);
    return {near > 0.0f ? p.x * (1.0f + (more * 0.75f * trunk + belly * 0.22f * mid) * near) : p.x, p.y, z};
}

// Of arms in sleeves only what one sees when looking into them: a hand's breadth above the wrist, a little thinner
bool cuffs(geometry::Mesh& mesh, const animation::Skeleton& skeleton) {
    Array<bool> shown;
    for (u32 i = 0; i < mesh.positions.size(); ++i) {
        const bool right = mesh.positions[i].x > 0.0f;
        const u32 elbow = right ? kElbowR : kElbowL;
        const Mat4 toWorld = inverse(skeleton.inverseBind[elbow]);
        const Vec3 q = skeleton.inverseBind[elbow].transformPoint(mesh.positions[i]);
        shown.push(q.y < -0.15f);
        if (shown.back()) mesh.positions[i] = toWorld.transformPoint({q.x * 0.9f, q.y, q.z * 0.9f});
    }
    Array<u32> indices;
    Array<geometry::Submesh> submeshes;
    for (geometry::Submesh part : mesh.submeshes) {
        const u32 first = indices.size();
        for (u32 t = part.firstIndex; t + 2 < part.firstIndex + part.indexCount; t += 3) {
            if (shown[mesh.indices[t]] && shown[mesh.indices[t + 1]] && shown[mesh.indices[t + 2]]) indices.pushAll(mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]);
        }
        part.firstIndex = first, part.indexCount = indices.size() - first;
        if (part.indexCount) submeshes.push(part);
    }
    mesh.indices = move(indices), mesh.submeshes = move(submeshes);
    return !mesh.indices.empty();
}

// --- Animals and monsters ------------------------------------------------------------------------------------------------

using Plan = CreatureLook::Plan;
using Head = CreatureLook::Head;
using Tail = CreatureLook::Tail;
using Form = CreatureLook::Form;

// The words that the bones of each kind were made with: for beasts from their files (Breeds.inl)
struct Beast {
    const char* kind;
    Head head;
    Tail tail;
    bool squat, longNeck, wings;
    u32 heads, tails;
    CreatureLook::Proportions own = {}; // if its leg is not 0
};
#include "Breeds.inl"
// Where the joints of creatures lie whose models have bones of their own size
struct Joints {
    const char* kind;
    bool tucks;
    u32 first, count;
};
#include "Joints.inl"
struct Other {
    const char* kind;
    Plan plan;
    Form form;
    bool wings = false;
    u32 heads = 1;
};
constexpr Other kOthers[] = {
    {"Creatures/Spider", Plan::Spider, Form::Usual}, {"Creatures/Serpent", Plan::Serpent, Form::Usual}, {"Creatures/SerpentWinged", Plan::Serpent, Form::Usual, true}, {"Creatures/Tree", Plan::Tree, Form::Usual}, {"Creatures/Mound", Plan::Mound, Form::Usual},
    {"Creatures/Eagle", Plan::Bird, Form::Usual}, {"Creatures/EagleTwoHeaded", Plan::Bird, Form::Usual, false, 2}, {"Creatures/Crow", Plan::Bird, Form::Usual}, {"Creatures/Vulture", Plan::Bird, Form::Usual}, {"Creatures/Owl", Plan::Bird, Form::Usual},
    {"Creatures/TerrorBird", Plan::Bird, Form::Usual}, {"Creatures/Phoenix", Plan::Bird, Form::Usual}, {"Creatures/Cockatrice", Plan::Bird, Form::Usual}, {"Creatures/Bat", Plan::Bird, Form::Bat}, {"Creatures/Scorpion", Plan::Scorpion, Form::Usual}, {"Creatures/Crab", Plan::Crab, Form::Usual},
    {"Creatures/Ant", Plan::Insect, Form::Ant}, {"Creatures/Beetle", Plan::Insect, Form::Beetle}, {"Creatures/Mantis", Plan::Insect, Form::Mantis}, {"Creatures/Hornet", Plan::Insect, Form::Hornet}, {"Creatures/Firefly", Plan::Insect, Form::Firefly}, {"Creatures/Centipede", Plan::Centipede, Form::Usual},
    {"Creatures/Shark", Plan::Fish, Form::Shark}, {"Creatures/Catfish", Plan::Fish, Form::Catfish}, {"Creatures/Angler", Plan::Fish, Form::Angler}, {"Creatures/Whale", Plan::Fish, Form::Whale}, {"Creatures/Dolphin", Plan::Fish, Form::Dolphin}, {"Creatures/Ray", Plan::Fish, Form::Ray}, {"Creatures/Makara", Plan::Fish, Form::Makara},
    {"Creatures/Kraken", Plan::Kraken, Form::Usual}, {"Creatures/Jelly", Plan::Jelly, Form::Usual}, {"Creatures/Bloom", Plan::Bloom, Form::Usual}, {"Creatures/Worm", Plan::Worm, Form::Usual}, {"Creatures/Slug", Plan::Slug, Form::Usual}, {"Creatures/Snail", Plan::Slug, Form::Usual},
    {"Creatures/RatSwarm", Plan::Swarm, Form::Rat}, {"Creatures/BatSwarm", Plan::Swarm, Form::Bat}, {"Creatures/BugSwarm", Plan::Swarm, Form::Bug}, {"Creatures/CrowSwarm", Plan::Swarm, Form::Crow}, {"Creatures/FishSwarm", Plan::Swarm, Form::Fish}, {"Creatures/SnakeSwarm", Plan::Swarm, Form::Snake}, {"Creatures/WeaselSwarm", Plan::Swarm, Form::Weasel}, {"Creatures/FireflySwarm", Plan::Swarm, Form::Firefly},
    {"Creatures/Flame", Plan::Floater, Form::Flame}, {"Creatures/Wave", Plan::Floater, Form::Wave}, {"Creatures/Cloud", Plan::Floater, Form::Cloud}, {"Creatures/BellSpirit", Plan::Floater, Form::Bell}, {"Creatures/Wisp", Plan::Floater, Form::Wisp},
    {"Creatures/Umbrella", Plan::Spook, Form::Umbrella}, {"Creatures/Lantern", Plan::Spook, Form::Lantern}, {"Creatures/FlyingHead", Plan::Spook, Form::Head}, {"Creatures/SeaMonk", Plan::Spook, Form::Monk}, {"Creatures/ClothSpirit", Plan::Spook, Form::Cloth},
    {"Creatures/GhostWhale", Plan::Fish, Form::Whale}, // after the living one, which is meant unless this one is named
};

const char* beastOf(const CreatureLook& look, u32 luck) {
    const auto either = [&](const char* a, const char* b) { return mixLuck(luck, 77) % 2 ? a : b; };
    const bool horned = look.horns || look.antlers || look.horn;
    switch (look.head) {
        case Head::Wolf:
            if (look.heads > 1) return "Cerberus";
            if (look.tail == Tail::Thin) return look.glowingEyes || look.spines ? "HellHound" : "Dog"; // the hound has horns and a collar
            if (look.tail == Tail::Hand) return "Dog";
            return look.mane || look.tail != Tail::Bushy ? "DireWolf" : either("Wolf", "DireWolf");
        case Head::Bear: return "Bear";
        case Head::Boar: return look.tail == Tail::Tuft ? "Bull" : look.tail == Tail::Spiked ? "Rhino" : horned ? "Goat" : "Boar";
        case Head::Rat: return look.wings ? "Jackalope" : look.spines ? "Porcupine" : "Rat";
        case Head::Cat: return look.sabres ? "SabreCat" : look.tail == Tail::Stub ? "Lynx" : "Cat";
        case Head::Owl: return "Griffin"; // an owl's head is for birds
        case Head::Lion: return look.wings ? "Manticore" : horned && look.tail == Tail::Lizard ? "Chimera" : "Lion";
        case Head::Eagle: return "Griffin";
        case Head::Lizard:
            if (look.heads > 1) return look.heads > 3 ? "Hydra" : "Zmey"; // the zmey: three heads and wings
            if (look.wings) return "Dragon";
            if (look.longNeck) return "LongNeck";
            return look.mane && horned ? "Stag" : look.squat && !look.spines ? "Lizard" : either("Drake", "Lizard");
        case Head::Toad: return "Toad";
        case Head::Bug: return "BugBeast";
        case Head::Centaur: return "Centaur";
        case Head::Horse: return look.wings ? "Peryton" : look.squat ? "Drake" : "Horse";
        case Head::Croc: return "Croc";
        case Head::Stag: return look.wings ? "Peryton" : "Stag";
        case Head::Elephant: return look.tusks || look.pattern == CreatureLook::Pattern::Shag ? "Mammoth" : "Elephant";
        case Head::Rhino: return "Rhino";
        case Head::Fox: return look.tails > 1 ? "Kitsune" : "Fox";
        case Head::Ape: return "Ape";
        case Head::Tortoise: return "Tortoise";
        case Head::Hare: return horned ? "Jackalope" : "Hare";
        case Head::Seal: return "Seal";
        case Head::Man: return either("Lamassu", "Sphinx");
    }
    return "Wolf";
}

void bonesOf(const Beast& beast, CreatureLook& rig) {
    rig.plan = Plan::Beast, rig.form = Form::Usual, rig.head = beast.head, rig.tail = beast.tail, rig.squat = beast.squat, rig.longNeck = beast.longNeck, rig.heads = beast.heads, rig.tails = beast.tails;
    rig.wings = beast.wings ? (rig.wings ? rig.wings : rig.coat) : 0u;
    rig.proportions = beast.own.leg > 0.0f ? &beast.own : nullptr;
}
void bonesOf(const Other& other, CreatureLook& rig) {
    rig.plan = other.plan, rig.form = other.form, rig.heads = other.heads, rig.tails = 1;
    if (other.plan == Plan::Serpent) rig.wings = other.wings ? (rig.wings ? rig.wings : rig.accent) : 0u;
    rig.places = nullptr, rig.placeCount = 0, rig.tucks = false;
    for (const Joints& own : kJoints) {
        if (StringView(own.kind) == StringView(other.kind)) rig.places = kPlaces + own.first, rig.placeCount = own.count, rig.tucks = own.tucks;
    }
}

} // namespace

StringView breedOf(const CreatureLook& look, u32 luck, CreatureLook& rig) {
    rig = look;
    const StringView named = look.model.view();
    if (!named.empty() || look.plan == Plan::Beast) {
        const StringView wanted = named.empty() ? StringView(beastOf(look, luck)) : named;
        for (const Beast& beast : kBeasts) {
            if (StringView(beast.kind).substr(7) == wanted) return bonesOf(beast, rig), beast.kind;
        }
        for (const Other& other : kOthers) {
            if (StringView(other.kind).substr(10) == wanted) return bonesOf(other, rig), other.kind;
        }
        if (look.plan == Plan::Beast) return {};
    }
    if (look.plan == Plan::Slug && look.shell) return "Creatures/Snail";
    const Other* best = nullptr;
    u32 fits = 0;
    for (const Other& other : kOthers) {
        if (other.plan != look.plan) continue;
        // Birds: the big ones, by chance. The others have a name of their own
        const bool named_ = other.plan == Plan::Bird && other.form == Form::Usual && other.heads == 1 && !StringView(other.kind).endsWith("/Eagle") && !StringView(other.kind).endsWith("/Vulture");
        if (named_) continue;
        const u32 fit = 1u + (other.form == look.form ? 8u : 0u) + (other.heads == look.heads ? 4u : 0u) + (look.plan == Plan::Serpent && other.wings == (look.wings != 0) ? 4u : 0u);
        if (fit > fits || (fit == fits && look.plan == Plan::Bird && mixLuck(luck, 78) % 2)) best = &other, fits = fit;
    }
    if (!best) return {};
    bonesOf(*best, rig);
    return best->kind;
}

void forEachBreed(FunctionRef<void(StringView, const CreatureLook&)> each) {
    CreatureLook rig;
    for (const Beast& beast : kBeasts) rig = {}, bonesOf(beast, rig), each(beast.kind, rig);
    for (const Other& other : kOthers) rig = {}, bonesOf(other, rig), each(other.kind, rig);
}

Array<String> outfitOf(const Look& look, u32 luck) {
    Array<String> names;
    for (const Choice& part : choose(look, luck).parts) names.push(String::format("People/%s_%u", part.name.cStr(), part.version));
    return names;
}

void Wardrobe::create(Engine& engine) {
    m_engine = &engine;
    m_orders.clear();
    m_stocked = m_library.create(engine);
    if (!m_stocked) return;
    if (!engine.assets().hasLoader<characters::MotionSet>()) {
        asset::AssetLoader<characters::MotionSet> loader;
        loader.load = [](characters::MotionSet& set, asset::LoadContext& context) { return set.load(context.data()) ? true : context.fail("not a file of motions"); };
        engine.assets().registerLoader<characters::MotionSet>(loader);
    }
    m_motions = engine.assets().load<characters::MotionSet>("Motions/Human.motions");
}

void Wardrobe::dress(const Look& look, u32 luck, PersonKit& kit) {
    forget(&kit);
    if (!m_stocked) return makeFolk(*m_engine, look, kit);
    kit.figure = nullptr, kit.materials.clear();
    makeFolkBones(look, kit);
    Order& order = m_orders.emplace();
    order.kit = &kit, order.look = look, order.luck = luck;
    for (const Choice& part : choose(look, luck).parts) order.pieces.push(Piece{part.kind, part.version, m_library.load(part.kind, part.version)});
}

void Wardrobe::dress(const CreatureLook& look, u32 luck, CreatureKit& kit) {
    forget(&kit);
    CreatureLook rig;
    const u32 kind = m_stocked ? findKind(breedOf(look, luck, rig)) : kNoKind;
    if (kind == kNoKind) return makeCreature(*m_engine, look, kit);
    kit.materials.clear();
    makeCreatureRig(rig, kit);
    Order& order = m_orders.emplace();
    order.creature = &kit, order.luck = luck, order.snake = look.tail == CreatureLook::Tail::Serpent;
    const u32 version = versionBy(kind, luck);
    order.pieces.push(Piece{kind, version, m_library.load(kind, version)});
}

void Wardrobe::forget(const void* kit) {
    for (u32 i = m_orders.size(); i-- > 0;) {
        if (m_orders[i].kit != kit && m_orders[i].creature != kit) continue;
        m_orders[i] = move(m_orders.back()), m_orders.pop();
    }
}

void Wardrobe::update() {
    if (!m_stocked) return;
    m_library.update({});
    for (u32 i = 0; i < m_orders.size(); ++i) {
        bool complete = true;
        for (Piece& piece : m_orders[i].pieces) {
            if (!piece.model || piece.model.get()) continue;
            if (piece.model.state() == asset::AssetState::Failed) piece.model.reset(); // the others go without it
            else complete = false;
        }
        // People wait for their motions too, which are few and come early
        if (m_orders[i].kit && m_motions && !m_motions.get() && m_motions.state() != asset::AssetState::Failed) complete = false;
        if (!complete) continue;
        const Order order = move(m_orders[i]);
        m_orders[i] = move(m_orders.back()), m_orders.pop();
        if (order.kit) sew(order);
        else raise(order);
        return; // one in each frame
    }
}

void Wardrobe::sew(const Order& order) {
    const Look& look = order.look;
    PersonKit& kit = *order.kit;
    kit.motions = motions();
    const u32 hides = choose(look, order.luck).bits;
    const bool bones = look.face == Look::Face::Skull, stockings = !(hides & HidesLegs);
    // What the body itself is covered with
    const StringView hide = bones ? "Bone" : look.face == Look::Face::Stone ? "StoneRough" : look.face == Look::Face::Wraps ? "LinenDirty" : look.scales || look.snout == Look::Snout::Lizard || look.snout == Look::Snout::Fish ? "Scales"
        : look.snout == Look::Snout::Beak ? "Feathers" : look.snout == Look::Snout::Ape ? "SkinRough" : look.snout != Look::Snout::None ? "FurShort" : "";
    Array<Tint> tints;
    const auto tint = [&](const char* slot, u32 color) { tints.push(Tint{Name(slot), color}); };
    tint("skin", look.skin), tint("hair", look.hairColor), tint("eyes", look.eyes), tint("main", look.main), tint("trim", look.trim), tint("belt", look.belt), tint("legs", look.legs), tint("boots", look.boots), tint("hands", look.hands);
    tint("hat", look.hat), tint("hatTrim", look.hatTrim), tint("horn", look.hornColor), tint("light", look.scales ? look.scales : 0xE0D4B8), tint("shell", look.shell ? look.shell : 0x6A5A3A), tint("tail", look.tail ? look.tail : look.skin), tint("wings", look.wings ? look.wings : 0xFFFFFF), tint("cape", look.cape);

    geometry::Mesh whole;
    Array<render::MaterialId> materials;
    const auto use = [&](render::MaterialId material) {
        for (u32 i = 0; i < materials.size(); ++i) {
            if (materials[i] == material) return i;
        }
        materials.push(material);
        return materials.size() - 1;
    };
    for (const Piece& piece : order.pieces) {
        const Model* const model = piece.model ? piece.model.get() : nullptr;
        if (!model || model->skinCount() == 0 || model->skeleton(0).jointCount() != kJointCount) continue;
        const StringView group = kindName(piece.kind).substr(7); // after "People/"
        const bool body = group.startsWith("Body"), round = group == "EarsRound", beard = group.startsWith("Beard");
        // Their joints may come in another order
        u16 mine[kJointCount];
        for (u32 i = 0; i < kJointCount; ++i) {
            const u32 found = kit.skeleton.find(model->skeleton(0).names[i]);
            mine[i] = static_cast<u16>(found == animation::kNoJoint ? 0u : found);
        }
        model->forEachSkinnedPart([&](StringView name, u32, const geometry::Mesh& shape, Span<const render::MaterialId>) {
            if (body && ((hides & HidesTorso && name.startsWith("BodyTorso")) || (hides & HidesLegs && name.startsWith("BodyLegs")) || (hides & HidesFeet && name.startsWith("BodyFeet")) || (hides & HidesHands && name.startsWith("Bones")))) return;
            if (name.endsWith(look.fists ? "Open" : "Fist")) return; // gloves have both
            geometry::Mesh part = shape;
            part.submeshes = shape.resolvedSubmeshes();
            const bool sleeved = body && hides & HidesArms && name.startsWith("BodyArms");
            if (sleeved && !cuffs(part, kit.skeleton)) return;
            for (geometry::JointIndices& index : part.joints) {
                for (u32 k = 0; k < 4; ++k) index.index[k] = mine[min(static_cast<u32>(index.index[k]), static_cast<u32>(kJointCount) - 1)];
            }
            if (round) { // closer to the head than they were made
                for (Vec3& p : part.positions) p.x = (abs(p.x) > 0.078f ? 0.078f + (abs(p.x) - 0.078f) * 0.55f : abs(p.x)) * (p.x < 0.0f ? -1.0f : 1.0f);
            }
            if (look.width != 1.0f || look.belly > 0.0f) {
                for (Vec3& p : part.positions) p = fattened(p, look.width, look.belly);
            }
            for (geometry::Submesh& piecewise : part.submeshes) {
                const StringView named = model->materialName(piecewise.material);
                render::MaterialId material;
                if (beard && named.endsWith("@hair")) {
                    const Tint own{Name("hair"), look.beardColor};
                    material = m_library.materialFor(named, order.luck, {&own, 1});
                } else if (named == "Skin@skin" && body && stockings && name.startsWith("BodyLegs") && hides & HidesTorso && hide.empty()) material = m_library.material("Linen", look.legs);
                else if (named == "Skin@skin" && !hide.empty()) material = m_library.material(hide, hide == "Bone" || hide == "StoneRough" || hide == "LinenDirty" ? 0xFFFFFF : look.skin);
                else if (look.glowing && named.endsWith("@eyes")) material = m_library.material("Glow", look.eyes);
                else material = m_library.materialFor(named, order.luck, tints.span());
                piecewise.material = use(material);
            }
            whole.append(part);
        });
    }
    if (whole.positions.empty()) return;
    kit.mesh = move(whole), kit.materials = move(materials);
    show(kit.mesh, kit.materials);
}

// Those who are there already
void Wardrobe::show(const geometry::Mesh& mesh, const Array<render::MaterialId>& materials) {
    Array<ecs::Entity> wearers;
    ecs::World& world = m_engine->world();
    world.query(ecs::QueryDesc().read<SkinnedMeshRenderer>()).each<const SkinnedMeshRenderer>([&](ecs::Entity entity, const SkinnedMeshRenderer& shown) {
        if (shown.mesh == &mesh) wearers.push(entity);
    });
    for (const ecs::Entity wearer : wearers) world.getMut<SkinnedMeshRenderer>(wearer)->materials = materials;
}

void Wardrobe::raise(const Order& order) {
    CreatureKit& kit = *order.creature;
    const CreatureLook& look = kit.look;
    const Piece& piece = order.pieces[0];
    const Model* const model = piece.model ? piece.model.get() : nullptr;
    if (!model || model->skinCount() == 0 || model->skeleton(0).jointCount() != kit.skeleton.jointCount()) {
        NT_LOG_WARNING("Models", "%s_%u does not fit its bones", String(kindName(piece.kind)).cStr(), piece.version);
        const CreatureLook wanted = look;
        makeCreature(*m_engine, wanted, kit);
        return show(kit.mesh, kit.materials);
    }
    const StringView kind = kindName(piece.kind);
    const bool beast = look.plan == CreatureLook::Plan::Beast, reptile = beast && (look.head == CreatureLook::Head::Lizard || look.head == CreatureLook::Head::Croc);
    // Fur has its own shades and is multiplied with these: what is nearly black would lose them all
    const auto lifted = [&](u32 color) {
        const f32 r = static_cast<f32>(color >> 16 & 255u), g = static_cast<f32>(color >> 8 & 255u), b = static_cast<f32>(color & 255u), most = max(max(r, g), max(b, 1.0f)), least = most < 48.0f ? 84.0f : reptile ? 96.0f : 118.0f; // what is meant to be black stays near it
        if (!beast || most >= least) return color;
        const f32 by = least / most;
        return static_cast<u32>(r * by) << 16 | static_cast<u32>(g * by) << 8 | static_cast<u32>(b * by);
    };
    const auto or_ = [](u32 a, u32 b) { return a ? a : b; };
    const u32 horn = or_(look.horn, or_(look.horns, look.antlers)), light = or_(look.light, beast ? 0xE0D0B0 : look.coat);
    const Tint tints[] = {{Name("coat"), lifted(look.coat)}, {Name("light"), lifted(light)}, {Name("accent"), lifted(look.accent)}, {Name("eyes"), look.eyes}, {Name("horn"), or_(horn, 0xE0D4B8)}, {Name("mane"), lifted(or_(look.mane, look.accent))},
                          {Name("wings"), or_(look.wings, look.coat)}, {Name("spines"), or_(look.spines, horn ? horn : 0xD0C0A0)}, {Name("shell"), or_(look.shell, 0x7A6A4A)}, {Name("growth"), or_(look.growth, 0x5A7A3A)}, {Name("skin"), or_(look.light, 0xD8A880)}, {Name("glow"), light}};
    geometry::Mesh whole;
    Array<render::MaterialId> materials;
    model->forEachSkinnedPart([&](StringView name, u32, const geometry::Mesh& shape, Span<const render::MaterialId>) {
        if (!look.saddle && name.startsWith("Saddle")) return;
        const bool plain = kind.endsWith("/Lizard") || kind.endsWith("/LongNeck") || kind.endsWith("/Drake");
        if ((plain && !horn && name == "Horns") || (kind.endsWith("/Bull") && !look.light && name == "Mane") || ((plain || kind.endsWith("/Boar")) && !look.spines && name == "Spines") || (kind.endsWith("/Seal") && !look.tusks && name == "Tusks") || (kind.endsWith("/BugBeast") && !look.shell && name == "Shell")
            || (kind.endsWith("/Tortoise") && !look.growth && name == "Growth") || (kind.endsWith("/Ape") && !order.snake && name == "Serpent") || (kind.endsWith("/HellHound") && look.spines && (name == "Horns" || name == "Collar")) || (kind.endsWith("/Jackalope") && name == (look.horn ? "Horns" : "Horn"))) return; // a wild one with a crest is nobody's hound
        geometry::Mesh part = shape;
        part.submeshes = shape.resolvedSubmeshes();
        for (geometry::Submesh& piecewise : part.submeshes) {
            const StringView own = model->materialName(piecewise.material), named = look.spines && own == "Beasts_HellHound@coat" ? StringView("Beasts_HellHoundPlain@coat") : own; // the cracks glow in a hell hound only
            const render::MaterialId material = (look.glowingEyes || look.glows) && named.endsWith("@eyes") ? m_library.material("Glow", look.eyes) : m_library.materialFor(named, order.luck, tints);
            u32 at = 0;
            while (at < materials.size() && !(materials[at] == material)) ++at;
            if (at == materials.size()) materials.push(material);
            piecewise.material = at;
        }
        whole.append(part);
    });
    kit.mesh = move(whole), kit.materials = move(materials);
    show(kit.mesh, kit.materials);
}

} // namespace nt::packs::models
