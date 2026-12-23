#pragma once

#include <Nothonics/Runtime/Breakable.h>
#include <Nothonics/Runtime/Engine.h>

namespace sandbox {

// What can be smashed in the dungeon.
enum class Kind : nt::u8 { Crate, Box, Barrel, Vase, Urn, Jug, Torch, Brazier, Table, Stool, Shelf, Chest, Door, Wall, Column, Idol, GearLarge, GearMiddle, GearSmall, Chandelier, Winch, Count };
inline constexpr nt::u32 kKinds = static_cast<nt::u32>(Kind::Count);

enum class Stuff : nt::u8 { Wood, Clay, Stone, Metal }; // how it sounds, and what dust it makes

struct KindInfo {
    const char* name;
    Stuff stuff;
    nt::u32 blows;       // of a sword, until nothing is left of it
    nt::f32 density;     // kg/m^3
    nt::f32 toughness;   // against falls and things that fall on it, see DestructibleDesc
    nt::f32 debrisMass;  // pieces lighter than this do not stop the knight, who kicks them away
    nt::f32 speed;       // of the pieces, m/s
};
const KindInfo& infoOf(Kind kind);

// Teeth and pitch radius: gears that mesh have teeth of the same size.
struct GearSize {
    nt::u32 teeth;
    nt::f32 radius;
};
GearSize gearOf(Kind kind);

inline constexpr nt::u32 kCandles = 8;
nt::Vec3 candleAt(nt::u32 index); // the wick, in the chandelier's space

// The models of all kinds, built of the parts that they fall into: boards, staves, hoops, bricks, shards.
class BreakableKit {
public:
    bool make(nt::runtime::Engine& engine);
    const nt::runtime::BreakableModel& model(Kind kind) const { return m_models[static_cast<nt::u32>(kind)]; }
    const nt::Aabb& bounds(Kind kind) const { return m_bounds[static_cast<nt::u32>(kind)]; }

    // What they are made of, for things that do not break
    nt::render::MaterialId wood = 0, iron = 0, stone = 0, brass = 0;

    // The parts alone, without a GPU: for tests.
    static bool assemble(Kind kind, nt::geometry::Fracture& out);

private:
    nt::runtime::BreakableModel m_models[kKinds];
    nt::Aabb m_bounds[kKinds];
};

// A box with its texture in meters. `up`: along the grain.
nt::geometry::Mesh makeSlab(nt::Vec3 size, nt::f32 repeats, nt::Vec3 up = {0, 1, 0}, nt::Vec2 shift = {});

} // namespace sandbox
