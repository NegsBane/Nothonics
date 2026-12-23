#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Editor/TerrainWork.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Terrain/TerrainFile.h>

NT_REFLECT_ENUM_BEGIN(nt::terrain::NoiseType)
    NT_REFLECT_ENUM_VALUE(Simplex)
    NT_REFLECT_ENUM_VALUE(Perlin)
    NT_REFLECT_ENUM_VALUE(Ridged)
    NT_REFLECT_ENUM_VALUE(Billow)
    NT_REFLECT_ENUM_VALUE(Cellular)
NT_REFLECT_ENUM_END()

NT_REFLECT_ENUM_BEGIN(nt::terrain::LayerBlend)
    NT_REFLECT_ENUM_VALUE(Add)
    NT_REFLECT_ENUM_VALUE(Subtract)
    NT_REFLECT_ENUM_VALUE(Multiply)
    NT_REFLECT_ENUM_VALUE(Max)
    NT_REFLECT_ENUM_VALUE(Min)
    NT_REFLECT_ENUM_VALUE(Replace)
NT_REFLECT_ENUM_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::NoiseLayer)
    NT_REFLECT_FIELD(type)
    NT_REFLECT_FIELD(blend)
    NT_REFLECT_FIELD(frequency)
    NT_REFLECT_FIELD(amplitude)
    NT_REFLECT_FIELD(octaves)
    NT_REFLECT_FIELD(lacunarity)
    NT_REFLECT_FIELD(gain)
    NT_REFLECT_FIELD(exponent)
    NT_REFLECT_FIELD(offset)
    NT_REFLECT_FIELD(warp)
    NT_REFLECT_FIELD(maskMin)
    NT_REFLECT_FIELD(maskMax)
    NT_REFLECT_FIELD(maskFade)
    NT_REFLECT_FIELD(seed)
    NT_REFLECT_FIELD(enabled)
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::HydraulicErosion)
    NT_REFLECT_FIELD(maxSteps)
    NT_REFLECT_FIELD(inertia)
    NT_REFLECT_FIELD(capacity)
    NT_REFLECT_FIELD(minCapacity)
    NT_REFLECT_FIELD(erosion)
    NT_REFLECT_FIELD(deposition)
    NT_REFLECT_FIELD(evaporation)
    NT_REFLECT_FIELD(gravity)
    NT_REFLECT_FIELD(radius)
    NT_REFLECT_FIELD(seed)
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::ThermalErosion)
    NT_REFLECT_FIELD(iterations)
    NT_REFLECT_FIELD(talusAngle)
    NT_REFLECT_FIELD(rate)
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(nt::editor::TerrainRecipe)
    NT_REFLECT_FIELD(island)
    NT_REFLECT_FIELD(islandSize)
    NT_REFLECT_FIELD(shore)
    NT_REFLECT_FIELD(sea)
    NT_REFLECT_FIELD(rain)
    NT_REFLECT_FIELD(rainfall)
    NT_REFLECT_FIELD(water)
    NT_REFLECT_FIELD(slides)
    NT_REFLECT_FIELD(loose)
NT_REFLECT_STRUCT_END()

namespace nt::editor {

using namespace terrain;

// --- Recipes ---------------------------------------------------------------------------------------------------------------------

static void rainOn(Heightfield& field, const TerrainRecipe& recipe) {
    HydraulicErosion water = recipe.water;
    water.droplets = static_cast<u32>(clamp(recipe.rainfall, 0.0f, 20.0f) * static_cast<f32>(field.columns() * field.rows()));
    erodeHydraulic(field, water);
}

void makeLand(Heightfield& field, const TerrainRecipe& recipe) {
    const u32 columns = field.columns(), rows = field.rows();
    // Each sample depends only on its place: many strips at a time
    constexpr u32 kStrip = 32;
    const auto strips = [&](u32 begin, u32 end) {
        for (u32 s = begin; s < end; ++s) {
            const u32 z = s * kStrip, count = min(kStrip, rows - z);
            Heightfield strip(columns, max(count, 2u), field.spacing(), field.origin() + Vec3{0, 0, static_cast<f32>(z) * field.spacing()});
            generate(strip, recipe.layers.span());
            __builtin_memcpy(field.data() + static_cast<usize>(z) * columns, strip.data(), static_cast<usize>(count) * columns * sizeof(f32));
        }
    };
    const u32 count = (rows + kStrip - 1) / kStrip;
    if (jobs::isInitialized()) jobs::parallelFor(count, 1, strips, jobs::Priority::Low, "Land from noise");
    else strips(0, count);
    if (recipe.island) {
        const Vec2 half = field.extent() * 0.5f;
        const f32 reach = min(half.x, half.y);
        radialFalloff(field, Vec2{field.origin().x, field.origin().z} + half, recipe.islandSize * reach, recipe.shore * reach, recipe.sea);
    }
    if (recipe.rain) rainOn(field, recipe);
    if (recipe.slides) erodeThermal(field, recipe.loose);
    field.markDirty({0, 0, columns, rows});
}

static NoiseLayer noise(NoiseType type, f32 across, f32 height, u64 seed) { // `across`: meters from one hill to the next
    NoiseLayer layer;
    layer.type = type;
    layer.frequency = 1.0f / across;
    layer.amplitude = height;
    layer.seed = seed;
    return layer;
}

Span<const LandPreset> landPresets() {
    static constexpr LandPreset presets[] = {
        {"Flat", [](f32) { return TerrainRecipe{}; }},
        {"Hills", [](f32 size) {
             TerrainRecipe r;
             NoiseLayer hills = noise(NoiseType::Simplex, size * 0.4f, size * 0.1f, 11);
             hills.gain = 0.42f;
             hills.exponent = 1.4f;
             r.layers.push(hills);
             return r;
         }},
        {"Mountains", [](f32 size) {
             TerrainRecipe r;
             NoiseLayer mass = noise(NoiseType::Simplex, size * 0.5f, size * 0.24f, 21);
             mass.exponent = 2.0f;
             NoiseLayer ridges = noise(NoiseType::Ridged, size * 0.3f, size * 0.14f, 22);
             ridges.exponent = 1.6f;
             ridges.warp = size * 0.06f;
             ridges.maskMin = size * 0.05f; // not in the valleys
             ridges.maskFade = size * 0.08f;
             r.layers.push(mass);
             r.layers.push(ridges);
             r.rain = true;
             r.rainfall = 1.5f;
             return r;
         }},
        {"Island", [](f32 size) {
             TerrainRecipe r;
             NoiseLayer hills = noise(NoiseType::Simplex, size * 0.35f, size * 0.09f, 31);
             hills.offset = size * 0.01f;
             NoiseLayer peaks = noise(NoiseType::Ridged, size * 0.4f, size * 0.13f, 32);
             peaks.exponent = 2.2f;
             r.layers.push(hills);
             r.layers.push(peaks);
             r.island = true;
             r.sea = size * -0.02f;
             r.rain = true;
             return r;
         }},
        {"Dunes", [](f32 size) {
             TerrainRecipe r;
             r.layers.push(noise(NoiseType::Simplex, size * 0.6f, size * 0.03f, 41));
             NoiseLayer dunes = noise(NoiseType::Ridged, size * 0.11f, size * 0.025f, 42);
             dunes.octaves = 2;
             dunes.gain = 0.25f;
             dunes.warp = size * 0.03f;
             r.layers.push(dunes);
             r.slides = true;
             r.loose = {30, 0.55f, 0.5f};
             return r;
         }},
        {"Canyons", [](f32 size) {
             TerrainRecipe r;
             NoiseLayer plateau = noise(NoiseType::Simplex, size * 0.5f, size * 0.04f, 51);
             plateau.offset = size * 0.1f;
             plateau.octaves = 4;
             NoiseLayer rivers = noise(NoiseType::Ridged, size * 0.6f, size * 0.12f, 52);
             rivers.blend = LayerBlend::Subtract;
             rivers.octaves = 3;
             rivers.exponent = 5.0f;
             rivers.warp = size * 0.05f;
             r.layers.push(plateau);
             r.layers.push(rivers);
             r.rain = true;
             return r;
         }},
    };
    return presets;
}

// --- Pictures in squares -----------------------------------------------------------------------------------------------------------

TilePlane::TilePlane(const TilePlane& other) : m_columns(other.m_columns), m_rows(other.m_rows), m_size(other.m_size), m_tiles(other.m_tiles) {
    for (Tile* const tile : m_tiles) ++tile->uses;
}
TilePlane::TilePlane(TilePlane&& other) noexcept : m_columns(other.m_columns), m_rows(other.m_rows), m_size(other.m_size), m_tiles(move(other.m_tiles)) {
    other.m_tiles.clear();
    other.m_columns = other.m_rows = other.m_size = 0;
}
TilePlane& TilePlane::operator=(TilePlane other) noexcept {
    m_columns = other.m_columns;
    m_rows = other.m_rows;
    m_size = other.m_size;
    Array<Tile*> before = move(m_tiles);
    m_tiles = move(other.m_tiles);
    other.m_tiles = move(before); // which lets go of them
    return *this;
}
TilePlane::~TilePlane() {
    for (Tile* const tile : m_tiles) {
        if (--tile->uses == 0) deleteObject(heapAllocator(), tile);
    }
}

Rect TilePlane::rectOf(u32 tile) const {
    const u32 across = (m_columns + kTile - 1) / kTile, x = tile % across * kTile, z = tile / across * kTile;
    return {x, z, min(x + kTile, m_columns), min(z + kTile, m_rows)};
}

static bool meet(const Rect& a, const Rect& b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.z0 < b.z1 && b.z0 < a.z1; }

u64 TilePlane::take(const void* data, u32 columns, u32 rows, u32 size, const TilePlane* before, Rect only) {
    TilePlane next;
    next.m_columns = columns;
    next.m_rows = rows;
    next.m_size = size;
    if (before && !before->fits(next)) before = nullptr;
    const u8* const bytes = static_cast<const u8*>(data);
    const u32 count = ((columns + kTile - 1) / kTile) * ((rows + kTile - 1) / kTile);
    next.m_tiles.reserve(count);
    u64 added = 0;
    for (u32 t = 0; t < count; ++t) {
        const Rect r = next.rectOf(t);
        const usize line = static_cast<usize>(r.width()) * size;
        const auto from = [&](u32 z) { return bytes + (static_cast<usize>(z) * columns + r.x0) * size; };
        if (before) {
            Tile* const old = before->m_tiles[t];
            bool same = true;
            if (meet(r, only)) {
                for (u32 z = r.z0; z < r.z1 && same; ++z) same = __builtin_memcmp(from(z), old->bytes.data() + (z - r.z0) * line, line) == 0;
            }
            if (same) {
                ++old->uses;
                next.m_tiles.push(old);
                continue;
            }
        }
        Tile* const tile = newObject<Tile>(heapAllocator());
        tile->bytes.resize(static_cast<u32>(line) * r.depth());
        for (u32 z = r.z0; z < r.z1; ++z) __builtin_memcpy(tile->bytes.data() + (z - r.z0) * line, from(z), line);
        added += tile->bytes.size();
        next.m_tiles.push(tile);
    }
    *this = move(next);
    return added;
}

Rect TilePlane::give(void* data, const TilePlane* there, Rect only) const {
    u8* const bytes = static_cast<u8*>(data);
    if (there && !there->fits(*this)) there = nullptr;
    Rect changed;
    for (u32 t = 0; t < m_tiles.size(); ++t) {
        const Rect r = rectOf(t);
        if (there && there->m_tiles[t] == m_tiles[t] && !meet(r, only)) continue;
        const usize line = static_cast<usize>(r.width()) * m_size;
        for (u32 z = r.z0; z < r.z1; ++z) __builtin_memcpy(bytes + (static_cast<usize>(z) * m_columns + r.x0) * m_size, m_tiles[t]->bytes.data() + (z - r.z0) * line, line);
        changed.merge(r);
    }
    return changed;
}

bool TilePlane::same(const TilePlane& other) const {
    if (!fits(other) || m_tiles.size() != other.m_tiles.size()) return false;
    for (u32 t = 0; t < m_tiles.size(); ++t) {
        if (m_tiles[t] != other.m_tiles[t]) return false;
    }
    return true;
}

// --- Steps --------------------------------------------------------------------------------------------------------------------------

TerrainPlant TerrainWork::settingsOf(const TerrainPlant& plant) {
    TerrainPlant p;
    p.name = plant.name;
    p.model = plant.model;
    p.collider = plant.collider;
    p.rule = plant.rule;
    p.distance = plant.distance;
    p.castShadows = plant.castShadows;
    p.grass = plant.grass;
    return p;
}

static void copySettings(const TerrainData& from, TerrainData& to) {
    to.lowest = from.lowest;
    to.highest = from.highest;
    to.painted = from.painted;
    to.layers = from.layers;
    to.paths = from.paths;
    to.plants.resize(from.plants.size());
    for (u32 i = 0; i < from.plants.size(); ++i) {
        Array<u8> growth = move(to.plants[i].growth);
        to.plants[i] = TerrainWork::settingsOf(from.plants[i]);
        to.plants[i].growth = move(growth);
    }
}

void TerrainWork::takePlanes(TerrainState& state, const TerrainState* before) {
    const Heightfield& field = m_base.field;
    const u32 columns = field.columns(), rows = field.rows();
    state.columns = columns;
    state.rows = rows;
    state.spacing = field.spacing();
    state.origin = field.origin();
    state.added = state.heights.take(field.heights().data(), columns, rows, sizeof(f32), before ? &before->heights : nullptr, m_heightsTouched);
    if (field.hasHoles()) state.added += state.holes.take(field.holes().data(), columns - 1, rows - 1, 1, before && !before->holes.empty() ? &before->holes : nullptr, m_holesTouched);
    if (m_base.painted) state.added += state.weights.take(m_base.splat.data().data(), columns, rows, m_base.splat.layers(), before && !before->weights.empty() ? &before->weights : nullptr, m_weightsTouched);
    state.growth.resize(m_base.plants.size());
    for (u32 i = 0; i < m_base.plants.size(); ++i) {
        const TilePlane* const old = before && i < before->growth.size() && !before->growth[i].empty() ? &before->growth[i] : nullptr;
        if (!m_base.plants[i].growth.empty()) state.added += state.growth[i].take(m_base.plants[i].growth.data(), columns, rows, 1, old, m_growthTouched);
    }
    m_heightsTouched = m_holesTouched = m_weightsTouched = m_growthTouched = {};
}

void TerrainWork::commit(StringView label, u64 merge) {
    TerrainState next;
    copySettings(m_base, next.look);
    for (TerrainPlant& plant : next.look.plants) plant.growth.clear();
    next.recipe = m_recipe;
    takePlanes(next, &m_history.now());
    m_history.push(move(next), label, merge);
}

// The base as in the present step; `from` is that which it comes from, except for what was touched since
void TerrainWork::restore(const TerrainState* from) {
    const TerrainState& now = m_history.now();
    const u32 columns = now.columns, rows = now.rows, samples = columns * rows;
    Heightfield& field = m_base.field;
    const bool sized = field.columns() == columns && field.rows() == rows;
    if (!sized || field.spacing() != now.spacing || length(field.origin() - now.origin) > 0.0f) {
        field.resize(columns, rows, now.spacing, now.origin);
        from = nullptr;
    }
    now.heights.give(field.data(), from ? &from->heights : nullptr, m_heightsTouched);
    Array<u8> holes;
    holes.resize((columns - 1) * (rows - 1));
    for (u8& h : holes) h = 0;
    now.holes.give(holes.data(), nullptr);
    if (field.hasHoles() || !now.holes.empty()) {
        for (u32 i = 0; i < holes.size(); ++i) field.setHole(i % (columns - 1), i / (columns - 1), holes[i] != 0);
    }
    const bool painted = m_base.painted;
    copySettings(now.look, m_base);
    m_recipe = now.recipe;
    if (!m_base.painted) {
        m_base.splat = {};
    } else {
        const u32 layers = max(m_base.layers.size(), 1u);
        const bool there = painted && from && from->look.painted && m_base.splat.columns() == columns && m_base.splat.rows() == rows && m_base.splat.layers() == layers;
        if (!there) m_base.splat.resize(columns, rows, layers);
        now.weights.give(m_base.splat.bytes().data(), there ? &from->weights : nullptr, m_weightsTouched);
    }
    for (u32 i = 0; i < m_base.plants.size(); ++i) {
        Array<u8>& growth = m_base.plants[i].growth;
        if (i >= now.growth.size() || now.growth[i].empty()) {
            growth.clear();
            continue;
        }
        const bool there = growth.size() == samples && from && i < from->growth.size() && !from->growth[i].empty();
        growth.resize(samples);
        now.growth[i].give(growth.data(), there ? &from->growth[i] : nullptr, m_growthTouched);
    }
    m_heightsTouched = m_holesTouched = m_weightsTouched = m_growthTouched = {};
    if (sized) lay(all());
    else startOver();
    ++m_lookVersion;
}

void TerrainWork::undo() {
    cancelStroke();
    if (working() && !m_wears) { // what is not there yet is taken back first
        dropJob();
        return;
    }
    if (!m_history.canUndo()) return;
    dropJob();
    const TerrainState from = m_history.now();
    m_history.undo();
    restore(&from);
}

void TerrainWork::redo() {
    cancelStroke();
    if (!m_history.canRedo()) return;
    dropJob();
    const TerrainState from = m_history.now();
    m_history.redo();
    restore(&from);
}

// --- What the game gets ---------------------------------------------------------------------------------------------------------------

template <typename T>
static void copyRows(const T* from, T* to, u32 columns, u32 each, Rect r) {
    for (u32 z = r.z0; z < r.z1; ++z) {
        const usize at = (static_cast<usize>(z) * columns + r.x0) * each;
        __builtin_memcpy(to + at, from + at, static_cast<usize>(r.width()) * each * sizeof(T));
    }
}

void TerrainWork::lay(Rect changed, u32 what) {
    TerrainData& out = ground.land;
    const u32 columns = m_base.field.columns(), rows = m_base.field.rows();
    const f32 lowest = out.lowest, highest = out.highest;
    copySettings(m_base, out);
    ++m_detailVersion;
    for (u32 i = 0; i < out.plants.size(); ++i) {
        const Array<u8>& from = m_base.plants[i].growth;
        Array<u8>& to = out.plants[i].growth;
        if (from.size() != to.size()) to = from;
        else if (!from.empty() && !changed.empty()) copyRows(from.data(), to.data(), columns, 1, changed);
    }
    if (out.splat.columns() != columns || out.splat.rows() != rows || out.splat.layers() != m_base.layers.size()) {
        if (!m_base.layers.empty()) out.splat.resize(columns, rows, m_base.layers.size());
        changed = all();
        what |= kHeights;
    }
    // Where paths are, they are laid again on the ground as it was sculpted. Elsewhere, brushes need nothing but the copy.
    Array<Rect> parts;
    if (what & (kHeights | kWeights)) parts.push(changed);
    bool paths = what & kPaths;
    const Rect near{changed.x0 > 2 ? changed.x0 - 3 : 0, changed.z0 > 2 ? changed.z0 - 3 : 0, changed.x1 + 3, changed.z1 + 3};
    for (const Rect& tile : m_laid) paths = paths || (!parts.empty() && meet(tile, near));
    if (paths) {
        for (const Rect& tile : m_laid) parts.push(tile);
    }
    Array<Rect> tiles;
    tilesOf(m_base.field, parts.span(), tiles);
    for (const Rect& tile : tiles) {
        copyRows(m_base.field.heights().data(), out.field.data(), columns, 1, tile);
        if (m_base.painted) copyRows(m_base.splat.data().data(), out.splat.bytes().data(), columns, m_base.splat.layers(), tile);
        out.field.markDirty(tile);
        if (!m_base.field.hasHoles() && !out.field.hasHoles()) continue;
        for (u32 z = tile.z0; z < min(tile.z1, rows - 1); ++z) {
            for (u32 x = tile.x0; x < min(tile.x1, columns - 1); ++x) {
                if (m_base.field.hole(x, z) != out.field.hole(x, z)) out.field.setHole(x, z, m_base.field.hole(x, z));
            }
        }
    }
    if (paths) {
        if (tiles.empty()) tiles.push({0, 0, 1, 1}); // nothing else has to be made again
        out.field.markDirty(layPaths(out, tiles.span()));
        pathTiles(out, m_laid);
        if (what & kPaths) markPaths(out);
    } else if (!m_base.painted && !m_base.layers.empty() && !parts.empty()) {
        computeAutoMaterial(out.field, out.layers.span(), out.splat, {near.x0, near.z0, min(near.x1, columns), min(near.z1, rows)});
    }
    if (!tiles.empty()) m_weightsNew = true;
    for (const Rect& tile : m_laid) { // rivers can be below all else
        const Vec2 range = out.field.range(tile);
        if (range.x < out.lowest) out.lowest = floor(range.x);
        if (range.y > out.highest) out.highest = ceil(range.y);
    }
    if (out.lowest != lowest || out.highest != highest) ++m_lookVersion;
}

void TerrainWork::startOver() {
    ground.land = {};
    ground.land.field = m_base.field;
    m_laid.clear();
    lay(all());
    ++m_lookVersion;
}

void TerrainWork::widen() {
    const Vec2 range = m_base.field.range();
    if (range.x < m_base.lowest) m_base.lowest = floor(range.x);
    if (range.y > m_base.highest) m_base.highest = ceil(range.y);
}

bool TerrainWork::raycast(const Ray& ray, Vec3& hit) const {
    f32 t = 0.0f;
    Vec3 normal;
    const Vec2 heights{ground.land.lowest, ground.land.highest};
    if (!ground.land.field.raycast(ray.origin, ray.direction, 1e6f, t, normal, &heights)) return false;
    hit = ray.origin + ray.direction * t;
    return true;
}

// --- Files ----------------------------------------------------------------------------------------------------------------------------

String TerrainWork::assetOf(StringView reference) const {
    if (reference.startsWith("@")) return String(reference.substr(1));
    return platform::pathJoin(platform::pathParent(m_path), reference);
}

bool TerrainWork::read(Span<const u8> file, StringView path, StringView folder, String* error) {
    JsonDocument text;
    if (!isAssetText(file)) {
        if (error) *error = "This terrain is cooked: open the text that it was made from";
        return false;
    }
    if (!parseAssetText(file, text, error)) return false;
    const String before = move(m_path);
    m_path = path;
    m_folder = folder;
    TerrainData land;
    const auto load = [&](StringView reference, Array<u8>& data) { return platform::readFile(platform::pathJoin(m_folder, assetOf(reference)).cStr(), data) == platform::FileError::None; };
    if (!readTerrainText(text.root(), load, land, error)) {
        m_path = before;
        return false;
    }
    TerrainRecipe recipe;
    if (const JsonValue* const made = text.root().find("recipe")) {
        readJson(*made, recipe);
        for (const JsonValue& layer : (*made)["layers"].items()) readJson(layer, recipe.layers.emplace());
    }
    cancelStroke();
    dropJob();
    m_base = move(land);
    m_recipe = move(recipe);
    TerrainState state;
    copySettings(m_base, state.look);
    for (TerrainPlant& plant : state.look.plants) plant.growth.clear();
    state.recipe = m_recipe;
    takePlanes(state, nullptr);
    m_files = {};
    m_files.heights = text.root()["heights"].asString();
    m_files.weights = text.root()["weights"].asString();
    m_files.holes = text.root()["holes"].asString();
    m_files.heightsIn = state.heights;
    m_files.weightsIn = state.weights;
    m_files.holesIn = state.holes;
    m_files.growthIn = state.growth;
    for (u32 i = 0; i < m_base.plants.size(); ++i) m_files.growth.push(String(text.root()["plants"][i]["growth"].asString()));
    m_files.lowest = m_base.lowest;
    m_files.highest = m_base.highest;
    m_history.reset(move(state));
    startOver();
    return true;
}

bool TerrainWork::isFlat() const {
    if (m_base.field.columns() != m_base.field.rows()) return false;
    const f32 level = clamp(0.0f, m_base.lowest, m_base.highest);
    for (const f32 h : m_base.field.heights()) {
        if (h != level) return false;
    }
    return true;
}

String TerrainWork::nameOf(StringView kind, StringView ending) const {
    const StringView folder = platform::pathParent(m_path);
    String name("@");
    if (!folder.empty()) {
        name += folder;
        name += "/";
    }
    name += "_";
    const StringView file = platform::pathFileName(m_path);
    name += file.removeSuffix(platform::pathExtension(file).size());
    name += kind;
    name += ending;
    return name;
}

// Which files are needed. Those that hold what is there stay; `write` makes the others.
void TerrainWork::nameFiles(Files& files, bool write, bool& ok) const {
    const TerrainState& now = m_history.now();
    const auto keep = [&](String& name, TilePlane& in, const TilePlane& plane, StringView kind, StringView ending, auto&& encode) {
        if (plane.empty()) {
            name.clear();
            in = {};
            return;
        }
        if (!name.empty() && plane.same(in)) return;
        name = nameOf(kind, ending);
        in = plane;
        if (!write) return;
        Array<u8> file;
        encode(file);
        const String path = platform::pathJoin(m_folder, assetOf(name));
        platform::createDirectory(String(platform::pathParent(path)).cStr());
        ok &= platform::writeFileAtomic(path.cStr(), file.data(), file.size()) == platform::FileError::None;
    };
    const u32 columns = m_base.field.columns(), rows = m_base.field.rows();
    const auto gray = [](Span<const u8> values, u32 width, u32 height, bool full, Array<u8>& file) {
        asset::Image image;
        image.width = width;
        image.height = height;
        image.channels = 1;
        image.pixels.resize(width * height);
        for (u32 i = 0; i < image.pixels.size(); ++i) image.pixels[i] = full && values[i] ? 255 : values[i];
        asset::encodePng(image, file);
    };
    // Pictures of heights are for a range; .r32 files have meters.
    if (!files.heights.view().endsWith(".r32") && (files.lowest != m_base.lowest || files.highest != m_base.highest)) files.heights.clear();
    if (isFlat()) {
        files.heights.clear();
        files.heightsIn = {};
    } else {
        keep(files.heights, files.heightsIn, now.heights, "", ".r32", [&](Array<u8>& file) { exportHeightmap(m_base.field, HeightmapFormat::Raw32, {}, file); });
    }
    files.lowest = m_base.lowest;
    files.highest = m_base.highest;
    keep(files.weights, files.weightsIn, now.weights, "Layers", ".png", [&](Array<u8>& file) {
        const u32 layers = m_base.splat.layers();
        asset::Image image;
        image.width = columns;
        image.height = rows;
        image.channels = layers > 3 ? 4 : 3;
        image.pixels.resize(columns * rows * image.channels);
        for (u32 i = 0; i < columns * rows; ++i) {
            for (u32 c = 0; c < image.channels; ++c) image.pixels[i * image.channels + c] = c < layers ? m_base.splat.data()[i * layers + c] : u8{0};
        }
        asset::encodePng(image, file);
    });
    keep(files.holes, files.holesIn, now.holes, "Holes", ".png", [&](Array<u8>& file) { gray(m_base.field.holes(), columns - 1, rows - 1, true, file); });
    files.growth.resize(m_base.plants.size());
    files.growthIn.resize(m_base.plants.size());
    for (u32 i = 0; i < m_base.plants.size(); ++i) {
        const String kind = String::format("Growth%u", i);
        keep(files.growth[i], files.growthIn[i], now.growth[i], kind, ".png", [&](Array<u8>& file) { gray(m_base.plants[i].growth.span(), columns, rows, false, file); });
    }
}

bool TerrainWork::writeOthers(String* error) {
    finish();
    endStroke();
    bool ok = true;
    Files files = m_files;
    nameFiles(files, true, ok);
    if (ok) m_files = move(files);
    else if (error) *error = "The files beside the terrain cannot be written";
    return ok;
}

void TerrainWork::write(Array<u8>& file) const {
    Files files = m_files;
    bool ok = true;
    nameFiles(files, false, ok);
    String text;
    JsonWriter writer(text, true);
    writer.beginObject();
    writeTerrainText(writer, m_base, {files.heights.view(), files.weights.view(), files.holes.view(), files.growth.span()});
    if (!m_recipe.empty()) {
        writer.key("recipe").beginObject();
        writeJsonMembers(writer, m_recipe);
        if (!m_recipe.layers.empty()) {
            writer.key("layers").beginArray();
            for (const NoiseLayer& layer : m_recipe.layers) writeJsonChanges(writer, layer);
            writer.endArray();
        }
        writer.endObject();
    }
    writer.endObject();
    text += "\n";
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.cStr(), text.size());
}

// --- The land as a whole ------------------------------------------------------------------------------------------------------------------

void TerrainWork::changeSize(u32 samples, f32 size, bool stretch) {
    const Heightfield old = m_base.field;
    const Vec2 extent = old.extent();
    const u32 columns = old.columns(), rows = old.rows();
    // What was sculpted, as the difference to what the recipe makes, goes on top of what it makes in the new size.
    Array<f32> sculpted;
    sculpted.resize(columns * rows);
    __builtin_memcpy(sculpted.data(), old.heights().data(), static_cast<usize>(columns) * rows * sizeof(f32));
    const Vec3 origin = old.origin() + Vec3{(extent.x - size) * 0.5f, 0.0f, (extent.y - size) * 0.5f};
    Heightfield next(samples, samples, size / static_cast<f32>(samples - 1), origin);
    if (!m_recipe.empty()) {
        Heightfield made(columns, rows, old.spacing(), old.origin());
        makeLand(made, m_recipe);
        for (u32 i = 0; i < sculpted.size(); ++i) sculpted[i] -= made.heights()[i];
        if (stretch) {
            const f32 by = size / extent.x;
            for (NoiseLayer& layer : m_recipe.layers) {
                layer.frequency /= by;
                layer.warp *= by;
            }
        }
        makeLand(next, m_recipe);
    }
    const f32 step = next.spacing();
    // Where a new sample was before
    const auto placeOf = [&](f32 x, f32 z) {
        if (stretch) return Vec2{x * static_cast<f32>(columns - 1), z * static_cast<f32>(rows - 1)} / static_cast<f32>(samples - 1);
        return Vec2{x * step - (size - extent.x) * 0.5f, z * step - (size - extent.y) * 0.5f} / old.spacing();
    };
    const Vec2 last{static_cast<f32>(columns - 1), static_cast<f32>(rows - 1)};
    Array<u32> nearest;
    nearest.resize(samples * samples);
    for (u32 z = 0; z < samples; ++z) {
        for (u32 x = 0; x < samples; ++x) {
            const Vec2 g = clamp(placeOf(static_cast<f32>(x), static_cast<f32>(z)), Vec2{0, 0}, last);
            const u32 cx = min(static_cast<u32>(g.x), columns - 2), cz = min(static_cast<u32>(g.y), rows - 2);
            const f32 fx = g.x - static_cast<f32>(cx), fz = g.y - static_cast<f32>(cz);
            const f32* const at = sculpted.data() + cz * columns + cx;
            next.data()[z * samples + x] += lerp(lerp(at[0], at[1], fx), lerp(at[columns], at[columns + 1], fx), fz);
            nearest[z * samples + x] = (cz + (fz > 0.5f ? 1u : 0u)) * columns + cx + (fx > 0.5f ? 1u : 0u);
        }
    }
    for (u32 z = 0; z < samples - 1 && old.hasHoles(); ++z) {
        for (u32 x = 0; x < samples - 1; ++x) {
            const Vec2 g = placeOf(static_cast<f32>(x) + 0.5f, static_cast<f32>(z) + 0.5f);
            if (g.x >= 0.0f && g.y >= 0.0f && g.x < last.x && g.y < last.y && old.hole(static_cast<u32>(g.x), static_cast<u32>(g.y))) next.setHole(x, z, true);
        }
    }
    if (m_base.painted) {
        const u32 layers = m_base.splat.layers();
        const SplatMap before = move(m_base.splat);
        m_base.splat = SplatMap(samples, samples, layers);
        for (u32 i = 0; i < nearest.size(); ++i) __builtin_memcpy(m_base.splat.bytes().data() + static_cast<usize>(i) * layers, before.data().data() + static_cast<usize>(nearest[i]) * layers, layers);
    }
    for (TerrainPlant& plant : m_base.plants) {
        if (plant.growth.empty()) continue;
        const Array<u8> before = move(plant.growth);
        plant.growth = {};
        plant.growth.resize(nearest.size());
        for (u32 i = 0; i < nearest.size(); ++i) plant.growth[i] = before[nearest[i]];
    }
    for (TerrainPath& path : m_base.paths) {
        for (Vec3& p : path.points) {
            p = stretch ? Vec3{p.x * size / extent.x, p.y, p.z * size / extent.y} : p + Vec3{(size - extent.x) * 0.5f, 0.0f, (size - extent.y) * 0.5f};
        }
    }
    m_base.field = move(next);
    widen();
    m_heightsTouched = m_holesTouched = m_weightsTouched = m_growthTouched = all();
}

void TerrainWork::resize(u32 samples, f32 size, bool stretch) {
    finish();
    endStroke();
    changeSize(clamp(samples, kSmallest, kLargest), clamp(size, 1.0f, 100000.0f), stretch);
    commit("Size of the land");
    startOver();
}

void TerrainWork::setHeights(f32 lowest, f32 highest) {
    endStroke();
    if (!(highest > lowest)) return;
    m_base.lowest = lowest;
    m_base.highest = highest;
    f32* const heights = m_base.field.data();
    for (u32 i = 0; i < m_base.field.heights().size(); ++i) heights[i] = clamp(heights[i], lowest, highest);
    m_heightsTouched = all();
    commit("Lowest and highest", 0x5465720000000001ull);
    lay(all());
    ++m_lookVersion;
}

bool TerrainWork::importHeights(Span<const u8> file, StringView name, f32 lowest, f32 highest, String* error) {
    const HeightmapFormat format = name.endsWith(".r16") ? HeightmapFormat::Raw16 : name.endsWith(".r32") ? HeightmapFormat::Raw32 : name.endsWith(".pgm") ? HeightmapFormat::Pgm : HeightmapFormat::Png;
    Heightfield picture;
    if (!importHeightmap(file, format, {lowest, highest}, 1.0f, picture, error)) return false;
    finish();
    endStroke();
    const u32 wanted = max(picture.columns(), picture.rows());
    u32 samples = kSmallest;
    for (u32 s = kSmallest; s <= kLargest; s = (s - 1) * 2 + 1) {
        if (abs(static_cast<i32>(s) - static_cast<i32>(wanted)) < abs(static_cast<i32>(samples) - static_cast<i32>(wanted))) samples = s;
    }
    if (picture.columns() != samples || picture.rows() != samples) picture = picture.resampled(samples, samples);
    m_recipe = {}; // it does not come from there
    const bool sized = m_base.field.columns() == samples && m_base.field.rows() == samples;
    if (!sized) changeSize(samples, size(), false);
    __builtin_memcpy(m_base.field.data(), picture.heights().data(), static_cast<usize>(samples) * samples * sizeof(f32));
    m_base.lowest = lowest;
    m_base.highest = highest;
    widen();
    m_heightsTouched = all();
    commit(String::format("Heights from %.*s", static_cast<int>(name.size()), name.data()));
    startOver();
    return true;
}

bool TerrainWork::exportHeights(HeightmapFormat format, bool withPaths, Array<u8>& file) const {
    const TerrainData& from = withPaths ? ground.land : m_base;
    return exportHeightmap(from.field, format, {from.lowest, from.highest}, file);
}

// --- In the background ------------------------------------------------------------------------------------------------------------------------

struct TerrainWork::Job {
    jobs::Counter done;
    bool wear = false, keep = true, dropped = false;
    TerrainRecipe from, to;
    Heightfield field;  // when it began
    Array<f32> change;  // of each height
    static void run(void* data) {
        Job& job = *static_cast<Job*>(data);
        const u32 count = job.field.columns() * job.field.rows();
        job.change.resize(count);
        Heightfield before(job.field.columns(), job.field.rows(), job.field.spacing(), job.field.origin());
        if (job.wear || !job.keep) __builtin_memcpy(before.data(), job.field.data(), static_cast<usize>(count) * sizeof(f32));
        else if (!job.from.empty()) makeLand(before, job.from);
        if (job.wear) {
            if (job.to.rain) rainOn(job.field, job.to);
            if (job.to.slides) erodeThermal(job.field, job.to.loose);
        } else {
            makeLand(job.field, job.to);
        }
        for (u32 i = 0; i < count; ++i) job.change[i] = job.field.heights()[i] - before.heights()[i];
    }
};

TerrainWork::~TerrainWork() {
    if (!m_job) return;
    jobs::waitForCounter(m_job->done);
    deleteObject(heapAllocator(), m_job);
}

bool TerrainWork::working() const { return m_waits || (m_job && !m_job->dropped); }

void TerrainWork::startJob() {
    m_waits = false;
    m_job = newObject<Job>(heapAllocator());
    m_job->wear = m_wears;
    m_job->keep = m_keep;
    m_job->from = m_recipe;
    m_job->to = m_wanted;
    m_job->field = m_base.field;
    if (jobs::isInitialized()) jobs::submit({&Job::run, m_job, "Make land", jobs::Priority::Low}, &m_job->done);
    else Job::run(m_job);
}

void TerrainWork::dropJob() {
    m_waits = false;
    if (m_job) m_job->dropped = true;
}

void TerrainWork::make(const TerrainRecipe& recipe, bool keep) {
    if (working() && m_wears) finish();
    m_wears = false;
    m_wanted = recipe;
    m_keep = keep;
    if (m_job) m_waits = true;
    else startJob();
}

void TerrainWork::wear(const TerrainRecipe& how) {
    finish();
    m_wears = true;
    m_wanted = how;
    if (m_job) m_waits = true;
    else startJob();
}

void TerrainWork::update() {
    // All weights go to the GPU at once: not in each frame while a brush is on its way
    if (m_weightsNew && (!m_stroking || ++m_frames % 4 == 0)) {
        m_weightsNew = false;
        ground.land.splat.changed();
    }
    if (!m_job || m_stroking || m_job->done.value() > 0) return;
    Job* const job = m_job;
    m_job = nullptr;
    if (!job->dropped) {
        f32* const heights = m_base.field.data();
        for (u32 i = 0; i < job->change.size(); ++i) heights[i] += job->change[i];
        if (!job->wear) m_recipe = job->to;
        widen();
        m_heightsTouched = all();
        commit(job->wear ? "Wear down" : "Shape of the land", job->wear ? 0 : 0x5465720000000002ull);
        lay(all());
        ++m_lookVersion;
    }
    deleteObject(heapAllocator(), job);
    if (m_waits) startJob();
}

void TerrainWork::finish() {
    endStroke();
    while (m_job) {
        jobs::waitForCounter(m_job->done);
        update();
    }
}

// --- Layers, plants and paths -----------------------------------------------------------------------------------------------------------------------

void TerrainWork::addLayer(MaterialLayer layer) {
    endStroke();
    if (m_base.layers.size() >= kMostLayers) return;
    m_base.layers.push(move(layer));
    if (m_base.painted) {
        const u32 layers = m_base.layers.size(), old = layers - 1;
        const SplatMap before = move(m_base.splat);
        m_base.splat = SplatMap(m_base.field.columns(), m_base.field.rows(), layers);
        for (u32 i = 0; i < before.columns() * before.rows(); ++i) {
            for (u32 l = 0; l < layers; ++l) m_base.splat.bytes()[i * layers + l] = l < old ? before.data()[i * old + l] : u8{0};
        }
        m_weightsTouched = all();
    }
    commit("New layer");
    lay(all());
    ++m_lookVersion;
}

void TerrainWork::setLayer(u32 index, const MaterialLayer& layer, u64 merge) {
    endStroke();
    m_base.layers[index] = layer;
    commit("Layer", merge);
    if (m_base.painted) lay({}, 0);
    else lay(all(), kHeights);
    ++m_lookVersion;
}

void TerrainWork::removeLayer(u32 index) {
    endStroke();
    m_base.layers.removeAt(index);
    if (m_base.layers.empty()) m_base.painted = false;
    if (m_base.painted) {
        const u32 layers = m_base.layers.size(), old = layers + 1;
        const SplatMap before = move(m_base.splat);
        const u32 columns = m_base.field.columns();
        m_base.splat = SplatMap(columns, m_base.field.rows(), layers);
        f32 weights[SplatMap::kMaxLayers];
        for (u32 i = 0; i < before.columns() * before.rows(); ++i) {
            for (u32 l = 0; l < layers; ++l) weights[l] = static_cast<f32>(before.data()[i * old + l + (l >= index ? 1 : 0)]);
            m_base.splat.setWeights(i % columns, i / columns, {weights, layers});
        }
        m_weightsTouched = all();
    } else {
        m_base.splat = {};
    }
    const auto follow = [&](i32& layer) {
        if (layer == static_cast<i32>(index)) layer = -1;
        else if (layer > static_cast<i32>(index)) --layer;
    };
    for (TerrainPlant& plant : m_base.plants) follow(plant.rule.layer);
    for (TerrainPath& path : m_base.paths) follow(path.layer);
    commit("Remove layer");
    lay(all());
    ++m_lookVersion;
}

void TerrainWork::paintByRules() {
    endStroke();
    if (!m_base.painted) return;
    m_base.painted = false;
    m_base.splat = {};
    commit("Layers by their rules");
    lay(all());
}

void TerrainWork::addPlant(TerrainPlant plant) {
    endStroke();
    if (m_base.plants.size() >= TerrainData::kMaxPlants) return;
    plant.growth.clear();
    m_base.plants.push(move(plant));
    commit("New plant");
    lay({}, kGrowth);
}

void TerrainWork::setPlant(u32 index, const TerrainPlant& plant, u64 merge) {
    endStroke();
    Array<u8> growth = move(m_base.plants[index].growth);
    m_base.plants[index] = settingsOf(plant);
    m_base.plants[index].growth = move(growth);
    commit("Plant", merge);
    lay({}, kGrowth);
}

void TerrainWork::removePlant(u32 index) {
    endStroke();
    m_base.plants.removeAt(index);
    m_growthTouched = all();
    commit("Remove plant");
    lay(all(), kGrowth);
}

void TerrainWork::growEverywhere(u32 plant) {
    endStroke();
    if (m_base.plants[plant].growth.empty()) return;
    m_base.plants[plant].growth.clear();
    commit("Grow everywhere");
    lay({}, kGrowth);
}

void TerrainWork::growNowhere(u32 plant) {
    endStroke();
    Array<u8>& growth = m_base.plants[plant].growth;
    growth.resize(m_base.field.columns() * m_base.field.rows());
    for (u8& g : growth) g = 0;
    m_growthTouched = all();
    commit("Grow nowhere");
    lay(all(), kGrowth);
}

void TerrainWork::addPath(TerrainPath path) {
    endStroke();
    if (m_base.paths.size() >= TerrainData::kMaxPaths) return;
    m_base.paths.push(move(path));
    commit("New path");
    lay({}, kPaths);
}

void TerrainWork::setPath(u32 index, const TerrainPath& path, StringView label, u64 merge) {
    endStroke();
    m_base.paths[index] = path;
    commit(label, merge);
    lay({}, kPaths);
}

void TerrainWork::removePath(u32 index) {
    endStroke();
    m_base.paths.removeAt(index);
    commit("Remove path");
    lay({}, kPaths);
}

// --- Brushes ------------------------------------------------------------------------------------------------------------------------------------------

void TerrainWork::setStampPicture(Array<f32> values, u32 width, u32 height) {
    m_picture = move(values);
    m_pictureWidth = width;
    m_pictureHeight = height;
}

bool TerrainWork::beginStroke(const TerrainBrush& brush, Vec2 at, bool other) {
    endStroke();
    message.clear();
    if (brush.tool == TerrainTool::Paint) {
        if (brush.layer >= m_base.layers.size()) return message = "There is no layer to paint yet", false;
        if (m_base.layers.size() > kMostLayers) return message = "Only terrain with up to 4 layers can be painted", false;
        if (!m_base.painted) { // from what the rules have made
            m_base.painted = true;
            m_base.splat = {};
            computeAutoMaterial(m_base.field, m_base.layers.span(), m_base.splat);
            m_weightsTouched = all();
        }
    }
    if (brush.tool == TerrainTool::Grow) {
        if (brush.plant >= m_base.plants.size()) return message = "There is no plant to paint yet", false;
        Array<u8>& growth = m_base.plants[brush.plant].growth;
        if (growth.empty()) {
            if (!other) return message = "It grows everywhere already: press \"Nowhere\" first to paint where, or take it away with Ctrl", false;
            growth.resize(m_base.field.columns() * m_base.field.rows());
            for (u8& g : growth) g = 255;
            m_growthTouched = all();
        }
    }
    if (brush.tool == TerrainTool::Stamp && brush.stamp == StampShape::Picture && m_picture.empty()) return message = "Choose a picture for the stamp first", false;
    m_brush = brush;
    m_brush.radius = max(brush.radius, m_base.field.spacing());
    m_other = other;
    m_stroking = true;
    m_at = at;
    m_owed = 0.0f;
    if (brush.tool == TerrainTool::Flatten && brush.flattenHere) m_brush.flattenTo = m_base.field.sample(at.x, at.y);
    if (brush.tool == TerrainTool::Stamp) stampAt(at);
    else dab(at, 1.0f / 30.0f); // a click is something too
    return true;
}

void TerrainWork::stroke(Vec2 to, f32 seconds) {
    if (!m_stroking) return;
    const f32 way = length(to - m_at), apart = m_brush.radius * 0.2f;
    if (m_brush.tool == TerrainTool::Stamp) {
        if (way > 0.0f) stampAt(to);
        m_at = to;
        return;
    }
    if (m_brush.tool == TerrainTool::Paint || m_brush.tool == TerrainTool::Grow) { // bytes do not feel small changes
        m_owed += seconds;
        if (m_owed < 0.04f && way < apart) return;
        seconds = m_owed;
        m_owed = 0.0f;
    }
    const u32 steps = static_cast<u32>(clamp(ceil(way / apart), 1.0f, 64.0f));
    const Vec2 from = m_at;
    for (u32 i = 1; i <= steps; ++i) dab(lerp(from, to, static_cast<f32>(i) / static_cast<f32>(steps)), seconds / static_cast<f32>(steps));
    m_at = to;
}

void TerrainWork::dab(Vec2 at, f32 seconds) {
    Heightfield& field = m_base.field;
    const u32 columns = field.columns();
    const f32 way = m_other ? -1.0f : 1.0f, part = 1.0f - exp(-m_brush.strength * 10.0f * seconds);
    Brush brush{at, m_brush.radius, part, m_brush.falloff};
    Rect changed;
    bool heights = true;
    switch (m_brush.tool) {
    case TerrainTool::Raise:
        brush.strength = way * m_brush.strength * m_brush.radius * seconds;
        changed = raise(field, brush);
        break;
    case TerrainTool::Smooth: {
        // It looks only at the next samples: more often where these are close together
        const u32 times = static_cast<u32>(clamp(m_brush.radius / field.spacing() * 0.15f, 1.0f, 6.0f));
        for (u32 i = 0; i < times; ++i) changed.merge(smooth(field, brush));
        break;
    }
    case TerrainTool::Flatten: changed = flatten(field, brush, m_brush.flattenTo); break;
    case TerrainTool::Noise:
        brush.strength = way * m_brush.strength * m_brush.radius * seconds;
        changed = addNoise(field, brush, 1.0f / max(m_brush.noiseSize, 0.01f), 77);
        break;
    case TerrainTool::Weather: {
        const Rect r = field.rectAround(at, m_brush.radius);
        if (r.width() < 3 || r.depth() < 3) return;
        // From each sample to its neighbors, so that nothing is lost
        const f32 allowed = tan(clamp(m_brush.steepest, 1.0f, 80.0f) * kDegreesToRadians) * field.spacing();
        static constexpr i32 kNext[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
        for (u32 round = 0; round < 4; ++round) {
            for (u32 z = r.z0; z < r.z1; ++z) {
                for (u32 x = r.x0; x < r.x1; ++x) {
                    const f32 w = brushWeight(brush, {field.origin().x + static_cast<f32>(x) * field.spacing(), field.origin().z + static_cast<f32>(z) * field.spacing()});
                    if (w <= 0.0f) continue;
                    f32& h = field.data()[z * columns + x];
                    for (u32 k = 0; k < 4; ++k) {
                        const u32 nx = x + static_cast<u32>(kNext[k][0]), nz = z + static_cast<u32>(kNext[k][1]);
                        if (nx < r.x0 || nx >= r.x1 || nz >= r.z1) continue;
                        f32& other = field.data()[nz * columns + nx];
                        const f32 over = abs(h - other) - allowed * (k < 2 ? 1.0f : 1.41421356f);
                        if (over <= 0.0f) continue;
                        const f32 moves = over * 0.25f * w * min(part * 2.0f, 1.0f) * (h > other ? 1.0f : -1.0f);
                        h -= moves;
                        other += moves;
                    }
                }
            }
        }
        changed = r;
        break;
    }
    case TerrainTool::Hole: {
        heights = false;
        const Rect r = field.rectAround(at, m_brush.radius);
        for (u32 z = r.z0; z < min(r.z1, field.rows() - 1); ++z) {
            for (u32 x = r.x0; x < min(r.x1, columns - 1); ++x) {
                const Vec2 middle{field.origin().x + (static_cast<f32>(x) + 0.5f) * field.spacing(), field.origin().z + (static_cast<f32>(z) + 0.5f) * field.spacing()};
                if (length(middle - at) >= m_brush.radius || field.hole(x, z) == !m_other) continue;
                field.setHole(x, z, !m_other);
                changed.merge({x, z, x + 1, z + 1});
            }
        }
        m_holesTouched.merge(changed);
        break;
    }
    case TerrainTool::Paint:
        heights = false;
        changed = paintLayer(m_base.splat, field, brush, m_other ? 0 : m_brush.layer);
        m_weightsTouched.merge(changed);
        break;
    case TerrainTool::Grow: {
        heights = false;
        Array<u8>& growth = m_base.plants[m_brush.plant].growth;
        const Rect r = field.rectAround(at, m_brush.radius);
        for (u32 z = r.z0; z < r.z1; ++z) {
            for (u32 x = r.x0; x < r.x1; ++x) {
                const Vec3 p = field.samplePosition(x, z);
                const f32 w = brushWeight(brush, {p.x, p.z}) * part;
                if (w < 0.004f) continue;
                u8& g = growth[z * columns + x];
                const f32 now = static_cast<f32>(g);
                g = static_cast<u8>(m_other ? floor(now * (1.0f - w)) : ceil(now + (255.0f - now) * w));
            }
        }
        changed = r;
        m_growthTouched.merge(r);
        break;
    }
    case TerrainTool::Stamp: return;
    }
    if (changed.empty()) return;
    if (heights) {
        for (u32 z = changed.z0; z < changed.z1; ++z) {
            for (u32 x = changed.x0; x < changed.x1; ++x) {
                f32& h = field.data()[z * columns + x];
                h = clamp(h, m_base.lowest, m_base.highest);
            }
        }
        m_heightsTouched.merge(changed);
    }
    lay(changed, m_brush.tool == TerrainTool::Grow ? kGrowth : m_brush.tool == TerrainTool::Paint ? kWeights : kHeights);
}

// A stamp follows the mouse until the button is released: the last place becomes as it was.
void TerrainWork::stampAt(Vec2 at) {
    Heightfield& field = m_base.field;
    const TilePlane& before = m_history.now().heights;
    Rect changed = m_heightsTouched.empty() ? Rect{} : before.give(field.data(), &before, m_heightsTouched);
    constexpr u32 kSide = 129;
    u32 width = kSide, height = kSide;
    if (m_brush.stamp == StampShape::Picture) {
        m_stamp = m_picture;
        width = m_pictureWidth;
        height = m_pictureHeight;
    } else {
        m_stamp.resize(kSide * kSide);
        const auto soft = [](f32 t) {
            t = clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };
        for (u32 i = 0; i < m_stamp.size(); ++i) {
            const Vec2 p = Vec2{static_cast<f32>(i % kSide), static_cast<f32>(i / kSide)} / (static_cast<f32>(kSide - 1) * 0.5f) - Vec2{1, 1};
            const f32 r = length(p);
            f32 v = 0.0f;
            switch (m_brush.stamp) {
            case StampShape::Hill: v = soft(1.0f - r); break;
            case StampShape::Mesa: v = soft((1.0f - r) / 0.35f); break;
            case StampShape::Crater: v = r < 0.6f ? lerp(-0.7f, 1.0f, soft(r / 0.6f)) : soft((1.0f - r) / 0.4f); break;
            case StampShape::Ridge: v = soft(1.0f - abs(p.y + 0.12f * sin(p.x * 5.0f)) * 1.6f) * soft((1.0f - r) * 2.0f) * (0.85f + 0.15f * cos(p.x * 9.0f)); break;
            case StampShape::Picture: break;
            }
            m_stamp[i] = v;
        }
    }
    const f32 tall = m_other ? -m_brush.stampHeight : m_brush.stampHeight;
    if (m_brush.blend != StampBlend::Add && abs(tall) > 1e-6f) { // from the ground below its middle
        const f32 from = (field.sample(at.x, at.y) - field.origin().y) / tall;
        for (f32& v : m_stamp) v += from;
    }
    const Brush brush{at, m_brush.radius, 1.0f, m_brush.stamp == StampShape::Picture ? m_brush.falloff : Falloff::Constant};
    const Rect stamped = stamp(field, brush, m_stamp.span(), width, height, tall, m_brush.stampTurn * kDegreesToRadians, m_brush.blend);
    for (u32 z = stamped.z0; z < stamped.z1; ++z) {
        for (u32 x = stamped.x0; x < stamped.x1; ++x) {
            f32& h = field.data()[z * field.columns() + x];
            h = clamp(h, m_base.lowest, m_base.highest);
        }
    }
    m_heightsTouched = stamped;
    changed.merge(stamped);
    lay(changed, kHeights);
}

void TerrainWork::endStroke() {
    if (!m_stroking) return;
    m_stroking = false;
    static constexpr const char* names[] = {"Raise or lower", "Smooth", "Flatten", "Roughen", "Weather", "Stamp", "Holes", "Paint", "Plants"};
    commit(names[static_cast<u32>(m_brush.tool)]);
}

void TerrainWork::cancelStroke() {
    if (!m_stroking) return;
    m_stroking = false;
    restore(&m_history.now());
}

} // namespace nt::editor
