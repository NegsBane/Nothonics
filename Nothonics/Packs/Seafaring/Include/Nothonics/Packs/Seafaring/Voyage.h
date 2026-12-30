#pragma once

#include <Nothonics/Characters/Fray.h>
#include <Nothonics/Packs/Seafaring/Ship.h>

// A party that travels on a ship: one of them steers, or walks about, while the others stand at their places. The wind is
// always fair. Whoever falls into the water swims back and climbs aboard; the one who is led does that when the player says so.
//
//   voyage.create(engine, kit, at, yaw, look);  voyage.board(fray, party);
//   each fixed step:  voyage.step(dt, stick);   // before the physics, stick: right and ahead, for whoever is at the helm
//   each frame:       voyage.update(dt);
namespace nt::packs::seafaring {

class Voyage {
public:
    ~Voyage() { destroy(); }
    void create(runtime::Engine& engine, const ShipKit& kit, Vec3 at, f32 yaw, const ShipLook& look);
    void destroy();
    bool sails() const { return m_engine != nullptr; }
    void board(characters::Fray& fray, Span<const u32> party); // onto the deck, the first one at the helm
    void step(f32 dt, Vec2 stick);
    void update(f32 dt);

    u32 helmsman() const { return m_helmsman; }             // 0: nobody
    bool nearHelm(const characters::FrayMember& who) const;
    void takeHelm(characters::FrayMember& who);
    void leaveHelm() { m_helmsman = 0; }
    void relieve(u32 hand, u32 by);                         // another one takes the place of a hand, and the helm if they had it
    bool nearDoor(const characters::FrayMember& who) const; // of the cabin: ship.orders.door opens it
    bool below(const characters::FrayMember& who) const;    // in the cabin or on the lower deck
    bool inWater(const characters::FrayMember& who) const;
    bool reachable(const characters::FrayMember& who) const; // from the water
    bool climb(characters::FrayMember& who);
    u32 overboard() const { return m_overboard; }           // how many are in the water
    f32 wind = 9.0f; // m/s
    Ship ship;

private:
    struct Hand {
        u32 id = 0;
        f32 wet = 0.0f, away = 0.0f; // seconds in the water, and off their post
    };
    runtime::Engine* m_engine = nullptr;
    characters::Fray* m_fray = nullptr;
    Array<Hand> m_hands;
    u32 m_helmsman = 0, m_overboard = 0, m_wind = kMaxU32;
};

} // namespace nt::packs::seafaring
