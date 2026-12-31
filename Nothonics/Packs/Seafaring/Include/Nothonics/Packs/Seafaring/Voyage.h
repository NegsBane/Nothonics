#pragma once

#include <Nothonics/Characters/Fray.h>
#include <Nothonics/Packs/Seafaring/Ship.h>

// A party that travels on a ship: one of them steers, or walks about, while the others stand at their places. The wind is
// always fair. Whoever falls into the water swims back and climbs aboard; the one who is led does that when the player says so,
// and the crew takes in the sails for them, so that the ship does not go on without the one who steers it.
// With the sails down the crew rows her astern, and so off the ground again where she has run onto it.
// In a small boat without a sail (ShipPlan::seats) nobody walks about: they sit, and those who have oars or a paddle use them. It goes
// as long as the stick is held, wherever the one who is led sits.
//
//   voyage.create(engine, kit, at, yaw, look);  voyage.board(fray, party);
//   each fixed step:  voyage.step(dt, stick);   // before the physics, stick: right and ahead, for whoever is at the helm
//   each frame:       voyage.update(dt);
namespace nt::packs::seafaring {

class Voyage {
public:
    ~Voyage() { m_fray = nullptr, destroy(); } // whoever sailed may be gone already
    void create(runtime::Engine& engine, const ShipKit& kit, Vec3 at, f32 yaw, const ShipLook& look);
    void destroy();
    bool sails() const { return m_engine != nullptr; }
    void board(characters::Fray& fray, Span<const u32> party); // onto the deck, the first one at the helm
    void step(f32 dt, Vec2 stick);
    void update(f32 dt);

    u32 helmsman() const { return m_helmsman; }             // 0: nobody
    bool nearHelm(const characters::FrayMember& who) const;
    void takeHelm(characters::FrayMember& who);
    void leaveHelm() { m_helmsman = seated() ? m_helmsman : 0; }
    bool seated() const { return m_engine && ship.plan().oarsOnly(); } // they sit, and there is no helm to leave
    u32 seats() const { return m_engine ? ship.plan().seats.size() : 0u; }
    void relieve(u32 hand, u32 by);                         // another one takes the place of a hand, and the helm if they had it
    Vec3 freePost() const;                                  // where the next one goes who comes as a hand (relieve with 0), in the world
    bool nearDoor(const characters::FrayMember& who) const; // of the cabin: ship.orders.door opens it
    bool below(const characters::FrayMember& who) const;    // in the cabin or on the lower deck
    bool inWater(const characters::FrayMember& who) const;
    bool reachable(const characters::FrayMember& who) const; // from the water
    bool climb(characters::FrayMember& who);
    bool hail(characters::FrayMember& who); // from farther off than that: they come about and fish them out
    // Others who come aboard, over the rail at the bow: where the index-th of them stands first, in the world, and from then on
    // they are kept on the ship as the party is. Whoever falls into the sea climbs back, so that no fight ends in the water
    Vec3 rail(u32 index) const;
    void receive(u32 id);
    u32 overboard() const { return m_overboard; }           // how many are in the water
    bool aground() const { return m_stuck > 3.0f; }         // the sails pull, and she does not move
    f32 wind = 9.0f;   // m/s
    f32 astern = 1.4f; // m/s: how fast the crew rows her back when the sails are down and the stick is pulled
    Ship ship;

private:
    Vec3 post(u32 index) const; // of a hand, in the world
    const characters::FrayMember* leading() const;
    struct Hand {
        u32 id = 0;
        f32 wet = 0.0f, away = 0.0f; // seconds in the water, and off their post
        u32 seat = kMaxU32;
    };
    void sit(); // each on a seat of their own, with their hands where the oars are now
    void rise();
    runtime::Engine* m_engine = nullptr;
    characters::Fray* m_fray = nullptr;
    Array<Hand> m_hands, m_guests;
    u32 m_helmsman = 0, m_overboard = 0, m_wind = kMaxU32;
    f32 m_stuck = 0.0f; // seconds
};

} // namespace nt::packs::seafaring
