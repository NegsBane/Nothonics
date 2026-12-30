#include <Game/BestiaryDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;

namespace {
CVar<f32> gAside("sandbox.bestiaryAside", 0.0f, "Bestiary demo: and how far to the right, m");
CVar<i32> gPage("sandbox.bestiaryPage", 0, "Bestiary demo: which page is open at the start");
CVar<i32> gMood("sandbox.bestiaryMood", 0, "Bestiary demo: 1 they walk, 2 they fight, 3 they fall");
CVar<f32> gNear("sandbox.bestiaryNear", 8.8f, "Bestiary demo: how far away the camera begins, m");
CVar<bool> gGrown("sandbox.bestiaryGrown", false, "Bestiary demo: bodies that the engine grows, instead of the models");
CVar<i32> gOne("sandbox.bestiaryOne", -1, "Bestiary demo: show this one of the page alone");
CVar<String> gView("sandbox.bestiaryView", "", "Bestiary demo: with bestiaryOne, where the camera stays, as \"yaw distance height\" with the height of the middle after that: degrees around them and meters");
CVar<String> gModel("sandbox.bestiaryModel", "", "Bestiary demo: beasts wear this model instead of their own, such as Cow or Goat");
CVar<String> gWords("sandbox.bestiaryWords", "", "Bestiary demo: how they look, as the entries of this file say it (JSON), instead of their own words");

struct Entry {
    const char* name;
    bool folk;
    f32 size;
    const char* words;
};
struct Page {
    const char* name;
    Span<const Entry> entries;
};
constexpr Entry kPeople[] = {
    {"Human", true, 1.0f, R"({"female":true,"hair":"ponytail","hairColor":"#7a3b1e","garment":"tunic","main":"#3f7d5a","trim":"#e3d6a8","legs":"#4a3a2c","handwear":"bracers"})"},
    {"Elf", true, 1.05f, R"({"ears":"long","hair":"long","hairColor":"#e8d9a0","skin":"#f3d9c0","garment":"robe","main":"#2f5aa8","trim":"#d9b85a","headgear":"circlet","width":0.92})"},
    {"Dwarf", true, 0.72f, R"({"beard":"full","beardColor":"#a8481e","hair":"braids","hairColor":"#a8481e","garment":"armor","main":"#8f979f","trim":"#6b2f2a","headgear":"helmet","legPlates":"greaves","footwear":"sabatons","handwear":"gauntlets","width":1.35})"},
    {"Halfling", true, 0.58f, R"({"female":true,"hair":"curly","hairColor":"#5a3520","garment":"tunic","main":"#b5862f","footwear":"bare","width":1.12,"headgear":"none"})"},
    {"Orc", true, 1.12f, R"({"skin":"#7d9a56","tusks":true,"brow":true,"ears":"pointed","hair":"mohawk","hairColor":"#1c1a18","garment":"furs","main":"#6b4f35","width":1.28,"handwear":"bracers"})"},
    {"Gnome", true, 0.62f, R"({"beard":"small","beardColor":"#e8e4da","hair":"short","hairColor":"#e8e4da","garment":"robe","main":"#8a3f7a","headgear":"wizardHat","hat":"#8a3f7a","ears":"pointed"})"},
    {"Dragon folk", true, 1.12f, R"({"snout":"lizard","skin":"#b5452a","scales":"#e0b070","ears":"none","hair":"none","horns":"swept","tail":"#b5452a","garment":"armor","main":"#4a4f5a","trim":"#22252c","width":1.15,"eyes":"#f2c14e"})"},
    {"Horned folk", true, 1.02f, R"({"female":true,"skin":"#a83a4a","horns":"swept","hornColor":"#3a2a2a","hair":"long","hairColor":"#201018","tail":"#a83a4a","garment":"robe","main":"#2a2030","trim":"#a87f3a","headgear":"none","eyes":"#f2d24e"})"},
};
constexpr Entry kUndead[] = {
    {"Skeleton", true, 1.0f, R"({"face":"skull","skin":"#e8e2cc","eyes":"#7cc8ff","ears":"none","hair":"none","garment":"none","footwear":"bare"})"},
    {"Minotaur", true, 1.35f, R"({"snout":"bull","skin":"#6b4a32","horns":"bull","hair":"none","garment":"furs","main":"#4a3626","width":1.3,"tail":"#6b4a32"})"},
    {"Goblin", true, 0.66f, R"({"skin":"#8aa34a","ears":"long","hair":"none","fangs":true,"bigEyes":true,"eyes":"#d02020","garment":"tunic","main":"#5a4632"})"},
    {"Mummy", true, 1.0f, R"({"face":"wraps","faceColor":"#cfc39c","skin":"#cfc39c","glowing":true,"eyes":"#ffb020","hair":"none","ears":"none","garment":"tunic","main":"#c4b78e","trim":"#a89a70","legs":"#c4b78e"})"},
    {"Dark knight", true, 1.1f, R"({"garment":"armor","main":"#2a2c34","trim":"#501820","headgear":"greatHelm","plates":"#2a2c34","legPlates":"cuisses","footwear":"sabatons","handwear":"gauntlets","width":1.15})"},
    {"Harpy", true, 1.0f, R"({"female":true,"wings":"#7a5a3a","hair":"wild","hairColor":"#3a2a20","garment":"furs","main":"#7a5a3a","footwear":"bare"})"},
    {"Ogre", true, 1.6f, R"({"skin":"#b89a6a","brow":true,"tusks":true,"belly":1.0,"width":1.4,"hair":"none","garment":"furs","main":"#5a4028"})"},
    {"Cyclops", true, 1.9f, R"({"face":"cyclops","skin":"#c08a5a","hair":"none","beard":"full","garment":"furs","main":"#7a5a3a","width":1.3})"},
};
constexpr Entry kBeasts[] = {
    {"Wolf", false, 1.0f, R"({"head":"wolf","coat":"#6b6f78","light":"#c9c4b8","tail":"bushy"})"},
    {"Bear", false, 1.15f, R"({"head":"bear","coat":"#5a3d28","tail":"stub"})"},
    {"Horse", false, 1.0f, R"({"head":"horse","coat":"#8a5a34","mane":"#2a1c14","tail":"tuft","saddle":"#5b3a24","eyes":"#2a1b10"})"},
    {"Lion", false, 1.1f, R"({"head":"lion","coat":"#c9974a","light":"#ecd7a8","mane":"#7a4a20","tail":"tuft"})"},
    {"Tiger", false, 1.1f, R"({"head":"cat","coat":"#d9822b","light":"#f4ead8","tail":"thin","pattern":"stripes","accent":"#1c1614"})"},
    {"Dragon", false, 2.0f, R"({"head":"lizard","coat":"#a8322a","light":"#e0a860","horns":"#e8dcc0","wings":"#7a1f1c","spines":"#e8dcc0","tail":"spiked","longNeck":true,"eyes":"#ffd23a","glowingEyes":true})"},
    {"Griffin", false, 1.25f, R"({"head":"eagle","coat":"#b58a4a","light":"#f0e4c8","wings":"#8a6430","tail":"tuft"})"},
    {"Elephant", false, 1.6f, R"({"head":"elephant","coat":"#8d8a86","tusks":"#efe6cf","tail":"tuft","eyes":"#3a2a1a"})"},
};
constexpr Entry kCrawlers[] = {
    {"Spider", false, 1.3f, R"({"plan":"crawler","coat":"#2e2630","light":"#b03a2e","eyes":"#e02020","glowingEyes":true})"},
    {"Scorpion", false, 1.3f, R"({"plan":"scorpion","coat":"#7a4a24","eyes":"#201010"})"},
    {"Crab", false, 1.3f, R"({"plan":"crab","coat":"#b8492e","eyes":"#f0e8d0","spines":"#e0c0a0"})"},
    {"Mantis", false, 1.3f, R"({"plan":"insect","form":"mantis","coat":"#6fa03a","eyes":"#e0d060"})"},
    {"Hornet", false, 1.2f, R"({"plan":"insect","form":"hornet","coat":"#e0b030","pattern":"stripes","accent":"#201a10","wings":"#d8e4ea"})"},
    {"Centipede", false, 1.3f, R"({"plan":"centipede","coat":"#5a2a20","light":"#c04a28","accent":"#d8a040"})"},
    {"Hydra", false, 1.6f, R"({"plan":"serpent","heads":5,"coat":"#3f7a5a","light":"#c8d8a0","eyes":"#f0d040"})"},
    {"Worm", false, 1.5f, R"({"plan":"worm","coat":"#a8785a","light":"#d8b090"})"},
};
constexpr Entry kOdd[] = {
    {"Kraken", false, 1.5f, R"({"plan":"kraken","coat":"#7a3a5a","light":"#e0a8b0","eyes":"#f0d040"})"},
    {"Man eater", false, 1.4f, R"({"plan":"bloom","coat":"#c0304a","light":"#f0b0a0","accent":"#4a7a34","eyes":"#f0e040"})"},
    {"Raven", false, 1.2f, R"({"plan":"bird","head":"eagle","coat":"#22242c","flies":true,"tail":"feathers","eyes":"#e0b040","horns":"#38383c"})"},
    {"Rats", false, 1.2f, R"({"plan":"swarm","form":"rat","coat":"#5a4a40"})"},
    {"Wisp", false, 1.0f, R"({"plan":"floater","form":"wisp","coat":"#7cd8ff","glows":true,"eyes":"#ffffff"})"},
    {"Ghost", false, 1.1f, R"({"plan":"spook","form":"cloth","coat":"#c8d4dc","light":"#e8ece8","mane":"#20242c","eyes":"#d02030","glowingEyes":true})"},
    {"Shark", false, 1.3f, R"({"plan":"fish","form":"shark","coat":"#5a6a78","light":"#d8dce0"})"},
    {"Tree", false, 1.4f, R"({"plan":"tree","coat":"#5a4430","light":"#4a7a34","eyes":"#f0c040","glowingEyes":true})"},
    {"Ooze", false, 1.1f, R"({"plan":"mound","coat":"#5a8a4a","eyes":"#f0e060"})"},
    {"Catfish", false, 1.3f, R"({"plan":"fish","form":"catfish","coat":"#5a5a3a","light":"#a8a080","eyes":"#e8d040"})"},
    {"Angler", false, 1.3f, R"({"plan":"fish","form":"angler","coat":"#3a3a4a","light":"#6a5a5a","eyes":"#e8f0ff"})"},
    {"Cockatrice", false, 1.2f, R"({"plan":"bird","model":"Cockatrice","coat":"#6a7a3a","light":"#d8c890","eyes":"#e03030"})"},
};
constexpr Page kPages[] = {{"Peoples", kPeople}, {"Monsters who walk upright", kUndead}, {"Beasts", kBeasts}, {"Crawlers", kCrawlers}, {"Odd ones", kOdd}};
} // namespace

bool BestiaryDemo::build() {
    ground(80.0f, 0xA9A08F, 0x9C9382);
    setSun(0.75f, 2.7f, 90000.0f, 0xFFEFD8);
    m_walks = gMood.get() == 1, m_fights = gMood.get() == 2;
    m_modeled = !gGrown.get();
    show(static_cast<u32>(clamp(gPage.get(), 0, static_cast<i32>(Span<const Page>(kPages).size()) - 1)));
    return true;
}

bool BestiaryDemo::framed() const { return gNear.get() == 8.8f; } // no window in pictures from near

void BestiaryDemo::clear() {
    for (UniquePtr<Shown>& one : m_shown) one->person.destroy(), one->creature.destroy(), wardrobe().forget(&one->folk), wardrobe().forget(&one->kit);
    m_shown.clear();
}

void BestiaryDemo::show(u32 page) {
    clear();
    m_page = page;
    m_since = Stopwatch();
    const Span<const Entry> all = kPages[page].entries;
    f32 wide = 0.0f, x = 0.0f;
    // The modeled animals are longer and broader than the grown ones
    const auto room = [&](const Entry& e) { return e.folk ? 0.75f + 0.55f * e.size : m_modeled ? 0.9f + 1.6f * e.size : 0.7f + 1.15f * e.size; };
    for (u32 i = 0; i < all.size(); ++i) wide += gOne.get() < 0 || static_cast<u32>(gOne.get()) == i ? room(all[i]) : 0.0f;
    x = -0.5f * wide;
    // Far enough away to see the whole row
    const f32 away = gNear.get() == 8.8f ? max(8.8f, 0.62f * wide) : gNear.get();
    camera.place({gAside.get(), 0.9f + 0.17f * away, away}, {gAside.get(), 0.95f, 0});
    for (u32 i = 0; i < all.size(); ++i) {
        const Entry& e = all[i];
        if (gOne.get() >= 0 && static_cast<u32>(gOne.get()) != i) continue;
        UniquePtr<Shown> one = makeUnique<Shown>();
        JsonDocument words(heapAllocator());
        if (!words.parse(gWords.get().empty() ? StringView(e.words) : StringView(gWords.get()))) NT_LOG_WARNING("Bestiary", "Cannot read %s", e.name);
        one->name = e.name, one->human = e.folk;
        one->home = {x + 0.5f * room(e), 0.02f, 0};
        x += room(e);
        if (e.folk) {
            FolkLook look;
            readFolk(words.root(), look);
            if (m_modeled) wardrobe().dress(look, 100 + i, one->folk);
            else makeFolk(engine(), look, one->folk);
            one->person.create(engine(), one->folk, one->home, kPi + 0.35f, e.size);
        } else {
            CreatureLook look;
            readCreature(words.root(), look);
            if (!gModel.get().empty()) look.model = Name(gModel.get());
            if (m_modeled) wardrobe().dress(look, 100 + i, one->kit);
            else makeCreature(engine(), look, one->kit);
            one->creature.create(engine(), one->kit, one->home, kPi + 0.75f, e.size);
        }
        m_shown.push(move(one));
    }
    m_arriving = true;
}

void BestiaryDemo::frame(f32 dt) {
    m_clock += dt;
    if (m_arriving && wardrobe().waiting() == 0) {
        m_arriving = false, m_grew = static_cast<f32>(m_since.elapsed().seconds());
        NT_LOG_INFO("Bestiary", "%s %s in %.2f s", kPages[m_page].name, m_modeled ? "came" : "grew", m_grew);
    }
    if (gOne.get() >= 0) free = false, look = Transform{Vec3{0.0f, 1.25f, 2.7f}, Quat::fromAxisAngle({1, 0, 0}, -0.16f), Vec3{1.0f}};
    if (gOne.get() >= 0 && !gView.get().empty()) {
        f32 numbers[4] = {0, 1, 1.6f, 1.6f};
        const StringView text = gView.get();
        usize at = 0;
        for (u32 i = 0; i < 4 && at < text.size(); ++i, ++at) {
            const usize from = at;
            while (at < text.size() && text[at] != ' ') ++at;
            static_cast<void>(parseF32(StringView(text.data() + from, at - from), numbers[i]));
        }
        const f32 yaw = numbers[0] * kDegreesToRadians;
        look.translation = {numbers[1] * sin(yaw), numbers[2], numbers[1] * cos(yaw)};
        look.rotation = Quat::lookRotation(Vec3{0, numbers[3], 0} - look.translation);
    }
    for (UniquePtr<Shown>& one : m_shown) {
        if (one->human) continue;
        Creature& c = one->creature;
        c.update(dt);
        c.lookAt(camera.position());
        if (m_fights && !c.busy() && m_clock >= m_next) c.act(c.favorite(m_acts++));
        if (gMood.get() == 3 && m_clock > 1.0f) c.die();
    }
    if (m_fights && m_clock >= m_next) m_next = m_clock + 3.2f, ++m_acts; // all at once, with a rest between, and not the same one each time
}

void BestiaryDemo::step(f32 dt) {
    // Around in circles
    for (UniquePtr<Shown>& one : m_shown) {
        const bool goes = m_walks;
        if (one->human) {
            Person& p = one->person;
            if (goes) p.turn(p.yaw + 1.2f, 1.3f, dt);
            p.walk(goes ? p.facing() * (1.8f * sqrt(p.size())) : Vec3{}, dt);
        } else {
            Creature& c = one->creature;
            // Whoever lunged at somebody goes back to its place
            const Vec3 back = one->home - c.feet();
            c.walk(goes ? c.facing() * (1.8f * sqrt(c.size())) : c.busy() ? Vec3{} : Vec3{back.x, 0, back.z} * 2.0f, goes ? c.yaw + 1.3f : c.yaw, dt);
        }
    }
}

void BestiaryDemo::widgets(ui::Context& ui) {
    for (u32 i = 0; i < Span<const Page>(kPages).size(); ++i) {
        if (ui.button(kPages[i].name)) show(i);
    }
    ui.checkbox("Walk", m_walks);
    ui.checkbox("Fight", m_fights);
    if (ui.button("Fall")) {
        for (UniquePtr<Shown>& one : m_shown) {
            if (!one->human) one->creature.die();
        }
    }
    if (ui.checkbox("From the Models pack", m_modeled)) show(m_page);
    ui.labelFormat(m_arriving ? "On their way" : m_modeled ? "There in %.2f s" : "Grown in %.2f s", m_grew);
}

void BestiaryDemo::overlay(ui::Context& ui) {
    for (const UniquePtr<Shown>& one : m_shown) writeAt(ui, one->home + Vec3{0, -0.02f, 0.9f}, 18.0f, one->name);
}

} // namespace sandbox
