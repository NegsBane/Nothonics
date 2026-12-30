#include <Nothonics/Packs/Places/Backdrop.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>

#include "Nature.h"

namespace nt::packs::places {

using namespace runtime;

namespace {
constexpr u32 kSamples = 513;
constexpr f32 kLowest = -16.0f, kHighest = 460.0f;
constexpr f32 kUnder = -0.3f, kOver = 0.1f; // the ground lies under the place's own, and comes up through it near its rim
constexpr f32 kRise = 8.0f, kShelf = 26.0f; // m beyond the apron where the country begins to fall to the sea, and so much farther out to rise
constexpr f32 kWoods = 720.0f;              // m beyond the place: so far trees stand one by one
constexpr f32 kTreeStep = 10.0f;
constexpr f32 kTreeLine = 150.0f, kSnowLine = 170.0f;
constexpr u32 kBiomes = static_cast<u32>(Biome::Count);

// What the ground is of. The first is what the place itself stands on
enum Layer : u32 { Own, Meadow, DryGrass, Woods, Sand, Stone, White, Bog, kLayers };
constexpr const char* kLooks[kLayers] = {nullptr, "Ground_Grass_1", "Ground_GrassDry_1", "Ground_ForestFloor_1", "Ground_Sand_1", "RockCliff", "Ground_Snow_1", "Ground_Swamp_1"};
constexpr f32 kRough[kLayers] = {0.95f, 0.95f, 0.95f, 0.95f, 0.93f, 0.88f, 0.6f, 0.85f};
struct Mixture {
    Layer most, some;
    f32 much;  // of the second
    f32 trees; // on 256 square meters, as in open country
};
// As open country has them (Land.cpp), by Biome; fewer trees in the woods, where each hides those behind it
constexpr Mixture kMixtures[kBiomes] = {{Sand, Stone, 0.25f, 0}, {Sand, DryGrass, 0.15f, 0.25f}, {Meadow, DryGrass, 0.4f, 0.45f}, {Woods, Meadow, 0.4f, 3.4f}, {DryGrass, Meadow, 0.5f, 0.8f},
                                        {Stone, DryGrass, 0.45f, 0.7f}, {Sand, Stone, 0.12f, 0}, {Bog, Meadow, 0.35f, 1.1f}, {White, DryGrass, 0.25f, 0.7f}};

// The trees of the pack Models as they stand in the distance
struct Card {
    f32 from, to, bottom, top; // m
    f32 u0, v0, u1, v1;        // of the lower corner at `from` and of the upper one at `to`
};
struct FarTree {
    Card along, across; // x and z
    f32 trunk;          // m, half of it
    f32 u, v;           // a spot without a hole
};
constexpr struct {
    const char* name;
    FarTree versions[4];
} kTrees[] = {
#include "FarTrees.inl"
};
enum TreeKind : u32 { Oak, Beech, Birch, Pine, Spruce, Cedar, Palm, Willow, SwampTree, DeadTree, SnowPine, FruitTree };

// Noise from 0 to 1 that repeats about every `length` meters. Its tables are made once: terrain::evaluateLayer makes them anew
// for every point, which is too slow for a quarter of a million of them
class Waves {
public:
    enum class Kind : u8 { Smooth, Ridged, Billow };
    Waves(Kind kind, f32 length, u32 octaves, u64 seed, f32 gain = 0.5f) : m_noise(seed), m_kind(kind) { m_fractal.octaves = octaves, m_fractal.frequency = 1.0f / length, m_fractal.gain = gain; }
    f32 operator()(Vec2 p) const {
        const auto one = [this](Vec2 q) { return m_noise.simplex(q); };
        return clamp(m_kind == Kind::Smooth ? fbm(p, m_fractal, one) * 0.5f + 0.5f : m_kind == Kind::Ridged ? ridged(p, m_fractal, one) : turbulence(p, m_fractal, one), 0.0f, 1.0f);
    }

private:
    Noise m_noise;
    FractalSettings m_fractal;
    Kind m_kind;
};
struct AllWaves {
    Waves roll{Waves::Kind::Smooth, 260.0f, 3, 31}, fine{Waves::Kind::Smooth, 55.0f, 2, 7}; // rolling ground, and what is small on it
    Waves ridge{Waves::Kind::Ridged, 640.0f, 3, 12, 0.42f}, dune{Waves::Kind::Billow, 95.0f, 2, 3};
    Waves wander{Waves::Kind::Smooth, 330.0f, 2, 44}, stretch{Waves::Kind::Smooth, 410.0f, 2, 45}; // of the borders between kinds of country
    Waves spots{Waves::Kind::Smooth, 34.0f, 2, 5};
};
const AllWaves& waves() {
    static const AllWaves all;
    return all;
}

u32 chanceAt(i32 x, i32 y, u32 seed) {
    u32 h = static_cast<u32>(x) * 73856093u ^ static_cast<u32>(y) * 19349663u ^ seed * 83492791u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return h;
}

// Every place has other hills: the noise is looked at somewhere else
Vec2 shifted(const BackdropPlan& plan, f32 x, f32 z) { return {x + static_cast<f32>(plan.seed % 977u) * 37.0f, z + static_cast<f32>(plan.seed / 977u % 977u) * 23.0f}; }

struct Country {
    f32 of[kBiomes] = {}; // sums to 1
    f32 out = 0.0f;       // m beyond the place
    f32 sea = 0.0f;       // 1: the sea is near in this direction
};
Country countryAt(const BackdropPlan& plan, f32 x, f32 z) {
    Country c;
    const Vec2 middle{(plan.low.x + plan.high.x) * 0.5f, (plan.low.z + plan.high.z) * 0.5f}, p{x - middle.x, z - middle.y}, q = shifted(plan, x, z);
    c.out = Backdrop::beyond(plan, x, z);
    // Borders between two kinds of country are not straight lines from the town, and not circles around it
    const f32 turn = atan2(p.x, -p.y) / (kPi * 0.25f) + 8.0f + 1.1f * (waves().wander(q) - 0.5f);
    const f32 far = c.out * (1.0f + 0.3f * (waves().stretch(q) - 0.5f));
    const u32 first = static_cast<u32>(turn) % 8u, second = (first + 1) % 8u;
    const f32 toSecond = smoothstep(0.2f, 0.8f, turn - floor(turn));
    const auto wet = [&](u32 way) { return plan.country[0][way] == Biome::Ocean ? 1.0f : 0.0f; };
    c.sea = lerp(wet(first), wet(second), toSecond);
    const f32 here = 1.0f - smoothstep(plan.apron, plan.apron + 110.0f - 70.0f * c.sea, far);
    // A town on the coast has its beach where the sea is, and behind it the country as it is there
    const auto home = [&](u32 way) { return plan.here == Biome::Coast && plan.country[0][way] != Biome::Ocean ? plan.country[0][way] : plan.here; };
    const f32 near = 1.0f - smoothstep(0.24f * Backdrop::kReach, 0.36f * Backdrop::kReach, far), last = smoothstep(0.46f * Backdrop::kReach, 0.72f * Backdrop::kReach, far);
    const f32 rings[3] = {near, 1.0f - near - last, last};
    c.of[static_cast<u32>(home(first))] += here * (1.0f - toSecond), c.of[static_cast<u32>(home(second))] += here * toSecond;
    for (u32 ring = 0; ring < 3; ++ring) {
        c.of[static_cast<u32>(plan.country[ring][first])] += (1.0f - here) * rings[ring] * (1.0f - toSecond);
        c.of[static_cast<u32>(plan.country[ring][second])] += (1.0f - here) * rings[ring] * toSecond;
    }
    return c;
}

// The country without the place in it: what it rises to, far from the level ground
f32 wild(const BackdropPlan& plan, const Country& c, f32 x, f32 z) {
    const Vec2 q = shifted(plan, x, z);
    const f32 f = saturate((c.out - plan.apron) / Backdrop::kReach); // how far out, 0 to 1
    const f32 roll = waves().roll(q), fine = waves().fine(q);
    f32 h = 0.0f;
    const auto add = [&](Biome biome, f32 high) { h += c.of[static_cast<u32>(biome)] * high; };
    const auto land = [](f32 high) { return max(high, 0.2f); }; // never a pond by chance
    add(Biome::Ocean, -6.0f - 4.0f * f);
    add(Biome::Coast, land(0.5f + 2.5f * roll * (0.5f + f)));
    add(Biome::Grass, land(2.0f + 16.0f * f + (6.0f + 16.0f * f) * (roll - 0.35f) + 1.5f * fine));
    add(Biome::Forest, land(3.0f + 18.0f * f + (7.0f + 18.0f * f) * (roll - 0.35f) + 2.0f * fine));
    add(Biome::Hills, land(6.0f + 42.0f * f + (16.0f + 50.0f * f) * (roll - 0.3f) + 4.0f * fine));
    add(Biome::Swamp, land(0.3f + 2.0f * f + 1.2f * roll));
    add(Biome::Tundra, land(2.0f + 14.0f * f + (6.0f + 16.0f * f) * (roll - 0.35f) + 1.5f * fine));
    if (c.of[static_cast<u32>(Biome::Mountains)] > 0.0f || c.of[static_cast<u32>(Biome::Desert)] > 0.0f) {
        const f32 ridge = waves().ridge(q);
        // Foothills near the place, so that it does not stand in a pit, and the peaks far out
        add(Biome::Mountains, land(8.0f + 60.0f * f + (20.0f + 50.0f * f) * (roll - 0.3f) + (8.0f + 210.0f * f * sqrt(f)) * ridge + 5.0f * fine));
        // Dunes, and bare ridges that stand out of them
        add(Biome::Desert, land(2.0f + 12.0f * f + (5.0f + 14.0f * f) * waves().dune(q) + (20.0f + 60.0f * f) * max(ridge - 0.55f, 0.0f)));
    }
    return h;
}

// Where the level ground ends
f32 shelf(const BackdropPlan& plan, const Country& c) { return plan.apron + kRise + kShelf * (1.0f - c.sea); }

// As the mesh has it: under the place's own ground, up through it near its rim, level for a while, and from there on as the
// country is
f32 groundAt(const BackdropPlan& plan, const Country& c, f32 x, f32 z) {
    const f32 comes = plan.apron - 12.0f + 8.0f * waves().spots(shifted(plan, x, z)); // not along a straight line
    if (c.out < comes) return kUnder;
    const f32 ends = shelf(plan, c);
    if (c.out < ends) return lerp(kUnder, kOver, saturate((c.out - comes) / 5.0f));
    return lerp(kOver, wild(plan, c, x, z), smoothstep(ends, ends + 82.0f, c.out));
}

u32 treeFor(Biome biome, u32 which, u32 luck) {
    switch (biome) {
    case Biome::Coast: return Palm;
    case Biome::Mountains: return which < 6 ? Pine : which < 10 ? Spruce : Cedar;
    case Biome::Tundra: return which < 9 ? SnowPine : DeadTree;
    case Biome::Swamp: return which < 7 ? SwampTree : Willow;
    case Biome::Forest: return which < 4 ? Oak : which < 6 ? Beech : which < 8 ? Birch : which < 10 ? Spruce : which < 11 ? Pine : DeadTree;
    default: return which < 4 ? Oak : which < 6 ? Beech : which < 8 ? Birch : which < 10 ? Spruce : which < 11 ? Pine : luck % 3 ? Oak : FruitTree;
    }
}

const char* ownLook(Ground ground) {
    switch (ground) {
    case Ground::Grass: return "Ground_Grass";
    case Ground::Sand: return "Ground_Sand";
    case Ground::Snow: return "Ground_Snow";
    case Ground::Dirt: return "Ground_Dirt";
    case Ground::Gravel: return "Ground_Gravel";
    case Ground::Soil: return "Ground_Soil";
    default: return "Ground_Grass";
    }
}
} // namespace

f32 Backdrop::beyond(const BackdropPlan& plan, f32 x, f32 z) {
    const Vec2 middle{(plan.low.x + plan.high.x) * 0.5f, (plan.low.z + plan.high.z) * 0.5f}, half{(plan.high.x - plan.low.x) * 0.5f, (plan.high.z - plan.low.z) * 0.5f};
    return length(Vec2{max(abs(x - middle.x) - half.x, 0.0f), max(abs(z - middle.y) - half.y, 0.0f)});
}

bool Backdrop::levelAt(const BackdropPlan& plan, f32 x, f32 z) {
    const f32 out = beyond(plan, x, z);
    return out < plan.apron - 2.0f || (out < plan.apron + kRise + kShelf - 6.0f && out < shelf(plan, countryAt(plan, x, z)) - 6.0f);
}

f32 Backdrop::heightAt(const BackdropPlan& plan, f32 x, f32 z) {
    const Country c = countryAt(plan, x, z);
    return c.out < plan.apron ? 0.0f : groundAt(plan, c, x, z);
}

f32 Backdrop::share(const BackdropPlan& plan, f32 x, f32 z, Biome biome) { return countryAt(plan, x, z).of[static_cast<u32>(biome)]; }

const char* Backdrop::treeName(u32 kind) { return kTrees[kind].name; }
u32 Backdrop::treeKinds() { return static_cast<u32>(sizeof(kTrees) / sizeof(kTrees[0])); }
f32 Backdrop::treeTop(u32 kind, u32 version) { return kTrees[kind].versions[version - 1].along.top; }

void Backdrop::trees(const BackdropPlan& plan, Array<Tree>& out) {
    out.clear();
    const i32 x0 = static_cast<i32>(floor((plan.low.x - kWoods) / kTreeStep)), x1 = static_cast<i32>(floor((plan.high.x + kWoods) / kTreeStep));
    const i32 z0 = static_cast<i32>(floor((plan.low.z - kWoods) / kTreeStep)), z1 = static_cast<i32>(floor((plan.high.z + kWoods) / kTreeStep));
    const f32 first = plan.apron + kRise + 6.0f; // where the sea is near; farther out elsewhere
    for (i32 iz = z0; iz <= z1; ++iz) {
        for (i32 ix = x0; ix <= x1; ++ix) {
            const f32 mx = (static_cast<f32>(ix) + 0.5f) * kTreeStep, mz = (static_cast<f32>(iz) + 0.5f) * kTreeStep;
            const f32 off = beyond(plan, mx, mz);
            if (off < first || off > kWoods) continue;
            const Country c = countryAt(plan, mx, mz);
            f32 wanted = 0.0f;
            for (u32 b = 0; b < kBiomes; ++b) wanted += c.of[b] * kMixtures[b].trees;
            // Farther away fewer and larger ones do: nobody counts them. The woods end raggedly, not on a line
            const f32 thin = lerp(1.0f, 0.07f, smoothstep(70.0f, 500.0f, off)) * (1.0f - smoothstep(kWoods - 190.0f, kWoods - 20.0f, off + 140.0f * waves().spots(shifted(plan, mz, mx))));
            wanted *= kTreeStep * kTreeStep / 256.0f * groveAt(mx, mz) * thin;
            if (wanted <= 0.0f) continue;
            Pcg32 random(chanceAt(ix, iz, plan.seed));
            const u32 count = static_cast<u32>(wanted + random.nextFloat());
            for (u32 i = 0; i < count; ++i) {
                const f32 x = (static_cast<f32>(ix) + random.nextFloat()) * kTreeStep, z = (static_cast<f32>(iz) + random.nextFloat()) * kTreeStep;
                const u32 luck = random.nextU32();
                const f32 pick = random.nextFloat(), size = (0.85f + 0.55f * random.nextFloat()) * 0.85f, yaw = random.nextFloat() * kTwoPi;
                const Country here = countryAt(plan, x, z);
                if (here.out < shelf(plan, here) + 6.0f) continue;
                // One of the kinds of country that meet here, as much as there is of each and as many trees as it has
                f32 sum = 0.0f, upTo = 0.0f;
                for (u32 b = 0; b < kBiomes; ++b) sum += here.of[b] * kMixtures[b].trees;
                Biome biome = Biome::Grass;
                for (u32 b = 0; b < kBiomes && sum > 0.0f; ++b) {
                    upTo += here.of[b] * kMixtures[b].trees;
                    if (pick * sum <= upTo) {
                        biome = static_cast<Biome>(b);
                        break;
                    }
                }
                const f32 h = groundAt(plan, here, x, z);
                if (h < 0.6f || h > kTreeLine + static_cast<f32>(luck % 40u)) continue; // the shore, and bare heights
                const f32 dx = groundAt(plan, countryAt(plan, x + 3.0f, z), x + 3.0f, z) - h, dz = groundAt(plan, countryAt(plan, x, z + 3.0f), x, z + 3.0f) - h;
                if (dx * dx + dz * dz > 5.5f) continue; // rock
                Tree tree;
                tree.kind = treeFor(biome, standAt(x, z, luck), luck), tree.version = 1 + luck / 16 % 4;
                tree.size = size * (1.0f + 0.7f * (1.0f - thin)), tree.yaw = yaw, tree.luck = luck;
                tree.at = {x, h - 0.15f * tree.size, z};
                out.push(tree);
            }
        }
    }
    // Around a large town in the woods there would be too many to draw at once: of those far away some go, by chance
    constexpr u32 kMost = 9000;
    constexpr f32 kKept = 220.0f; // m beyond the place: nearer ones all stay
    if (out.size() <= kMost) return;
    u32 near = 0;
    for (const Tree& t : out) near += beyond(plan, t.at.x, t.at.z) < kKept ? 1u : 0u;
    const f32 keep = static_cast<f32>(kMost - min(near, kMost)) / static_cast<f32>(out.size() - near);
    u32 kept = 0;
    for (u32 i = 0; i < out.size(); ++i) {
        if (beyond(plan, out[i].at.x, out[i].at.z) >= kKept && (static_cast<f32>(out[i].luck >> 4 & 0xFFFFu) / 65536.0f >= keep || kept >= kMost)) continue;
        out[kept++] = out[i];
    }
    out.resize(kept);
}

void Backdrop::build(Engine& engine, PlaceKit& kit, const BackdropPlan& plan) {
    clear();
    m_engine = &engine, m_kit = &kit, m_plan = plan, m_snow = plan.snow, m_built = true;
    if (engine.headless()) return;
    const Stopwatch watch;
    ecs::World& world = engine.world();

    // The ground: a square around the place, with a hole where the place is
    const f32 wide = max(plan.high.x - plan.low.x, plan.high.z - plan.low.z) + 2.0f * kReach, step = wide / static_cast<f32>(kSamples - 1);
    const Vec3 corner{(plan.low.x + plan.high.x - wide) * 0.5f, 0, (plan.low.z + plan.high.z - wide) * 0.5f};
    m_field.resize(kSamples, kSamples, step, corner);
    m_layers.resize(kSamples, kSamples, kLayers);
    m_bare.resize(kSamples * kSamples * kLayers), m_white.resize(kSamples * kSamples);
    Array<Country> lands; // what the country is at each sample: asked once, used for its height and for what it is of
    lands.resize(kSamples * kSamples);
    f32* const heights = m_field.data();
    for (u32 iz = 0; iz < kSamples; ++iz) {
        for (u32 ix = 0; ix < kSamples; ++ix) {
            const f32 x = corner.x + static_cast<f32>(ix) * step, z = corner.z + static_cast<f32>(iz) * step;
            const Country& c = lands[iz * kSamples + ix] = countryAt(plan, x, z);
            heights[iz * kSamples + ix] = clamp(groundAt(plan, c, x, z), kLowest, kHighest);
        }
    }
    for (u32 iz = 0; iz + 1 < kSamples; ++iz) {
        for (u32 ix = 0; ix + 1 < kSamples; ++ix) {
            const f32 farthest = max(max(lands[iz * kSamples + ix].out, lands[iz * kSamples + ix + 1].out), max(lands[(iz + 1) * kSamples + ix].out, lands[(iz + 1) * kSamples + ix + 1].out));
            if (farthest < plan.apron - 22.0f) m_field.setHole(ix, iz, true);
        }
    }
    // What it is of: as open country is, and near the place what the place stands on
    for (u32 iz = 0; iz < kSamples; ++iz) {
        for (u32 ix = 0; ix < kSamples; ++ix) {
            const f32 x = corner.x + static_cast<f32>(ix) * step, z = corner.z + static_cast<f32>(iz) * step;
            const auto h = [&](u32 a, u32 b) { return heights[b * kSamples + a]; };
            const u32 l = ix ? ix - 1 : 0, u = iz ? iz - 1 : 0, r = min(ix + 1, kSamples - 1), d = min(iz + 1, kSamples - 1);
            const f32 sx = (h(r, iz) - h(l, iz)) / (static_cast<f32>(r - l) * step), sz = (h(ix, d) - h(ix, u)) / (static_cast<f32>(d - u) * step);
            const f32 steep = 1.0f - 1.0f / sqrt(1.0f + sx * sx + sz * sz), high = h(ix, iz);
            const Country& c = lands[iz * kSamples + ix];
            const f32 light = waves().spots(shifted(plan, x * 1.7f + 90.0f, z * 1.7f));
            f32 w[kLayers] = {}, stony = 0.0f, white = 0.0f;
            for (u32 b = 0; b < kBiomes; ++b) {
                const Mixture& mix = kMixtures[b];
                const f32 some = smoothstep(-0.18f, 0.18f, light - (1.0f - mix.much));
                w[mix.most] += c.of[b] * (1.0f - some), w[mix.some] += c.of[b] * some;
                const Biome biome = static_cast<Biome>(b);
                stony += biome == Biome::Desert || biome == Biome::Coast ? 0.3f * c.of[b] : c.of[b];
                white += biome == Biome::Desert || biome == Biome::Ocean ? 0.0f : biome == Biome::Coast ? 0.55f * c.of[b] : c.of[b];
            }
            const auto toward = [&](Layer layer, f32 much) {
                for (f32& v : w) v *= 1.0f - much;
                w[layer] += much;
            };
            toward(Stone, stony * smoothstep(0.09f, 0.2f, steep));
            toward(Sand, max(saturate(c.of[static_cast<u32>(Biome::Ocean)] * 50.0f), c.sea) * (1.0f - smoothstep(0.5f, 1.8f, high))); // the beach, and what lies under water
            toward(White, smoothstep(kSnowLine, kSnowLine + 50.0f, high + 40.0f * light) * (1.0f - 0.7f * smoothstep(0.25f, 0.45f, steep))); // the peaks, all year
            const f32 ends = shelf(plan, c);
            toward(Own, (1.0f - smoothstep(ends + 4.0f, ends + 72.0f, c.out)) * smoothstep(-0.6f, 0.0f, high) * (1.0f - c.sea * smoothstep(plan.apron + 2.0f, plan.apron + 10.0f, c.out)));
            u32 left = 255, largest = 0;
            u8* const to = m_bare.data() + (iz * kSamples + ix) * kLayers;
            for (u32 k = 0; k < kLayers; ++k) {
                to[k] = static_cast<u8>(clamp(w[k], 0.0f, 1.0f) * 255.0f);
                left -= min(static_cast<u32>(to[k]), left);
                if (w[k] > w[largest]) largest = k;
            }
            to[largest] = static_cast<u8>(to[largest] + left);
            // Less snow where it is steep, and none in the sea
            m_white[iz * kSamples + ix] = static_cast<u8>(255.0f * saturate(white * (0.8f + 0.2f * light) * (1.0f - 0.8f * smoothstep(0.12f, 0.3f, steep)) * smoothstep(kSeaLevel, 0.3f, high)));
        }
    }
    paint();

    TerrainSurface ground;
    ground.field = &m_field, ground.splat = &m_layers, ground.lowest = kLowest, ground.highest = kHighest, ground.collides = false;
    ground.look.lodDistance = max(420.0f, 90.0f * step), ground.look.castShadows = false;
    const String own = String::format("%s_%u", ownLook(plan.ground), 1 + plan.groundLuck % 3);
    for (u32 i = 0; i < kLayers; ++i) {
        (void)kit.library.material(i == Own ? own.view() : StringView(kLooks[i]));
        ground.look.layers[i].color = colorFromHex(i == White ? 0xC6D2DA : i == Sand ? 0xC8A262 : i == Stone ? 0x6A6662 : 0x64863A), ground.look.layers[i].roughness = kRough[i];
    }
    m_ground = world.create(LocalTransform{}, ground);
    m_painted = 0, m_draws = 1;

    // All its trees in one mesh: two pictures crosswise for each, and a trunk for those that are near
    Array<Tree> all;
    trees(plan, all);
    geometry::Mesh mesh;
    Array<u32> sorts[models::ModelLibrary::kLeaves]; // the triangles by the sort of leaves: each has a material, which snow makes white
    Array<u32>* indices = &sorts[0];
    const Vec2 middle{(plan.low.x + plan.high.x) * 0.5f, (plan.low.z + plan.high.z) * 0.5f};
    // `narrow`: how much of its width is left at the top
    const auto quad = [&](Vec3 foot, Vec3 along, f32 from, f32 to, f32 bottom, f32 top, Vec2 uvLow, Vec2 uvHigh, Vec3 toTown, Vec3 color, f32 narrow = 1.0f) {
        const u32 first = mesh.positions.size();
        for (u32 k = 0; k < 4; ++k) {
            const bool right = k & 1, up = k >> 1;
            mesh.positions.push(foot + along * ((right ? to : from) * (up ? narrow : 1.0f)) + Vec3{0, up ? top : bottom, 0});
            // As light falls on a round crown, seen from the town
            mesh.normals.push(normalize(toTown * 0.5f + along * (right ? 0.45f : -0.45f) + Vec3{0, up ? 0.95f : 0.45f, 0}));
            mesh.tangents.push(Vec4{along.x, along.y, along.z, 1.0f});
            mesh.uvs.push(Vec2{right ? uvHigh.x : uvLow.x, up ? uvHigh.y : uvLow.y});
            mesh.colors.push(Vec4{color.x, color.y, color.z, 1.0f});
        }
        indices->pushAll(first, first + 1, first + 3), indices->pushAll(first, first + 3, first + 2);
    };
    for (const Tree& tree : all) {
        const FarTree& far = kTrees[tree.kind].versions[tree.version - 1];
        indices = &sorts[models::ModelLibrary::leavesOf(treeName(tree.kind))];
        const Vec3 along{cos(tree.yaw), 0, sin(tree.yaw)}, across{-along.z, 0, along.x};
        const Vec3 toTown = normalize(Vec3{middle.x - tree.at.x, 0, middle.y - tree.at.z});
        // No two are quite the same green
        const f32 shade = 0.78f + 0.22f * static_cast<f32>(tree.luck >> 8 & 255u) / 255.0f, warm = static_cast<f32>(tree.luck >> 16 & 255u) / 255.0f;
        const Vec3 color{shade * (0.92f + 0.08f * warm), shade, shade * (1.0f - 0.1f * warm)};
        const f32 s = tree.size;
        // Crosswise where they are near; farther away one picture that faces the town will do, and nobody misses the trunk
        const Vec3 side = normalize(cross(Vec3{0, 1, 0}, toTown));
        const bool close = beyond(plan, tree.at.x, tree.at.z) < 300.0f;
        quad(tree.at, close ? along : side, far.along.from * s, far.along.to * s, far.along.bottom * s, far.along.top * s, {far.along.u0, far.along.v0}, {far.along.u1, far.along.v1}, toTown, color);
        if (!close) continue;
        quad(tree.at, across, far.across.from * s, far.across.to * s, far.across.bottom * s, far.across.top * s, {far.across.u0, far.across.v0}, {far.across.u1, far.across.v1}, toTown, color);
        if (far.along.bottom * s < 0.7f) continue; // the crown reaches the ground
        // The stem goes on up into the crown, thinner and thinner: the pictures show only what is green
        const f32 thick = clamp(0.55f * far.trunk, 0.14f, 0.3f) * s, top = (far.along.bottom + 0.8f * (far.along.top - far.along.bottom)) * s;
        quad(tree.at, side, -thick, thick, -0.5f, top, {far.u, far.v}, {far.u, far.v}, toTown, Vec3{0.2f, 0.15f, 0.11f} * shade, 0.2f);
    }
    MeshRenderer shown;
    for (const Array<u32>& sort : sorts) {
        if (sort.empty()) continue;
        StringView kind;
        for (u32 k = 0; k < treeKinds(); ++k) kind = &sorts[models::ModelLibrary::leavesOf(treeName(k))] == &sort ? StringView(treeName(k)) : kind;
        mesh.submeshes.push(geometry::Submesh{mesh.indices.size(), sort.size(), shown.materials.size()});
        for (const u32 index : sort) mesh.indices.push(index);
        shown.materials.push(kit.library.farTrees(kind));
        ++m_draws;
    }
    if (!mesh.indices.empty()) {
        m_mesh = engine.scene().addMesh(mesh, "Backdrop");
        shown.mesh = m_mesh, shown.castShadows = false;
        m_trees = world.create(LocalTransform{}, move(shown));
    }

    // The sea, where the country has it
    bool sea = plan.here == Biome::Ocean;
    for (const auto& ring : plan.country) {
        for (const Biome way : ring) sea |= way == Biome::Ocean;
    }
    if (sea) {
        WaterSurface water;
        water.look.size = 2.0f * kReach + 1400.0f, water.look.resolution = 256, water.look.scattering = {0.008f, 0.068f, 0.085f, 1};
        water.depth = 40.0f, water.sea.length = 20.0f, water.sea.height = 0.25f;
        water.floats = false; // nobody gets there
        m_sea = world.create(LocalTransform{Transform::fromTranslation({middle.x, kSeaLevel, middle.y})}, water);
        ++m_draws;
    }
    NT_LOG_INFO("Places", "The far country: %u trees, %u things to draw, made in %.0f ms", all.size(), m_draws, watch.elapsed().milliseconds());
}

void Backdrop::clear() {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    const auto drop = [&](Entity& e) {
        if (!e.isNull() && world.alive(e)) world.destroyRecursive(e);
        e = {};
    };
    drop(m_ground), drop(m_trees), drop(m_sea);
    if (m_mesh != render::kInvalidMesh) m_engine->scene().meshes().remove(m_mesh), m_mesh = render::kInvalidMesh;
    m_built = false, m_painted = 0, m_draws = 0;
    m_engine = nullptr, m_kit = nullptr;
}

// Snow over what the ground is of
void Backdrop::paint() {
    u8* const to = m_layers.bytes().data();
    for (u32 i = 0; i < kSamples * kSamples; ++i) {
        const u8* const bare = m_bare.data() + i * kLayers;
        const u32 much = static_cast<u32>(m_snow * static_cast<f32>(m_white[i]));
        u32 sum = 0;
        for (u32 k = 0; k < kLayers; ++k) to[i * kLayers + k] = static_cast<u8>(static_cast<u32>(bare[k]) * (255u - much) / 255u), sum += to[i * kLayers + k];
        to[i * kLayers + White] = static_cast<u8>(to[i * kLayers + White] + 255u - sum);
    }
    m_layers.changed();
}

void Backdrop::snow(f32 much) {
    if (!m_built || abs(much - m_snow) < 0.01f) return;
    m_snow = much;
    if (!m_ground.isNull()) paint();
}

u32 Backdrop::coming() const {
    // Only while the library still waits for pictures: one that cannot be read never comes, and its layer stays plain
    if (m_ground.isNull() || m_kit->library.painting() == 0) return 0;
    u32 left = 0;
    for (u32 i = 0; i < kLayers; ++i) left += m_painted >> i & 1 ? 0u : 1u;
    return left;
}

void Backdrop::update() {
    if (m_ground.isNull() || m_painted == (1u << kLayers) - 1) return;
    TerrainSurface* surface = nullptr;
    const String own = String::format("%s_%u", ownLook(m_plan.ground), 1 + m_plan.groundLuck % 3);
    for (u32 i = 0; i < kLayers; ++i) {
        if (m_painted >> i & 1) continue;
        const render::MaterialDesc& look = m_engine->scene().material(m_kit->library.material(i == Own ? own.view() : StringView(kLooks[i])));
        if (look.baseColorTexture == render::kNoTexture) continue;
        if (!surface) surface = m_engine->world().getMut<TerrainSurface>(m_ground);
        render::TerrainMaterial& layer = surface->look.layers[i];
        layer.color = look.baseColor, layer.colorTexture = look.baseColorTexture, layer.normalTexture = look.normalTexture, layer.tiling = 1.0f / max(look.uvScale, 0.01f);
        m_painted |= 1u << i;
    }
}

} // namespace nt::packs::places
