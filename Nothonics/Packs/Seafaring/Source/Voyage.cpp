#include <Nothonics/Packs/Seafaring/Voyage.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::seafaring {

using namespace runtime;
using characters::Fray;
using characters::FrayMember;

const FrayMember* Voyage::leading() const {
    for (const Hand& hand : m_hands) {
        if (const FrayMember* const who = m_fray ? m_fray->find(hand.id) : nullptr; who && who->led) return who;
    }
    return nullptr;
}

Vec3 Voyage::post(u32 index) const {
    const Array<Vec3>& posts = ship.plan().posts;
    return ship.toWorld(posts.empty() ? ship.plan().helmFeet : posts[index % posts.size()]);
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
    rise(); // they are carried by her, and would go with her
    ship.destroy();
    m_engine->forceFields().remove(m_wind);
    m_hands.clear(), m_guests.clear();
    m_helmsman = m_overboard = 0, m_stuck = 0.0f, m_engine = nullptr, m_fray = nullptr;
}

void Voyage::board(Fray& fray, Span<const u32> party) {
    m_fray = &fray;
    m_hands.clear();
    for (const u32 id : party) {
        FrayMember* const who = fray.find(id);
        if (!who || !who->fighter) continue;
        const u32 place = m_hands.size();
        m_hands.push(Hand{id, 0.0f});
        who->leader = 0, who->post = post(place);
        who->fighter->person.teleport(who->post + Vec3{0, 0.08f, 0}, ship.yaw());
    }
    for (const Hand& hand : m_hands) {
        if (FrayMember* const who = fray.find(hand.id); who->led && !seated()) return takeHelm(*who);
    }
    if (seated()) sit();
}

void Voyage::rise() {
    for (Hand& hand : m_hands) {
        FrayMember* const who = m_fray && seated() ? m_fray->find(hand.id) : nullptr;
        if (who && who->fighter && who->fighter->person.inBoat()) who->fighter->person.standUp(ship.toWorld(ship.plan().seats[hand.seat].at), ship.yaw());
        hand.seat = kMaxU32;
    }
}

void Voyage::sit() {
    const ShipPlan& plan = ship.plan();
    if (ship.sunk()) return rise();
    // Whoever is led takes the oars when all come aboard. Later everybody stays where they are
    const auto taken = [&](u32 seat) {
        for (const Hand& hand : m_hands) {
            if (hand.seat == seat && m_fray->find(hand.id)) return true;
        }
        return false;
    };
    for (u32 round = 0; round < 2; ++round) {
        for (Hand& hand : m_hands) {
            const FrayMember* const who = m_fray->find(hand.id);
            if (!who || !who->fighter || hand.seat < plan.seats.size() || (round == 0 && !who->led)) continue;
            u32 seat = 0;
            while (seat < plan.seats.size() && taken(seat)) ++seat;
            hand.seat = seat < plan.seats.size() ? seat : kMaxU32;
        }
    }
    ship.manned = 0;
    for (const Hand& hand : m_hands) {
        FrayMember* const who = m_fray->find(hand.id);
        if (!who || !who->fighter) continue;
        if (who->led) m_helmsman = who->id;
        if (hand.seat >= plan.seats.size() || who->down) continue;
        characters::Person& person = who->fighter->person;
        const ShipPlan::Seat& seat = plan.seats[hand.seat];
        const Quat turned = Quat::fromAxisAngle({0, 1, 0}, seat.yaw);
        // Short arms reach the oars from the edge of the bench, a little higher, and a paddle from the side where it is, as broad people do, whose other arm has to go across the chest
        const f32 size = person.size(), small = max(1.0f - size, 0.0f);
        const Vec3 at = seat.at + turned.rotate({0, 0.2f * small, (plan.paddled ? -0.3f : -0.42f) * small}) + Vec3{plan.paddled && hand.seat < plan.oars.size() ? plan.oars[hand.seat].side * (0.4f * small + 0.09f * size * max(person.lengths().shoulder / 0.185f - 1.0f, 0.0f)) : 0.0f, 0, 0};
        if (person.lies()) continue;
        if (!person.sits()) person.sitIn(ship.entity, at, seat.yaw);
        const f32 hips = person.kit().skeleton.rest[characters::kHips].translation.y;
        const auto body = [&](Vec3 p) { return conjugate(turned).rotate(p - at) / size + Vec3{0, hips, 0}; };
        characters::Rower::Grips& grips = person.rower.grips;
        grips.feet = body(seat.at + turned.rotate({0, 0, -0.56f * size}) * Vec3{1, 0, 1} + Vec3{0, seat.floor, 0});
        // The oars that are theirs: a paddle for both hands, or one oar for each
        person.rower.on = plan.paddled ? hand.seat < plan.oars.size() : hand.seat == 0 && plan.oars.size() > 1;
        if (!person.rower.on) continue;
        const auto hold = [&](u32 side, const Transform& oar, Vec3 grip, Vec3 along) { grips.hands[side] = body(oar.transformPoint(grip)), grips.along[side] = conjugate(turned).rotate(oar.rotation.rotate(along)); };
        const f32 reach = clamp(person.lengths().arms() * size, 0.4f, 1.0f);
        if (plan.paddled) {
            ship.manned |= 1u << hand.seat;
            if (hand.seat < 2) ship.reaches[hand.seat] = reach;
            const Transform oar = ship.oar(hand.seat);
            const u32 low = plan.oars[hand.seat].side > 0.0f ? 1u : 0u; // the hand on the side of the blade
            hold(low, oar, {0, 0, 0}, {-1, 0, 0});
            hold(1 - low, oar, {(0.03f - plan.oarInside[0]) * reach, 0, 0}, {0, low ? 1.0f : -1.0f, 0});
            grips.twist = low ? 0.35f : -0.35f; // the shoulder above the blade goes ahead
        } else {
            for (u32 i = 0; i < 2; ++i) {
                ship.reaches[i] = reach;
                const u32 side = (plan.oars[i].side > 0.0f) == (seat.yaw == 0.0f) ? 1u : 0u; // they look astern
                hold(side, ship.oar(i), {0.08f - plan.oarInside[plan.oars[i].bank], 0, 0}, {-1, 0, 0});
            }
            grips.twist = 0.0f;
        }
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
    return ship.sheltered(who.feet());
}

Vec3 Voyage::rail(u32 index) const {
    const Array<Vec3>& places = ship.plan().boarding;
    if (places.empty()) return ship.toWorld(ship.plan().ropes);
    // When there are more of them than places, the next ones stand a little aside
    const Vec3 at = places[index % places.size()];
    const u32 round = index / places.size();
    return ship.toWorld(at + Vec3{(at.x < 0.0f ? -1.0f : 1.0f) * (ship.plan().kind == ShipKind::GreatShip ? 0.5f : -0.4f) * static_cast<f32>(round), 0.15f, 0});
}

void Voyage::receive(u32 id) {
    for (const Hand& one : m_guests) {
        if (one.id == id) return;
    }
    m_guests.push(Hand{id});
}

void Voyage::takeHelm(FrayMember& who) {
    const Ship::Station helm = ship.station(ship.toWorld(ship.plan().helmFeet), 4.0f);
    if (helm.kind != Ship::Station::Kind::Helm || !who.fighter) return;
    who.fighter->person.teleport(ship.toWorld(helm.at + Vec3{0, 0.05f, 0}), ship.yaw() + helm.yaw);
    m_helmsman = who.id;
}

Vec3 Voyage::freePost() const {
    u32 place = 0;
    while (place < m_hands.size() && m_fray && m_fray->find(m_hands[place].id)) ++place;
    return post(place);
}

void Voyage::relieve(u32 hand, u32 by) {
    bool found = false;
    for (Hand& one : m_hands) {
        if (one.id == hand) one.id = by, one.wet = one.away = 0.0f, found = true;
    }
    // The place of somebody who has gone from the stage is free again
    for (Hand& one : m_hands) {
        if (!found && m_engine && m_fray && !m_fray->find(one.id)) one = Hand{by}, found = true;
    }
    if (!found && m_engine) m_hands.push(Hand{by});
    if (m_helmsman == hand) m_helmsman = by;
}

bool Voyage::reachable(const FrayMember& who) const {
    if (!inWater(who) || ship.sunk()) return false;
    const Vec3 p = ship.toShip(who.feet());
    const ShipPlan& plan = ship.plan();
    const f32 fore = plan.front + 2.0f, aft = plan.back - 1.3f; // at the stern and the bow too
    return p.z > fore - 5.0f && p.z < aft + 5.0f && abs(p.x) < plan.width(plan.deck, clamp(p.z, fore, aft)) + 4.0f;
}

bool Voyage::climb(FrayMember& who) { return reachable(who) && hail(who); }

bool Voyage::hail(FrayMember& who) {
    if (!inWater(who) || ship.sunk() || !who.fighter) return false;
    const Vec3 p = ship.toShip(who.feet());
    const ShipPlan& plan = ship.plan();
    const f32 z = clamp(p.z, plan.climbFront, plan.climbBack);
    who.fighter->person.teleport(ship.toWorld({(p.x < 0.0f ? -1.0f : 1.0f) * (plan.width(plan.deck, z) - plan.climbIn), plan.deck + 0.1f, z}), ship.yaw());
    return true;
}

void Voyage::step(f32 dt, Vec2 stick) {
    if (!m_engine) return;
    m_engine->forceFields().at(m_wind).velocity = Quat::fromAxisAngle({0, 1, 0}, ship.yaw()).rotate({0, 0, -wind});
    if (!m_helmsman) stick = {};
    ship.orders.set = seated() ? 0.0f : saturate(ship.orders.set + stick.y * 0.5f * dt);
    ship.orders.wheel = clamp(stick.x == 0.0f ? ship.orders.wheel * (1.0f - 0.9f * dt) : ship.orders.wheel - stick.x * 1.3f * dt, -1.0f, 1.0f);
    // Galleys row whenever they are under way. Others take to the oars where the sails do not help
    const bool astern_ = stick.y < -0.1f && ship.orders.set <= 0.0f;
    ship.orders.row = astern_ ? -0.8f : ship.plan().rowsAlways || wind < 2.0f ? ship.orders.set : 0.0f;
    // In a small boat they pull while the stick is held, and turn her by pulling at one side
    if (seated() && !astern_) ship.orders.row = max(saturate(stick.y), 0.3f * abs(stick.x));
    ship.step(dt);

    // Sails only push ahead: with them down the crew takes to the oars, and turns her where the rudder has nothing to bite on
    physics::Vessel* const hull = ship.vessel();
    if (!hull || ship.sunk() || !m_engine->physics().alive(hull->body())) return;
    physics::Body& body = m_engine->physics().body(hull->body());
    const Vec3 ahead = Quat::fromAxisAngle({0, 1, 0}, ship.yaw()).rotate({0, 0, -1});
    const f32 speed = dot(ship.velocity(), ahead);
    if (astern_) {
        body.velocity -= ahead * (clamp((speed + astern) * 4.0f, 0.0f, 3.0f) * dt);
        if (stick.x != 0.0f && !seated()) body.angularVelocity.y += clamp(-0.12f * stick.x - body.angularVelocity.y, -0.1f, 0.1f) * 2.0f * dt;
    }
    if (seated() && stick.x != 0.0f) body.angularVelocity.y += clamp(-0.5f * stick.x - body.angularVelocity.y, -0.6f, 0.6f) * 2.5f * dt;
    m_stuck = (seated() ? stick.y > 0.3f && ship.rowing() > 0.3f : ship.set() > 0.3f) && length(Vec3{ship.velocity().x, 0, ship.velocity().z}) < 0.25f ? m_stuck + dt : 0.0f;
}

void Voyage::update(f32 dt) {
    if (!m_engine) return;
    ship.update(dt);
    m_overboard = 0;
    if (seated()) {
        for (Hand& hand : m_hands) { // where they sit is where they are wanted
            FrayMember* const who = m_fray->find(hand.id);
            if (who) who->leader = 0, who->post = who->feet(), m_overboard += inWater(*who);
            if (who && !who->down && inWater(*who) && (hand.wet += dt) > 2.0f) hand.wet = 0.0f, climb(*who);
        }
        sit();
    }
    for (u32 i = 0; i < m_hands.size() && !seated(); ++i) {
        Hand& hand = m_hands[i];
        FrayMember* const who = m_fray->find(hand.id);
        if (!who || !who->fighter) continue;
        const Vec3 post = this->post(i);
        const bool wet = inWater(*who);
        hand.wet = wet ? hand.wet + dt : 0.0f;
        m_overboard += wet;
        if (wet && m_helmsman == hand.id) m_helmsman = 0;
        if (wet && who->led) ship.orders.set = 0.0f;
        if (m_helmsman == hand.id) {
            // The deck moves below them, and they keep to the wheel
            const Ship::Station helm = ship.station(who->feet(), 0.9f);
            if (helm.kind != Ship::Station::Kind::Helm) takeHelm(*who);
        }
        who->leader = 0, who->post = post;
        // On a vessel with decks they go below with whoever is led, and come up again with them
        const FrayMember* const led = ship.plan().ways.empty() ? nullptr : leading();
        const bool follows = led && led != who && !wet && ship.plan().deckOf(ship.toShip(led->feet()).y) > 0;
        if (follows) who->leader = led->id;
        // Whoever was left below the deck finds no way straight up: they are at work again when they have tried for a while
        hand.away = who->led || wet || distance(who->feet(), follows ? led->feet() : post) < (follows ? 7.0f : 2.0f) ? 0.0f : hand.away + dt;
        if (who->led) continue;
        if (hand.away > (follows ? 25.0f : ship.plan().ways.empty() ? 9.0f : 18.0f)) {
            // (Behind the one who is led when they are below, in the middle of the deck)
            const Vec3 at = follows ? ship.toShip(led->feet()) : Vec3{};
            hand.away = 0.0f, who->fighter->person.teleport(follows ? ship.toWorld({clamp(at.x, -0.3f, 0.3f), at.y + 0.1f, at.z}) : post + Vec3{0, 0.1f, 0}, ship.yaw());
        }
        // To the side of the ship, up, and to work again. Nobody is left behind
        if (wet) {
            const Vec3 p = ship.toShip(who->feet());
            who->post = ship.toWorld({(p.x < 0.0f ? -1.0f : 1.0f) * (ship.plan().width(ship.plan().deck, 0.0f) + 0.35f), 0.0f, clamp(p.z, ship.plan().climbFront + 0.5f, ship.plan().climbBack + 0.2f)});
            // She may be far ahead before they have swum a stroke: then they are thrown a line
            if (hand.wet > 1.5f && !climb(*who) && hand.wet > 4.0f && ship.plan().kind != ShipKind::GreatShip) hail(*who);
            if (hand.wet > 25.0f || length(p) > 60.0f) who->fighter->person.teleport(post + Vec3{0, 0.1f, 0}, ship.yaw());
        }
    }
    for (u32 i = m_guests.size(); i-- > 0;) {
        Hand& guest = m_guests[i];
        FrayMember* const who = m_fray ? m_fray->find(guest.id) : nullptr;
        if (!who) {
            m_guests[i] = m_guests.back(), m_guests.pop();
            continue;
        }
        guest.wet = !who->down && !ship.aboard(who->feet() + Vec3{0, 0.2f, 0}) ? guest.wet + dt : 0.0f;
        if (guest.wet < 2.5f) continue;
        guest.wet = 0.0f;
        const Vec3 at = rail(i);
        if (who->fighter) who->fighter->person.teleport(at, ship.yaw());
        else m_engine->world().getMut<LocalTransform>(who->entity())->value.translation += at - who->feet();
    }
}

} // namespace nt::packs::seafaring
