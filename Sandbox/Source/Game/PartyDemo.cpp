#include <Game/PartyDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Terrain/Generation.h>

namespace sandbox {

using namespace nt;
using namespace nt::characters;
using namespace nt::packs::medieval;
using namespace nt::runtime;
using input::Control;
using input::MouseControl;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
CVar<i32> gWave("sandbox.partyWave", 0, "Party demo: which wave comes first");
CVar<bool> gRides("sandbox.partyRides", false, "Unattended runs of the Party demo: the leader rides around");
CVar<bool> gSails("sandbox.partySails", false, "Unattended runs of the Land demo: they go to sea, and somebody falls into it");
CVar<f32> gView("sandbox.partyView", 0.0f, "Unattended runs of the Party demo: how far away the camera is, m");
CVar<bool> gHigh("sandbox.partyHigh", false, "Unattended runs of the Party demos: seen from above");
// One letter is one cell of three meters
constexpr const char* kHalls[] = {
    "##############################", "#.....#########......#########", "#.k...###....##..A...##....h##", "#.....D......D.......##.....##", "#..S..###.##.##.l..l.D......##", "#.....###.##.####D#####..o..##", "#b...b###.##.####.#####.....##", "#########.##.####.########D###", "#########.##......####......##", "##......#.############.~~~~.##", "##.tt.c.D..........##..~~~~.##",
    "##......#########..DD..~~~~.##", "##w...h.#########..##..====.##", "##################.##..~~~~.##", "####,,,,,,########.##.......##", "####,%,,,,,,,,,,,,.##########", "####,,,x,,################XXX#", "####,,,,,%################X.X#", "##############################"};
constexpr const char* kTown[] = {
    "TTTTTTTTTTTTTTTTTTTTTTTTTTTT", "T,,,,,,,,,,_,,,,,,,,,,,,,,,T", "T,HHHHHH,,,_,,HHHHHHHH,,,,,T", "T,H__h_H,,,_,,H_____sH,,,,,T", "T,H____H,L,_,,H_tt___H,,,,,T", "T,Ht__bH,,,_,,H______H,ffff", "T,HHDHHH,,,_L,HHHDHHHH,f,,,T", "T,,,_,,,,,,_,,,,,_,,,,,f,,,T", "T___________________________", "T,,,_,,,,___W__,,_,,,,,,,,,T", "T,k,_,,L,_______,_L,,HHHHH,T", "T,,HDHHH,_______,_,,,H_b_H,T", "T,,H___H,,,_,,,,,____D___H,T", "T,,H_cHH,,,_,,,,,,,,,H_h_H,T", "T,,HHHH,,~~~~~,,,,ll,HHHHH,T", "T,,,,,,,,~~~~~,,,,,,,,,,,,,T", "TTTTTTTTTTT_TTTTTTTTTTTTTTTT"};
// A camp in a clearing, for the fight in the open
constexpr const char* kField[] = {
    "TTTTTTTTTTTTTTTTTTTTTTTTTTTT", "T,,p,,,,,,,,,,,,,,,,,,,p,,,T", "Tp,,,,,F,,,,,,,,,,,,B,,,,,pT", "T,,,,,,,,,,,,,,,,,,,,,,,,,,T", "T,,,,%,,,,,,,,,,,,,,,,,%,,,T", "T,,,,,,,,,,,,,,,,,,,,,,,,,,T", "T,,,,,,,,,,n,,,n,,,,,,,,,,,T",
    "T,,B,,,,,,,,,,,,,,kb,,,,,,,T", "T,,,,,,,,,,r,C,r,,,bv,,,,,,T", "T,,,,,,,,,,,,,,,,,,,,,,,,F,T", "T,,,,,,,,,,,,,,,,,,,,,,,,,,T", "T,,,,,,,,,,,,,,,,,,,,,,,,,,T", "Tp,,,,,,,,,,,,,,,ffff,,,,,,T", "T,,,%,,,,,,,,,,,,,,,f,,,,,,T",
    "T,,,,,,,,,,,,,,,,,,,f,,,B,,T", "T,,,,,,F,,,,,,,,,,,,,,,,,,,T", "T,,,,,,,,,,,,,,,,,,,,,,,,,pT", "T,,p,,,,,,,,,,,,,,,,,,,,,,,T", "T,,,,,,,,,p,,,,,,,,,,p,,,,,T", "TTTTTTTTTTTTTTTTTTTTTTTTTTTT"};
// A country out of thin air
void someLand(i32 cx, i32 cy, packs::places::LandTile (&tiles)[256]) {
    using namespace packs::places;
    const terrain::NoiseLayer high{.frequency = 1.0f / 30.0f, .amplitude = 1.0f, .octaves = 3, .seed = 4}, wet{.frequency = 1.0f / 22.0f, .amplitude = 1.0f, .octaves = 2, .seed = 9};
    for (i32 i = 0; i < 256; ++i) {
        const i32 x = cx * 16 + i % 16, y = cy * 16 + i / 16;
        const f32 h = terrain::evaluateLayer(high, {static_cast<f32>(x), static_cast<f32>(y)}), w = terrain::evaluateLayer(wet, {static_cast<f32>(x), static_cast<f32>(y)});
        LandTile& t = tiles[i] = {};
        t.height = static_cast<u8>(clamp(128.0f + (h - 0.42f) * 220.0f, 0.0f, 255.0f));
        t.biome = h < 0.38f ? Biome::Ocean : h < 0.42f ? Biome::Coast : h > 0.7f ? Biome::Mountains : h > 0.6f ? Biome::Hills : w > 0.55f ? Biome::Forest : w < 0.3f ? Biome::Desert : Biome::Grass;
        if (t.biome == Biome::Ocean) continue;
        if (y == 6) t.road = 4 | 64;
        if (x == 9) t.river = 1 | 16;
        if (x == 4 && y == 3) t.cell = static_cast<u8>(placeCell("site_city"));
        if (x == 1 && y == 2) t.cell = static_cast<u8>(placeCell("site_dungeon"));
        if (x == 7 && y == 9) t.cell = static_cast<u8>(placeCell("site_poi"));
        if (x == -2 && y == 5) t.cell = static_cast<u8>(placeCell("site_base"));
    }
}
const char* cellOf(char letter) {
    switch (letter) {
    case '#': return "wall";
    case '%': return "rubble";
    case 'X': return "rock";
    case 'H': return "timber_wall";
    case 'D': return "door";
    case 'T': return "tree";
    case ',': return "grass";
    case '_': return "cobbles";
    case '~': return "water";
    case '=': return "bridge";
    case 'A': return "altar";
    case 'S': return "stairs_up";
    case 'W': return "fountain";
    case 'L': return "lantern_post";
    case 'b': return "barrel";
    case 'k': return "crate";
    case 'c': return "chest";
    case 't': return "table";
    case 'h': return "hearth";
    case 's': return "shelf";
    case 'l': return "statue";
    case 'f': return "fence";
    case 'o': return "brazier";
    case 'w': return "weapon_rack";
    case 'x': return "fungus";
    case 'p': return "pine";
    case 'n': return "tent";
    case 'C': return "campfire";
    case 'r': return "bedroll";
    case 'v': return "vase";
    case 'F': return "flowers";
    case 'B': return "berry_bushes";
    default: return "floor";
    }
}
enum Button : u32 { Strike_, Heavy, Block, Dodge, Jump, Crouch, Sprint, Cast, Ride, Next, One, Two, Three, Four };
constexpr const char* kNames[] = {"Brenna", "Oswin", "Liri", "Tamsin"};
} // namespace

bool PartyDemo::build() {
    free = false;
    // Everybody is dressed first: the files of people and animals are asked for before those of the place, and come first
    FolkLook looks[4];
    looks[0].female = true, looks[0].garment = FolkLook::Garment::Armor, looks[0].main = 0x9AA3AD, looks[0].trim = 0x7A2430, looks[0].hair = FolkLook::Hair::Braids, looks[0].hairColor = 0xB8562A, looks[0].legPlates = FolkLook::LegPlates::Greaves, looks[0].handwear = FolkLook::Handwear::Gauntlets;
    looks[1].beard = FolkLook::Beard::Full, looks[1].garment = FolkLook::Garment::Furs, looks[1].main = 0x5A4632, looks[1].width = 1.25f, looks[1].height = 0.76f, looks[1].headgear = FolkLook::Headgear::Helmet;
    looks[2].female = true, looks[2].ears = FolkLook::Ears::Long, looks[2].hair = FolkLook::Hair::Long, looks[2].hairColor = 0xE8D9A0, looks[2].main = 0x3F6B3A, looks[2].trim = 0xC9B26A, looks[2].handwear = FolkLook::Handwear::Bracers;
    looks[3].garment = FolkLook::Garment::Robe, looks[3].main = 0x3A3F8A, looks[3].trim = 0xD9B85A, looks[3].headgear = FolkLook::Headgear::WizardHat, looks[3].hat = 0x3A3F8A, looks[3].beard = FolkLook::Beard::Full, looks[3].beardColor = 0xDCD8CC;
    for (u32 i = 0; i < 4; ++i) wardrobe().dress(looks[i], 31 + i, m_friends[i].kit);
    FolkLook goblin;
    goblin.skin = 0x8AA34A, goblin.ears = FolkLook::Ears::Long, goblin.hair = FolkLook::Hair::None, goblin.fangs = goblin.bigEyes = true, goblin.eyes = 0xD02020, goblin.main = 0x5A4632;
    wardrobe().dress(goblin, 5, m_goblin);
    FolkLook bones;
    bones.face = FolkLook::Face::Skull, bones.skin = 0xE8E2CC, bones.eyes = 0x7CC8FF, bones.glowing = true, bones.ears = FolkLook::Ears::None, bones.hair = FolkLook::Hair::None, bones.garment = FolkLook::Garment::None, bones.footwear = FolkLook::Footwear::Bare;
    wardrobe().dress(bones, 6, m_skeleton);
    CreatureLook wolf, spider, dragon, horse;
    wolf.light = 0xC9C4B8;
    spider.plan = CreatureLook::Plan::Spider, spider.coat = 0x2E2630, spider.light = 0xB03A2E, spider.eyes = 0xE02020, spider.glowingEyes = true;
    dragon.head = CreatureLook::Head::Lizard, dragon.coat = 0x8A2A24, dragon.light = 0xE0A860, dragon.horns = 0xE8DCC0, dragon.wings = 0x6A1F1C, dragon.spines = 0xE8DCC0, dragon.tail = CreatureLook::Tail::Spiked, dragon.longNeck = dragon.glowingEyes = true, dragon.eyes = 0xFFD23A;
    horse.head = CreatureLook::Head::Horse, horse.coat = 0x8A5A34, horse.mane = 0x2A1C14, horse.tail = CreatureLook::Tail::Tuft, horse.saddle = 0x5B3A24, horse.eyes = 0x2A1B10;
    wardrobe().dress(wolf, 1, m_wolf), wardrobe().dress(spider, 2, m_spider), wardrobe().dress(dragon, 3, m_dragon), wardrobe().dress(horse, 4, m_horse);

    if (!m_things.make(engine())) return false;
    if (m_where == Where::Halls) {
        setSun(0.5f, 0.0f, 0.0f);
        dimSky({12.0f, 12.0f, 14.0f}, {8.0f, 7.6f, 7.4f});
        render::RenderSettings& settings = engine().renderer().settings;
        settings.autoExposure = false, settings.manualEv100 = 4.9f, settings.exposureCompensation = 0.0f;
    } else setSun(0.7f, 2.4f, 90000.0f, 0xFFEFD8);
    if (m_where == Where::Land) {
        m_placeKit.create(engine());
        m_land.create(engine(), m_placeKit);
        m_wildlife.create(engine(), m_placeKit.library, &wardrobe());
        m_wildlife.hour = 15.0f;
        engine().unseenLayers |= packs::places::Place::kBarrierLayer;
        render::FogDesc& haze = engine().scene().fog;
        haze.enabled = true, haze.density = 0.0022f, haze.heightFalloff = 0.012f, haze.maxOpacity = 1.0f, haze.color = {13000.0f, 16000.0f, 19500.0f, 1};
        const Vec3 middle{5.5f * 16.0f, 0, 8.5f * 16.0f};
        for (u32 i = 0; i < 12; ++i) {
            m_land.update(middle, 0.0f);
            for (i32 x, y; m_land.asks(x, y);) {
                packs::places::LandTile tiles[256];
                someLand(x, y, tiles);
                m_land.give(x, y, tiles);
            }
        }
        m_start = m_land.on(middle.x, middle.z) + Vec3{0, 0.4f, 0};
    } else buildPlace();
    m_armory.create(engine());
    m_bolt = packs::basics::makeFlames(), m_burst = packs::basics::makeSparkBurst(), m_blood = packs::basics::makeHit(), m_clash = packs::basics::makeClash();
    m_swing = packs::basics::makeWhoosh(0.24f, 3), m_thud = packs::basics::makeThud(5), m_clang = packs::basics::makeClang(1.0f, 7), m_twang = packs::basics::makeTwang(1.0f, 9);
    m_fray.create(engine(), *this, 11);
    m_leader.create(engine(), m_fray);

    const Arms arms[] = {m_armory.arms(Weapon::Sword, OffHand::Shield, 0, 0x7A2430), m_armory.arms(Weapon::Hammer), m_armory.arms(Weapon::Bow), m_armory.arms(Weapon::Staff, OffHand::None, 0xFF9A4A)};
    for (u32 i = 0; i < 4; ++i) {
        Friend& f = m_friends[i];
        f.fighter.create(engine(), f.kit, arms[i], m_start + Vec3{static_cast<f32>(i % 2) * 1.2f - 0.6f, 0.03f, 1.0f + static_cast<f32>(i / 2) * 1.2f}, 0.0f, looks[i].height);
        f.fighter.speeds.runCost = 0.0f;
        f.id = m_party[i] = m_fray.add(f.fighter, 0);
        FrayMember& member = *m_fray.find(f.id);
        member.skill = 0.75f, member.keeps = i > 1 ? 9.0f : 0.0f, member.leader = m_party[0], member.place = i > 0 ? i - 1 : 0;
    }
    m_leader.lead(m_party[0]);

    m_leader.mounts.clear();
    if (m_where != Where::Halls) {
        m_steed.create(engine(), m_horse, m_start + Vec3{5.0f, 0.03f, 4.0f}, 0.6f, 1.05f);
        m_mount.create(m_steed);
        m_leader.mounts.push(&m_mount);
    }

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    const struct {
        const char* name;
        Key key;
        GamepadButton pad;
    } kButtons[] = {{"strike", Key::Count, GamepadButton::X}, {"heavy", Key::G, GamepadButton::Y}, {"block", Key::Count, GamepadButton::LeftShoulder}, {"dodge", Key::LeftAlt, GamepadButton::B}, {"jump", Key::Space, GamepadButton::A}, {"crouch", Key::C, GamepadButton::LeftStick},
                    {"sprint", Key::LeftShift, GamepadButton::RightShoulder}, {"cast", Key::F, GamepadButton::DPadUp}, {"ride", Key::E, GamepadButton::DPadDown}, {"next", Key::Q, GamepadButton::DPadRight}, {"one", Key::Num1, GamepadButton::Count}, {"two", Key::Num2, GamepadButton::Count}, {"three", Key::Num3, GamepadButton::Count}, {"four", Key::Num4, GamepadButton::Count}};
    for (u32 i = 0; i < 14; ++i) m_buttons[i] = button(kButtons[i].name, kButtons[i].key, kButtons[i].pad);
    m_buttons[Strike_]->bind(Control::mouse(MouseControl::Left)), m_buttons[Block]->bind(Control::mouse(MouseControl::Right));
    m_sail = button("sail", Key::B, GamepadButton::DPadLeft);
    captureMouse(true);
    m_wave = static_cast<u32>(gWave.get());
    m_quiet = 2.0f;
    return true;
}

void PartyDemo::clear() {
    m_voyage.destroy();
    m_mount.getOff();
    m_fray.clear();
    for (Friend& f : m_friends) f.fighter.destroy();
    for (UniquePtr<Foe>& foe : m_foes) foe->fighter.destroy(), foe->creature.destroy();
    m_foes.clear();
    m_steed.destroy();
    m_place.clear();
    m_wildlife.clear();
    m_land.clear(), m_embarks = false;
}

// To sea, where there is some near; or ashore again
void PartyDemo::sail(bool out) {
    FrayMember* const lead = m_leader.member();
    Vec3 at;
    f32 yaw = 0.0f;
    if (!lead || m_where != Where::Land) return;
    if (out) {
        if (!m_land.harbor(lead->feet(), at, yaw, unattended() ? 40 : 6)) return;
        if (!m_shipKit) {
            m_shipKit = makeUnique<packs::seafaring::ShipKit>();
            if (!m_shipKit->make(engine(), &m_placeKit.library)) return m_shipKit.reset();
        }
        m_embarks = !m_shipKit->ready(); // its files take a moment: see frame()
        if (m_embarks) return;
        m_leader.getOff();
        m_land.shores(false);
        m_voyage.create(engine(), *m_shipKit, at + Vec3{0, 0.1f, 0}, yaw, {});
        m_voyage.board(m_fray, m_party);
        m_leader.room = 8.0f;
        m_leader.camera.angles.yaw = yaw, m_leader.camera.jump(lead->feet());
    } else {
        if (!m_land.landing(m_voyage.ship.place().translation, at)) return;
        m_voyage.destroy();
        m_land.shores(true);
        for (u32 i = 0; i < 4; ++i) {
            m_friends[i].fighter.person.teleport(m_land.on(at.x + static_cast<f32>(i % 2) * 1.4f, at.z + static_cast<f32>(i / 2) * 1.4f) + Vec3{0, 0.2f, 0}, 0.0f);
            FrayMember& member = *m_fray.find(m_party[i]);
            member.leader = member.led ? 0 : m_leader.led();
        }
        m_leader.room = 3.4f;
        m_leader.camera.jump(m_leader.member()->feet());
    }
}

void PartyDemo::buildPlace() {
    using namespace nt::packs::places;
    m_placeKit.create(engine());
    const bool halls = m_where == Where::Halls;
    PlacePlan plan;
    const Span<const char* const> rows = halls ? Span<const char* const>(kHalls) : m_where == Where::Field ? Span<const char* const>(kField) : Span<const char* const>(kTown);
    plan.resize(halls ? 30 : 28, rows.size(), halls);
    plan.seed = 5;
    for (u32 y = 0; y < plan.height; ++y) {
        const StringView row = rows[y];
        for (u32 x = 0; x < plan.width; ++x) plan.set(x, y, placeCell(x < row.size() ? cellOf(row[x]) : halls ? "wall" : "grass"));
    }
    // Beside the houses of cells, one that was built as a whole: with its rooms, stairs and furniture
    if (m_where == Where::Town) plan.homes.push({.kind = packs::models::findKind("Buildings/House"), .x = 23, .y = 1, .w = 3, .h = 3, .door = 0, .luck = 3});
    m_place.build(engine(), m_placeKit, m_things, plan);
    m_lairs.clear();
    if (halls) m_start = m_place.at(3, 5), m_lairs.pushAll(m_place.at(18, 3), m_place.at(25, 4), m_place.at(4, 11), m_place.at(24, 14), m_place.at(7, 15));
    else if (m_where == Where::Field) m_start = m_place.at(13, 10), m_lairs.pushAll(m_place.at(13, 3), m_place.at(4, 10), m_place.at(23, 10), m_place.at(11, 16));
    else m_start = m_place.at(11, 12), m_lairs.pushAll(m_place.at(17, 8), m_place.at(24, 8), m_place.at(4, 8), m_place.at(11, 2));
}

bool PartyDemo::sees(Vec3 from, Vec3 to) const { return !m_place.plan().width ? FrayRules::sees(from, to) : m_place.sees(from, to); }
Vec3 PartyDemo::way(const FrayMember& who, Vec3 from, Vec3 to) { return !m_place.plan().width ? to : m_place.way(who.id, from, to, min(who.radius(), 0.6f)); }

// Of the small ones many come, and of the great ones only one
void PartyDemo::nextWave() {
    struct Wave {
        u32 kind, count;
        f32 size;
    };
    static constexpr Wave kWaves[] = {{0, 5, 0.68f}, {1, 4, 1.0f}, {2, 5, 1.0f}, {3, 3, 1.5f}, {4, 1, 2.1f}};
    const Wave& wave = kWaves[m_wave++ % 5];
    const FrayMember* const lead = m_leader.member();
    const Vec3 middle = lead ? lead->feet() : Vec3{};
    const Vec3 lair = m_lairs.empty() ? Vec3{} : m_lairs[m_wave % m_lairs.size()];
    for (u32 i = 0; i < wave.count; ++i) {
        const Vec3 at = !m_lairs.empty() ? lair + Vec3{static_cast<f32>(i % 3) * 1.6f - 1.6f, 0.03f, static_cast<f32>(i / 3) * 1.6f - 0.8f} : m_where == Where::Land ? m_land.on(middle.x + static_cast<f32>(i) * 1.8f - 4.0f, middle.z - 14.0f) + Vec3{0, 0.3f, 0} : Vec3{middle.x + (static_cast<f32>(i) - 0.5f * static_cast<f32>(wave.count - 1)) * 1.8f, 0.03f, middle.z - 11.0f - static_cast<f32>(i % 2)};
        UniquePtr<Foe> foe = makeUnique<Foe>();
        foe->human = wave.kind == 0 || wave.kind == 1;
        if (foe->human) {
            const Weapon weapons[] = {Weapon::Dagger, Weapon::Spear, Weapon::Axe, Weapon::Bow, Weapon::Mace};
            const Weapon weapon = wave.kind ? (i % 2 ? Weapon::Bow : Weapon::Sword) : weapons[i % 5];
            foe->fighter.create(engine(), wave.kind ? m_skeleton : m_goblin, m_armory.arms(weapon, wave.kind && i % 2 == 0 ? OffHand::Shield : OffHand::None, 0, 0x3A3A3A), at, kPi, wave.size);
            foe->id = m_fray.add(foe->fighter, 1);
            m_fray.find(foe->id)->keeps = weapon == Weapon::Bow ? 9.0f : 0.0f;
        } else {
            foe->creature.create(engine(), wave.kind == 2 ? m_wolf : wave.kind == 3 ? m_spider : m_dragon, at, kPi, wave.size);
            foe->id = m_fray.add(foe->creature, 1);
            FrayMember& member = *m_fray.find(foe->id);
            member.swift = wave.kind == 2 ? 5.0f : 3.4f, member.keeps = wave.kind == 4 ? 7.0f : 0.0f, member.pace = wave.kind == 4 ? 0.8f : 1.0f;
        }
        m_fray.find(foe->id)->sight = 30.0f;
        engine().world().add(foe->human ? foe->fighter.person.entity : foe->creature.entity, HealthBar{.offset = {0, 0.6f * (foe->human ? 1.8f * wave.size : foe->creature.height()) + 0.3f, 0}});
        if (!foe->human) engine().world().add(foe->creature.entity, Health{1.0f, 1.0f});
        m_foes.push(move(foe));
    }
}

void PartyDemo::sendAway() {
    for (u32 i = m_foes.size(); i-- > 0;) {
        Foe& foe = *m_foes[i];
        const FrayMember* const member = m_fray.find(foe.id);
        if (!member || !member->down) continue;
        foe.since += static_cast<f32>(engine().time().delta);
        if (foe.since < 6.0f) continue;
        m_fray.remove(foe.id);
        foe.fighter.destroy(), foe.creature.destroy();
        m_foes[i] = move(m_foes.back()), m_foes.pop();
    }
}

void PartyDemo::frame(f32 dt) {
    m_things.update();
    if (m_embarks && m_shipKit->update()) sail(true);
    Leader::Wish& wish = m_leader.wish;
    const Vec2 stick = m_move->vector();
    if (unattended()) {
        wish.move = m_mount.rider() ? Vec2{0.0f, 1.0f} : seconds() < 1.5f ? Vec2{0, 1} : Vec2{}, wish.look = m_mount.rider() ? Vec2{0.4f * dt, 0} : Vec2{};
        wish.mount = gRides.get() && !m_mount.rider() && m_leader.mountNear();
        if (gRides.get() && !m_mount.rider()) wish.move = {0.9f, -0.35f};
        // To the next foe, around all corners
        if (const FrayMember* const lead = m_leader.member(); lead && !m_lairs.empty() && !gRides.get()) {
            const FrayMember* const foe = m_fray.nearest(*lead, 1e6f);
            const Vec3 to = foe ? m_place.way(9999, lead->feet(), foe->feet(), lead->radius()) - lead->feet() : Vec3{};
            const f32 turn = foe ? wrapAngle(atan2(-to.x, -to.z) - m_leader.camera.angles.yaw) : 0.0f;
            wish.look = {turn * min(dt * 5.0f, 1.0f), 0};
            wish.move = foe && distance(foe->feet(), lead->feet()) > 2.0f && abs(turn) < 0.6f ? Vec2{0, 1} : Vec2{};
        }
        wish.sprint = gRides.get();
        if (!gRides.get()) wish.attack = seconds() > 2.0f && m_fray.fighting(0) && frames() % 34 == 0;
    } else {
        wish.move = stick, wish.look = lookInput(dt);
        wish.sprint = m_buttons[Sprint]->down(), wish.block = m_buttons[Block]->down();
        if (m_buttons[Crouch]->pressed()) m_crouches = !m_crouches;
        wish.crouch = m_crouches;
        wish.attack |= m_buttons[Strike_]->pressed(), wish.heavy |= m_buttons[Heavy]->pressed(), wish.dodge |= m_buttons[Dodge]->pressed(), wish.jump |= m_buttons[Jump]->pressed();
        wish.cast |= m_buttons[Cast]->pressed(), wish.mount |= m_buttons[Ride]->pressed();
        if (m_buttons[Next]->pressed()) m_leader.leadNext(m_party);
        for (u32 i = 0; i < 4; ++i) {
            if (m_buttons[One + i]->pressed()) m_leader.lead(m_party[i]);
        }
    }
    if (unattended() && gSails.get() && m_where == Where::Land) {
        if (frames() == 5) sail(true);
        m_helm = {frames() > 300 ? 0.6f : 0.0f, 1.0f};
        wish = {};
        if (frames() == 200) m_friends[1].fighter.person.teleport(m_voyage.ship.toWorld({9, 1, -4}), 0.0f);
    } else if (m_voyage.sails()) {
        m_helm = m_voyage.helmsman() == m_leader.led() ? wish.move : Vec2{};
        if (m_voyage.helmsman() == m_leader.led()) wish.move = {};
        if (m_buttons[Ride]->pressed()) {
            FrayMember& lead = *m_leader.member();
            if (m_voyage.inWater(lead)) m_voyage.climb(lead);
            else if (m_voyage.helmsman() == lead.id) m_voyage.leaveHelm();
            else if (m_voyage.nearHelm(lead)) m_voyage.takeHelm(lead);
        }
        wish.mount = false;
    }
    if (m_sail->pressed()) sail(!m_voyage.sails());
    m_leader.update(dt);
    m_fray.update(dt);
    m_voyage.update(dt);
    if (m_steed.engine()) m_steed.update(dt);
    if (m_where == Where::Land) {
        const Vec3 seen = m_leader.member() ? m_leader.member()->feet() : m_start;
        m_land.update(seen, dt);
        Array<Vec3> walkers;
        for (const UniquePtr<FrayMember>& member : m_fray.members()) {
            if (!member->down) walkers.push(member->feet());
        }
        m_wildlife.update(dt, seen, walkers.span(), [this](f32 x, f32 z, packs::places::Site& site) { return m_land.site(x, z, site); });
        for (i32 x, y; m_land.asks(x, y);) {
            packs::places::LandTile tiles[256];
            someLand(x, y, tiles);
            m_land.give(x, y, tiles);
        }
    } else {
        Array<Vec3> walkers;
        for (const UniquePtr<FrayMember>& member : m_fray.members()) {
            if (!member->down) walkers.push(member->feet());
        }
        m_place.update(dt, walkers, m_leader.member() ? m_leader.member()->feet() : m_start);
    }
    sendAway();
    for (UniquePtr<Foe>& foe : m_foes) {
        const FrayMember* const member = m_fray.find(foe->id);
        if (!foe->human && member) {
            if (Health* const health = engine().world().getMut<Health>(foe->creature.entity)) health->now = member->health;
        }
    }
    // Quiet for a while: everybody gets up, and the next ones come
    m_quiet = m_fray.nearest(*m_fray.find(m_party[0]), 1e6f) ? 0.0f : m_quiet + dt;
    if (m_quiet > 3.0f && !m_voyage.sails()) {
        for (Friend& f : m_friends) m_fray.heal(f.id, 1.0f);
        nextWave();
    }
    if (const FrayMember* const lead = m_leader.member(); lead && lead->down) m_leader.leadNext(m_party);
}

void PartyDemo::step(f32 dt) {
    m_voyage.step(dt, m_helm);
    if (m_where == Where::Land) m_wildlife.step(dt);
    m_leader.step(dt);
    m_fray.step(dt);
}

void PartyDemo::follow(f32 dt) {
    m_fray.late();
    if (unattended() && gView.get() > 0.0f) m_leader.room = gView.get();
    look = m_leader.follow(dt);
    if (unattended() && gHigh.get()) look = Transform{m_start + Vec3{8, 38, 34}, Quat::fromAxisAngle({1, 0, 0}, -0.85f), Vec3{1.0f}};
}

f32 PartyDemo::worth(const nt::characters::Strike& s) {
    const FrayMember& to = *m_fray.find(s.to);
    const f32 sturdy = to.side == 0 ? 9.0f : to.creature ? 3.0f * to.creature->size() * to.creature->size() : 3.2f;
    engine().effects().play(m_blood, s.at);
    engine().playAt(s.at, m_thud, 0.7f);
    if (to.led) m_leader.shake.add(0.35f);
    const f32 much = (s.heavy ? 1.6f : 1.0f) * s.worth / sturdy;
    engine().overlay().note(s.at + Vec3{0, 0.4f, 0}, String::format("%u", static_cast<u32>(much * 100.0f)).view(), {.color = ui::Color::hex(to.side ? 0xFFE28A : 0xFF7A66)});
    return much;
}
void PartyDemo::falls(FrayMember& who, const nt::characters::Strike&) {
    m_fallen += who.side != 0;
    engine().world().remove<HealthBar>(who.entity());
}
void PartyDemo::stopped(const nt::characters::Strike& s, bool parried) {
    engine().effects().play(m_clash, s.at);
    engine().playAt(s.at, m_clang, parried ? 1.0f : 0.6f, parried ? 1.3f : 0.9f);
}

void PartyDemo::shoots(FrayMember& by, FrayMember* to) {
    Shot shot;
    shot.by = by.id;
    const bool bow = by.fighter && by.fighter->arms().bow;
    shot.at = by.fighter ? by.fighter->castsFrom() : by.creature->mouth();
    const Vec3 at = by.led ? m_leader.aim() : to ? to->middle() : shot.at + by.facing() * 10.0f;
    const Vec3 way = at - shot.at;
    const f32 far = max(length(way), 0.1f), speed = bow ? 30.0f : 15.0f;
    shot.velocity = way * (speed / far);
    if (bow) {
        shot.gravity = 6.0f, shot.velocity.y += 0.5f * shot.gravity * far / speed, shot.sticks = true;
        MeshRenderer arrow(m_armory.arrow, m_armory.steel);
        arrow.materials.pushAll(m_armory.wood, m_armory.color(0xD8D2C0));
        shot.shown = world().create(LocalTransform{Transform::fromTranslation(shot.at)}, move(arrow));
        engine().playAt(shot.at, m_twang, 0.6f);
    } else {
        shot.blast = by.creature ? 2.2f : 1.5f, shot.spell = 0, shot.stopped = false, shot.radius = 0.15f;
        shot.trail = engine().effects().play(m_bolt, shot.at);
    }
    m_fray.shoot(shot);
}
void PartyDemo::ends(const Shot& shot, Vec3 at) {
    if (shot.blast > 0.0f) engine().effects().play(m_burst, at), m_leader.shake.add(0.3f, at, look.translation, 14.0f);
}

void PartyDemo::widgets(ui::Context& ui) {
    ui.labelFormat("%u have fallen", m_fallen);
    ui.label("Left mouse: strike, G: heavy, right: block");
    ui.label("F: cast or shoot, Alt: dodge, Space: jump, C: crouch");
    ui.label("Shift: sprint, E: ride, Q or 1 to 4: another one");
    if (m_where == Where::Land) ui.label("B: to sea or ashore, E there: the helm, or climb aboard");
}

void PartyDemo::overlay(ui::Context& ui) {
    const Vec2 screen = screenSize();
    for (u32 i = 0; i < 4; ++i) {
        const FrayMember* const member = m_fray.find(m_friends[i].id);
        if (!member) continue;
        write(ui, {screen.x * (0.35f + 0.1f * static_cast<f32>(i)), screen.y * 0.95f}, member->led ? 28.0f : 20.0f, String::format("%s %u", kNames[i], static_cast<u32>(member->health * 100.0f)).view(), member->down ? ui::Color::hex(0xC05048) : member->led ? ui::Color::hex(0xFFE28A) : kWhite);
    }
    if (const Mount* const near = m_leader.mountNear()) writeAt(ui, near->animal()->middle() + Vec3{0, 1.2f, 0}, 22.0f, "E: ride");
}

} // namespace sandbox
