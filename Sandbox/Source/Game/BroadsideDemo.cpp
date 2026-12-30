#include <Game/BroadsideDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Terrain/Generation.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::packs::seafaring;
using characters::Person;
using input::Control;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;
using Kind = Ship::Station::Kind;

namespace {
CVar<String> gLook("sandbox.shipLook", "", "Broadside demo: what the player's ship looks like at the start, a digit each for its wood, paint, sails, flag, cannons, figurehead and that one's finish");
CVar<String> gView("sandbox.shipView", "", "Unattended runs of the Broadside demo: where the camera stays, as \"yaw distance height\", with a height of the middle after that and a place along the ship");

constexpr Vec3 kUp{0, 1, 0};
constexpr Vec2 kIsland{-150.0f, -150.0f};
constexpr f32 kSeabed = -26.0f;
constexpr f32 kStartYaw[] = {-0.35f, 2.1f};
constexpr Vec3 kStart[] = {{0, 0.1f, 0}, {85.0f, 0.1f, -80.0f}};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
Vec3 wayOf(f32 yaw) { return about(kUp, yaw).rotate({0, 0, -1}); }
f32 yawOf(Vec3 way) { return atan2(-way.x, -way.z); }
} // namespace

bool BroadsideDemo::build() {
    free = false;
    setSun(0.62f, 2.2f, 100000.0f, 0xFFF1DC);
    buildSea();
    buildIsland();
    // The ship is put together from the models of the Models pack: its files take a moment, see frame()
    if (!m_kit.make(engine(), &models())) return false;
    const struct {
        Sailor who;
        characters::PersonKit* kit;
    } crew[] = {{Sailor::Pirate, &m_pirate}, {Sailor::Officer, &m_officer}, {Sailor::Deckhand, &m_deckhand}};
    for (u32 i = 0; i < 3; ++i) wardrobe().dress(sailorLook(crew[i].who), 7 + i, *crew[i].kit), addSailorGear(engine(), crew[i].who, *crew[i].kit);

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_run = button("run", Key::LeftShift, GamepadButton::LeftShoulder);
    m_jump = button("jump", Key::Space, GamepadButton::A);
    m_use = button("use", Key::E, GamepadButton::X);
    m_fire = &c.addAction("fire", input::ActionType::Button);
    m_fire->bind(Control::mouse(input::MouseControl::Left));
    m_fire->bind(Control::gamepadButton(GamepadButton::RightShoulder));
    m_volley = button("broadside", Key::F, GamepadButton::Y);
    m_braceLeft = button("brace left", Key::Q, GamepadButton::DPadLeft);
    m_braceRight = button("brace right", Key::C, GamepadButton::DPadRight);
    m_trim = button("trim", Key::T, GamepadButton::DPadUp);
    m_mend = button("mend", Key::G, GamepadButton::B);
    m_view = button("view", Key::V, GamepadButton::DPadDown);
    m_again = button("again", Key::R);
    m_follow.pivot = {0, 1.5f, 0};
    m_follow.shoulder = {0.35f, 0, 0};
    u32* const parts[] = {&m_looks[0].wood, &m_looks[0].paint, &m_looks[0].sails, &m_looks[0].flag, &m_looks[0].cannons, &m_looks[0].figure, &m_looks[0].finish};
    for (u32 i = 0; i < gLook.get().size() && i < 7; ++i) *parts[i] = static_cast<u32>(gLook.get()[i] - '0');
    look = Transform{{6.0f, 9.0f, 24.0f}, about(kUp, 0.25f) * about({1, 0, 0}, -0.3f), Vec3{1.0f}}; // the sea, until the ships are there
    m_ready = m_kit.update();
    if (m_ready) newGame();
    captureMouse(true);
    return true;
}

void BroadsideDemo::clear() {
    for (Hand& hand : m_hands) hand.person.destroy();
    m_player.destroy();
    for (Ship& ship : m_ships) ship.destroy();
}

void BroadsideDemo::buildSea() {
    WaterSurface water;
    water.look.size = 2600.0f;
    water.look.resolution = 512;
    water.look.scattering = {0.008f, 0.068f, 0.085f, 1};
    water.depth = 60.0f;
    water.sea.length = 24.0f;
    m_water = world().create(LocalTransform{}, water);
    m_windYaw = 0.35f;
    m_wind = engine().forceFields().add(physics::ForceField::wind(wayOf(m_windYaw) * m_windSpeed, 0.3f));
    engine().forceFields().at(m_wind).gustSize = 70.0f;
    AudioSource sound(packs::basics::makeSea(), true);
    sound.voice.spatial = false, sound.voice.volume = 0.32f;
    world().create(LocalTransform{}, move(sound));
}

void BroadsideDemo::buildIsland() {
    constexpr u32 kSide = 257;
    constexpr f32 kSpacing = 3.0f, kHalf = kSpacing * (kSide - 1) * 0.5f, kLevel = -kSeabed;
    m_field.resize(kSide, kSide, kSpacing, {-kHalf, kSeabed, -kHalf});
    const terrain::NoiseLayer shore{.frequency = 1.0f / 70.0f, .octaves = 3, .seed = 5}, dunes{.frequency = 1.0f / 45.0f, .octaves = 4, .seed = 8};
    const terrain::NoiseLayer hills{.type = terrain::NoiseType::Ridged, .frequency = 1.0f / 95.0f, .octaves = 5, .warp = 12.0f, .seed = 13};
    for (u32 z = 0; z < kSide; ++z) {
        for (u32 x = 0; x < kSide; ++x) {
            const Vec2 at{-kHalf + kSpacing * static_cast<f32>(x), -kHalf + kSpacing * static_cast<f32>(z)};
            const f32 r = length(at - kIsland) + 46.0f * (terrain::evaluateLayer(shore, at) - 0.5f);
            const f32 rises = 1.0f - smoothstep(90.0f, 165.0f, r), land = 1.0f - smoothstep(42.0f, 92.0f, r), high = 1.0f - smoothstep(8.0f, 66.0f, r);
            const f32 rough = terrain::evaluateLayer(dunes, at);
            m_field.setHeight(x, z, lerp(3.0f * rough, kLevel - 1.4f, rises) + land * (5.5f + 3.0f * rough) + high * 34.0f * terrain::evaluateLayer(hills, at));
        }
    }
    m_layers.clear();
    const auto layer = [&](const char* name, u32 color, f32 roughness) -> terrain::MaterialLayer& {
        terrain::MaterialLayer& l = m_layers.emplace();
        l.name = name, l.color = colorFromHex(color), l.roughness = roughness;
        return l;
    };
    terrain::MaterialLayer& grass = layer("grass", 0x6F8F3A, 0.95f);
    grass.minHeight = 2.4f, grass.maxSlope = 0.72f, grass.heightTransition = 1.2f;
    terrain::MaterialLayer& rock = layer("rock", 0x7D7264, 0.85f);
    rock.minSlope = 0.66f, rock.slopeTransition = 0.14f, rock.strength = 1.6f;
    terrain::MaterialLayer& sand = layer("sand", 0xE6D0A0, 0.95f);
    sand.maxHeight = 2.4f, sand.heightTransition = 1.2f, sand.maxSlope = 0.75f;
    m_splat.resize(kSide, kSide, 3);
    terrain::computeAutoMaterial(m_field, m_layers.span(), m_splat);
    TerrainSurface surface;
    surface.field = &m_field, surface.splat = &m_splat;
    surface.lowest = 0.0f, surface.highest = 90.0f;
    for (u32 i = 0; i < 3; ++i) surface.look.layers[i].color = m_layers[i].color, surface.look.layers[i].roughness = m_layers[i].roughness;
    world().create(LocalTransform{}, move(surface));
    block({0, kSeabed - 1.6f, 0}, {2600.0f, 2.0f, 2600.0f}, paint(0xBCA878, 0.95f)); // the sea goes on

    // Palms along the beach, woods behind them: models of the Models pack, which shows simpler ones from afar. Nobody walks
    // there, so nothing collides
    static constexpr const char* kWoods[] = {"Trees/Oak", "Trees/Beech", "Trees/Cedar", "Trees/Oak"};
    packs::models::Wish wish;
    wish.collides = false;
    models().farFrom = 110.0f;
    Pcg32 random(31);
    u32 count = 0;
    for (u32 i = 0; i < 6000 && count < 260; ++i) {
        const f32 a = random.nextFloat() * kTwoPi, r = 125.0f * sqrt(random.nextFloat()), x = kIsland.x + cos(a) * r, z = kIsland.y + sin(a) * r, y = m_field.sample(x, z);
        const bool palm = y < 5.5f;
        if (y < 1.1f || y > 30.0f || m_field.slope(x, z) > 0.6f || random.nextFloat() > (palm ? 0.45f : 0.6f)) continue;
        const f32 size = palm ? 0.85f + 0.4f * random.nextFloat() : 0.8f + 0.5f * random.nextFloat();
        const u32 luck = random.nextU32();
        models().place(palm ? "Trees/Palm" : kWoods[luck % 4], luck, Transform{{x, y - 0.1f, z}, about(kUp, random.nextFloat() * kTwoPi), Vec3{size}}, wish);
        ++count;
    }
}

void BroadsideDemo::newGame() {
    clear();
    engine().shots().clear();
    engine().overlay().clear();
    for (u32 i = 0; i < 2; ++i) m_ships[i].create(engine(), m_kit, kStart[i], kStartYaw[i], m_looks[i]);
    m_ships[0].orders.set = 0.35f, m_ships[0].orders.trims = true;
    Captain* const captains[] = {&m_captain, &m_own};
    for (Captain* const captain : captains) {
        *captain = {};
        captain->shoals.push({kIsland, 125.0f});
        captain->home = {60.0f, 40.0f};
    }
    m_hostile = false;
    m_hits = m_fired = m_salvo = 0, m_told = 0.0f, m_holds = 0.0f;

    const Transform own = m_ships[0].place(), other = m_ships[1].place();
    const Station helm = m_ships[0].station(own.transformPoint({0, kQuarterdeck, 6.0f}));
    m_player.create(engine(), m_pirate, own.transformPoint(helm.at + Vec3{1.25f, 0.05f, -0.2f}), kStartYaw[0]);
    m_player.adjust = &BroadsideDemo::hold, m_player.user = this;
    m_player.controller();
    const struct {
        u32 ship;
        const characters::PersonKit* kit;
        Vec3 post;
        f32 yaw;
    } kCrew[] = {{1, &m_officer, helm.at, 0.0f}, {1, &m_deckhand, {1.2f, kDeckHeight, -3.2f}, -kHalfPi}, {1, &m_deckhand, {-1.2f, kDeckHeight, 2.6f}, kHalfPi}, {0, &m_deckhand, {-0.8f, kDeckHeight, -3.3f}, 0.4f}, {0, &m_deckhand, {0, kForecastle, -8.9f}, 0.0f}};
    for (u32 i = 0; i < 5; ++i) {
        const Transform& on = kCrew[i].ship ? other : own;
        m_hands[i].ship = kCrew[i].ship, m_hands[i].post = kCrew[i].post, m_hands[i].yaw = kCrew[i].yaw;
        m_hands[i].person.create(engine(), *kCrew[i].kit, on.transformPoint(kCrew[i].post) + Vec3{0, 0.05f, 0}, kStartYaw[kCrew[i].ship] + kCrew[i].yaw);
        m_hands[i].person.adjust = &BroadsideDemo::hold, m_hands[i].person.user = this;
    }
    m_station = {};
    m_mends = nullptr, m_hammers = m_outside = 0.0f;
    if (!world().alive(m_hammer)) {
        MeshRenderer hammer(m_kit.hammer, paint(0x9A7146, 0.7f));
        for (u32 i = 1; i <= kIron; ++i) hammer.materials.push(i == kIron ? paint(0x3A3D42, 0.4f, 0.9f) : hammer.materials[0]);
        hammer.visible = false;
        m_hammer = world().create(LocalTransform{}, move(hammer));
    }
    m_follow.angles.yaw = m_lastYaw = kStartYaw[0], m_follow.angles.pitch = -0.32f;
    m_follow.jump(m_player.feet());
}

// --- What the player does -----------------------------------------------------------------------------------------------------------

Ship* BroadsideDemo::shipUnder(Vec3 feet) {
    for (Ship& ship : m_ships) {
        if (ship.aboard(feet + Vec3{0, 0.2f, 0})) return &ship;
    }
    return nullptr;
}

void BroadsideDemo::take(const Station& station) {
    m_station = station;
    if (station.kind == Kind::Gun) m_ships[0].guns[station.gun].turn = 0.0f, m_ships[0].guns[station.gun].elevation = 0.05f;
}

bool BroadsideDemo::climb(Vec3 feet, Vec3& to) {
    if (!world().get<Character>(m_player.entity)->swimming) return false;
    for (Ship& ship : m_ships) {
        if (ship.sunk()) continue;
        const Vec3 p = ship.toShip(feet);
        if (p.z < -9.5f || p.z > 9.5f || abs(p.x) > hullWidth(kDeckHeight, p.z) + 2.2f) continue;
        const f32 z = clamp(p.z, -5.5f, 1.8f);
        to = ship.toWorld({(p.x < 0.0f ? -1.0f : 1.0f) * (hullWidth(kDeckHeight, z) - 1.6f), kDeckHeight + 0.1f, z});
        return true;
    }
    return false;
}

bool BroadsideDemo::target(Vec3& at) const {
    // The other ship, when the player looks about there; else the sea, or somewhere far
    const Vec3 way = look.rotation.rotate({0, 0, -1});
    if (m_ships[1].exists() && !m_ships[1].sunk()) {
        const Vec3 to = m_ships[1].place().translation - look.translation;
        if (dot(normalize(Vec3{to.x, 0, to.z}), normalize(Vec3{way.x, 0, way.z})) > 0.965f) return at = m_ships[1].place().translation, true;
    }
    const f32 far = way.y < -0.02f ? min(-look.translation.y / way.y, 250.0f) : 250.0f;
    at = look.translation + way * far, at.y = 0.0f;
    return false;
}

void BroadsideDemo::broadside() {
    Ship& ship = m_ships[0];
    Vec3 at;
    target(at);
    const f32 side = ship.toShip(at).x < 0.0f ? -1.0f : 1.0f;
    for (u32 g = 0; g < kGuns; ++g) {
        if (m_kit.plan.guns[g].side == side && ship.ready(g)) m_salvo |= 1u << g;
    }
}

void BroadsideDemo::work(f32 dt) {
    Ship& ship = m_ships[0];
    const Vec2 stick = m_move->vector();
    if (m_trim->down()) ship.orders.trims = true;
    if (m_station.kind == Kind::Helm || m_station.kind == Kind::Ropes) {
        // Both can work the sails; only the wheel steers
        ship.orders.set = saturate(ship.orders.set + stick.y * 0.35f * dt);
        const bool ropes = m_station.kind == Kind::Ropes;
        const f32 turn = (m_braceLeft->down() ? 1.0f : 0.0f) - (m_braceRight->down() ? 1.0f : 0.0f) - (ropes ? stick.x : 0.0f);
        if (turn != 0.0f) {
            if (ship.orders.trims) ship.orders.brace = ship.brace();
            ship.orders.trims = false;
            ship.orders.brace = clamp(ship.orders.brace + turn * 0.5f * dt, -0.95f, 0.95f);
        }
        if (!ropes) ship.orders.wheel = clamp(stick.x == 0.0f ? ship.orders.wheel * (1.0f - 0.7f * dt) : ship.orders.wheel - stick.x * 1.1f * dt, -1.0f, 1.0f);
    }
    if (m_station.kind == Kind::Gun && !ship.usable(m_station.gun)) m_station = {};
    if (ship.sunk() || (m_station.kind == Kind::None && !shipUnder(m_player.feet()))) ship.orders.wheel *= 1.0f - 0.5f * dt;

    // One gun after the other
    m_salvoWait -= dt;
    if (m_salvo == 0 || m_salvoWait > 0.0f) return;
    Vec3 at;
    const bool enemy = target(at);
    for (u32 g = 0; g < kGuns; ++g) {
        if (!(m_salvo & (1u << g))) continue;
        m_salvo &= ~(1u << g);
        const Vec3 where = enemy ? m_ships[1].toWorld({0, 0.3f, 5.0f * (m_random.nextFloat() * 2.0f - 1.0f)}) : at;
        ship.aim(g, where, enemy ? m_ships[1].velocity() : Vec3{});
        if (ship.fire(g)) ++m_fired;
        m_salvoWait = 0.14f + 0.16f * m_random.nextFloat();
        break;
    }
}

void BroadsideDemo::mending(f32 dt) {
    m_mends = nullptr;
    Ship* const ship = m_mend->down() && m_station.kind == Kind::None ? shipUnder(m_player.feet()) : nullptr;
    const Ship::Damage damage = ship ? ship->damage(m_player.feet()) : Ship::Damage{};
    if (damage && ship->mend(m_player.feet(), dt)) m_mends = ship, m_mendsAt = ship->toWorld(damage.at);
    m_player.crouch(m_mends && m_mendsAt.y < m_player.feet().y + 0.7f);
}

void BroadsideDemo::hands(f32 dt) {
    const auto stand = [&](Person& person, const Ship& ship, Vec3 post, f32 yaw) {
        const Vec3 to = ship.toWorld(post) - person.feet();
        const f32 away = length(Vec3{to.x, 0, to.z});
        if (!ship.aboard(person.feet() + Vec3{0, 0.2f, 0}) || away > 6.0f) return person.walk({}, dt); // in the water
        person.walk(away < 0.06f ? Vec3{} : Vec3{to.x, 0, to.z} * (min(away * 5.0f, 2.6f) / away), dt);
        person.turn(away > 0.9f ? yawOf(to) : ship.yaw() + yaw, 7.0f, dt);
    };
    for (Hand& hand : m_hands) stand(hand.person, m_ships[hand.ship], hand.post, hand.yaw);
    if (m_station.kind != Kind::None) {
        const f32 aside = m_station.kind == Kind::Gun ? m_ships[0].guns[m_station.gun].turn : 0.0f;
        stand(m_player, m_ships[0], m_station.at, m_station.yaw + aside);
        if (!m_ships[0].aboard(m_player.feet() + Vec3{0, 0.2f, 0})) m_station = {};
        return;
    }
    const Vec2 stick = m_move->vector();
    const bool swims = world().get<Character>(m_player.entity)->swimming;
    if (m_mends) {
        const Vec3 to = m_mendsAt - m_player.feet();
        if (length(Vec3{to.x, 0, to.z}) > 0.15f) m_player.turn(yawOf(to), 9.0f, dt);
        return m_player.walk({}, dt);
    }
    const Vec3 wanted = (m_follow.ahead() * stick.y + m_follow.right() * stick.x) * (swims ? (m_run->down() ? 2.6f : 1.7f) : m_run->down() ? 5.0f : 2.6f);
    if (length(wanted) > 0.1f) m_player.turn(yawOf(wanted), 11.0f, dt);
    if (m_wantsJump) m_player.jump();
    m_wantsJump = false;
    m_player.walk(wanted, dt);
}

void BroadsideDemo::step(f32 dt) {
    if (!m_ready) return;
    // The wind turns, and nobody knows where to
    const f32 t = static_cast<f32>(engine().forceFields().time);
    const f32 yaw = m_windYaw + (m_shifts ? 0.5f * sin(t * 0.021f) + 0.25f * sin(t * 0.047f + 1.0f) : 0.0f);
    const Vec3 wind = wayOf(yaw) * m_windSpeed;
    engine().forceFields().at(m_wind).velocity = wind;

    work(dt);
    m_captain.fires = m_defends && m_hostile;
    m_captain.command(m_ships[1], m_hostile && !m_ships[0].sunk() ? &m_ships[0] : nullptr, wind, dt);
    if (unattended()) {
        m_hostile = true;
        m_own.command(m_ships[0], &m_ships[1], wind, dt);
        if (const Station near = m_ships[0].station(m_player.feet()); m_station.kind == Kind::None && near.kind == Kind::Helm) take(near);
    }
    mending(dt);
    for (Ship& ship : m_ships) ship.step(dt);
    hands(dt);
}

void BroadsideDemo::frame(f32 dt) {
    if (!m_ready) {
        if (!m_kit.update()) return;
        m_ready = true;
        newGame();
    }
    seenFrom = m_player.feet();
    if (m_again->pressed()) newGame();
    WaterSurface* const water = world().getMut<WaterSurface>(m_water);
    const Vec3 to = wayOf(m_windYaw);
    if (water->sea.height != m_waves || water->sea.variation != m_variation) water->sea.wind = {to.x, to.z}, water->sea.height = m_waves, water->sea.variation = m_variation;

    Ship& ship = m_ships[0];
    m_wantsJump = m_wantsJump || (m_jump->pressed() && m_station.kind == Kind::None);
    if (m_view->pressed()) m_far = (m_far + 1) % 3;
    if (m_use->pressed()) {
        Vec3 up;
        if (m_station.kind != Kind::None) m_station = {};
        else if (climb(m_player.feet(), up)) m_player.teleport(up, m_player.yaw);
        else if (const Station near = ship.station(m_player.feet()); near.kind != Kind::None) take(near);
    }
    Vec2 turn = lookInput(dt);
    if (m_station.kind == Kind::Gun) {
        Ship::Gun& gun = ship.guns[m_station.gun];
        gun.turn = clamp(gun.turn + turn.x * 0.45f, -Ship::kMostTurn, Ship::kMostTurn);
        gun.elevation = clamp(gun.elevation + turn.y * 0.45f, Ship::kLowest, Ship::kHighest);
        if ((mouseCaptured() && m_fire->pressed()) || m_jump->pressed()) m_fired += ship.fire(m_station.gun);
    } else {
        m_follow.rotate(turn);
    }
    if (m_volley->pressed() && shipUnder(m_player.feet()) == &ship) broadside();
    const bool holding = m_station.kind == Kind::Helm || m_station.kind == Kind::Ropes;
    m_holds += ((holding ? 1.0f : 0.0f) - m_holds) * (1.0f - exp(-7.0f * dt));
    m_hammers += ((m_mends ? 1.0f : 0.0f) - m_hammers) * (1.0f - exp(-10.0f * dt));
    for (Ship& each : m_ships) each.update(dt);
    // The hammer is in the hand while it is needed
    MeshRenderer* const hammer = world().getMut<MeshRenderer>(m_hammer);
    hammer->visible = m_hammers > 0.3f && !m_player.joints().empty();
    if (hammer->visible) {
        const Transform hand = m_player.shownPlace() * m_player.joints()[characters::kWristR];
        world().getMut<LocalTransform>(m_hammer)->value = hand * Transform{{0, -0.09f, -0.02f}, about({1, 0, 0}, -1.45f), Vec3{1.0f}};
    }

    world().read(m_shots, [&](const ShotEvent& e) {
        if (e.type != ShipKit::kCannonball) return;
        m_kit.show(e);
        if (e.kind == ShotEvent::Kind::Struck) m_shake.add(0.5f, e.at, look.translation, 26.0f);
        if (e.owner != ship.entity || e.entity != m_ships[1].entity || e.kind != ShotEvent::Kind::Struck) return;
        ++m_hits;
        m_hostile = true;
    });
    if (m_ships[0].sunk() || m_ships[1].sunk()) m_told += dt;
}

void BroadsideDemo::follow(f32 dt) {
    if (!m_ready) return;
    const Transform shown = engine().shownTransform(m_ships[0].entity);
    const f32 yaw = yawOf(shown.rotation.rotate({0, 0, -1}));
    // Turns along with the ship
    if (m_station.kind != Kind::None || shipUnder(m_player.feet()) == &m_ships[0]) m_follow.angles.yaw += wrapAngle(yaw - m_lastYaw);
    m_lastYaw = yaw;
    const Vec3 feet = m_player.shownFeet();
    // At the wheel and the sails the whole ship is seen, else the player
    constexpr f32 kShip[] = {21.0f, 38.0f, 4.2f}, kPerson[] = {4.2f, 7.0f, 2.6f};
    const bool sails = (m_station.kind == Kind::Helm || m_station.kind == Kind::Ropes) && m_far < 2;
    const f32 part = 1.0f - exp(-3.5f * dt);
    m_distance += ((sails ? kShip : kPerson)[m_far] - m_distance) * part;
    m_above += ((sails ? 1.0f : 0.0f) - m_above) * part;
    m_follow.distance = m_distance;
    m_follow.pivot.y = lerp(1.5f, 6.5f, m_above);
    m_follow.shoulder.x = 0.35f * (1.0f - m_above);
    m_follow.update(dt, nt::lerp(feet, shown.translation, m_above), [&](Vec3 from, Vec3 to, f32 radius) { return engine().cameraBlocked(from, to, radius, m_player.entity); });
    gameplay::CameraPose pose = m_follow.pose();
    if (m_station.kind == Kind::Gun) {
        const ShipPlan::Gun& spot = m_kit.plan.guns[m_station.gun];
        const Ship::Gun& gun = m_ships[0].guns[m_station.gun];
        const Quat turned = shown.rotation * about(kUp, -spot.side * kHalfPi + gun.turn) * about({1, 0, 0}, gun.elevation - 0.06f);
        pose.position = shown.transformPoint(spot.at) + turned.rotate({-0.1f, 1.05f, 2.5f});
        pose.rotation = Quat::lookRotation(turned.rotate({0, 0, -1}));
        m_follow.angles.yaw = yawOf(turned.rotate({0, 0, -1}));
    }
    // Work on the side of a ship is seen from beside it
    const Vec3 board = m_mends ? m_mends->toShip(m_mendsAt) : Vec3{};
    const bool side = m_mends && abs(board.x) > hullWidth(clamp(board.y, 0.0f, kDeckHeight + 1.0f), board.z) - 0.6f;
    if (side) {
        if (m_outside < 0.05f) m_board = board;
        m_board = nt::lerp(m_board, board, 1.0f - exp(-3.0f * dt)), m_boards = m_mends == &m_ships[1];
    }
    m_outside += ((side ? 1.0f : 0.0f) - m_outside) * (1.0f - exp(-(side ? 4.0f : 2.5f) * dt));
    if (m_outside > 0.002f && m_ships[m_boards].exists()) {
        const Transform on = engine().shownTransform(m_ships[m_boards].entity);
        const f32 way = m_board.x < 0.0f ? -1.0f : 1.0f, seen = smoothstep(0.0f, 1.0f, m_outside);
        const Vec3 from = on.transformPoint({m_board.x + way * 4.2f, 2.7f, m_board.z + 2.4f}), to = on.transformPoint({m_board.x, lerp(m_board.y, kDeckHeight + 0.6f, 0.45f), m_board.z});
        pose.position = nt::lerp(pose.position, from, seen);
        pose.rotation = slerp(pose.rotation, Quat::lookRotation(to - from), seen);
    }
    if (unattended()) {
        // Around the battle, for who watches
        const f32 t = seconds(), scene = modulo(t, 40.0f);
        const u32 which = (scene > 14.0f && scene < 22.0f) || scene > 28.0f ? 1 : 0;
        const Transform ship = engine().shownTransform(m_ships[which].entity);
        const f32 a = t * 0.13f + (which ? 2.0f : 0.6f), far = scene > 36.0f ? 55.0f : 23.0f;
        const Vec3 middle = ship.translation + Vec3{0, 4.5f, 0};
        if (scene < 7.0f || scene > 14.0f) pose.position = middle + Vec3{cos(a) * far, 0.22f * far, sin(a) * far}, pose.rotation = Quat::lookRotation(middle - pose.position);
    }
    if (f32 view[5] = {0, 20, 5, 4.5f, 0}; unattended() && !gView.get().empty()) {
        const StringView text = gView.get();
        usize at = 0;
        for (u32 i = 0; i < 5 && at < text.size(); ++i, ++at) {
            const usize from = at;
            while (at < text.size() && text[at] != ' ') ++at;
            static_cast<void>(parseF32(StringView(text.data() + from, at - from), view[i]));
        }
        const Vec3 middle = shown.transformPoint({0, view[3], view[4]});
        pose.position = middle + about(kUp, yaw + view[0]).rotate({0, 0, view[1]}) + Vec3{0, view[2], 0}, pose.rotation = Quat::lookRotation(middle - pose.position);
    }
    f32 surface = 0.0f; // the camera does not get wet, except with the player
    if (engine().forceFields().fluidAt(pose.position, surface) && feet.y > surface - 1.6f) pose.position.y = max(pose.position.y, surface + 0.35f);
    m_shake.update(dt);
    look = m_shake.apply(pose).transform();
}

// Hands at the spokes, or at a rope
void BroadsideDemo::hold(Person& person, animation::Pose& pose, Span<Transform>, f32, void* user) {
    BroadsideDemo& demo = *static_cast<BroadsideDemo*>(user);
    f32 much = 0.0f, wheel = 0.0f;
    bool ropes = false;

    if (&person == &demo.m_player) much = demo.m_holds, wheel = demo.m_ships[0].wheel(), ropes = demo.m_station.kind == Kind::Ropes;
    else if (&person == &demo.m_hands[0].person && demo.m_ships[1].aboard(person.feet())) much = 1.0f, wheel = demo.m_ships[1].wheel();
    if (much < 0.01f) return;
    if (&person == &demo.m_player && demo.m_hammers > 0.01f) {
        // One hand holds the board, the other strikes
        const f32 t = modulo(demo.seconds() * 2.6f, 1.0f), blow = t < 0.65f ? smoothstep(0.0f, 0.65f, t) : 1.0f - smoothstep(0.65f, 0.8f, t);
        const auto raise = [&](u32 joint, Quat to) { pose.joints[joint].rotation = slerp(pose.joints[joint].rotation, to, demo.m_hammers); };
        raise(characters::kSpine, about({1, 0, 0}, -0.28f));
        raise(characters::kShoulderR, about({1, 0, 0}, 0.75f + 0.85f * blow)), raise(characters::kElbowR, about({1, 0, 0}, 0.75f + 0.75f * blow));
        raise(characters::kShoulderL, about({0, 0, 1}, 0.12f) * about({1, 0, 0}, 0.95f)), raise(characters::kElbowL, about({1, 0, 0}, 0.45f));
        return;
    }
    const auto put = [&](u32 joint, Quat to) { pose.joints[joint].rotation = slerp(pose.joints[joint].rotation, to, much); };
    for (u32 side = 0; side < 2; ++side) {
        const f32 s = side ? 1.0f : -1.0f, reach = ropes ? 0.25f * sin(demo.seconds() * 4.0f + (side ? kPi : 0.0f)) * (demo.m_move->vector().y != 0.0f ? 1.0f : 0.1f) : 0.22f * s * sin(wheel * 4.2f);
        put(side ? characters::kShoulderR : characters::kShoulderL, about({0, 0, 1}, s * 0.2f) * about({1, 0, 0}, (ropes ? 1.75f : 0.95f) + reach));
        put(side ? characters::kElbowR : characters::kElbowL, about({0, 0, 1}, -s * 0.25f) * about({1, 0, 0}, ropes ? 0.7f - reach : 0.55f - reach * 0.5f));
    }
}

// --- What is written ----------------------------------------------------------------------------------------------------------------

void BroadsideDemo::overlay(ui::Context& ui) {
    if (!m_ready) return;
    const Vec2 screen = screenSize();
    const f32 u = screen.y / 1080.0f;
    ui::DrawList& list = ui.background();
    Ship& ship = m_ships[0];
    const physics::Vessel* const vessel = ship.vessel();
    const ui::Color back = ui::Color::hex(0x0C1118, 165), gold = ui::Color::hex(0xE3B54C), pale = ui::Color::hex(0xDDE6EE), blue = ui::Color::hex(0x5BB2E8), red = ui::Color::hex(0xE05A46);

    // The wind, as it meets the ship: the bow is up
    if (vessel) {
        const Vec2 middle{screen.x - 130.0f * u, 140.0f * u};
        const auto at = [&](f32 yaw, f32 r) { return middle + Vec2{-sin(yaw), -cos(yaw)} * (r * u); };
        list.circle(middle, 100.0f * u, back);
        for (u32 i = 0; i < 16; ++i) list.line(at(kTwoPi * static_cast<f32>(i) / 16.0f, 94.0f), at(kTwoPi * static_cast<f32>(i) / 16.0f, i % 4 ? 88.0f : 82.0f), pale, 2.0f * u);
        const Vec2 hull[] = {at(0, 52), at(0.42f, 30), at(2.75f, 44), at(-2.75f, 44), at(-0.42f, 30)};
        list.lines(hull, gold, 3.0f * u, true);
        const f32 brace = ship.brace();
        const f32 masts[] = {-14.0f, 12.0f};
        for (const f32 mast : masts) {
            const Vec2 yard{cos(brace) * 26.0f * u, -sin(brace) * -26.0f * u}, on = middle + Vec2{0, mast * u};
            list.line(on - yard, on + yard, pale, (1.5f + 4.0f * ship.set()) * u);
        }
        const Vec3 wind = engine().forceFields().windAt(ship.place().translation + Vec3{0, 8, 0});
        const f32 to = yawOf(wind) - ship.yaw();
        const Vec2 head[] = {at(to, -58), at(to - 0.13f, -80), at(to + 0.13f, -80)};
        list.line(at(to, -96), at(to, -62), blue, 5.0f * u);
        list.lines(head, blue, 4.0f * u, true);
        if (!m_ships[1].sunk()) list.circle(at(yawOf(m_ships[1].place().translation - ship.place().translation) - ship.yaw(), 90.0f), 6.0f * u, red);
        write(ui, middle + Vec2{0, 122.0f * u}, 22.0f, String::format("Wind %.0f m/s", static_cast<f64>(length(wind))), blue);
    }
    // The state of the ship
    const auto bar = [&](Vec2 where, f32 wide, StringView name, f32 part, ui::Color color, StringView value) {
        write(ui, where, 21.0f, name, pale, ui::TextAlign::Left);
        const Vec2 low = where + Vec2{118.0f * u, -8.0f * u};
        list.fill({low, low + Vec2{wide * u, 16.0f * u}}, back, 5.0f * u);
        if (part > 0.005f) list.fill({low, low + Vec2{wide * u * saturate(part), 16.0f * u}}, color, 5.0f * u);
        write(ui, low + Vec2{(wide + 12.0f) * u, 8.0f * u}, 21.0f, value, pale, ui::TextAlign::Left);
    };
    if (vessel) {
        const Vec2 low{40.0f * u, screen.y - 160.0f * u};
        const f32 trim = max(vessel->trim(), 0.0f), water = vessel->flooded();
        list.fill({low - Vec2{20.0f * u, 24.0f * u}, low + Vec2{430.0f * u, 124.0f * u}}, back, 10.0f * u);
        bar(low, 170.0f, "Speed", abs(vessel->speed()) / 9.0f, gold, String::format("%.1f knots", static_cast<f64>(vessel->speed() * 1.944f)));
        bar(low + Vec2{0, 34.0f * u}, 170.0f, "Sails", ship.set(), pale, String::format("%.0f%%", static_cast<f64>(ship.set() * 100.0f)));
        bar(low + Vec2{0, 68.0f * u}, 170.0f, "Trim", trim, trim > 0.6f ? ui::Color::hex(0x6CC270) : gold, ship.orders.trims ? "by the crew" : "by hand");
        bar(low + Vec2{0, 102.0f * u}, 170.0f, "Water", water, blue, vessel->inflow() > 0.003f && water > 0.005f ? String::format("%.0f%%, rising", static_cast<f64>(water * 100.0f)) : String::format("%.0f%%", static_cast<f64>(water * 100.0f)));
    }
    if (const physics::Vessel* const other = m_ships[1].vessel(); other && m_hits > 0) {
        const Vec2 low{screen.x * 0.5f - 230.0f * u, 48.0f * u};
        bar(low, 230.0f, "Her water", other->flooded(), blue, String::format("%u parts lost", m_ships[1].lost()));
    }

    // Where the ship has holes; and what the hammer does
    if (!unattended() && !ship.sunk() && m_station.kind != Kind::Gun) {
        const auto mark = [&](Vec3 at, ui::Color color, f32 size) {
            Vec2 pixel;
            if (!onScreen(at, pixel)) return;
            const Vec2 drop[] = {pixel + Vec2{0, -1.5f} * (size * u), pixel + Vec2{0.8f, 0.0f} * (size * u), pixel + Vec2{0, 0.9f} * (size * u), pixel + Vec2{-0.8f, 0.0f} * (size * u)};
            list.lines(drop, color, 3.0f * u, true);
        };
        const Ship::Damage near = ship.damage(m_player.feet());
        for (const u32 part : ship.damaged()) {
            const ShipPlan::Repair& repair = m_kit.plan.repairs[part];
            if (part != near.part && m_kit.plan.skin[part] > 0.0f) mark(ship.toWorld((repair.box.min + repair.box.max) * 0.5f), blue, 7.0f);
        }
        if (near) {
            const Vec3 at = ship.toWorld(near.at);
            mark(at, gold, 11.0f);
            Vec2 pixel;
            if (m_mends && onScreen(at, pixel)) {
                Vec2 ring[25];
                const f32 part = saturate(ship.mending());
                for (u32 i = 0; i < 25; ++i) {
                    const f32 a = kTwoPi * part * static_cast<f32>(i) / 24.0f;
                    ring[i] = pixel + Vec2{sin(a), -cos(a)} * (34.0f * u);
                }
                list.circle(pixel, 40.0f * u, back);
                list.lines(ring, gold, 7.0f * u, false);
            }
        }
    }

    // At a gun: where the ball will fall
    if (m_station.kind == Kind::Gun && !unattended()) {
        Vec3 from, velocity, place;
        f32 flies = 0.0f;
        ship.muzzle(m_station.gun, from, velocity);
        const f32 loads = ship.guns[m_station.gun].loads;
        const ui::Color color = loads > 0.0f ? ui::Color::hex(0xFFFFFF, 90) : gold;
        for (u32 i = 1; i < 40; ++i) {
            const f32 t = 0.1f * static_cast<f32>(i);
            const Vec3 p = from + velocity * t + physics().gravity() * (0.5f * t * t);
            Vec2 pixel;
            if (p.y < 0.0f) break;
            if (onScreen(p, pixel)) list.circle(pixel, 2.6f * u, color);
        }
        if (Shots::landsAt(from, velocity, 0.0008f, 0.0f, place, flies)) writeAt(ui, place, 24.0f, String::format("%.0f m", static_cast<f64>(length(place - from))), color);
        if (loads > 0.0f) write(ui, {(450.0f * u + screen.x) * 0.5f, screen.y - 100.0f * u}, 26.0f, String::format("Loading: %.0f s", static_cast<f64>(ceil(loads))), pale);
    }

    // What can be done here
    if (unattended()) return;
    const char* help = nullptr;
    Vec3 up;
    switch (m_station.kind) {
    case Kind::Helm: help = "A, D: steer    W, S: more or less sail    Q, C: turn the yards    T: the crew does it    F: broadside    E: let go"; break;
    case Kind::Ropes: help = "W, S: set or furl the sails    A, D: turn the yards to the wind    T: the crew does it    E: let go"; break;
    case Kind::Gun: help = "Mouse: aim    Left button or Space: fire    E: leave the cannon"; break;
    case Kind::None:
        if (climb(m_player.feet(), up)) help = "E: climb aboard";
        else if (const Ship::Damage near = ship.damage(m_player.feet())) help = m_mends ? "Keep holding G: every blow helps" : near.leaks ? "G (hold): patch the leak" : "G (hold): patch the damage";
        else switch (ship.station(m_player.feet()).kind) {
            case Kind::Helm: help = "E: take the wheel"; break;
            case Kind::Ropes: help = "E: work the sails"; break;
            case Kind::Gun: help = "E: man this cannon"; break;
            case Kind::None: break;
            }
        break;
    }
    if (help) write(ui, {(450.0f * u + screen.x) * 0.5f, screen.y - 60.0f * u}, 25.0f, help, gold);
    if (m_told > 0.0f && m_told < 12.0f) {
        const bool own = m_ships[0].sunk();
        write(ui, {screen.x * 0.5f, screen.y * 0.2f}, 64.0f, own ? "Your ship is lost" : "She goes down!", own ? red : gold);
        write(ui, {screen.x * 0.5f, screen.y * 0.2f + 56.0f * u}, 28.0f, own ? "Swim to the island, or press R to start again" : "The sea is yours. R: start again", pale);
    }
}

namespace {
// True when something else has been chosen
bool dressing(ui::Context& ui, ShipLook& look, Pcg32& random) {
    const ShipLook before = look;
    const auto choose = [&](StringView label, u32& index, const auto& list) {
        Array<StringView> names;
        for (const auto& entry : list) names.push(entry.name);
        ui.combo(label, index, names.span());
    };
    choose("Sails", look.sails, sailDesigns()), choose("Side paint", look.paint, sidePaints()), choose("Wood", look.wood, woodKinds());
    choose("Cannons", look.cannons, cannonFinishes());
    Array<StringView> figures;
    for (const char* const name : figureNames()) figures.push(name);
    ui.combo("Figurehead", look.figure, figures.span());
    choose("Its finish", look.finish, figureFinishes()), choose("Flag", look.flag, flagDesigns());
    if (ui.button("Surprise me")) look = randomLook(random.nextU32());
    return !(look == before);
}
} // namespace

// Two shots into the side that the player is nearest to, from close by
void BroadsideDemo::hole() {
    const Ship& ship = m_ships[0];
    const Vec3 feet = ship.toShip(m_player.feet());
    const f32 side = feet.x < 0.0f ? -1.0f : 1.0f, along = clamp(feet.z, -5.0f, 2.0f);
    for (u32 i = 0; i < 2; ++i) {
        ShotDesc shot;
        const f32 z = along - 0.8f + 1.6f * static_cast<f32>(i), height = i ? 1.85f : 0.45f;
        shot.from = ship.toWorld({side * 7.0f, height + 0.5f, z});
        shot.velocity = normalize(ship.toWorld({side * 2.7f, height, z}) - shot.from) * Ship::kShotSpeed + ship.velocity();
        shot.radius = 0.1f, shot.mass = 6.0f, shot.pieces = 3, shot.reach = 0.7f, shot.impulse = 800.0f, shot.passes = 0.0f;
        shot.mesh = m_kit.ball, shot.material = paint(0x2B2D31, 0.4f, 0.8f), shot.kind = ShipKit::kCannonball;
        engine().shots().fire(shot);
    }
}

void BroadsideDemo::widgets(ui::Context& ui) {
    if (!m_ready) return ui.label("The ships are being fitted out");
    if (ui.primaryButton("Start again (R)")) newGame();
    ui.slider("Waves", m_waves, 0.0f, 1.6f, "%.2f m");
    ui.slider("Their variety", m_variation, 0.0f, 1.0f, "%.1f");
    ui.slider("Wind", m_windSpeed, 0.0f, 18.0f, "%.0f m/s");
    f32 from = wrapAngle(m_windYaw) * kRadiansToDegrees;
    if (ui.slider("Its direction", from, -180.0f, 180.0f, "%.0f deg")) m_windYaw = from * kDegreesToRadians;
    ui.checkbox("The wind shifts", m_shifts);
    ui.checkbox("The other ship fires back", m_defends);
    ui.labelFormat("%u shots, %u hits, %u parts patched", m_fired, m_hits, m_ships[0].patched());
    if (ui.button("Hole my ship, to practice patching")) hole();
    static constexpr StringView kWhose[] = {"My ship", "The other ship"};
    ui.combo("Look of", m_dresses, kWhose);
    if (dressing(ui, m_looks[m_dresses], m_random)) m_ships[m_dresses].dress(m_looks[m_dresses]);
    ui.paragraph("WASD: walk. Shift: run. Space: jump. E: wheel, sails, cannons, climb aboard. G: hold it near a hole to patch it. F: broadside to where you look. V: farther away. R: start again. Tab: free the mouse.");
}

} // namespace sandbox
