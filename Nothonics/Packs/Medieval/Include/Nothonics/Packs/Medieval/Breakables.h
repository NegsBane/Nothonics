#pragma once

#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Runtime/Breakable.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::packs::medieval {

// Things that can be smashed. MedievalKit (Kit.h) places them with their sounds and lights.
enum class Kind : u8 { Crate, Box, Barrel, Vase, Urn, Jug, Torch, Brazier, Table, Stool, Chair, Shelf, Chest, Door, Wall, Column, Idol, GearLarge, GearMiddle, GearSmall, Chandelier, Winch, Count };
inline constexpr u32 kKinds = static_cast<u32>(Kind::Count);

enum class Stuff : u8 { Wood, Clay, Stone, Metal }; // how it sounds, and what dust it makes

struct KindInfo {
    const char* name;
    Stuff stuff;
    u32 blows;       // of a sword, until nothing is left of it
    f32 density;     // kg/m^3
    f32 toughness;   // against falls and things that fall on it, see DestructibleDesc
    f32 debrisMass;  // pieces lighter than this do not stop anybody, see Character::kickLayers
    f32 speed;       // of the pieces, m/s
};
const KindInfo& infoOf(Kind kind);

// Teeth and pitch radius: gears that mesh have teeth of the same size.
struct GearSize {
    u32 teeth;
    f32 radius;
};
GearSize gearOf(Kind kind);
u32 modelOf(Kind kind); // in the pack Models, or models::kNoKind: those are only built here

inline constexpr u32 kCandles = 8;
Vec3 candleAt(u32 index); // the wick, in the chandelier's space

// The models of all kinds, built of the parts that they fall into: boards, staves, hoops, bricks, shards.
class BreakableKit {
public:
    // With a library its materials are used, and what it has better models of is left out: those have only bounds.
    bool make(runtime::Engine& engine, models::ModelLibrary* library = nullptr);
    const runtime::BreakableModel& model(Kind kind) const { return m_models[static_cast<u32>(kind)]; }
    const Aabb& bounds(Kind kind) const { return m_bounds[static_cast<u32>(kind)]; }

    // What they are made of, for things that do not break
    render::MaterialId wood = 0, iron = 0, stone = 0, brass = 0;

    // The parts alone, without a GPU: for tests.
    static bool assemble(Kind kind, geometry::Fracture& out);

private:
    runtime::BreakableModel m_models[kKinds];
    Aabb m_bounds[kKinds];
};

// A box with its texture in meters. `up`: along the grain.
geometry::Mesh makeSlab(Vec3 size, f32 repeats, Vec3 up = {0, 1, 0}, Vec2 shift = {});

} // namespace nt::packs::medieval
