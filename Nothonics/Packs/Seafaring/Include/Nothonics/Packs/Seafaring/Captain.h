#pragma once

#include <Nothonics/Packs/Seafaring/Ship.h>

namespace nt::packs::seafaring {

// Sails a ship when no player does: around land, not into the wind, and in a fight so that its guns bear.
//
//   captain.shoals.push({{0, 0}, 90.0f});              // an island
//   each fixed step:  captain.command(ship, &enemy, wind, dt);   // before ship.step()
class Captain {
public:
    struct Shoal {
        Vec2 at{};  // x and z
        f32 radius = 50.0f; // to keep off
    };
    Array<Shoal> shoals;
    Vec2 home{};              // cruises around here without an enemy
    f32 range = 75.0f;        // m, that it fights at
    f32 farthest = 170.0f;    // that it fires from
    f32 skill = 0.7f;         // 0 to 1: how well the guns are aimed
    bool fires = true;

    void command(Ship& ship, const Ship* enemy, Vec3 wind, f32 dt);

private:
    Pcg32 m_random{23};
    f32 m_wait = 2.0f; // until the next gun
    f32 m_course = 0.0f;
};

} // namespace nt::packs::seafaring
