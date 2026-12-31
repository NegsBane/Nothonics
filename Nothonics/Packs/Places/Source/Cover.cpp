#include <Nothonics/Packs/Places/Cover.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Terrain/Generation.h>

namespace nt::packs::places {

using namespace runtime;

namespace {
enum Kind : u16 { Meadow, GrassTuft, TallGrass, WildFlowers, Fern, Nettle, Heather, Reeds, Cattail, DesertShrub, Seaweed, Sapling, YoungPine, DeadWood, Stone, Pebbles, Stump, kKindCount };
struct Row {
    const char* name;
    f32 low, high;  // size
    f32 sink;       // into the ground, times its size, m
    bool shadows;
    bool grass;     // has blades that dry
    u8 first, last; // versions, if not all
};
constexpr Row kRows[kKindCount] = {
    {"Plants/Meadow", 0.9f, 1.4f, 0.02f, false, true, 0, 0},     {"Plants/GrassTuft", 1.0f, 1.9f, 0.02f, false, true, 0, 0},  {"Plants/TallGrass", 0.75f, 1.2f, 0.03f, false, true, 0, 0},
    {"Plants/WildFlowers", 0.9f, 1.3f, 0.01f, false, false, 0, 0}, {"Plants/Fern", 0.7f, 1.25f, 0.03f, false, false, 0, 0},   {"Plants/Nettle", 0.7f, 1.1f, 0.03f, false, false, 0, 0},
    {"Plants/Heather", 0.8f, 1.4f, 0.03f, false, false, 0, 0},  {"Plants/Reeds", 0.7f, 1.15f, 0.05f, false, false, 0, 0},   {"Plants/Cattail", 0.7f, 1.1f, 0.05f, false, false, 0, 0},
    {"Plants/DesertShrub", 0.7f, 1.2f, 0.04f, true, false, 3, 4}, {"Plants/Seaweed", 0.45f, 0.8f, 0.02f, false, false, 0, 0}, {"Plants/Sapling", 0.7f, 1.3f, 0.04f, true, false, 0, 0},
    {"Plants/YoungPine", 0.7f, 1.4f, 0.04f, true, false, 0, 0}, {"Plants/DeadWood", 0.8f, 1.25f, 0.03f, true, false, 0, 0},  {"Rocks/Stone", 0.8f, 2.6f, 0.05f, true, false, 0, 0},
    {"Rocks/Pebbles", 0.8f, 1.4f, 0.0f, false, false, 0, 0},    {"Plants/Stump", 0.7f, 1.0f, 0.05f, true, false, 0, 0},
};
constexpr u32 kVersions = 8, kTones = 4;
constexpr u32 kBlooms[kTones] = {0xF2F0E6, 0xE8C84A, 0xD86A8A, 0x9A78D0};
constexpr u32 kGreen = 0x9EAD80, kDry = 0xC8B070; // times the picture of the blades

// Some of each, by weight
struct Mix {
    f32 chance; // of each place where one could stand
    struct {
        Kind kind;
        u8 weight;
    } of[5];
};
struct Flora {
    Mix turf, herbs, large;
    bool dry;
};
// By Biome: ocean, coast, grassland, forest, hills, mountains, desert, swamp, tundra
constexpr Flora kFlora[] = {
    {},
    {{0.2f, {{GrassTuft, 50}, {TallGrass, 30}, {Meadow, 20}}}, {0.14f, {{TallGrass, 75}, {DesertShrub, 25}}}, {0.07f, {{Stone, 40}, {Pebbles, 30}, {DeadWood, 30}}}, true},
    {{0.85f, {{Meadow, 70}, {GrassTuft, 20}, {TallGrass, 10}}}, {0.32f, {{TallGrass, 50}, {Meadow, 30}, {Nettle, 8}, {Fern, 5}, {Heather, 7}}}, {0.10f, {{Sapling, 35}, {Stone, 30}, {DeadWood, 15}, {Pebbles, 10}, {YoungPine, 10}}}, false},
    {{0.5f, {{GrassTuft, 50}, {Meadow, 50}}}, {0.6f, {{Fern, 58}, {Nettle, 12}, {TallGrass, 13}, {Heather, 5}, {Meadow, 12}}}, {0.4f, {{Sapling, 38}, {YoungPine, 14}, {DeadWood, 32}, {Stone, 8}, {Stump, 8}}}, false},
    {{0.7f, {{Meadow, 55}, {GrassTuft, 30}, {TallGrass, 15}}}, {0.3f, {{Heather, 40}, {TallGrass, 30}, {Meadow, 15}, {Fern, 8}, {Nettle, 7}}}, {0.14f, {{Stone, 45}, {Pebbles, 10}, {Sapling, 15}, {YoungPine, 15}, {DeadWood, 15}}}, false},
    {{0.45f, {{GrassTuft, 55}, {Meadow, 45}}}, {0.24f, {{Heather, 60}, {TallGrass, 30}, {Fern, 10}}}, {0.28f, {{Stone, 60}, {Pebbles, 10}, {YoungPine, 22}, {DeadWood, 8}}}, true},
    {{0.12f, {{GrassTuft, 70}, {Meadow, 30}}}, {0.1f, {{DesertShrub, 60}, {TallGrass, 40}}}, {0.08f, {{Stone, 55}, {Pebbles, 30}, {DeadWood, 15}}}, true},
    {{0.6f, {{Meadow, 40}, {GrassTuft, 30}, {TallGrass, 30}}}, {0.5f, {{Reeds, 30}, {Cattail, 22}, {Fern, 22}, {TallGrass, 16}, {Nettle, 10}}}, {0.28f, {{DeadWood, 50}, {Sapling, 25}, {Stump, 10}, {Stone, 15}}}, false},
    {{0.3f, {{GrassTuft, 60}, {Meadow, 40}}}, {0.18f, {{Heather, 60}, {TallGrass, 40}}}, {0.14f, {{Stone, 45}, {Pebbles, 10}, {YoungPine, 33}, {DeadWood, 12}}}, true},
};
// Flowers stand in drifts, grass is thick here and thin there, and one kind takes over a corner
const terrain::NoiseLayer kDrift{.frequency = 1.0f / 17.0f, .amplitude = 1.0f, .octaves = 2, .seed = 31}, kLush{.frequency = 1.0f / 33.0f, .amplitude = 1.0f, .octaves = 3, .seed = 47}, kCorner{.frequency = 1.0f / 9.0f, .amplitude = 1.0f, .octaves = 1, .seed = 53};

i32 below(f32 v) { return static_cast<i32>(floor(v)); }
u32 hashOf(i32 x, i32 z, u32 more) {
    u32 h = static_cast<u32>(x) * 73856093u ^ static_cast<u32>(z) * 19349663u ^ more * 83492791u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return h;
}
Kind choose(const Mix& mix, f32 chance, f32 lean) {
    u32 sum = 0;
    for (const auto& one : mix.of) sum += one.weight;
    // `lean` moves the choice along the list, the same way for all that stand near each other: so kinds stand together
    f32 at = saturate(chance + (lean - 0.5f) * 0.5f) * static_cast<f32>(sum);
    for (const auto& one : mix.of) {
        if (at < static_cast<f32>(one.weight) || !one.weight) return one.kind;
        at -= static_cast<f32>(one.weight);
    }
    return mix.of[0].kind;
}
} // namespace

const char* Cover::kindName(u32 kind) { return kind < kKindCount ? kRows[kind].name : ""; }

void Cover::grow(i32 px, i32 pz, bool turf, bool rest, f32 density, SiteOf site, Array<Plant>& out) {
    u32 versions[kKindCount] = {};
    bool small = false;
    const auto add = [&](Kind kind, u32 tone, const Site& s, f32 x, f32 z, Pcg32& random) {
        const Row& row = kRows[kind];
        if (!versions[kind]) versions[kind] = max(models::versionsOf(models::findKind(row.name)), 1u);
        const u32 first = row.first ? row.first : 1u, last = row.last ? min(static_cast<u32>(row.last), versions[kind]) : min(versions[kind], kVersions);
        Plant plant;
        plant.kind = kind, plant.small = small, plant.version = static_cast<u8>(first + random.nextU32() % (max(last, first) - first + 1)), plant.tone = static_cast<u8>(tone);
        plant.scale = lerp(row.low, row.high, random.nextFloat());
        plant.at = {x, s.height - row.sink * plant.scale, z}, plant.yaw = random.nextFloat() * kTwoPi;
        plant.slope = {clamp(s.slope.x, -0.7f, 0.7f), clamp(s.slope.y, -0.7f, 0.7f)};
        if (s.floor < 4.0f) {
            const Aabb box = models::boundsOf(models::findKind(row.name), plant.version);
            const f32 wide = max(max(box.max.x, -box.min.x), max(box.max.z, -box.min.z)) * plant.scale;
            if (s.floor < wide) return;
        }
        out.push(plant);
    };
    // Where nobody mows and few step: small tufts close beside a path
    if (turf) {
        constexpr f32 kApart = 0.6f, kFar = 0.4f;
        Pcg32 random(hashOf(px, pz, 11));
        const u32 side = static_cast<u32>(kPatch / kApart);
        small = true;
        for (u32 i = 0; i < side * side; ++i) {
            const f32 x = static_cast<f32>(px) * kPatch + (static_cast<f32>(i % side) + random.nextFloat()) * kApart, z = static_cast<f32>(pz) * kPatch + (static_cast<f32>(i / side) + random.nextFloat()) * kApart;
            const f32 luck = random.nextFloat(), size = random.nextFloat(), yaw = random.nextFloat() * kTwoPi;
            const u32 version = random.nextU32();
            Site s;
            if (luck > 0.6f * density || !site(x, z, s) || !s.free || s.verge <= 0.0f || s.verge > kFar || s.floor < s.verge || s.water <= 0.0f || s.snow > 0.4f || s.biome == Biome::Desert) continue;
            Plant plant;
            plant.kind = GrassTuft, plant.small = true, plant.version = static_cast<u8>(1 + version % min(max(models::versionsOf(models::findKind(kRows[GrassTuft].name)), 1u), kVersions));
            plant.scale = lerp(0.45f, 1.0f, size * size), plant.at = {x, s.height - 0.02f, z}, plant.yaw = yaw, plant.slope = {clamp(s.slope.x, -0.7f, 0.7f), clamp(s.slope.y, -0.7f, 0.7f)};
            out.push(plant);
        }
    }
    // Three layers: the small ones 1.5 m apart, herbs 3 m, what is large 6 m
    constexpr f32 kCells[3] = {1.5f, 3.0f, 6.0f};
    for (u32 layer = turf ? 0u : 1u; layer < (rest ? 3u : 1u); ++layer) {
        Pcg32 random(hashOf(px, pz, 7 + layer));
        small = layer == 0;
        const u32 side = static_cast<u32>(kPatch / kCells[layer]);
        for (u32 i = 0; i < side * side; ++i) {
            const f32 x = static_cast<f32>(px) * kPatch + (static_cast<f32>(i % side) + random.nextFloat()) * kCells[layer], z = static_cast<f32>(pz) * kPatch + (static_cast<f32>(i / side) + random.nextFloat()) * kCells[layer];
            const f32 luck = random.nextFloat(), which = random.nextFloat();
            Site s;
            if (!site(x, z, s) || !s.free || s.water <= 0.0f || s.road < 0.5f) continue;
            const u32 biome = static_cast<u32>(s.biome);
            if (biome == 0 || biome >= sizeof(kFlora) / sizeof(kFlora[0])) continue;
            const f32 steep = length(s.slope), lush = terrain::evaluateLayer(kLush, {x, z}), corner = terrain::evaluateLayer(kCorner, {x, z});
            const bool wet = s.water < 2.6f && s.biome != Biome::Coast && s.snow < 0.5f; // the bank of a river or a pond
            const bool grove = (s.biome == Biome::Grass || s.biome == Biome::Hills) && s.woods > 0.45f, glade = s.biome == Biome::Forest && s.woods < 0.3f;
            const Flora& flora = kFlora[grove ? static_cast<u32>(Biome::Forest) : glade ? static_cast<u32>(Biome::Grass) : biome];
            const bool dry = !wet && (flora.dry || s.snow > 0.4f || (s.biome == Biome::Hills && lush < 0.42f));
            // Thin toward roads, on steep ground and under snow; thick here and thin there
            const f32 soft = smoothstep(0.5f, 4.5f, s.road) * (1.0f - smoothstep(0.4f, 0.7f, steep)) * lerp(0.4f, 1.25f, smoothstep(0.3f, 0.65f, lush)) * (1.0f - 0.55f * s.snow) * density;
            if (s.biome == Biome::Coast && s.height < 0.7f) { // where the waves come: what they left
                if (layer == 1 && luck < 0.07f * density && s.height < 0.45f) add(Seaweed, 0, s, x, z, random);
                if (layer == 2 && luck < 0.08f * density) add(which < 0.5f ? DeadWood : Pebbles, 0, s, x, z, random);
                continue;
            }
            if (layer == 0) {
                const f32 chance = wet ? 0.9f : flora.turf.chance;
                if (luck < chance * soft) add(choose(flora.turf, which, corner), dry, s, x, z, random);
            } else if (layer == 1) {
                const f32 drift = terrain::evaluateLayer(kDrift, {x, z});
                const bool blooms = !flora.dry && s.biome != Biome::Swamp && s.woods < 0.5f && s.snow < 0.3f && drift > 0.6f;
                if (wet && luck < 0.55f * density) add(which < 0.55f ? Reeds : which < 0.85f ? Cattail : TallGrass, 0, s, x, z, random);
                else if (blooms && luck < 0.8f * soft) add(WildFlowers, hashOf(below(x / 24.0f), below(z / 24.0f), 3) % kTones, s, x, z, random); // one color for each drift
                else if (luck < flora.herbs.chance * soft) {
                    const Kind kind = choose(flora.herbs, which, corner);
                    add(kind, kRows[kind].grass && dry, s, x, z, random);
                }
            } else {
                const Kind kind = choose(flora.large, which, 0.5f);
                const bool stone = kind == Stone || kind == Pebbles; // they lie on slopes too, and beside roads
                const f32 chance = flora.large.chance * (stone ? density * (1.0f - smoothstep(0.6f, 0.9f, steep)) * (0.7f + 1.5f * smoothstep(0.2f, 0.5f, steep)) : soft * (0.5f + s.woods));
                if (luck < chance) add(kind, 0, s, x, z, random);
            }
        }
    }
}

void Cover::create(Engine& engine, models::ModelLibrary& library) {
    clear();
    m_engine = &engine, m_library = &library;
    m_sorts.resize(kKindCount * kVersions * kTones);
}

void Cover::drop(Patch& patch, bool small) {
    Array<render::InstanceId>& instances = small ? patch.small : patch.large;
    for (const render::InstanceId id : instances) m_engine->scene().removeInstance(id);
    instances.clear();
    m_shown -= patch.count[small], m_triangles -= patch.triangles[small];
    patch.count[small] = patch.triangles[small] = 0;
}

void Cover::renew() {
    if (!m_engine || m_engine->headless()) return;
    for (UniquePtr<Patch>& p : m_patches) drop(*p, true), drop(*p, false);
    m_patches.clear();
}

void Cover::renew(Vec3 at, f32 far) {
    if (!m_engine || m_engine->headless()) return;
    for (u32 i = m_patches.size(); i-- > 0;) {
        Patch& p = *m_patches[i];
        const Vec2 low{static_cast<f32>(p.x) * kPatch, static_cast<f32>(p.z) * kPatch};
        if (length(Vec2{clamp(at.x, low.x, low.x + kPatch) - at.x, clamp(at.z, low.y, low.y + kPatch) - at.z}) > far) continue;
        drop(p, true), drop(p, false);
        m_patches[i] = move(m_patches.back()), m_patches.pop();
    }
}

void Cover::clear() {
    if (!m_engine) return;
    renew();
    m_sorts.clear();
    m_engine = nullptr, m_library = nullptr, m_growing = 0;
}

Cover::Sort& Cover::sort(const Plant& plant) {
    Sort& s = m_sorts[(plant.kind * kVersions + min(static_cast<u32>(plant.version), kVersions) - 1) * kTones + plant.tone % kTones];
    if (!s.asked) s.asked = true, s.model = m_library->load(models::findKind(kRows[plant.kind].name), plant.version);
    return s;
}

bool Cover::show(Patch& patch, const Plant& plant) {
    Sort& s = sort(plant);
    const Model* const model = s.model.get();
    if (!model) return !s.model || s.model.state() == asset::AssetState::Failed; // there is none: forget it
    const Row& row = kRows[plant.kind];
    if (s.looks.empty()) {
        const models::Tint tints[] = {{Name("grass"), plant.kind == WildFlowers || !plant.tone ? kGreen : kDry}, {Name("bloom"), kBlooms[plant.tone % kTones]}, {Name("leaf"), 0xFFFFFF}, {Name("needles"), 0xFFFFFF}};
        s.looks = m_library->looksOf(*model, 1, tints);
    }
    const Quat lies = Quat::fromTo({0, 1, 0}, normalize(Vec3{-plant.slope.x, 1.0f, -plant.slope.y}));
    const Mat4 place = Transform{plant.at, lies * Quat::fromAxisAngle({0, 1, 0}, plant.yaw), Vec3{plant.scale}}.toMat4();
    render::Scene& scene = m_engine->scene();
    model->forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId> materials, const Mat4& node) {
        Array<render::MaterialId> looks;
        for (u32 i = 0; i < materials.size(); ++i) looks.push(i < s.looks.size() && s.looks[i] != render::kInvalidId ? s.looks[i] : materials[i]);
        const render::InstanceId id = scene.addInstance(mesh, looks.span(), place * node, row.shadows);
        if (id == render::kInvalidId) return;
        (plant.small ? patch.small : patch.large).push(id);
        u32 triangles = 0;
        for (render::MeshId part = mesh; part != render::kInvalidMesh; part = scene.meshes().nextPart(part)) triangles += scene.meshes().mesh(part).indexCount / 3;
        patch.triangles[plant.small] += triangles, m_triangles += triangles;
    });
    ++patch.count[plant.small], ++m_shown;
    return true;
}

void Cover::update(Vec3 seen, SiteOf site) {
    if (!m_engine || m_engine->headless()) return;
    const auto away = [&](i32 x, i32 z) { return length(Vec2{(static_cast<f32>(x) + 0.5f) * kPatch - seen.x, (static_cast<f32>(z) + 0.5f) * kPatch - seen.z}); };
    // Far ones go, and those that are not near any more lose their small plants
    for (u32 i = m_patches.size(); i-- > 0;) {
        Patch& p = *m_patches[i];
        const f32 off = away(p.x, p.z);
        if (off > reach + 18.0f) {
            drop(p, true), drop(p, false);
            m_patches[i] = move(m_patches.back()), m_patches.pop();
        } else if (p.turf && off > turf + 12.0f) {
            drop(p, true), p.turf = false;
            for (u32 k = p.waiting.size(); k-- > 0;) {
                if (p.waiting[k].small) p.waiting[k] = p.waiting.back(), p.waiting.pop();
            }
        }
    }
    // What is missing: the nearest first, a few in each frame
    const i32 cx = below(seen.x / kPatch), cz = below(seen.z / kPatch), around = static_cast<i32>(reach / kPatch) + 1, wide = around * 2 + 1;
    Array<u8> there; // 1: has a patch, 2: with its small plants
    there.resize(static_cast<u32>(wide * wide));
    const auto slot = [&](i32 x, i32 z) -> u8* { return abs(x - cx) <= around && abs(z - cz) <= around ? &there[static_cast<u32>((z - cz + around) * wide + x - cx + around)] : nullptr; };
    for (const UniquePtr<Patch>& p : m_patches) {
        if (u8* const s = slot(p->x, p->z)) *s = p->turf ? 2 : 1;
    }
    m_growing = 0;
    for (u32 turn = 0, tried = 0; turn < 2 && tried < 6; ++tried) {
        i32 bx = 0, bz = 0;
        f32 best = 1e9f;
        for (i32 z = cz - around; z <= cz + around; ++z) {
            for (i32 x = cx - around; x <= cx + around; ++x) {
                const u8 has = *slot(x, z);
                const f32 off = away(x, z);
                if (has == 2 || has == 9 || off >= best || (has ? off > turf : off > reach)) continue;
                best = off, bx = x, bz = z;
            }
        }
        if (best > 1e8f) break;
        u8& has = *slot(bx, bz);
        // Only where the ground is known at all its corners
        Site probe;
        bool known = true;
        for (u32 k = 0; k < 4 && known; ++k) known = site((static_cast<f32>(bx) + (k & 1 ? 0.98f : 0.02f)) * kPatch, (static_cast<f32>(bz) + (k >> 1 ? 0.98f : 0.02f)) * kPatch, probe);
        if (!known) {
            has = 9; // not in this frame
            continue;
        }
        Patch* patch = nullptr;
        for (const UniquePtr<Patch>& p : m_patches) patch = p->x == bx && p->z == bz ? p.get() : patch;
        const bool fresh = !patch;
        if (fresh) m_patches.push(makeUnique<Patch>()), patch = m_patches.back().get(), patch->x = bx, patch->z = bz;
        const bool small = best <= turf;
        grow(bx, bz, small, fresh, density, site, patch->waiting);
        patch->turf = small, has = small ? 2 : 1;
        ++turn, ++m_growing;
    }
    // Whose models have arrived
    u32 budget = 700;
    for (const UniquePtr<Patch>& p : m_patches) {
        for (u32 k = p->waiting.size(); k-- > 0 && budget > 0;) {
            if (!show(*p, p->waiting[k])) continue;
            p->waiting[k] = p->waiting.back(), p->waiting.pop(), --budget;
        }
        m_growing += p->waiting.size();
    }
}

} // namespace nt::packs::places
