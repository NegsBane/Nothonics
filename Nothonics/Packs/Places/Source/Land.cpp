#include <Nothonics/Packs/Places/Land.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Generation.h>

#include "Nature.h"

namespace nt::packs::places {

using namespace runtime;

namespace {
constexpr u32 kSamples = 129; // 2 m apart
constexpr f32 kStep = kChunkSize / static_cast<f32>(kSamples - 1);
constexpr u32 kDrawn = 513;   // samples of the ground that is drawn: 512 m to each side of whoever travels
constexpr f32 kGoes = 64.0f;  // it goes along in steps of this many meters
constexpr f32 kLowest = -14.0f, kHighest = 100.0f;
constexpr i32 kBlock = 4; // tiles
constexpr f32 kPierHalf = 1.35f; // of its width, to walk on
constexpr f32 kTreeLine = 38.0f; // m: higher up there are no trees
// What the ground is of
enum Layer : u32 { Meadow, DryGrass, Woods, Dirt, Sand, Stone, White, Bog, kLayers };
constexpr struct {
    const char* material;
    u32 color; // times that of the picture
    f32 roughness;
} kLooks[kLayers] = {{"Ground_Grass_1", 0xFFFFFF, 0.95f}, {"Ground_GrassDry_1", 0xFFFFFF, 0.95f}, {"Ground_ForestFloor_1", 0xFFFFFF, 0.95f}, {"Ground_Dirt_3", 0xFFFFFF, 0.95f},
                     {"Ground_Sand_1", 0xFFFFFF, 0.93f},  {"RockCliff", 0xFFFFFF, 0.88f},         {"Ground_Snow_1", 0xFFFFFF, 0.6f},          {"Ground_Swamp_1", 0xFFFFFF, 0.85f}};
struct Mixture {
    Layer most, some;
    f32 much; // of the second
};
constexpr Mixture kMixtures[] = {{Sand, Stone, 0.25f}, {Sand, DryGrass, 0.15f}, {Meadow, DryGrass, 0.4f}, {Woods, Meadow, 0.4f}, {DryGrass, Meadow, 0.5f}, {Stone, DryGrass, 0.45f}, {Sand, Dirt, 0.15f}, {Bog, Meadow, 0.35f}, {White, DryGrass, 0.25f}};
constexpr f32 kNear = 105.0f, kFar = 290.0f; // where everything grows, and where there are trees at all
struct Nature {
    const char* name;
    u32 light, dark; // sRGB
    f32 bumps;       // m
    f32 lift;        // above the plain height, m
    f32 trees;       // of each tile
};
constexpr Nature kNatures[] = {{"ocean", 0x8F8A6A, 0x6C6A54, 0.5f, -5.0f, 0}, {"coast", 0xE0CE9A, 0xCDB680, 0.3f, 0.1f, 0.25f}, {"grassland", 0x86A34C, 0x64863A, 0.9f, 0.8f, 0.45f}, {"forest", 0x5C7E3A, 0x43622C, 1.3f, 1.0f, 4.5f}, {"hills", 0x93995A, 0x767C48, 5.0f, 2.5f, 0.8f},
                              {"mountains", 0x8A8580, 0x6A6662, 12.0f, 7.0f, 0.7f}, {"desert", 0xDDBD7C, 0xC8A262, 2.4f, 1.0f, 0.35f}, {"swamp", 0x5E6B42, 0x434F34, 0.5f, 0.35f, 2.2f}, {"tundra", 0xE6EBEF, 0xC6D2DA, 1.0f, 1.0f, 0.7f}};
const Nature& natureOf(Biome biome) { return kNatures[static_cast<u32>(biome)]; }
i32 below(f32 v) { return static_cast<i32>(floor(v)); }
i32 floorDiv(i32 a, i32 b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
const terrain::NoiseLayer kHills{.frequency = 1.0f / 62.0f, .amplitude = 1.0f, .octaves = 3, .seed = 21}, kSpots{.frequency = 1.0f / 14.0f, .amplitude = 1.0f, .octaves = 2, .seed = 5};
} // namespace

Biome biomeNamed(StringView name) {
    for (u32 i = 0; i < static_cast<u32>(Biome::Count); ++i) {
        if (name == kNatures[i].name) return static_cast<Biome>(i);
    }
    return Biome::Grass;
}

u32 woodOf(Biome biome) {
    switch (biome) {
    case Biome::Hills:
    case Biome::Mountains:
    case Biome::Tundra: return placeCell("pine");
    case Biome::Desert: return placeCell("cactus");
    default: return placeCell("tree");
    }
}

void Land::tileAt(Vec3 place, i32& x, i32& y) { x = below(place.x / kTile), y = below(place.z / kTile); }

Land::Chunk* Land::chunk(i32 x, i32 y) const {
    if (m_last && m_last->x == x && m_last->y == y) return m_last;
    for (const UniquePtr<Chunk>& c : m_chunks) {
        if (c->x == x && c->y == y) return m_last = const_cast<Chunk*>(c.get());
    }
    return nullptr;
}
const LandTile* Land::tile(i32 x, i32 y) const {
    const i32 cx = floorDiv(x, kLandChunk), cy = floorDiv(y, kLandChunk);
    const Chunk* const c = chunk(cx, cy);
    return c ? &c->tiles[(y - cy * kLandChunk) * kLandChunk + x - cx * kLandChunk] : nullptr;
}

constexpr f32 kUnknown = -1e9f, kClimb = 7.0f; // m from one tile to the next at most, before the bumps
constexpr i32 kSlopes = 6;                     // tiles over which a height comes down to its neighbours

f32 Land::level(i32 x, i32 y) const {
    const i32 cx = floorDiv(x, kLandChunk), cy = floorDiv(y, kLandChunk);
    const Chunk* const c = chunk(cx, cy);
    f32* const known = c ? &c->levels[(y - cy * kLandChunk) * kLandChunk + x - cx * kLandChunk] : nullptr;
    if (known && *known != kUnknown) return *known;
    f32 best = 1e9f;
    bool all = true;
    for (i32 dy = -kSlopes; dy <= kSlopes; ++dy) {
        for (i32 dx = -kSlopes; dx <= kSlopes; ++dx) {
            const LandTile* const t = tile(x + dx, y + dy);
            if (!t) {
                all = false;
                if (dx || dy) continue;
            }
            const LandTile none;
            const LandTile& is = t ? *t : none;
            const f32 rise = is.biome == Biome::Ocean ? 0.0f : max(static_cast<f32>(is.height) - 128.0f, 0.0f) * 0.32f;
            const f32 high = natureOf(is.biome).lift + (is.biome == Biome::Coast ? 0.15f : 1.0f) * rise;
            best = min(best, high + kClimb * length(Vec2{static_cast<f32>(dx), static_cast<f32>(dy)}));
        }
    }
    if (known && all) *known = best;
    return best;
}

// Between the middles of four tiles
f32 Land::plain(f32 x, f32 z) const {
    const f32 gx = x / kTile - 0.5f, gz = z / kTile - 0.5f;
    const i32 ix = below(gx), iz = below(gz);
    const f32 fx = smoothstep(0.0f, 1.0f, gx - static_cast<f32>(ix)), fz = smoothstep(0.0f, 1.0f, gz - static_cast<f32>(iz));
    f32 sum = 0.0f;
    for (u32 k = 0; k < 4; ++k) {
        sum += level(ix + static_cast<i32>(k & 1), iz + static_cast<i32>(k >> 1)) * (k & 1 ? fx : 1.0f - fx) * (k >> 1 ? fz : 1.0f - fz);
    }
    return sum;
}
f32 Land::rough(f32 x, f32 z) const {
    const f32 gx = x / kTile - 0.5f, gz = z / kTile - 0.5f;
    const i32 ix = below(gx), iz = below(gz);
    const f32 fx = gx - static_cast<f32>(ix), fz = gz - static_cast<f32>(iz);
    f32 sum = 0.0f;
    for (u32 k = 0; k < 4; ++k) {
        const LandTile* const t = tile(ix + static_cast<i32>(k & 1), iz + static_cast<i32>(k >> 1));
        f32 bumps = t ? natureOf(t->biome).bumps : 1.0f;
        if (t && t->cell) bumps = 0.0f; // level ground for what stands there
        sum += bumps * (k & 1 ? fx : 1.0f - fx) * (k >> 1 ? fz : 1.0f - fz);
    }
    return sum;
}
f32 Land::line(f32 x, f32 z, bool river) const {
    const i32 tx = below(x / kTile), tz = below(z / kTile);
    f32 best = 99.0f;
    for (i32 dz = -1; dz <= 1; ++dz) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            const LandTile* const t = tile(tx + dx, tz + dz);
            const u8 ways = t ? river ? t->river : t->road : u8(0);
            if (!ways) continue;
            const Vec2 middle{(static_cast<f32>(tx + dx) + 0.5f) * kTile, (static_cast<f32>(tz + dz) + 0.5f) * kTile}, to = Vec2{x, z} - middle;
            for (u32 k = 0; k < 8; ++k) {
                if (!(ways >> k & 1)) continue;
                const Vec2 way = Vec2{static_cast<f32>(kWays[k][0]), static_cast<f32>(kWays[k][1])} * (kTile * 0.5f);
                const f32 along = saturate(dot(to, way) / dot(way, way));
                best = min(best, length(to - way * along));
            }
        }
    }
    // Not as straight as a map has it
    return best > 90.0f ? best : max(best + 1.6f * (terrain::evaluateLayer(kSpots, {x + 300.0f, z}) - 0.5f), 0.0f);
}

f32 Land::height(f32 x, f32 z) const {
    // From the samples of the ground that is shown, as feet feel it
    const i32 cx = below(x / kChunkSize), cz = below(z / kChunkSize);
    if (const Chunk* const c = chunk(cx, cz); c && c->shown) {
        const f32 gx = clamp((x - static_cast<f32>(cx) * kChunkSize) / kStep, 0.0f, static_cast<f32>(kSamples) - 1.001f), gz = clamp((z - static_cast<f32>(cz) * kChunkSize) / kStep, 0.0f, static_cast<f32>(kSamples) - 1.001f);
        const u32 ix = static_cast<u32>(gx), iz = static_cast<u32>(gz);
        const f32 fx = gx - static_cast<f32>(ix), fz = gz - static_cast<f32>(iz);
        const auto h = [&](u32 a, u32 b) { return c->heights[b * kSamples + a]; };
        return lerp(lerp(h(ix, iz), h(ix + 1, iz), fx), lerp(h(ix, iz + 1), h(ix + 1, iz + 1), fx), fz);
    }
    return ground(x, z);
}

// Banks are not as straight as a map has them
static f32 winding(f32 far, f32 x, f32 z) { return max(far + terrain::evaluateLayer(kSpots, {x + 300.0f, z}) - 0.5f, 0.0f); }

// The country as its tiles have it: hills with bumps, level ground under what stands somewhere, and the beds of rivers
f32 Land::ground(f32 x, f32 z, Flow* told) const {
    const Flow river = flow(x, z);
    if (told) *told = river;
    const f32 road = line(x, z, false), calm = min(smoothstep(3.0f, 13.0f, river.far), smoothstep(2.0f, 10.0f, road));
    f32 level = 0.0f;
    const f32 flat = pad(x, z, level);
    const f32 open = lerp(plain(x, z) + rough(x, z) * (terrain::evaluateLayer(kHills, {x, z}) - 0.4f) * calm, level, flat);
    // A river is cut to its water, whatever the ground is like: a bed below it, a bank that begins above it, and where the
    // ground beside it is lower, a dike. (The sea has no banks.)
    const f32 far = winding(river.far, x, z);
    if (far >= 9.5f) return open;
    const f32 water = max(river.level, kSeaLevel - 0.15f); // (where a river has gone down under the sea, that is the water)
    const f32 bank = water + kRiverLip, bed = bank - (kRiverBed + kRiverLip) * (1.0f - smoothstep(1.0f, 4.4f, far));
    const f32 dike = smoothstep(2.5f, 4.4f, far) * (1.0f - smoothstep(7.6f, 9.5f, far)) * smoothstep(kSeaLevel - 0.45f, kSeaLevel - 0.3f, river.level);
    const f32 beside = lerp(open, max(open, bank), dike);
    // What stands on the bank has its level ground up to the bank's edge, like a quay
    const f32 out = max(smoothstep(4.0f, 6.5f, far), flat * smoothstep(4.4f, 4.9f, far));
    return min(beside, lerp(bed, beside, out));
}

// The layers of a chunk, for each of its heights
void Land::paint(Chunk& c) const {
    c.layers.resize(kSamples * kSamples * kLayers);
    for (u32 iz = 0; iz < kSamples; ++iz) {
        for (u32 ix = 0; ix < kSamples; ++ix) {
            const f32 x = (static_cast<f32>(c.x) * kChunkSize) + static_cast<f32>(ix) * kStep, z = (static_cast<f32>(c.y) * kChunkSize) + static_cast<f32>(iz) * kStep;
            const auto h = [&](u32 a, u32 b) { return c.heights[min(b, kSamples - 1) * kSamples + min(a, kSamples - 1)]; };
            const u32 l = ix ? ix - 1 : 0, u = iz ? iz - 1 : 0, r = min(ix + 1, kSamples - 1), d = min(iz + 1, kSamples - 1);
            const f32 sx = (h(r, iz) - h(l, iz)) / (static_cast<f32>(r - l) * kStep), sz = (h(ix, d) - h(ix, u)) / (static_cast<f32>(d - u) * kStep);
            const f32 steep = 1.0f - 1.0f / sqrt(1.0f + sx * sx + sz * sz);
            const f32 wobble = (terrain::evaluateLayer(kSpots, {x, z}) - 0.5f) * 9.0f; // borders are not straight
            const f32 gx = (x + wobble) / kTile - 0.5f, gz = (z - wobble) / kTile - 0.5f;
            const i32 tx = below(gx), tz = below(gz);
            const f32 fx = smoothstep(0.15f, 0.85f, gx - static_cast<f32>(tx)), fz = smoothstep(0.15f, 0.85f, gz - static_cast<f32>(tz)), light = saturate(terrain::evaluateLayer(kSpots, {x * 1.7f + 90.0f, z * 1.7f}));
            f32 w[kLayers] = {}, stony = 0.0f, white = 0.0f;
            for (u32 k = 0; k < 4; ++k) {
                const LandTile* const t = tile(tx + static_cast<i32>(k & 1), tz + static_cast<i32>(k >> 1));
                const Biome biome = t ? t->biome : Biome::Grass;
                const Mixture& mix = kMixtures[static_cast<u32>(biome)];
                const f32 much = (k & 1 ? fx : 1.0f - fx) * (k >> 1 ? fz : 1.0f - fz), some = smoothstep(-0.18f, 0.18f, light - (1.0f - mix.much));
                w[mix.most] += much * (1.0f - some), w[mix.some] += much * some;
                stony += biome == Biome::Desert || biome == Biome::Coast ? 0.0f : much;
                white += biome == Biome::Desert || biome == Biome::Ocean ? 0.0f : biome == Biome::Coast ? 0.55f * much : much;
            }
            const auto toward = [&](Layer layer, f32 much) {
                for (f32& v : w) v *= 1.0f - much;
                w[layer] += much;
            };
            toward(Stone, stony * smoothstep(0.09f, 0.2f, steep));
            // Less where it is steep, on roads and beside rivers
            toward(White, m_snow * white * (0.8f + 0.2f * light) * (1.0f - 0.8f * smoothstep(0.12f, 0.3f, steep)));
            toward(Dirt, (0.8f - 0.35f * m_snow) * (1.0f - smoothstep(3.4f, 6.2f, static_cast<f32>(c.shore[iz * kSamples + ix]) * 0.125f)));
            toward(Dirt, (1.0f - 0.3f * m_snow) * (1.0f - smoothstep(1.5f, 3.4f, line(x, z, false))));
            u32 left = 255, largest = 0;
            u8* const to = c.layers.data() + (iz * kSamples + ix) * kLayers;
            for (u32 k = 0; k < kLayers; ++k) {
                to[k] = static_cast<u8>(clamp(w[k], 0.0f, 1.0f) * 255.0f);
                left -= min(static_cast<u32>(to[k]), left);
                if (w[k] > w[largest]) largest = k;
            }
            to[largest] = static_cast<u8>(to[largest] + left);
        }
    }
    c.snow = m_snow;
}

// Puts what is known of the chunks into the ground that is drawn.
void Land::lay(Vec3 seen) {
    if (m_ground.isNull()) return;
    const f32 half = 0.5f * static_cast<f32>(kDrawn - 1) * kStep;
    const i32 ax = below((seen.x - half) / kGoes + 0.5f), az = below((seen.z - half) / kGoes + 0.5f);
    const bool moved = ax != m_atX || az != m_atZ;
    if (moved || m_stale) {
        m_atX = ax, m_atZ = az, m_stale = false;
        const i32 left = static_cast<i32>(static_cast<f32>(ax) * kGoes / kStep), top = static_cast<i32>(static_cast<f32>(az) * kGoes / kStep), side = static_cast<i32>(kSamples - 1), drawn = static_cast<i32>(kDrawn);
        f32* const heights = m_field.data();
        u8* const layers = m_layers.bytes().data();
        for (u32 i = 0; i < kDrawn * kDrawn; ++i) heights[i] = kLowest;
        for (const UniquePtr<Chunk>& c : m_chunks) {
            if (!c->shown) continue;
            const i32 cx = c->x * side - left, cz = c->y * side - top; // of its corner in the drawn ground
            const i32 x0 = max(cx, 0), x1 = min(cx + side + 1, drawn);
            for (i32 z = max(cz, 0); z < min(cz + side + 1, drawn) && x0 < x1; ++z) {
                const u32 from = static_cast<u32>((z - cz) * (side + 1) + x0 - cx), to = static_cast<u32>(z * drawn + x0), count = static_cast<u32>(x1 - x0);
                __builtin_memcpy(heights + to, c->heights.data() + from, count * sizeof(f32));
                __builtin_memcpy(layers + to * kLayers, c->layers.data() + from * kLayers, count * kLayers);
            }
        }
        m_layers.changed();
        m_field.setOrigin({static_cast<f32>(ax) * kGoes, 0, static_cast<f32>(az) * kGoes});
        m_field.markDirty({0, 0, kDrawn, kDrawn});
        (void)m_engine->world().getMut<TerrainSurface>(m_ground); // made anew
    }
    // The pictures come by and by
    if (m_painted == (1u << kLayers) - 1) return;
    TerrainSurface* surface = nullptr;
    for (u32 i = 0; i < kLayers; ++i) {
        if (m_painted >> i & 1) continue;
        const render::MaterialDesc& look = m_engine->scene().material(m_kit->library.material(kLooks[i].material));
        if (look.baseColorTexture == render::kNoTexture) continue;
        if (!surface) surface = m_engine->world().getMut<TerrainSurface>(m_ground);
        render::TerrainMaterial& layer = surface->look.layers[i];
        layer.color = look.baseColor, layer.colorTexture = look.baseColorTexture, layer.normalTexture = look.normalTexture, layer.tiling = 1.0f / max(look.uvScale, 0.01f);
        m_painted |= 1u << i;
    }
}

void Land::create(Engine& engine, PlaceKit& kit) {
    clear();
    m_engine = &engine, m_kit = &kit;
    m_homes.create(engine, kit.library);
    m_cover.create(engine, kit.library);
    if (engine.headless()) return;
    kit.rest();
    m_river = kit.water(PlaceKit::Water::River);
    WaterSurface sea;
    sea.look.size = 1400.0f, sea.look.resolution = 256, sea.look.scattering = {0.008f, 0.068f, 0.085f, 1};
    sea.depth = 40.0f, sea.sea.length = 20.0f, sea.sea.height = 0.35f;
    m_sea = engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.1f, 0})}, sea);

    m_field.resize(kDrawn, kDrawn, kStep);
    m_layers.resize(kDrawn, kDrawn, kLayers);
    m_stale = true, m_painted = 0;
    TerrainSurface ground;
    ground.field = &m_field, ground.splat = &m_layers, ground.lowest = kLowest, ground.highest = kHighest, ground.collides = false; // each chunk does
    ground.look.lodDistance = 170.0f;
    for (u32 i = 0; i < kLayers; ++i) {
        (void)kit.library.material(kLooks[i].material);
        ground.look.layers[i].color = colorFromHex(natureOf(Biome::Grass).dark), ground.look.layers[i].roughness = kLooks[i].roughness;
    }
    m_ground = engine.world().create(LocalTransform{}, ground);
}

void Land::clear() {
    if (!m_engine) return;
    for (UniquePtr<Chunk>& c : m_chunks) hide(*c);
    for (UniquePtr<Block>& b : m_blocks) {
        for (const Entity e : b->entities) m_engine->world().destroyRecursive(e);
    }
    m_homes.clear();
    m_cover.clear();
    m_chunks.clear(), m_blocks.clear(), m_asked.clear(), m_open.clear(), m_last = nullptr;
    forget();
    if (!m_sea.isNull()) m_engine->world().destroyRecursive(m_sea), m_sea = {};
    if (!m_ground.isNull()) m_engine->world().destroyRecursive(m_ground), m_ground = {};
}

bool Land::asks(i32& x, i32& y) {
    if (m_open.empty()) return false;
    x = m_open.back().x, y = m_open.back().y;
    m_open.pop();
    m_asked.push(Spot{x, y});
    return true;
}
void Land::give(i32 x, i32 y, Span<const LandTile> tiles) {
    Chunk* c = chunk(x, y);
    if (!c) m_chunks.push(makeUnique<Chunk>()), c = m_chunks.back().get(), c->x = x, c->y = y;
    for (u32 i = 0; i < min(static_cast<u32>(tiles.size()), static_cast<u32>(kLandChunk * kLandChunk)); ++i) c->tiles[i] = tiles[i];
    for (f32& level : c->levels) level = kUnknown;
    forget();
    if (c->shown) hide(*c);
}
void Land::put(i32 x, i32 y, u32 cell) {
    LandTile* const t = const_cast<LandTile*>(tile(x, y));
    if (!t || t->cell == cell) return;
    t->cell = static_cast<u8>(cell);
    forget();
    m_cover.renew(middle(x, y), kTile);
    // Its trees and its ground are made again: the ground as far around as it is leveled for what stands there
    for (i32 dy = -3; dy <= 3; dy += 3) {
        for (i32 dx = -3; dx <= 3; dx += 3) {
            if (Chunk* const c = chunk(floorDiv(x + dx, kLandChunk), floorDiv(y + dy, kLandChunk)); c && c->shown) hide(*c);
        }
    }
    for (u32 i = m_blocks.size(); i-- > 0;) {
        const i32 bx = m_blocks[i]->x, by = m_blocks[i]->y;
        if (bx < floorDiv(x - 2, kBlock) || bx > floorDiv(x + 2, kBlock) || by < floorDiv(y - 2, kBlock) || by > floorDiv(y + 2, kBlock)) continue; // trees beside it stand on that ground too
        for (const Entity e : m_blocks[i]->entities) m_engine->world().destroyRecursive(e);
        m_blocks[i] = move(m_blocks.back()), m_blocks.pop();
    }
}

bool Land::ready(Vec3 place) const {
    const Chunk* const c = chunk(below(place.x / kChunkSize), below(place.z / kChunkSize));
    return c && c->shown;
}
bool Land::deep(Vec3 place) const {
    i32 x, y;
    tileAt(place, x, y);
    const LandTile* const t = tile(x, y);
    return t && t->biome == Biome::Ocean;
}

void Land::shores(bool closed) {
    if (m_closed == closed) return;
    m_closed = closed;
    for (UniquePtr<Chunk>& c : m_chunks) {
        for (const Entity e : c->rims) m_engine->world().destroy(e);
        c->rims.clear();
        if (c->shown) rim(*c);
    }
}

bool Land::harbor(Vec3 near, Vec3& at, f32& yaw, i32 far) const {
    i32 x, y;
    tileAt(near, x, y);
    f32 best = 1e9f;
    for (i32 dy = -far; dy <= far; ++dy) {
        for (i32 dx = -far; dx <= far; ++dx) {
            bool wide = true;
            for (i32 k = 0; k < 9 && wide; ++k) {
                const LandTile* const t = tile(x + dx + k % 3 - 1, y + dy + k / 3 - 1);
                wide = t && t->biome == Biome::Ocean && !t->cell; // a town that stands in the sea has a bank under it
            }
            const Vec3 m{(static_cast<f32>(x + dx) + 0.5f) * kTile, 0, (static_cast<f32>(y + dy) + 0.5f) * kTile};
            const f32 off = length(Vec3{m.x - near.x, 0, m.z - near.z});
            if (!wide || off >= best) continue;
            best = off, at = m;
        }
    }
    if (best > 1e8f) return false;
    // The bow to the open sea
    i32 most = -1;
    for (u32 k = 0; k < 8; ++k) {
        i32 free = 0;
        for (i32 i = 2; i < 9; ++i) {
            const LandTile* const t = tile(below(at.x / kTile) + kWays[k][0] * i, below(at.z / kTile) + kWays[k][1] * i);
            if (t && (t->biome != Biome::Ocean || t->cell)) break;
            ++free;
        }
        if (free > most) most = free, yaw = atan2(-static_cast<f32>(kWays[k][0]), -static_cast<f32>(kWays[k][1]));
    }
    return true;
}

bool Land::landing(Vec3 near, Vec3& at, i32 far) const {
    i32 x, y;
    tileAt(near, x, y);
    f32 best = (static_cast<f32>(far) + 0.5f) * kTile;
    bool found = false;
    for (i32 dy = -far; dy <= far; ++dy) {
        for (i32 dx = -far; dx <= far; ++dx) {
            const LandTile* const t = tile(x + dx, y + dy);
            if (!t || (t->biome == Biome::Ocean) != (t->cell != 0)) continue; // open country, or a town that stands in the sea
            const Vec3 m = middle(x + dx, y + dy);
            const f32 off = length(Vec3{m.x - near.x, 0, m.z - near.z});
            Vec3 gate = m;
            if (f32 yaw = 0.0f; off >= best || (t->cell && !before(m, gate, yaw))) continue;
            best = off, at = gate, found = true;
        }
    }
    return found;
}

// Along the sea, for those who walk
void Land::rim(Chunk& c) {
    const i32 x0 = c.x * kLandChunk, y0 = c.y * kLandChunk;
    for (i32 i = 0; m_closed && i < kLandChunk * kLandChunk; ++i) {
        if (c.tiles[i].biome != Biome::Ocean) continue;
        const i32 tx = x0 + i % kLandChunk, ty = y0 + i / kLandChunk;
        const Vec2 m{(static_cast<f32>(tx) + 0.5f) * kTile, (static_cast<f32>(ty) + 0.5f) * kTile};
        for (u32 k = 0; k < 8; k += 2) {
            const LandTile* const other = tile(tx + kWays[k][0], ty + kWays[k][1]);
            if (!other || other->biome == Biome::Ocean) continue;
            const f32 half = kTile * 0.5f;
            const auto put = [&](Vec3 at, Vec3 size) {
                Collider wall{physics::Shape::makeBox(size), {}, {}, false};
                wall.filter.layers = Place::kBarrierLayer;
                c.rims.push(m_engine->world().create(LocalTransform{Transform::fromTranslation(at)}, wall));
            };
            const Vec3 out{static_cast<f32>(-kWays[k][0]), 0, static_cast<f32>(-kWays[k][1])}, along{abs(out.z), 0, abs(out.x)}; // to the sea, and along the shore
            const Vec3 edge{m.x - out.x * half, 4.0f, m.y - out.z * half}, thin = Vec3{abs(out.x), 0, abs(out.z)} * 0.3f + Vec3{0, 12.0f, 0};
            const Pier* pier = nullptr;
            for (const Pier& p : m_piers) pier = p.x == tx + kWays[k][0] && p.y == ty + kWays[k][1] && p.way == (k + 4) % 8 ? &p : pier;
            if (!pier) {
                put(edge, thin + along * half);
                continue;
            }
            // Open where the pier goes through, and closed along it
            const f32 side = (half - kPierHalf) * 0.5f, far = dot(pier->end - edge, out) * 0.5f;
            constexpr f32 kSides[] = {-1.0f, 1.0f};
            for (const f32 s : kSides) {
                put(edge + along * (s * (kPierHalf + side)), thin + along * side);
                put(edge + along * (s * (kPierHalf + 0.3f)) + out * far, Vec3{abs(out.x), 0, abs(out.z)} * far + along * 0.3f + Vec3{0, 12.0f, 0});
            }
            put(edge + out * (far * 2.0f + 0.3f), thin + along * (kPierHalf + 0.6f));
        }
    }
}

void Land::rims(i32 x, i32 y) {
    Chunk* const c = chunk(x, y);
    if (!c || !c->shown) return;
    for (const Entity e : c->rims) m_engine->world().destroy(e);
    c->rims.clear();
    rim(*c);
}

// Of a town: at the nearest shore, if that is not far, straight out to sea
void Land::buildPier(Chunk& c, i32 townX, i32 townY) {
    constexpr i32 kFarthest = 4;
    Pier pier;
    f32 best = 1e9f;
    for (i32 dy = -kFarthest; dy <= kFarthest; ++dy) {
        for (i32 dx = -kFarthest; dx <= kFarthest; ++dx) {
            const LandTile* const shore = tile(townX + dx, townY + dy);
            if (!shore || shore->biome == Biome::Ocean || shore->cell || shore->river || shore->road) continue;
            for (u32 k = 0; k < 8; k += 2) {
                bool open = true; // two tiles of water, and some on both sides
                for (i32 far = 1; far <= 2; ++far) {
                    for (i32 side = -1; side <= 1; ++side) {
                        const LandTile* const t = tile(townX + dx + kWays[k][0] * far + kWays[k][1] * side, townY + dy + kWays[k][1] * far + kWays[k][0] * side);
                        open &= t && t->biome == Biome::Ocean;
                    }
                }
                const f32 off = length(Vec2{static_cast<f32>(dx), static_cast<f32>(dy)}) + 0.01f * static_cast<f32>(k);
                if (open && off < best) best = off, pier.x = townX + dx, pier.y = townY + dy, pier.way = k;
            }
        }
    }
    if (best > 1e8f) return;
    const Vec3 out{static_cast<f32>(kWays[pier.way][0]), 0, static_cast<f32>(kWays[pier.way][1])}, right{-out.z, 0, out.x};
    const Vec3 middle{(static_cast<f32>(pier.x) + 0.5f) * kTile, 0, (static_cast<f32>(pier.y) + 0.5f) * kTile};
    const auto ground = [&](Vec3 at) { return on(at.x, at.z); };
    constexpr f32 kTop = 0.7f, kPiece = 3.0f;
    f32 from = -kTile * 0.4f; // where the shore is no higher than the boards
    while (from < kTile * 0.5f && ground(middle + out * from).y > kTop - 0.05f) from += 0.25f;
    const u32 pieces = static_cast<u32>(ceil((kTile * 0.5f + 11.0f - from) / kPiece));
    const f32 length = static_cast<f32>(pieces) * kPiece;
    pier.foot = middle + out * from + Vec3{0, kTop, 0}, pier.end = pier.foot + out * length;
    pier.owner[0] = c.x, pier.owner[1] = c.y;
    m_piers.push(pier);

    ecs::World& world = m_engine->world();
    const u32 luck = luckAt(townX, townY, 21);
    const f32 yaw = atan2(out.x, out.z);
    const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
    const Vec3 boards = (pier.foot + pier.end) * 0.5f - Vec3{0, 0.12f, 0};
    c.stays.push(world.create(LocalTransform{Transform{boards, turn, Vec3{1.0f}}}, Collider{physics::Shape::makeBox({1.5f, 0.12f, length * 0.5f}), {}, {}, false}));
    models::ModelLibrary& library = m_kit->library;
    for (u32 i = 0; i < pieces; ++i) {
        const Vec3 at = pier.foot + out * ((static_cast<f32>(i) + 0.5f) * kPiece);
        c.stays.push(library.place("Harbor/Dock", models::mixLuck(luck, i), Transform{at, turn, Vec3{1.0f}}, {.collides = false}));
    }
    // Boats, a little turned, as they lie. x: to the right of the pier, z: along it from its foot
    const auto float_ = [&](const char* kind, f32 x, f32 z, f32 about, f32 draught, u32 more) {
        const Vec3 at = pier.foot + right * x + out * z;
        if (ground(at).y > -0.8f) return;
        const Transform rest{{at.x, kSeaLevel - draught, at.z}, Quat::fromAxisAngle({0, 1, 0}, yaw + about), Vec3{1.0f}};
        const Entity e = library.place(kind, models::mixLuck(luck, more), rest, {.collides = false});
        if (e.isNull()) return;
        c.stays.push(e), m_afloat.push(Afloat{e, rest, static_cast<f32>(more) * 1.7f});
    };
    float_(luck % 3 ? "Boats/FishingBoat" : "Boats/CityBoat", -3.6f, length - 5.0f, 0.06f, luck % 3 ? 0.5f : 0.15f, 40);
    float_(luck % 4 ? "Boats/RowBoat" : "Boats/Canoe", 3.5f, length - 7.5f, kPi - 0.1f, 0.18f, 41);
    float_(luck % 5 < 2 ? "Boats/LongShip" : "Boats/FishingBoat", 6.0f, length + 7.0f, 1.2f, luck % 5 < 2 ? 0.45f : 0.5f, 42);
    float_("Harbor/Buoy", -9.0f, length + 16.0f, 0.0f, 0.0f, 43);
    float_("Harbor/Buoy", 12.0f, length + 22.0f, 0.4f, 0.0f, 44);
    // And what stands on the shore
    const auto stand = [&](const char* kind, f32 x, f32 z, f32 about, u32 more, bool solid = true) {
        const Vec3 at = ground(pier.foot + right * x + out * z);
        if (at.y < 0.2f) return;
        c.stays.push(library.place(kind, models::mixLuck(luck, more), Transform{at - Vec3{0, 0.04f, 0}, Quat::fromAxisAngle({0, 1, 0}, yaw + about), Vec3{1.0f}}, {.collides = solid, .yields = true}));
    };
    stand("Harbor/HarborCrane", -4.2f, -1.6f, 0.2f, 50);
    stand("Harbor/CargoPile", -4.4f, -5.6f, 0.5f, 51), stand("Harbor/CargoPile", 3.4f, -3.4f, -0.3f, 52);
    stand("Harbor/NetsHanging", 6.6f, -2.8f, 0.4f, 53), stand("Harbor/FishRack", 7.4f, -6.0f, -0.5f, 54);
    stand("Harbor/FishCrate", 2.3f, -1.2f, 0.7f, 55, false), stand("Harbor/LobsterPot", 4.9f, -1.6f, 1.1f, 56, false), stand("Harbor/LobsterPot", 5.6f, -1.2f, 2.2f, 57, false);
    stand("Harbor/RopeCoil", -2.2f, -0.9f, 0.3f, 58, false), stand("Boats/RowBoat", -9.0f, -1.4f, 1.9f, 59);
    // A lighthouse to climb, where there is level ground for it
    constexpr Vec2 kSites[] = {{14.0f, -7.0f}, {-14.0f, -7.0f}, {17.0f, -12.0f}, {-17.0f, -12.0f}, {13.0f, -14.0f}, {-13.0f, -14.0f}};
    for (const Vec2 site : kSites) {
        const Vec3 at = pier.foot + right * site.x + out * site.y;
        i32 tx, ty;
        tileAt(at, tx, ty);
        const LandTile* const t = tile(tx, ty);
        if (!t || t->cell || t->biome == Biome::Ocean || flow(at.x, at.z).far < 9.0f || line(at.x, at.z, false) < 7.0f) continue;
        f32 low = ground(at).y, high = low;
        for (u32 i = 0; i < 8; ++i) {
            const Vec3 edge = ground(at + Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(i) * kPi * 0.25f).rotate({0, 0, 3.8f}));
            low = min(low, edge.y), high = max(high, edge.y);
        }
        if (low < 0.4f || high - low > 0.5f) continue;
        // Its door looks to the pier
        const u32 home = m_homes.add("Landmarks/Lighthouse", luck, Transform{{at.x, low + min(high - low, 0.25f) * 0.5f, at.z}, Quat::fromAxisAngle({0, 1, 0}, atan2(pier.foot.x - at.x, pier.foot.z - at.z)), Vec3{1.0f}});
        if (home != models::Houses::kNone) c.homes.push(home);
        break;
    }
    // The walls along the sea have been there before it
    if (m_closed) rims(floorDiv(pier.x + kWays[pier.way][0], kLandChunk), floorDiv(pier.y + kWays[pier.way][1], kLandChunk));
}

void Land::strand(Block& block, i32 tx, i32 ty, u32 luck) {
    const LandTile* const t = tile(tx, ty);
    if (luck % 7 > 1 || !t || t->road || t->river) return;
    for (u32 k = 0; k < 8; k += 2) {
        const LandTile* const sea = tile(tx + kWays[k][0], ty + kWays[k][1]);
        if (!sea || sea->biome != Biome::Ocean) continue;
        // Down to where the waves come
        const Vec3 out{static_cast<f32>(kWays[k][0]), 0, static_cast<f32>(kWays[k][1])}, m = middle(tx, ty);
        f32 far = 0.0f;
        while (far < kTile * 0.5f && on(m.x + out.x * far, m.z + out.z * far).y > 0.35f) far += 0.5f;
        const Vec3 at = on(m.x + out.x * far, m.z + out.z * far);
        static constexpr const char* const kFinds[] = {"Ship/DriftWood", "Boats/RowBoat", "Ship/DriftWood", "Harbor/NetsHanging", "Ship/BrokenPlanks", "Boats/Wreck", "Ship/DriftWood", "Harbor/Anchor", "Boats/Canoe", "Harbor/SeaChest"};
        const char* const kind = kFinds[luck / 7 % 10];
        for (const Pier& p : m_piers) {
            if (distance(p.foot, at) < 34.0f) return;
        }
        block.entities.push(m_kit->library.place(kind, luck, Transform{at - Vec3{0, 0.08f, 0}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(luck / 70 % 628) * 0.01f), Vec3{1.0f}}));
        return;
    }
}

void Land::hide(Chunk& c) {
    for (u32 i = m_piers.size(); i-- > 0;) {
        if (m_piers[i].owner[0] != c.x || m_piers[i].owner[1] != c.y) continue;
        const Pier gone = m_piers[i];
        m_piers[i] = m_piers.back(), m_piers.pop();
        if (m_closed) rims(floorDiv(gone.x + kWays[gone.way][0], kLandChunk), floorDiv(gone.y + kWays[gone.way][1], kLandChunk));
    }
    ecs::World& world = m_engine->world();
    const auto drop = [&](Entity& e) {
        if (!e.isNull() && world.alive(e)) world.destroyRecursive(e);
        e = {};
    };
    drop(c.ground), drop(c.water);
    for (Chunk::Foot& foot : c.feet) {
        drop(foot.entity);
        if (foot.mesh != render::kInvalidMesh) m_engine->scene().meshes().remove(foot.mesh);
    }
    c.feet.clear();
    for (Entity& e : c.stays) drop(e);
    for (Entity& e : c.rims) drop(e);
    for (const u32 home : c.homes) m_homes.remove(home);
    c.homes.clear(), c.stays.clear(), c.rims.clear();
    if (c.shown && !m_engine->headless()) {
        if (c.waterMesh != render::kInvalidMesh) m_engine->scene().meshes().remove(c.waterMesh);
    }
    c.shown = false, m_stale = true;
}

void Land::show(Chunk& c) {
    ecs::World& world = m_engine->world();
    const Vec3 corner{static_cast<f32>(c.x) * kChunkSize, 0, static_cast<f32>(c.y) * kChunkSize};
    c.heights.resize(kSamples * kSamples), c.shore.resize(kSamples * kSamples);
    Array<f32> waters; // how high the river stands at each height that is near one
    Array<Vec2> runs, edges; // where it runs to there; how far its edge is, and how much of the frost it gets
    waters.resize(kSamples * kSamples), runs.resize(kSamples * kSamples), edges.resize(kSamples * kSamples);
    const auto at = [&](u32 x, u32 z) { return Vec2{corner.x + static_cast<f32>(x) * kStep, corner.z + static_cast<f32>(z) * kStep}; };
    for (u32 z = 0; z < kSamples; ++z) {
        for (u32 x = 0; x < kSamples; ++x) {
            const Vec2 p = at(x, z);
            Flow river;
            c.heights[z * kSamples + x] = ground(p.x, p.y, &river);
            c.shore[z * kSamples + x] = static_cast<u8>(min(river.far * 8.0f, 255.0f));
            waters[z * kSamples + x] = river.far < kRiverKnows ? river.level : kUnknown;
            if (river.far >= kRiverKnows) continue;
            const LandTile* const t = tile(below(p.x / kTile), below(p.y / kTile));
            const f32 mild = !t || t->biome == Biome::Desert || t->biome == Biome::Ocean ? 0.0f : t->biome == Biome::Coast ? 0.55f : 1.0f;
            runs[z * kSamples + x] = river.run, edges[z * kSamples + x] = {kRiverBank - winding(river.far, p.x, p.y), mild};
        }
    }
    c.waterMesh = render::kInvalidMesh;
    Collider solid{physics::Shape::makeHeightfield(c.heights.data(), kSamples, kSamples, kStep), {}, {}, false};
    c.ground = world.create(LocalTransform{Transform::fromTranslation(corner)}, solid);
    c.shown = true; // from here on height() reads these samples

    const i32 x0 = c.x * kLandChunk, y0 = c.y * kLandChunk;
    if (!m_engine->headless()) {
        render::Scene& scene = m_engine->scene();
        paint(c);

        // Rivers: one sheet over all the heights near them, as high as flow() has the water there. It has no pieces that
        // could lie over each other, it meets that of the next chunk point for point, and its rim is under the banks,
        // which the ground has above the water: what is seen as the water's edge is where the ground comes out of it.
        geometry::Mesh water;
        Array<u32> points;
        points.resize(kSamples * kSamples);
        for (u32& p : points) p = ~0u;
        const auto point = [&](u32 x, u32 z) {
            u32& p = points[z * kSamples + x];
            if (p != ~0u) return p;
            const f32 here = waters[z * kSamples + x];
            const auto high = [&](u32 a, u32 b) { return waters[b * kSamples + a] == kUnknown ? here : waters[b * kSamples + a]; };
            const u32 l = x ? x - 1 : 0, r = min(x + 1, kSamples - 1), u = z ? z - 1 : 0, d = min(z + 1, kSamples - 1);
            const Vec3 up = normalize(Vec3{(high(l, z) - high(r, z)) / (static_cast<f32>(r - l) * kStep), 1.0f, (high(x, u) - high(x, d)) / (static_cast<f32>(d - u) * kStep)});
            water.positions.push(Vec3{static_cast<f32>(x) * kStep, here, static_cast<f32>(z) * kStep}), water.normals.push(up), water.tangents.push(Vec4{1, 0, 0, -1});
            water.uvs.push(runs[z * kSamples + x]), water.uvs2.push(edges[z * kSamples + x]);
            return p = water.positions.size() - 1;
        };
        constexpr u8 kSheet = 37; // of shore: 4.6 m from the middle, beyond the water's edge
        for (u32 z = 0; z + 1 < kSamples; ++z) {
            for (u32 x = 0; x + 1 < kSamples; ++x) {
                const u32 i = z * kSamples + x, corners[4] = {i, i + 1, i + kSamples, i + kSamples + 1};
                bool near = false, known = true, sunk = true; // sunk: under the bed of the sea
                for (const u32 k : corners) near |= c.shore[k] < kSheet, known &= waters[k] != kUnknown, sunk &= waters[k] < kSeaLevel - 1.3f;
                if (!near || !known || sunk) continue;
                const u32 a = point(x, z), b = point(x + 1, z), d = point(x, z + 1), e = point(x + 1, z + 1);
                water.indices.pushAll(a, d, b), water.indices.pushAll(b, d, e);
            }
        }
        if (!water.indices.empty()) {
            c.waterMesh = scene.addMesh(water, "Water");
            c.water = world.create(LocalTransform{Transform::fromTranslation(corner)}, MeshRenderer(c.waterMesh, m_river));
        }
    }
    rim(c);
    for (i32 ty = 0; ty < kLandChunk; ++ty) {
        for (i32 tx = 0; tx < kLandChunk; ++tx) {
            const LandTile& t = c.tiles[ty * kLandChunk + tx];
            const Vec2 m{(static_cast<f32>(x0 + tx) + 0.5f) * kTile, (static_cast<f32>(y0 + ty) + 0.5f) * kTile};
            if (t.river && t.road && t.biome != Biome::Ocean) { // a bridge, along the road
                u32 way = 0;
                for (u32 k = 0; k < 8; ++k) way = t.road >> k & 1 ? k : way;
                const f32 yaw = atan2(static_cast<f32>(kWays[way][0]), static_cast<f32>(kWays[way][1]));
                const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
                const f32 h = plain(m.x, m.y) + 0.12f;
                const Entity deck = world.create(LocalTransform{Transform{{m.x, h, m.y}, turn, Vec3{1.0f}}}, Collider{physics::Shape::makeBox({2.0f, 0.12f, 6.5f}), {}, {}, false});
                const u32 luck = luckAt(x0 + tx, y0 + ty, 3);
                c.stays.push(m_kit->library.place("Landmarks/Bridge", luck, Transform{{m.x, h, m.y}, turn, Vec3{1.0f}}, {.collides = false, .yields = true}));
                c.stays.push(deck);
            }
            Stand s;
            if (t.cell && stand(x0 + tx, y0 + ty, s)) { // on its level ground, and solid: nobody walks through it
                const Transform to{s.at, Quat::fromAxisAngle({0, 1, 0}, s.yaw), Vec3{1.0f}};
                found(c, x0 + tx, y0 + ty, s);
                const StringView model = models::kindName(s.kind);
                if (model == "Landmarks/TowerFar" || model == "Landmarks/Mill") { // with rooms up to the top
                    if (const u32 home = m_homes.add(s.kind, s.luck, to); home != models::Houses::kNone) {
                        c.homes.push(home);
                        continue;
                    }
                }
                // A camp has tents that one goes into, stones and shrines stand open: they give way before the camera. Gates and towns do not
                const bool open = model == "Landmarks/Camp" || model == "Landmarks/StoneCircle" || model == "Landmarks/Shrine" || model == "Landmarks/Ruin";
                c.stays.push(m_kit->library.place(s.kind, s.luck, to, {.yields = open}));
            }
        }
    }
    for (i32 i = 0; i < kLandChunk * kLandChunk; ++i) {
        if (StringView(placeCellName(c.tiles[i].cell)) == "site_city") buildPier(c, x0 + i % kLandChunk, y0 + i / kLandChunk);
    }
}

void Land::plant(Block& block) {
    ecs::World& world = m_engine->world();
    for (i32 ty = block.y * kBlock; ty < (block.y + 1) * kBlock; ++ty) {
        for (i32 tx = block.x * kBlock; tx < (block.x + 1) * kBlock; ++tx) {
            const LandTile* const t = tile(tx, ty);
            if (!t || t->biome == Biome::Ocean || t->cell) continue;
            Pcg32 random(luckAt(tx, ty, 9));
            if (block.near) strand(block, tx, ty, luckAt(tx, ty, 13));
            const f32 wanted = natureOf(t->biome).trees * groveAt((static_cast<f32>(tx) + 0.5f) * kTile, (static_cast<f32>(ty) + 0.5f) * kTile); // in groves, with open ground between
            const u32 count = static_cast<u32>(wanted + random.nextFloat());
            for (u32 i = 0; i < count + 2; ++i) {
                const f32 x = (static_cast<f32>(tx) + random.nextFloat()) * kTile, z = (static_cast<f32>(ty) + random.nextFloat()) * kTile, yaw = random.nextFloat() * kTwoPi, size = 0.85f + 0.55f * random.nextFloat();
                const u32 luck = random.nextU32();
                if (!block.near && (i >= count || (count > 1 && luck / 7 % 5 < 2))) continue;
                f32 level = 0.0f; // of what stands near: nothing grows into it
                if (flow(x, z).far < 5.5f || line(x, z, false) < 4.0f || pad(x, z, level) > 0.5f) continue;
                const Vec3 at = on(x, z);
                if (at.y < 0.15f) continue;
                if (i < count && at.y > kTreeLine + static_cast<f32>(luck % 9)) continue;
                bool pier = false; // people work there
                for (const Pier& p : m_piers) pier |= length(Vec3{p.foot.x - at.x, 0, p.foot.z - at.z}) < 13.0f;
                if (pier || m_homes.at(at) != models::Houses::kNone) continue;
                const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
                const auto place = [&](const char* kind, f32 scale, f32 trunk = 0.0f, f32 low = 0.1f) {
                    const bool rock = StringView(kind).startsWith("Rocks/"); // trees give way before the camera that passes them
                    const Entity e = m_kit->library.place(kind, luck, Transform{at - Vec3{0, low * scale, 0}, turn, Vec3{scale}}, {.collides = false, .yields = !rock});
                    if (e.isNull()) return;
                    if (trunk > 0.0f && block.near) {
                        Collider body{physics::Shape::makeCapsule(2.0f, trunk), {}, {}, false};
                        if (!rock) body.filter.layers = models::ModelLibrary::kYieldingLayer;
                        world.add(e, body);
                    }
                    block.entities.push(e);
                };
                const u32 which = standAt(x, z, luck); // of what grows here, some more often than others, and those of a kind together
                const f32 tall = size * 0.85f;
                if (i < count) {
                    switch (t->biome) {
                    case Biome::Coast: place("Trees/Palm", tall, 0.25f); break;
                    case Biome::Desert: which < 8 ? place("Plants/Cactus", size, 0.3f) : place("Plants/DesertShrub", size); break;
                    case Biome::Mountains: place(which < 6 ? "Trees/Pine" : which < 10 ? "Trees/Spruce" : "Trees/Cedar", tall, 0.35f, 0.3f); break;
                    case Biome::Tundra: which < 9 ? place("Trees/SnowPine", tall, 0.35f, 0.2f) : place("Trees/DeadTree", tall, 0.3f); break;
                    case Biome::Swamp: which < 5 ? place("Plants/Reeds", size * 1.2f) : which < 7 ? place("Plants/Cattail", size) : place(which < 10 ? "Trees/SwampTree" : "Trees/Willow", tall, 0.35f); break;
                    default: place(which < 4 ? "Trees/Oak" : which < 6 ? "Trees/Beech" : which < 8 ? "Trees/Birch" : which < 10 ? "Trees/Spruce" : which < 11 ? "Trees/Pine" : t->biome == Biome::Forest ? "Trees/DeadTree" : "Trees/FruitTree", tall, 0.35f, 0.15f);
                    }
                    continue;
                }
                // Between the trees
                const bool green = t->biome == Biome::Grass || t->biome == Biome::Forest || t->biome == Biome::Hills;
                if (luck % 5 == 0 && t->biome != Biome::Swamp) {
                    const f32 big = 0.35f + 0.55f * random.nextFloat() * (t->biome == Biome::Mountains ? 2.2f : 1.0f);
                    place(t->biome == Biome::Desert ? "Rocks/DesertRock" : t->biome == Biome::Tundra ? "Rocks/SnowRock" : which < 7 ? "Rocks/Boulder" : "Rocks/Stone", big, big > 0.7f ? big : 0.0f, 0.1f);
                } else if (green && luck % 5 < 4) {
                    static constexpr const char* const kWoods[] = {"Fern", "Bush", "Fern", "Stump", "Log", "Mushrooms", "Bush", "BerryBush", "Fern", "Nettle", "GrassTuft", "TallGrass"};
                    static constexpr const char* const kMeadows[] = {"Flowers", "TallGrass", "Bush", "GrassTuft", "TallGrass", "Flowers", "BerryBush", "Heather", "GrassTuft", "Herbs", "Bush", "TallGrass"};
                    place(String::format("Plants/%s", (t->biome == Biome::Forest ? kWoods : kMeadows)[which]).cStr(), size * 0.9f, 0.0f, 0.03f);
                } else if (t->biome == Biome::Tundra && which < 6) place("Plants/Heather", size);
                else if (t->biome == Biome::Desert && which < 4) place("Plants/DesertShrub", size);
            }
        }
    }
}

Vec3 Land::way(Vec3 from, Vec3 to) {
    const u32 here = m_homes.at(from), there = m_homes.at(to);
    Vec3 next = to;
    if (here != models::Houses::kNone) { // through its rooms, or out of the door
        const Vec3 goal = here == there ? to : m_homes.gate(here);
        return m_homes.way(here, from, goal, next) ? next : goal;
    }
    if (there == models::Houses::kNone) return to;
    const Vec3 gate = m_homes.gate(there);
    return length(Vec3{gate.x - from.x, 0, gate.z - from.z}) < 0.8f && m_homes.way(there, from, to, next) ? next : gate;
}

// Whoever wades leaves rings behind: one for each step, and now and then one for who stands in the current
void Land::ripples(Span<const Vec3> walkers, f32 dt) {
    if (m_engine->headless()) return;
    m_waders.resize(walkers.size());
    for (u32 i = 0; i < walkers.size(); ++i) { // (whose turn in the list changes makes a ring too few, which nobody sees)
        Wader& w = m_waders[i];
        const Vec3 p = walkers[i];
        w.since += dt;
        const f32 gone = length(Vec2{p.x - w.at.x, p.z - w.at.z});
        if (w.since < 0.42f || (gone < 0.35f && w.since < 1.1f)) continue;
        const f32 waited = w.since;
        w.at = p, w.since = 0.0f;
        const Flow river = flow(p.x, p.z);
        if (river.far > kRiverBank + 0.5f || p.y > river.level - 0.03f || p.y < river.level - 1.6f || gone > 6.0f) continue;
        m_engine->ripple({.at = {p.x, river.level, p.z}, .strength = waited < 1.0f ? 1.0f : 0.6f, .drift = Vec3{river.run.x, 0, river.run.y} * 0.6f});
    }
}

void Land::update(Vec3 seen, f32 dt, Span<const Vec3> walkers) {
    m_homes.update(dt, walkers);
    ripples(walkers, dt);
    m_time += dt;
    for (u32 i = m_afloat.size(); i-- > 0;) {
        const Afloat& a = m_afloat[i];
        LocalTransform* const at = m_engine->world().alive(a.entity) ? m_engine->world().getMut<LocalTransform>(a.entity) : nullptr;
        if (!at) {
            m_afloat[i] = m_afloat.back(), m_afloat.pop();
            continue;
        }
        const f32 t = m_time + a.phase;
        at->value.translation.y = a.rest.translation.y + 0.07f * sin(t * 1.1f);
        at->value.rotation = a.rest.rotation * Quat::fromAxisAngle({0, 0, 1}, 0.035f * sin(t * 0.9f + 1.0f)) * Quat::fromAxisAngle({1, 0, 0}, 0.02f * sin(t * 1.3f));
    }
    m_kit->library.update(seen);
    if (abs(m_snow - m_coverSnow) > 0.2f) m_coverSnow = m_snow, m_cover.renew(); // other plants show through snow
    m_cover.update(seen, [this](f32 x, f32 z, Site& s) { return site(x, z, s); });
    const i32 cx = below(seen.x / kChunkSize), cy = below(seen.z / kChunkSize);
    // Far behind: gone. What was asked for can be asked for again
    for (u32 i = m_chunks.size(); i-- > 0;) {
        Chunk& c = *m_chunks[i];
        const i32 far = max(abs(c.x - cx), abs(c.y - cy));
        if (far > reach + 1 && c.shown) hide(c);
        if (far > reach + 3) m_chunks[i] = move(m_chunks.back()), m_chunks.pop(), m_last = nullptr, forget();
    }
    for (u32 i = m_asked.size(); i-- > 0;) {
        if (max(abs(m_asked[i].x - cx), abs(m_asked[i].y - cy)) > reach + 3) m_asked[i] = m_asked.back(), m_asked.pop();
    }
    m_open.clear(), m_coming = 0;
    Chunk* next = nullptr;
    f32 nearest = 1e9f;
    for (i32 y = cy - reach - 1; y <= cy + reach + 1; ++y) {
        for (i32 x = cx - reach - 1; x <= cx + reach + 1; ++x) {
            Chunk* const c = chunk(x, y);
            if (abs(x - cx) <= reach && abs(y - cy) <= reach && !(c && c->shown)) ++m_coming;
            if (!c) {
                bool asked = false;
                for (const Spot& s : m_asked) asked |= s.x == x && s.y == y;
                if (!asked) m_open.push(Spot{x, y});
                continue;
            }
            if (c->shown || abs(x - cx) > reach || abs(y - cy) > reach) continue;
            bool known = true;
            for (const auto& way : kWays) known &= chunk(x + way[0], y + way[1]) != nullptr;
            const f32 off = length(Vec2{(static_cast<f32>(x) + 0.5f) * kChunkSize - seen.x, (static_cast<f32>(y) + 0.5f) * kChunkSize - seen.z});
            if (known && off < nearest) nearest = off, next = c;
        }
    }
    if (next) show(*next), m_stale = true, --m_coming; // one at a time: nobody notices
    else if (!m_engine->headless()) { // it has snowed, or thawed: the nearest first
        for (const UniquePtr<Chunk>& c : m_chunks) {
            const f32 off = length(Vec2{(static_cast<f32>(c->x) + 0.5f) * kChunkSize - seen.x, (static_cast<f32>(c->y) + 0.5f) * kChunkSize - seen.z});
            if (c->shown && abs(c->snow - m_snow) > 0.01f && off < nearest) nearest = off, next = c.get();
        }
        if (next) paint(*next), m_stale = true;
    }
    if (!next || nearest < kChunkSize || m_stale == false) lay(seen); // not after each of those far away

    const f32 size = kTile * static_cast<f32>(kBlock);
    const auto away = [&](i32 x, i32 y) { return length(Vec2{(static_cast<f32>(x) + 0.5f) * size - seen.x, (static_cast<f32>(y) + 0.5f) * size - seen.z}); };
    for (u32 i = m_blocks.size(); i-- > 0;) {
        if (away(m_blocks[i]->x, m_blocks[i]->y) < kFar + 40.0f) continue;
        for (const Entity e : m_blocks[i]->entities) m_engine->world().destroyRecursive(e);
        m_blocks[i] = move(m_blocks.back()), m_blocks.pop();
    }
    const i32 bx = below(seen.x / size), by = below(seen.z / size);
    // One in each frame: what is near and not there, then what is nearest
    Spot best{};
    Block* again = nullptr;
    f32 close = 1e9f;
    const i32 around = static_cast<i32>(kFar / size) + 1;
    for (i32 y = by - around; y <= by + around; ++y) {
        for (i32 x = bx - around; x <= bx + around; ++x) {
            const f32 off = away(x, y);
            if (off >= min(close, kFar) || !ready({(static_cast<f32>(x) + 0.5f) * size, 0, (static_cast<f32>(y) + 0.5f) * size})) continue;
            Block* there = nullptr;
            for (const UniquePtr<Block>& b : m_blocks) there = b->x == x && b->y == y ? b.get() : there;
            if (there && (there->near ? off < kNear + 60.0f : off > kNear + 20.0f)) continue;
            best = {x, y}, close = off, again = there;
        }
    }
    if (close < kFar) {
        ++m_coming; // and perhaps more after it
        Block* block = again;
        if (!block) m_blocks.push(makeUnique<Block>()), block = m_blocks.back().get();
        for (const Entity e : block->entities) m_engine->world().destroyRecursive(e);
        block->entities.clear();
        block->x = best.x, block->y = best.y, block->near = close < kNear + 20.0f;
        plant(*block);
    }
    if (!m_sea.isNull()) {
        // It goes along, in steps that its waves do not show
        LocalTransform& sea = *m_engine->world().getMut<LocalTransform>(m_sea);
        sea.value.translation = {floor(seen.x / 64.0f) * 64.0f, -0.1f, floor(seen.z / 64.0f) * 64.0f};
    }
}

} // namespace nt::packs::places
