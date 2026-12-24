#include <Nothonics/Packs/Places/Land.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Nature/Forest.h>
#include <Nothonics/Terrain/Generation.h>

namespace nt::packs::places {

using namespace runtime;

namespace {
constexpr u32 kSamples = 65;
constexpr f32 kStep = kChunkSize / static_cast<f32>(kSamples - 1);
constexpr i32 kBlock = 4; // tiles
constexpr f32 kNear = 105.0f;
constexpr i32 kWays[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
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
u32 luckAt(i32 x, i32 y, u32 seed) {
    u32 h = static_cast<u32>(x) * 73856093u ^ static_cast<u32>(y) * 19349663u ^ seed * 83492791u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return h;
}
const terrain::NoiseLayer kHills{.frequency = 1.0f / 62.0f, .amplitude = 1.0f, .octaves = 3, .seed = 21}, kSpots{.frequency = 1.0f / 14.0f, .amplitude = 1.0f, .octaves = 2, .seed = 5};
} // namespace

Biome biomeNamed(StringView name) {
    for (u32 i = 0; i < static_cast<u32>(Biome::Count); ++i) {
        if (name == kNatures[i].name) return static_cast<Biome>(i);
    }
    return Biome::Grass;
}

void Land::tileAt(Vec3 place, i32& x, i32& y) { x = below(place.x / kTile), y = below(place.z / kTile); }

Land::Chunk* Land::chunk(i32 x, i32 y) const {
    for (const UniquePtr<Chunk>& c : m_chunks) {
        if (c->x == x && c->y == y) return const_cast<Chunk*>(c.get());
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
    const f32 river = line(x, z, true), road = line(x, z, false), calm = min(smoothstep(3.0f, 13.0f, river), smoothstep(2.0f, 10.0f, road));
    return plain(x, z) + rough(x, z) * (terrain::evaluateLayer(kHills, {x, z}) - 0.4f) * calm - 1.5f * (1.0f - smoothstep(1.2f, 5.0f, river));
}

Vec3 Land::color(f32 x, f32 z, f32 steep) const {
    const f32 wobble = (terrain::evaluateLayer(kSpots, {x, z}) - 0.5f) * 9.0f; // borders are not straight
    const f32 gx = (x + wobble) / kTile - 0.5f, gz = (z - wobble) / kTile - 0.5f;
    const i32 ix = below(gx), iz = below(gz);
    const f32 fx = smoothstep(0.15f, 0.85f, gx - static_cast<f32>(ix)), fz = smoothstep(0.15f, 0.85f, gz - static_cast<f32>(iz)), light = saturate(terrain::evaluateLayer(kSpots, {x * 1.7f + 90.0f, z * 1.7f}));
    Vec3 sum{};
    f32 stony = 0.0f, white = 0.0f;
    for (u32 k = 0; k < 4; ++k) {
        const LandTile* const t = tile(ix + static_cast<i32>(k & 1), iz + static_cast<i32>(k >> 1));
        const Biome biome = t ? t->biome : Biome::Grass;
        const LinearColor a = colorFromHex(natureOf(biome).dark), b = colorFromHex(natureOf(biome).light);
        const f32 much = (k & 1 ? fx : 1.0f - fx) * (k >> 1 ? fz : 1.0f - fz);
        sum += lerp(Vec3{a.r, a.g, a.b}, Vec3{b.r, b.g, b.b}, light) * much;
        stony += biome == Biome::Desert || biome == Biome::Coast ? 0.0f : much;
        white += biome == Biome::Desert || biome == Biome::Ocean ? 0.0f : biome == Biome::Coast ? 0.55f * much : much;
    }
    const auto toward = [&](u32 hex, f32 much) { const LinearColor c = colorFromHex(hex); sum = lerp(sum, Vec3{c.r, c.g, c.b}, much); };
    toward(0x77706A, stony * smoothstep(0.1f, 0.22f, steep));
    // Less where it is steep, on roads and beside rivers
    toward(0xEEF3FA, m_snow * white * (0.8f + 0.2f * light) * (1.0f - 0.8f * smoothstep(0.12f, 0.3f, steep)));
    toward(0x8A7A56, (0.8f - 0.35f * m_snow) * (1.0f - smoothstep(3.0f, 6.5f, line(x, z, true))));
    toward(0xA08A62, (0.92f - 0.3f * m_snow) * (1.0f - smoothstep(1.7f, 2.9f, line(x, z, false))));
    return sum;
}

void Land::create(Engine& engine, PlaceKit& kit) {
    clear();
    m_engine = &engine, m_kit = &kit;
    if (engine.headless()) return;
    render::Scene& scene = engine.scene();
    const auto paint = [&](u32 color, f32 roughness) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color), desc.roughness = roughness;
        return scene.addMaterial(desc);
    };
    m_river = paint(0x3A6E86, 0.06f), m_boards = kit.material(0), m_stone = kit.stone, m_dry = paint(0x6F8A4A, 0.9f), m_white = paint(0xE8EEF2, 0.8f);
    if (m_boulder != render::kInvalidMesh) return;
    m_boulder = kit.boulders[0];
    geometry::Mesh cactus, reeds, bush;
    const auto add = [](geometry::Mesh& to, geometry::Mesh part, Vec3 at, Vec3 size) {
        part.submeshes.clear();
        to.append(part, Mat4::translation(at) * Mat4::scale(size));
    };
    const geometry::Mesh ball = geometry::makeUvSphere(0.5f, 10, 7).toMesh(), can = geometry::makeCylinder(1.0f, 1.0f, 8).toMesh(1.0f), cone = geometry::makeCone(1.0f, 1.0f, 5).toMesh(1.0f);
    add(cactus, can, {0, 1.1f, 0}, {0.22f, 2.2f, 0.22f}), add(cactus, ball, {0, 2.2f, 0}, {0.44f, 0.4f, 0.44f}), add(cactus, can, {0.45f, 1.35f, 0}, {0.13f, 0.9f, 0.13f}), add(cactus, can, {0.25f, 0.95f, 0}, {0.3f, 0.2f, 0.12f}), add(cactus, ball, {0.45f, 1.8f, 0}, {0.26f, 0.3f, 0.26f});
    for (u32 i = 0; i < 9; ++i) add(reeds, cone, {0.5f * sin(static_cast<f32>(i) * 2.4f) * (0.3f + 0.08f * static_cast<f32>(i)), 0.55f, 0.5f * cos(static_cast<f32>(i) * 2.4f) * (0.3f + 0.08f * static_cast<f32>(i))}, {0.035f, 1.1f + 0.1f * static_cast<f32>(i % 4), 0.035f});
    add(bush, ball, {0, 0.35f, 0}, {1.2f, 0.9f, 1.1f}), add(bush, ball, {0.5f, 0.25f, 0.2f}, {0.8f, 0.7f, 0.8f}), add(bush, ball, {-0.35f, 0.25f, 0.4f}, {0.7f, 0.6f, 0.8f});
    m_cactus = scene.addMesh(cactus), m_reeds = scene.addMesh(reeds), m_bush = scene.addMesh(bush);
    WaterSurface sea;
    sea.look.size = 1400.0f, sea.look.resolution = 256, sea.look.scattering = {0.008f, 0.068f, 0.085f, 1};
    sea.depth = 40.0f, sea.sea.length = 20.0f, sea.sea.height = 0.35f;
    m_sea = engine.world().create(LocalTransform{Transform::fromTranslation({0, -0.1f, 0})}, sea);
}

void Land::clear() {
    if (!m_engine) return;
    for (UniquePtr<Chunk>& c : m_chunks) hide(*c);
    for (UniquePtr<Block>& b : m_blocks) {
        for (const Entity e : b->entities) m_engine->world().destroyRecursive(e);
    }
    m_chunks.clear(), m_blocks.clear(), m_asked.clear(), m_open.clear();
    if (!m_sea.isNull()) m_engine->world().destroyRecursive(m_sea), m_sea = {};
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
    if (c->shown) hide(*c);
}
void Land::put(i32 x, i32 y, u32 cell) {
    LandTile* const t = const_cast<LandTile*>(tile(x, y));
    if (!t || t->cell == cell) return;
    t->cell = static_cast<u8>(cell);
    // Its trees and its ground are made again
    if (Chunk* const c = chunk(floorDiv(x, kLandChunk), floorDiv(y, kLandChunk)); c->shown) hide(*c);
    for (u32 i = m_blocks.size(); i-- > 0;) {
        if (m_blocks[i]->x != floorDiv(x, kBlock) || m_blocks[i]->y != floorDiv(y, kBlock)) continue;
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
                wide = t && t->biome == Biome::Ocean;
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
            if (t && t->biome != Biome::Ocean) break;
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
            if (!t || t->biome == Biome::Ocean || t->cell) continue;
            const Vec3 m = middle(x + dx, y + dy);
            const f32 off = length(Vec3{m.x - near.x, 0, m.z - near.z});
            if (off < best) best = off, at = m, found = true;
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
            Collider wall{physics::Shape::makeBox(kWays[k][0] ? Vec3{0.3f, 12.0f, half} : Vec3{half, 12.0f, 0.3f}), {}, {}, false};
            wall.filter.layers = Place::kBarrierLayer;
            c.rims.push(m_engine->world().create(LocalTransform{Transform::fromTranslation({m.x + static_cast<f32>(kWays[k][0]) * half, 4.0f, m.y + static_cast<f32>(kWays[k][1]) * half})}, wall));
        }
    }
}

void Land::hide(Chunk& c) {
    ecs::World& world = m_engine->world();
    const auto drop = [&](Entity& e) {
        if (!e.isNull() && world.alive(e)) world.destroyRecursive(e);
        e = {};
    };
    drop(c.ground), drop(c.water);
    for (Entity& e : c.stays) drop(e);
    for (Entity& e : c.rims) drop(e);
    c.stays.clear(), c.rims.clear();
    if (c.shown && !m_engine->headless()) {
        render::Scene& scene = m_engine->scene();
        scene.meshes().remove(c.mesh);
        if (c.waterMesh != render::kInvalidMesh) scene.meshes().remove(c.waterMesh);
        scene.removeMaterial(c.material), scene.removeTexture(c.texture);
    }
    c.shown = false;
}

render::TextureId Land::picture(Chunk& c) const {
    constexpr u32 kPixels = 192;
    asset::Image image;
    image.width = image.height = kPixels, image.pixels.resize(kPixels * kPixels * 4);
    for (u32 y = 0; y < kPixels; ++y) {
        for (u32 x = 0; x < kPixels; ++x) {
            const f32 u = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(kPixels), v = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(kPixels);
            const u32 i = static_cast<u32>(v * static_cast<f32>(kSamples - 1)) * kSamples + static_cast<u32>(u * static_cast<f32>(kSamples - 1));
            const Vec3 paint = color((static_cast<f32>(c.x) + u) * kChunkSize, (static_cast<f32>(c.y) + v) * kChunkSize, c.steep[i]);
            u8* const to = image.at(x, y);
            const f32 parts[] = {paint.x, paint.y, paint.z};
            for (u32 k = 0; k < 3; ++k) to[k] = static_cast<u8>(255.0f * saturate(parts[k] <= 0.0031308f ? 12.92f * parts[k] : 1.055f * pow(parts[k], 1.0f / 2.4f) - 0.055f));
            to[3] = 255;
        }
    }
    c.snow = m_snow;
    return m_engine->scene().addTexture(image, true);
}

void Land::show(Chunk& c) {
    ecs::World& world = m_engine->world();
    const Vec3 corner{static_cast<f32>(c.x) * kChunkSize, 0, static_cast<f32>(c.y) * kChunkSize};
    c.heights.resize(kSamples * kSamples);
    const auto at = [&](u32 x, u32 z) { return Vec2{corner.x + static_cast<f32>(x) * kStep, corner.z + static_cast<f32>(z) * kStep}; };
    for (u32 z = 0; z < kSamples; ++z) {
        for (u32 x = 0; x < kSamples; ++x) {
            const Vec2 p = at(x, z);
            c.heights[z * kSamples + x] = height(p.x, p.y);
        }
    }
    c.waterMesh = render::kInvalidMesh;
    Collider ground{physics::Shape::makeHeightfield(c.heights.data(), kSamples, kSamples, kStep), {}, {}, false};
    c.ground = world.create(LocalTransform{Transform::fromTranslation(corner)}, ground);

    const i32 x0 = c.x * kLandChunk, y0 = c.y * kLandChunk;
    if (!m_engine->headless()) {
        render::Scene& scene = m_engine->scene();
        geometry::Mesh mesh;
        for (u32 z = 0; z < kSamples; ++z) {
            for (u32 x = 0; x < kSamples; ++x) {
                const f32 h = c.heights[z * kSamples + x];
                const Vec2 p = at(x, z);
                // Beyond the edge from the rule, so that chunks join without a seam
                const auto h2 = [&](i32 a, i32 b) { return a >= 0 && b >= 0 && a < static_cast<i32>(kSamples) && b < static_cast<i32>(kSamples) ? c.heights[static_cast<u32>(b) * kSamples + static_cast<u32>(a)] : height(corner.x + static_cast<f32>(a) * kStep, corner.z + static_cast<f32>(b) * kStep); };
                const i32 sx = static_cast<i32>(x), sz = static_cast<i32>(z);
                const Vec3 normal = normalize(Vec3{h2(sx - 1, sz) - h2(sx + 1, sz), 2.0f * kStep, h2(sx, sz - 1) - h2(sx, sz + 1)});
                mesh.positions.push(Vec3{p.x - corner.x, h, p.y - corner.z}), mesh.normals.push(normal), mesh.uvs.push(Vec2{(static_cast<f32>(x)) / static_cast<f32>(kSamples - 1), static_cast<f32>(z) / static_cast<f32>(kSamples - 1)});
                const Vec3 along = normalize(Vec3{1, 0, 0} - normal * normal.x);
                mesh.tangents.push(Vec4{along.x, along.y, along.z, -1.0f});
            }
        }
        for (u32 z = 0; z + 1 < kSamples; ++z) {
            for (u32 x = 0; x + 1 < kSamples; ++x) {
                const u32 i = z * kSamples + x;
                mesh.indices.pushAll(i, i + kSamples, i + kSamples + 1), mesh.indices.pushAll(i, i + kSamples + 1, i + 1);
            }
        }
        c.steep.resize(kSamples * kSamples);
        for (u32 i = 0; i < kSamples * kSamples; ++i) c.steep[i] = 1.0f - mesh.normals[i].y;
        render::MaterialDesc look;
        look.baseColorTexture = c.texture = picture(c), look.roughness = 0.96f;
        c.material = scene.addMaterial(look), c.mesh = scene.addMesh(mesh);
        world.add(c.ground, MeshRenderer(c.mesh, c.material));

        // Rivers: ribbons between the middles of the tiles, a little below their banks
        geometry::Mesh water;
        for (i32 ty = 0; ty < kLandChunk; ++ty) {
            for (i32 tx = 0; tx < kLandChunk; ++tx) {
                const LandTile& t = c.tiles[ty * kLandChunk + tx];
                if (!t.river || t.biome == Biome::Ocean) continue;
                const Vec2 middle{(static_cast<f32>(x0 + tx) + 0.5f) * kTile, (static_cast<f32>(y0 + ty) + 0.5f) * kTile};
                for (u32 k = 0; k < 8; ++k) {
                    if (!(t.river >> k & 1)) continue;
                    const Vec2 way = Vec2{static_cast<f32>(kWays[k][0]), static_cast<f32>(kWays[k][1])} * (kTile * 0.5f), side = normalize(Vec2{-way.y, way.x}) * 4.6f;
                    constexpr u32 kPieces = 4;
                    const u32 first = water.positions.size();
                    for (u32 i = 0; i <= kPieces; ++i) {
                        const Vec2 p = middle + way * (static_cast<f32>(i) / kPieces * 1.04f - 0.04f);
                        const f32 h = plain(p.x, p.y) - 0.62f;
                        for (u32 s = 0; s < 2; ++s) {
                            const Vec2 q = p + side * (s ? 1.0f : -1.0f) - Vec2{corner.x, corner.z};
                            water.positions.push(Vec3{q.x, h, q.y}), water.normals.push(Vec3{0, 1, 0}), water.uvs.push(q * 0.1f), water.tangents.push(Vec4{1, 0, 0, -1});
                        }
                        if (i > 0) {
                            const u32 b = first + i * 2;
                            water.indices.pushAll(b - 2, b - 1, b), water.indices.pushAll(b - 1, b + 1, b);
                            const Vec3 up = cross(water.positions[b - 1] - water.positions[b - 2], water.positions[b] - water.positions[b - 2]);
                            if (up.y < 0.0f) {
                                const u32 n = water.indices.size();
                                swap(water.indices[n - 5], water.indices[n - 4]), swap(water.indices[n - 2], water.indices[n - 1]);
                            }
                        }
                    }
                }
            }
        }
        if (!water.indices.empty()) {
            c.waterMesh = scene.addMesh(water);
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
                if (!m_engine->headless()) {
                    if (const render::MeshId bridge = m_kit->model(placeCell("site_bridge")); bridge != render::kInvalidMesh) {
                        MeshRenderer shown;
                        shown.mesh = bridge, shown.materials = m_kit->paints();
                        world.add(deck, move(shown));
                    }
                }
                c.stays.push(deck);
            }
            if (t.cell) {
                const f32 h = height(m.x, m.y);
                // Looking to the road that leads there, or to the south
                f32 yaw = 0.0f;
                for (u32 k = 0; k < 8; ++k) yaw = t.road >> k & 1 ? atan2(static_cast<f32>(kWays[k][0]), static_cast<f32>(kWays[k][1])) : yaw;
                const Entity site = world.create(LocalTransform{Transform{{m.x, h, m.y}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}});
                if (const render::MeshId mesh = m_kit->model(t.cell); mesh != render::kInvalidMesh) {
                    MeshRenderer shown;
                    shown.mesh = mesh, shown.materials = m_kit->paints();
                    world.add(site, move(shown));
                }
                const StringView name = placeCellName(t.cell);
                if (name == "site_city" || name == "site_dungeon") {
                    Collider wall{physics::Shape::makeBox({5.5f, 3.0f, 2.2f}), {}, {}, false};
                    c.stays.push(world.create(LocalTransform{Transform{Vec3{m.x, h + 2.5f, m.y} + Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -2.6f}), Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, wall));
                }
                c.stays.push(site);
            }
        }
    }
    c.shown = true;
}

void Land::plant(Block& block) {
    ecs::World& world = m_engine->world();
    for (i32 ty = block.y * kBlock; ty < (block.y + 1) * kBlock; ++ty) {
        for (i32 tx = block.x * kBlock; tx < (block.x + 1) * kBlock; ++tx) {
            const LandTile* const t = tile(tx, ty);
            if (!t || t->biome == Biome::Ocean || t->cell) continue;
            Pcg32 random(luckAt(tx, ty, 9));
            const f32 wanted = natureOf(t->biome).trees;
            const u32 count = static_cast<u32>(wanted + random.nextFloat());
            for (u32 i = 0; i < count + 2; ++i) {
                const f32 x = (static_cast<f32>(tx) + random.nextFloat()) * kTile, z = (static_cast<f32>(ty) + random.nextFloat()) * kTile, yaw = random.nextFloat() * kTwoPi, size = 0.85f + 0.55f * random.nextFloat();
                const u32 luck = random.nextU32();
                if (line(x, z, true) < 5.5f || line(x, z, false) < 4.0f) continue;
                const Vec3 at = on(x, z);
                if (at.y < 0.15f) continue;
                const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
                const auto place = [&](render::MeshId mesh, f32 scale, f32 trunk, f32 low, auto... materials) {
                    const Entity e = world.create(LocalTransform{Transform{at - Vec3{0, low, 0}, turn, Vec3{scale}}});
                    if (!m_engine->headless()) {
                        MeshRenderer shown;
                        shown.mesh = mesh, shown.materials.pushAll(materials...);
                        world.add(e, move(shown));
                    }
                    if (trunk > 0.0f) world.add(e, Collider{physics::Shape::makeCapsule(2.0f, trunk), {}, {}, false});
                    block.entities.push(e);
                };
                if (i < count) {
                    switch (t->biome) {
                    case Biome::Coast: place(m_kit->palm, size, 0.25f, 0.1f, m_kit->bark, m_kit->leaf, m_kit->bark); break;
                    case Biome::Desert: place(m_cactus, size * 1.2f, 0.3f, 0.1f, m_dry); break;
                    case Biome::Mountains: place(m_kit->pine, size, 0.35f, 0.3f, m_kit->bark, m_kit->needles); break;
                    case Biome::Tundra: place(m_kit->pine, size * 0.9f, 0.35f, 0.2f, m_kit->bark, luck % 2 ? m_white : m_kit->needles); break;
                    case Biome::Swamp: place(luck % 3 ? m_reeds : m_kit->oak, luck % 3 ? size * 1.4f : size * 0.8f, luck % 3 ? 0.0f : 0.35f, 0.1f, luck % 3 ? m_dry : m_kit->bark, m_dry); break;
                    default: luck % 4 == 0 ? place(m_kit->pine, size * 1.1f, 0.35f, 0.2f, m_kit->bark, m_kit->needles) : place(m_kit->oak, size * 1.15f, 0.35f, 0.15f, m_kit->bark, m_kit->leaf);
                    }
                } else if (luck % 5 == 0 && t->biome != Biome::Swamp) place(m_boulder, 0.4f + 0.9f * random.nextFloat() * (t->biome == Biome::Mountains ? 2.2f : 1.0f), 0.0f, 0.15f, m_stone, m_stone);
                else if (luck % 5 < 3 && (t->biome == Biome::Grass || t->biome == Biome::Forest || t->biome == Biome::Hills)) place(m_bush, size * 0.8f, 0.0f, 0.05f, m_kit->leaf);
            }
        }
    }
}

void Land::update(Vec3 seen, f32) {
    const i32 cx = below(seen.x / kChunkSize), cy = below(seen.z / kChunkSize);
    // Far behind: gone. What was asked for can be asked for again
    for (u32 i = m_chunks.size(); i-- > 0;) {
        Chunk& c = *m_chunks[i];
        const i32 far = max(abs(c.x - cx), abs(c.y - cy));
        if (far > reach + 1 && c.shown) hide(c);
        if (far > reach + 3) m_chunks[i] = move(m_chunks.back()), m_chunks.pop();
    }
    for (u32 i = m_asked.size(); i-- > 0;) {
        if (max(abs(m_asked[i].x - cx), abs(m_asked[i].y - cy)) > reach + 3) m_asked[i] = m_asked.back(), m_asked.pop();
    }
    m_open.clear();
    Chunk* next = nullptr;
    f32 nearest = 1e9f;
    for (i32 y = cy - reach - 1; y <= cy + reach + 1; ++y) {
        for (i32 x = cx - reach - 1; x <= cx + reach + 1; ++x) {
            Chunk* const c = chunk(x, y);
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
    if (next) show(*next); // one at a time: nobody notices
    else if (!m_engine->headless()) { // it has snowed, or thawed: the nearest first
        for (const UniquePtr<Chunk>& c : m_chunks) {
            const f32 off = length(Vec2{(static_cast<f32>(c->x) + 0.5f) * kChunkSize - seen.x, (static_cast<f32>(c->y) + 0.5f) * kChunkSize - seen.z});
            if (c->shown && abs(c->snow - m_snow) > 0.01f && off < nearest) nearest = off, next = c.get();
        }
        if (next) {
            render::Scene& scene = m_engine->scene();
            render::MaterialDesc look = scene.material(next->material);
            const render::TextureId old = next->texture;
            look.baseColorTexture = next->texture = picture(*next);
            scene.setMaterial(next->material, look), scene.removeTexture(old);
        }
    }

    const f32 size = kTile * static_cast<f32>(kBlock);
    const auto away = [&](i32 x, i32 y) { return length(Vec2{(static_cast<f32>(x) + 0.5f) * size - seen.x, (static_cast<f32>(y) + 0.5f) * size - seen.z}); };
    for (u32 i = m_blocks.size(); i-- > 0;) {
        if (away(m_blocks[i]->x, m_blocks[i]->y) < kNear + 40.0f) continue;
        for (const Entity e : m_blocks[i]->entities) m_engine->world().destroyRecursive(e);
        m_blocks[i] = move(m_blocks.back()), m_blocks.pop();
    }
    const i32 bx = below(seen.x / size), by = below(seen.z / size);
    Spot best{};
    f32 close = kNear + 20.0f;
    for (i32 y = by - 2; y <= by + 2; ++y) {
        for (i32 x = bx - 2; x <= bx + 2; ++x) {
            const f32 off = away(x, y);
            if (off >= close || !ready({(static_cast<f32>(x) + 0.5f) * size, 0, (static_cast<f32>(y) + 0.5f) * size})) continue;
            bool there = false;
            for (const UniquePtr<Block>& b : m_blocks) there |= b->x == x && b->y == y;
            if (!there) best = {x, y}, close = off;
        }
    }
    if (close < kNear + 20.0f) {
        m_blocks.push(makeUnique<Block>());
        m_blocks.back()->x = best.x, m_blocks.back()->y = best.y;
        plant(*m_blocks.back());
    }
    if (!m_sea.isNull()) {
        // It goes along, in steps that its waves do not show
        LocalTransform& sea = *m_engine->world().getMut<LocalTransform>(m_sea);
        sea.value.translation = {floor(seen.x / 64.0f) * 64.0f, -0.1f, floor(seen.z / 64.0f) * 64.0f};
    }
}

} // namespace nt::packs::places
