#include <Nothonics/Packs/Places/Land.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Generation.h>

#include "Nature.h"

// What the country is like at one point: for the plants between the trees (Cover) and for the animals (Wildlife).
namespace nt::packs::places {

namespace {
// As Land paints its ground: borders between kinds of country are not straight
const terrain::NoiseLayer kSpots{.frequency = 1.0f / 14.0f, .amplitude = 1.0f, .octaves = 2, .seed = 5};
const terrain::NoiseLayer kGroves{.frequency = 1.0f / 70.0f, .amplitude = 1.0f, .octaves = 2, .seed = 77}, kStands{.frequency = 1.0f / 95.0f, .amplitude = 1.0f, .octaves = 1, .seed = 91};
constexpr f32 kBank = 3.3f, kWay = 1.6f; // m from the middle of a river to its water's edge, and of a road to its side
i32 below(f32 v) { return static_cast<i32>(floor(v)); }
} // namespace

f32 groveAt(f32 x, f32 z) { return lerp(0.12f, 2.3f, smoothstep(0.3f, 0.75f, terrain::evaluateLayer(kGroves, {x, z}))); }

u32 standAt(f32 x, f32 z, u32 luck) {
    const u32 any = luck / 16 % 12;
    return luck / 3 % 10 < 7 ? static_cast<u32>(terrain::evaluateLayer(kStands, {x, z}) * 30.0f) % 12 : any;
}

bool Land::site(f32 x, f32 z, Site& out) const {
    if (!ready({x, 0, z})) return false;
    const LandTile* const here = tile(below(x / kTile), below(z / kTile));
    if (!here) return false;
    const f32 wobble = (terrain::evaluateLayer(kSpots, {x, z}) - 0.5f) * 9.0f;
    const LandTile* const painted = tile(below((x + wobble) / kTile), below((z - wobble) / kTile));
    out.biome = painted && painted->biome != Biome::Ocean ? painted->biome : here->biome;
    out.height = height(x, z);
    constexpr f32 kStep = 0.75f;
    out.slope = {(height(x + kStep, z) - height(x - kStep, z)) / (2.0f * kStep), (height(x, z + kStep) - height(x, z - kStep)) / (2.0f * kStep)};
    out.road = max(line(x, z, false) - kWay, 0.0f);
    const f32 river = line(x, z, true);
    out.water = max(river - kBank, 0.0f), out.surface = river < 30.0f ? plain(x, z) - 0.62f : -0.1f;
    if (out.height < 0.15f) out.water = 0.0f;
    // The sea: the nearest tile of it, if one is next to this one
    const i32 tx = below(x / kTile), tz = below(z / kTile);
    for (i32 dz = -1; dz <= 1; ++dz) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            const LandTile* const t = tile(tx + dx, tz + dz);
            if (!t || t->biome != Biome::Ocean) continue;
            const Vec2 low{static_cast<f32>(tx + dx) * kTile, static_cast<f32>(tz + dz) * kTile}, off{max(max(low.x - x, x - low.x - kTile), 0.0f), max(max(low.y - z, z - low.y - kTile), 0.0f)};
            out.water = min(out.water, length(off));
        }
    }
    out.snow = m_snow * (out.biome == Biome::Desert ? 0.0f : out.biome == Biome::Coast ? 0.55f : 1.0f);
    const f32 shade = out.biome == Biome::Forest ? 0.45f : out.biome == Biome::Swamp ? 0.3f : out.biome == Biome::Grass || out.biome == Biome::Hills ? 0.2f : 0.1f;
    out.woods = saturate(shade * groveAt(x, z));
    out.free = here->biome != Biome::Ocean && !here->cell && out.height >= 0.15f && m_homes.at({x, out.height, z}) == models::Houses::kNone;
    for (const Pier& p : m_piers) out.free = out.free && length(Vec2{p.foot.x - x, p.foot.z - z}) > 13.0f; // people work there
    return true;
}

} // namespace nt::packs::places
