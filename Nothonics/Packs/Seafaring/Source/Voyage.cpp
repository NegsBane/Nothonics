#include <Nothonics/Packs/Seafaring/Voyage.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::seafaring {

using namespace runtime;
using characters::Fray;
using characters::FrayMember;

namespace {
constexpr Vec3 kPosts[] = {{-1.3f, kQuarterdeck, 5.4f}, {1.4f, kDeckHeight, 1.2f}, {-1.5f, kDeckHeight, -1.6f}, {1.3f, kDeckHeight, -4.0f}, {0.0f, kForecastle, -8.4f}, {-1.2f, kDeckHeight, 2.2f}, {1.2f, kDeckHeight, -2.0f}};
}

void Voyage::create(Engine& engine, const ShipKit& kit, Vec3 at, f32 yaw, const ShipLook& look) {
    destroy();
    m_engine = &engine;
    ship.create(engine, kit, at, yaw, look);
    ship.orders.trims = true, ship.orders.set = 0.0f;
    m_wind = engine.forceFields().add(physics::ForceField::wind(Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -wind}), 0.3f));
}

void Voyage::destroy() {
    if (!m_engine) return;
    ship.destroy();
    m_engine->forceFields().remove(m_wind);
    m_hands.clear();
    m_helmsman = m_overboard = 0, m_engine = nullptr, m_fray = nullptr;
}

void Voyage::board(Fray& fray, Span<const u32> party) {
    m_fray = &fray;
    m_hands.clear();
    for (const u32 id : party) {
        FrayMember* const who = fray.find(id);
        if (!who || !who->fighter) continue;
        const u32 place = m_hands.size() % 7;
        m_hands.push(Hand{id, 0.0f});
        who->leader = 0, who->post = ship.toWorld(kPosts[place]);
        who->fighter->person.teleport(who->post + Vec3{0, 0.08f, 0}, ship.yaw());
    }
    for (const Hand& hand : m_hands) {
        if (FrayMember* const who = fray.find(hand.id); who->led) return takeHelm(*who);
    }
}

bool Voyage::inWater(const FrayMember& who) const {
    const Character* const body = m_engine ? m_engine->world().get<Character>(who.entity()) : nullptr;
    return body && body->swimming && !ship.aboard(who.feet() + Vec3{0, 0.2f, 0});
}

bool Voyage::nearHelm(const FrayMember& who) const {
    return m_engine && ship.aboard(who.feet() + Vec3{0, 0.2f, 0}) && ship.station(who.feet(), 1.8f).kind == Ship::Station::Kind::Helm;
}

bool Voyage::nearDoor(const FrayMember& who) const { return m_engine && ship.nearDoor(who.feet()); }

bool Voyage::below(const FrayMember& who) const {
    if (!m_engine || !ship.aboard(who.feet() + Vec3{0, 0.2f, 0})) return false;
    const Vec3 p = ship.toShip(who.feet());
    return p.y < kDeckHeight - 0.9f || (p.z > kQuarterFront + 0.1f && p.y < kQuarterdeck - 1.0f);
}

void Voyage::takeHelm(FrayMember& who) {
    const Ship::Station helm = ship.station(ship.toWorld({0, kQuarterdeck, 6.0f}), 4.0f);
    if (helm.kind != Ship::Station::Kind::Helm || !who.fighter) return;
    who.fighter->person.teleport(ship.toWorld(helm.at + Vec3{0, 0.05f, 0}), ship.yaw() + helm.yaw);
    m_helmsman = who.id;
}

void Voyage::relieve(u32 hand, u32 by) {
    bool found = false;
    for (Hand& one : m_hands) {
        if (one.id == hand) one.id = by, one.wet = one.away = 0.0f, found = true;
    }
    if (!found && m_engine) m_hands.push(Hand{by});
    if (m_helmsman == hand) m_helmsman = by;
}

bool Voyage::reachable(const FrayMember& who) const {
    if (!inWater(who) || ship.sunk()) return false;
    const Vec3 p = ship.toShip(who.feet());
    return abs(p.z) < 14.5f && abs(p.x) < hullWidth(kDeckHeight, clamp(p.z, -9.5f, 9.5f)) + 4.0f; // at the stern and the bow too
}

bool Voyage::climb(FrayMember& who) {
    if (!reachable(who) || !who.fighter) return false;
    const Vec3 p = ship.toShip(who.feet());
    const f32 z = clamp(p.z, -5.5f, 1.8f);
    who.fighter->person.teleport(ship.toWorld({(p.x < 0.0f ? -1.0f : 1.0f) * (hullWidth(kDeckHeight, z) - 1.6f), kDeckHeight + 0.1f, z}), ship.yaw());
    return true;
}

void Voyage::step(f32 dt, Vec2 stick) {
    if (!m_engine) return;
    m_engine->forceFields().at(m_wind).velocity = Quat::fromAxisAngle({0, 1, 0}, ship.yaw()).rotate({0, 0, -wind});
    if (!m_helmsman) stick = {};
    ship.orders.set = saturate(ship.orders.set + stick.y * 0.5f * dt);
    ship.orders.wheel = clamp(stick.x == 0.0f ? ship.orders.wheel * (1.0f - 0.9f * dt) : ship.orders.wheel - stick.x * 1.3f * dt, -1.0f, 1.0f);
    ship.step(dt);
}

void Voyage::update(f32 dt) {
    if (!m_engine) return;
    ship.update(dt);
    m_overboard = 0;
    for (u32 i = 0; i < m_hands.size(); ++i) {
        Hand& hand = m_hands[i];
        FrayMember* const who = m_fray->find(hand.id);
        if (!who || !who->fighter) continue;
        const Vec3 post = ship.toWorld(kPosts[i % 7]);
        const bool wet = inWater(*who);
        hand.wet = wet ? hand.wet + dt : 0.0f;
        m_overboard += wet;
        if (wet && m_helmsman == hand.id) m_helmsman = 0;
        if (m_helmsman == hand.id) {
            // The deck moves below them, and they keep to the wheel
            const Ship::Station helm = ship.station(who->feet(), 0.9f);
            if (helm.kind != Ship::Station::Kind::Helm) takeHelm(*who);
        }
        who->leader = 0, who->post = post;
        // Whoever was left below the deck finds no way straight up: they are at work again when they have tried for a while
        hand.away = who->led || wet || distance(who->feet(), post) < 2.0f ? 0.0f : hand.away + dt;
        if (who->led) continue;
        if (hand.away > 9.0f) hand.away = 0.0f, who->fighter->person.teleport(post + Vec3{0, 0.1f, 0}, ship.yaw());
        // To the side of the ship, up, and to work again. Nobody is left behind
        if (wet) {
            const Vec3 p = ship.toShip(who->feet());
            who->post = ship.toWorld({(p.x < 0.0f ? -1.0f : 1.0f) * 3.5f, 0.0f, clamp(p.z, -5.0f, 2.0f)});
            if (hand.wet > 1.5f) climb(*who);
            if (hand.wet > 25.0f || length(p) > 60.0f) who->fighter->person.teleport(post + Vec3{0, 0.1f, 0}, ship.yaw());
        }
    }
}

} // namespace nt::packs::seafaring
