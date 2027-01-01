#include <Nothonics/Packs/Models/ModelLibrary.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Flicker.h>
#include <Nothonics/Runtime/Game.h>
#include <Nothonics/Runtime/Smashing.h>

#include "Shatter.h"

namespace nt::packs::models {

using namespace runtime;
using ecs::Entity;

namespace {

struct KindRow {
    const char* name;
    u32 versions, first;
};
#include "Index.inl"
constexpr u32 kKindCount = sizeof(kKinds) / sizeof(kKinds[0]);

// Colors that people had: dyes of plants and earth, limewash and earth paints, glass with metals in it
constexpr u32 kDyes[] = {0xA8443A, 0x7C2F33, 0xC98A3A, 0xD2B45A, 0x6F7F42, 0x3F6A52, 0x3E6480, 0x34456E, 0x6A4A72, 0xB98A62, 0xD8C8A4, 0x8A6B52, 0x9FA9A0, 0x55606A};
constexpr u32 kPaints[] = {0xA64B36, 0x3F6F7C, 0x5D7A4A, 0xC79A3E, 0x7F3B34, 0x46597F, 0xD6C7A2, 0x6B5A48, 0x86A09A, 0xB56A3C};
constexpr u32 kLeathers[] = {0xB98455, 0x9A6238, 0x7A4A2C, 0xC9A06C, 0x8A3F2E, 0x5F4A38};
constexpr u32 kGlasses[] = {0x9CD0C0, 0x6FA66A, 0xC98A3A, 0x7FA8D8, 0xB65A5A, 0xD8E4DC, 0x9A78C0};
constexpr u32 kBlossoms[] = {0xF2F0E6, 0xE8C84A, 0xD86A8A, 0x9A78D0, 0xE0703A, 0xC03A3A, 0x7F9AE0, 0xF0B8C8};
constexpr u32 kCaps[] = {0xB05A3A, 0xC9A06C, 0x9A4A3A, 0xD8C8A4, 0x8A6B8A, 0xC0822E};
constexpr u32 kFurs[] = {0xC8A880, 0x9A7654, 0xB8AC9C, 0x7E6450};

StringView baseOf(StringView named) {
    const usize at = named.find("@");
    return at == StringView::kNotFound ? named : named.substr(0, static_cast<u32>(at));
}
StringView slotOf(StringView named) {
    const usize at = named.find("@");
    return at == StringView::kNotFound ? StringView() : named.substr(static_cast<u32>(at) + 1);
}
u32 hashOf(StringView text) {
    u32 h = 2166136261u;
    for (const char c : text) h = (h ^ static_cast<u8>(c)) * 16777619u;
    return h;
}

// What chance makes of a slot that nobody chose a color for
u32 colorFor(StringView base, StringView slot, u32 luck) {
    // Metals and lights of arms, which are never left to chance: `Steel@black`, `Glow@fire` (Blender/ArmsKit.py, kit.py)
    static constexpr struct {
        const char* slot;
        u32 color;
    } kArms[] = {{"black", 0x4A4C55}, {"blued", 0x7288B8}, {"crimson", 0xB0382E}, {"violet", 0x7A58A8}, {"silvery", 0xF4F8FF}, {"greenish", 0x7FA886}, {"fire", 0xFF8A2A}, {"frost", 0x9ADCFF}, {"lightning", 0xFFE66A},
                 {"holy", 0xFFE9A8}, {"death", 0x7BE08A}, {"shadow", 0x8A5BD0}, {"arcane", 0x5FB4FF}, {"blood", 0xFF3A2A}, {"moon", 0xCFE0FF}, {"star", 0xFFF2C0}};
    for (const auto& one : kArms) {
        if (slot == one.slot) return one.color;
    }
    const u32 chance = mixLuck(luck, hashOf(slot));
    const auto of = [&](Span<const u32> colors) { return colors[chance % static_cast<u32>(colors.size())]; };
    if (base == "Glow") return 0xFFC98A;
    if (base == "Glass" && slot == "dark") return 0x1C2429; // a window with nobody behind it, by day
    if (base == "Glass" || base == "CrystalClear") return slot == "glass" || slot == "light" ? 0xDDE8E0 : of(kGlasses);
    if (base == "Plants_Bloom" || base == "Plants_Blossom") return slot == "fruit" ? 0xC8402E : of(kBlossoms);
    if (base == "Plants_Mushroom") return of(kCaps);
    if (slot == "light") return 0xE8DCC0;
    if (base == "Cloth" || base == "Wool" || base == "Velvet" || base == "Carpet" || base == "Tartan") return of(kDyes);
    if (base == "WoodPainted" || base == "Glaze") return of(kPaints);
    if (base == "LeatherPale") return of(kLeathers);
    if (slot == "leaf" || slot == "needles" || slot == "grass") { // no two are quite the same green
        constexpr u32 kGreens[] = {0xFFFFFF, 0xF4FFD8, 0xFFF4CC, 0xE4F2E0};
        return of(kGreens);
    }
    if (base.startsWith("Fur") || base == "Horn" || base == "Feathers" || base == "Scales") return of(kFurs);
    return 0xFFFFFF;
}

LinearColor times(const LinearColor& a, const LinearColor& b) { return {a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a}; }

bool startsWithAny(StringView text, Span<const char* const> words) {
    for (const char* const word : words) {
        if (text.startsWith(word)) return true;
    }
    return false;
}

constexpr f32 kRoomHigh = 2.4f; // from the floor of a room of a house to its ceiling, at least

// Where furniture is that rooms ask for by its kind alone
constexpr const char* kGroups[] = {"Breakables/", "Furniture/", "Works/", "Plants/", "Rocks/", "Trees/", "Buildings/", "Landmarks/", "Harbor/", "Boats/", "Ship/"};

} // namespace

u32 kinds() { return kKindCount; }
u32 findKind(StringView name) {
    const auto exactly = [](StringView whole) {
        u32 low = 0, high = kKindCount; // sorted within each group, not over all
        for (; low < high; ++low) {
            if (whole == kKinds[low].name) return low;
        }
        return kNoKind;
    };
    if (name.find("/") != StringView::kNotFound) return exactly(name);
    for (const char* const group : kGroups) {
        String whole(group);
        whole.append(name);
        if (const u32 kind = exactly(whole.view()); kind != kNoKind) return kind;
    }
    return kNoKind;
}
StringView kindName(u32 kind) { return kind < kKindCount ? StringView(kKinds[kind].name) : StringView(); }
u32 versionsOf(u32 kind) { return kind < kKindCount ? kKinds[kind].versions : 0u; }
Aabb boundsOf(u32 kind, u32 version) {
    if (kind >= kKindCount || version == 0 || version > kKinds[kind].versions) return {};
    const i16* const b = kBoxes[kKinds[kind].first + version - 1];
    return {Vec3{static_cast<f32>(b[0]), static_cast<f32>(b[1]), static_cast<f32>(b[2])} * 0.01f, Vec3{static_cast<f32>(b[3]), static_cast<f32>(b[4]), static_cast<f32>(b[5])} * 0.01f};
}
bool hasExtra(u32 kind, u32 version, Extra extra) { return kind < kKindCount && version - 1 < kKinds[kind].versions && (static_cast<u32>(kBoxes[kKinds[kind].first + version - 1][6]) & extra) != 0; }
u32 mixLuck(u32 luck, u32 more) {
    u32 h = luck * 73856093u ^ more * 19349663u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12;
    return h;
}
u32 versionBy(u32 kind, u32 luck) { return kind < kKindCount ? 1u + mixLuck(luck, 0x5EED) % kKinds[kind].versions : 0u; }

// --- Materials ----------------------------------------------------------------------------------------------------------

render::MaterialId ModelLibrary::material(StringView name, u32 color, u32 leaves) {
    if (!m_engine || m_engine->headless()) return {};
    for (const Paint& paint : m_paints) {
        if (paint.color == color && paint.leaves == leaves && paint.name.view() == name) return paint.id;
    }
    Paint& paint = m_paints.emplace();
    paint.name = String(name), paint.color = color, paint.leaves = leaves;
    render::MaterialDesc plain; // until the pictures are there
    plain.baseColor = times(colorFromHex(color), {0.4f, 0.38f, 0.35f, 1}), plain.roughness = 0.9f;
    paint.id = m_engine->scene().addMaterial(plain);
    paint.file = m_engine->assets().load<RenderMaterial>(String::format("Materials/%s.material", paint.name.cStr()).view());
    chill(paint);
    return paint.id;
}

// What blooms has a picture of its own for the winter, with the same leaves in the same places, dry and with snow on them
// (Blender/Foliage.py): one color for all of it made its leaves white, and the lavender among them a bright purple. Loaded when
// it is needed for the first time
void ModelLibrary::chill(Paint& paint) {
    if (m_frost <= 0.0f || paint.winter) return;
    for (const char* const name : kWintered) {
        if (paint.name.view() == name) paint.winter = m_engine->assets().load<RenderMaterial>(String::format("Materials/%sWinter.material", name).view());
    }
}

render::MaterialId ModelLibrary::materialFor(StringView named, u32 luck, Span<const Tint> tints) {
    const StringView base = baseOf(named), slot = slotOf(named);
    if (slot.empty()) return material(base);
    for (const Tint& tint : tints) {
        if (tint.slot.view() == slot) return material(base, tint.color);
    }
    return material(base, colorFor(base, slot, luck));
}

// What a picture of leaves has to be multiplied with to be white. Each has greens of its own: one factor for all of them would
// make lilac of the firs, whose needles are nearly white already. False: snow does not lie on it (hair, feathers, a web)
static bool whitened(StringView name, u32 leaves, LinearColor& by) {
    static constexpr struct {
        const char* name;
        f32 r, g, b; // the mean of what is not a hole in it, linear
    } kLeaves[] = {{"Plants_Bare", 0.196f, 0.204f, 0.14f}, {"Plants_BeechLeaf", 0.137f, 0.249f, 0.068f}, {"Plants_BirchLeaf", 0.17f, 0.295f, 0.087f},
                   {"Plants_Blossom", 0.623f, 0.473f, 0.539f}, {"Plants_BushLeaf", 0.144f, 0.239f, 0.062f}, {"Plants_Cactus", 0.207f, 0.278f, 0.122f}, {"Plants_CedarNeedle", 0.076f, 0.114f, 0.066f},
                   {"Plants_Climber", 0.164f, 0.233f, 0.058f}, {"Plants_Crop", 0.192f, 0.302f, 0.119f}, {"Plants_FruitLeaf", 0.14f, 0.251f, 0.07f},
                   {"Plants_OakLeaf", 0.13f, 0.236f, 0.063f}, {"Plants_PalmLeaf", 0.193f, 0.191f, 0.07f}, {"Plants_PineNeedle", 0.099f, 0.142f, 0.066f},
                   {"Plants_SnowNeedle", 0.452f, 0.488f, 0.501f}, {"Plants_SpruceNeedle", 0.058f, 0.094f, 0.045f}, {"Plants_WillowLeaf", 0.233f, 0.285f, 0.084f}};
    constexpr f32 kWhite[] = {0.56f, 0.59f, 0.62f}; // as snow in the shade of itself
    // Of the picture of all trees far away, what belongs to one sort of them: broad leaves, willows and palms, needles, bare
    // trees, and firs that have snow on them already
    static constexpr f32 kFar[ModelLibrary::kLeaves][3] = {{0.136f, 0.174f, 0.088f}, {0.103f, 0.18f, 0.051f}, {0.16f, 0.187f, 0.058f}, {0.06f, 0.088f, 0.046f}, {0.126f, 0.119f, 0.087f}, {0.304f, 0.33f, 0.337f}};
    if (name == "Plants_TreesFar") return by = {kWhite[0] / kFar[leaves][0], kWhite[1] / kFar[leaves][1], kWhite[2] / kFar[leaves][2], 1}, true;
    for (const auto& leaf : kLeaves) {
        if (name == leaf.name) return by = {kWhite[0] / leaf.r, kWhite[1] / leaf.g, kWhite[2] / leaf.b, 1}, true;
    }
    return false;
}

void ModelLibrary::paint(const Paint& paint) {
    render::MaterialDesc desc = (paint.wintry ? paint.winter : paint.file).get()->desc;
    if (paint.name == "Water" || paint.name == "Works_Water") { // of a fountain, a trough, a barrel: real water, though not deep
        desc = render::waterSheet({.scattering = {0.020f, 0.075f, 0.080f, 1}, .absorption = {2.6f, 1.5f, 1.4f}, .ripples = 0.8f});
        return m_engine->scene().setMaterial(paint.id, desc);
    }
    LinearColor tint = colorFromHex(paint.color);
    if (paint.wintry && max(tint.g, tint.b) > 0.3f * tint.r) { // dry flowers have lost the color of their kind; berries are as red as ever
        const f32 gray = 0.45f + 0.55f * (0.3f * tint.r + 0.6f * tint.g + 0.1f * tint.b);
        tint = {lerp(tint.r, gray, 0.85f), lerp(tint.g, gray, 0.85f), lerp(tint.b, gray, 0.85f), 1};
    }
    if (LinearColor white; m_frost > 0.0f && !paint.wintry && whitened(paint.name.view(), paint.leaves, white)) tint = {lerp(tint.r, white.r, m_frost), lerp(tint.g, white.g, m_frost), lerp(tint.b, white.b, m_frost), 1};
    desc.baseColor = times(desc.baseColor, tint);
    if (desc.emissiveTexture == render::kNoTexture) desc.emissive = times(desc.emissive, tint); // a picture of what glows has its own colors
    for (const Shine& shine : m_shines) {
        if (shine.name == paint.name) desc.emissive = {desc.emissive.r * shine.much, desc.emissive.g * shine.much, desc.emissive.b * shine.much, desc.emissive.a};
    }
    m_engine->scene().setMaterial(paint.id, desc);
}

void ModelLibrary::frost(f32 much) {
    much *= 0.8f;
    if (abs(much - m_frost) < 0.004f) return;
    m_frost = much;
    for (Paint& paint : m_paints) {
        chill(paint);
        if (LinearColor white; paint.ready && paint.file.get() && whitened(paint.name.view(), paint.leaves, white)) this->paint(paint);
    }
}

void ModelLibrary::shine(StringView material, f32 much) {
    Shine* known = nullptr;
    for (Shine& shine : m_shines) {
        if (shine.name.view() == material) known = &shine;
    }
    if (known && abs(known->much - much) < 0.004f) return;
    if (!known) known = &m_shines.emplace(), known->name = String(material);
    known->much = much;
    for (const Paint& paint : m_paints) {
        if (paint.ready && paint.file.get() && paint.name.view() == material) this->paint(paint);
    }
}

u32 ModelLibrary::leavesOf(StringView kind) {
    static constexpr struct {
        const char* kind;
        u32 leaves;
    } kTrees[] = {{"Oak", 1}, {"Beech", 1}, {"Birch", 1}, {"FruitTree", 1}, {"OrnamentalTree", 1}, {"Willow", 2}, {"Palm", 2}, {"Pine", 3}, {"Spruce", 3}, {"Cedar", 3}, {"SwampTree", 4}, {"DeadTree", 4}, {"SnowPine", 5}};
    if (!kind.startsWith("Trees/")) return 0;
    for (const auto& tree : kTrees) {
        if (kind.substr(6) == tree.kind) return tree.leaves;
    }
    return 0;
}

Array<render::MaterialId> ModelLibrary::looksOf(const Model& model, u32 luck, Span<const Tint> tints, u32 kind) {
    Array<render::MaterialId> looks;
    if (!m_engine || m_engine->headless()) return looks;
    for (u32 i = 0; i < model.materialCount(); ++i) {
        const StringView named = model.materialName(i);
        const u32 leaves = kind != kNoKind && baseOf(named) == "Plants_TreesFar" ? leavesOf(kindName(kind)) : 0;
        if (!leaves) {
            looks.push(named.empty() ? render::kInvalidId : materialFor(named, luck, tints));
            continue;
        }
        u32 color = slotOf(named).empty() ? 0xFFFFFF : colorFor(baseOf(named), slotOf(named), luck);
        for (const Tint& tint : tints) color = tint.slot.view() == slotOf(named) ? tint.color : color;
        looks.push(material(baseOf(named), color, leaves));
    }
    return looks;
}

render::MaterialShaderId ModelLibrary::shader(const char* name, const render::MaterialShaderCode& code) {
    if (!m_engine || m_engine->headless()) return render::kStandardShader;
    for (const Shader& known : m_shaders) {
        if (StringView(known.name) == name) return known.id;
    }
    m_shaders.push(Shader{name, m_engine->renderer().addMaterialShader(code, name)});
    return m_shaders.back().id;
}

// --- Beginning and end --------------------------------------------------------------------------------------------------

bool ModelLibrary::create(Engine& engine) {
    if (m_engine != &engine) m_shaders.clear();
    clear();
    m_engine = &engine;
    engine.yieldingLayers |= kYieldingLayer;
    if (!engine.assets().hasLoader<BreakableShape>()) engine.assets().registerLoader<BreakableShape>({
        .load =
            [](BreakableShape& shape, asset::LoadContext& context) {
                geometry::ModelData data, whole;
                String error;
                const auto file = [&](StringView path, Array<u8>& out) {
                    Span<const u8> bytes;
                    if (!context.file(path, bytes)) return false;
                    for (const u8 b : bytes) out.push(b);
                    return true;
                };
                // Pottery has its shards in a second file
                const usize end = context.path().find("_shards.glb");
                const bool shards = end != StringView::kNotFound;
                const String name = String::format("%s.glb", String(platform::pathFileName(context.path().substr(0, shards ? static_cast<u32>(end) : 0))).cStr());
                const bool read = (!shards || geometry::loadModel(name.view(), file, whole, &error)) &&
                                  geometry::readModel(context.path(), context.data(), file, data, &error);
                if (context.waiting()) return false;
                return read && shatter(shards ? whole : data, shards ? &data : nullptr, shape, &error) ? true : context.fail("%s", error.cStr());
            },
        .finish =
            [](BreakableShape& shape, void* user) {
                Engine& e = *static_cast<Engine*>(user);
                shape.show(e.headless() ? nullptr : &e.scene());
                return true;
            },
        .user = &engine,
    });
    m_fire = basics::makeCampfire(), m_candle = basics::makeCandle();
    m_flame = basics::makeFlames({.wide = 0.12f, .high = 0.42f});
    m_smoke = {};
    m_smoke.loops = true;
    render::EffectEmitter& smoke = m_smoke.emitters.emplace();
    smoke.rate = 5.0f, smoke.duration = 4.0f, smoke.capacity = 48, smoke.extent = {0.15f, 0, 0}, smoke.spread = 0.15f, smoke.lifetime = {4.0f, 7.0f}, smoke.speed = {0.7f, 1.2f};
    smoke.size = {0.5f, 2.6f}, smoke.additive = false, smoke.lit = true, smoke.gravity = {0.12f, 0.12f, 0}, smoke.turbulence = 0.4f;
    const render::LifeCurve<LinearColor>::Key gray[] = {{0, {0.4f, 0.4f, 0.42f, 0}}, {0.15f, {0.42f, 0.42f, 0.44f, 0.28f}}, {1, {0.6f, 0.6f, 0.62f, 0}}};
    smoke.color.set(gray);
    // Under a roof: flames that fit into a fireplace, sparks that stay in it, and no smoke: that leaves by the chimney
    m_hearth = basics::makeFlames({.wide = 0.27f, .high = 0.7f, .embers = false});
    render::EffectEmitter& sparks = m_hearth.emitters.emplace();
    sparks.rate = 5.0f, sparks.duration = 4.0f, sparks.capacity = 8, sparks.extent = {0.2f, 0, 0}, sparks.spread = 0.4f, sparks.lifetime = {0.4f, 0.9f}, sparks.speed = {0.4f, 1.0f}, sparks.gravity = {0, 0.3f, 0}, sparks.turbulence = 2.0f, sparks.size = {0.014f, 0.005f};
    sparks.color = {LinearColor{1, 0.6f, 0.2f, 1}, LinearColor{1, 0.2f, 0.03f, 0}}, sparks.intensity = 2500.0f;
    m_calm = basics::makeFlames({.wide = 0.12f, .high = 0.42f, .embers = false});
    // Smoke that is gone within kWispRoom over where it begins: 0.6 m of rising at most, and half of its last size
    m_wisp = {};
    m_wisp.loops = true;
    render::EffectEmitter& wisp = m_wisp.emitters.emplace();
    wisp.rate = 2.5f, wisp.duration = 4.0f, wisp.capacity = 6, wisp.extent = {0.08f, 0, 0}, wisp.spread = 0.1f, wisp.lifetime = {1.1f, 1.7f}, wisp.speed = {0.2f, 0.35f}, wisp.drag = 0.3f;
    wisp.size = {0.22f, 0.7f}, wisp.additive = false, wisp.lit = true, wisp.gravity = {}, wisp.turbulence = 0.15f;
    const render::LifeCurve<LinearColor>::Key thin[] = {{0, {0.4f, 0.4f, 0.42f, 0}}, {0.2f, {0.42f, 0.42f, 0.44f, 0.2f}}, {1, {0.6f, 0.6f, 0.62f, 0}}};
    wisp.color.set(thin);
    m_lit = {};
    m_splash = basics::makeSplash(0.5f, 23);
    constexpr LinearColor kStraw{0.66f, 0.54f, 0.26f, 1};
    m_chaff = basics::makeSplinters(kStraw, 40, 0.012f, 3.2f);
    basics::addDust(m_chaff, kStraw, 7, 0.55f, 0.22f, 1.1f, 0.2f);
#ifdef NT_PACK_FOLDER
    return mountGameAssets(engine.assets(), NT_PACK_FILE, NT_PACK_FOLDER);
#else
    return mountGameAssets(engine.assets(), NT_PACK_FILE);
#endif
}

void ModelLibrary::clear() {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    for (const Placed& p : m_placed) {
        if (world.alive(p.entity)) world.destroyRecursive(p.entity);
    }
    m_placed.clear(), m_breaking.clear(), m_lids.clear(), m_filled.clear(), m_waiting = 0;
    // What is drawn still shows them until the next frame
    for (const Paint& paint : m_paints) m_retired.push(Retired{paint.id, 0});
    m_paints.clear();
}

void ModelLibrary::update(Vec3 seen) {
    if (!m_engine) return;
    m_seen = seen, m_turn = (m_turn + 1) % 16;
    ecs::World& world = m_engine->world();
    for (u32 i = m_retired.size(); i-- > 0;) {
        if (++m_retired[i].updates < 4) continue;
        m_engine->scene().removeMaterial(m_retired[i].material);
        m_retired[i] = m_retired.back(), m_retired.pop();
    }
    m_painting = 0;
    for (Paint& paint : m_paints) {
        if (const bool cold = m_frost >= 0.4f && paint.winter; cold && !paint.winter.get() && paint.winter.state() != asset::AssetState::Failed) ++m_painting;
        else if ((cold && paint.winter.get() != nullptr) != paint.wintry) {
            paint.wintry = !paint.wintry;
            if (paint.ready) this->paint(paint);
        }
        if (paint.ready) continue;
        if (!paint.file.get()) {
            if (paint.file.state() != asset::AssetState::Failed) ++m_painting;
            continue;
        }
        this->paint(paint);
        paint.ready = true;
    }
    m_waiting = 0;
    for (u32 i = m_breaking.size(); i-- > 0;) {
        Breaking& b = m_breaking[i];
        const bool gone = !world.alive(b.entity) || b.shape.state() == asset::AssetState::Failed;
        if (!gone && !b.shape.get()) {
            ++m_waiting;
            continue;
        }
        if (!gone) {
            const BreakableShape& shape = *b.shape.get();
            const bool up = b.opens && shape.opens; // it was opened before it was there
            Breakable breakable{up ? &shape.open : &shape.model, b.how};
            if (!m_engine->headless()) {
                for (const String& name : shape.materials) breakable.materials.push(name.empty() ? render::kInvalidId : materialFor(name.view(), b.luck, b.tints.span()));
            }
            if (shape.opens) {
                Lid& lid = m_lids.emplace();
                lid.entity = b.entity, lid.shape = b.shape, lid.up = up;
                if (up) raise(lid, breakable.materials.span());
            }
            if (shape.holds) m_filled.push(Filled{b.entity, b.shape});
            world.add(b.entity, move(breakable));
            const Smashable* const thing = world.get<Smashable>(b.entity);
            if (LocalTransform* const fire = thing && shape.fires.size() == 1 && world.alive(thing->light) ? world.getMut<LocalTransform>(thing->light) : nullptr) fire->value.translation = shape.fires[0];
        }
        m_breaking[i] = move(m_breaking.back()), m_breaking.pop();
    }
    // What held water or straw lets it go when the first piece comes off: it was seen with the whole thing, and is no piece
    for (u32 i = m_filled.size(); i-- > 0;) {
        const Filled& filled = m_filled[i];
        const bool there = world.alive(filled.entity);
        physics::Destructible* const whole = there ? m_engine->destructibleOf(filled.entity) : nullptr;
        if (there && (!whole || whole->groupCount() == 1)) continue; // one thing still, or the engine has not made it yet
        // What lay on it falls
        for (const u32 piece : filled.shape.get()->rests) {
            if (!whole || &whole->data() != &filled.shape.get()->model.data() || whole->groupOf(piece) == physics::Destructible::kGone) continue;
            physics::StrikeDesc loose;
            loose.point = whole->piecePose(piece).position, loose.radius = 0.02f, loose.pieces = 1;
            whole->strike(loose);
        }
        const WorldTransform* const where = whole ? world.get<WorldTransform>(filled.entity) : nullptr;
        if (where && !m_engine->headless()) {
            const Aabb &liquid = filled.shape.get()->liquid, &straw = filled.shape.get()->straw;
            if (liquid.min.x <= liquid.max.x) {
                const Vec3 size = liquid.max - liquid.min, at = where->matrix.transformPoint(liquid.center());
                m_engine->effects().play(basics::makeSpill(max(size.x, size.z)), at);
                m_engine->playAt(at, m_splash, 0.5f, 1.15f);
            }
            if (straw.min.x <= straw.max.x) m_engine->effects().play(m_chaff, where->matrix.transformPoint(straw.center()));
        }
        m_filled[i] = move(m_filled.back()), m_filled.pop();
    }
    // Lids that go up turn about their hinges, and stay there
    const f32 dt = static_cast<f32>(m_engine->time().delta);
    for (u32 i = m_lids.size(); i-- > 0;) {
        Lid& lid = m_lids[i];
        if (!world.alive(lid.entity)) {
            m_lids[i] = move(m_lids.back()), m_lids.pop();
            continue;
        }
        if (!lid.up) continue;
        const BreakableShape& shape = *lid.shape.get();
        // In pieces, the lid lies among them. (Until the engine has made the open thing, the one before is still there)
        const physics::Destructible* const whole = m_engine->destructibleOf(lid.entity);
        if (whole && &whole->data() == &shape.open.data() && whole->groupCount() != 1) {
            if (!lid.shown.isNull() && world.alive(lid.shown)) world.destroy(lid.shown);
            lid.shown = {}, lid.age = lid.seconds;
            continue;
        }
        if (lid.age >= lid.seconds) continue;
        lid.age = min(lid.age + dt, lid.seconds);
        if (LocalTransform* const at = !lid.shown.isNull() && world.alive(lid.shown) ? world.getMut<LocalTransform>(lid.shown) : nullptr) at->value.rotation = Quat::fromAxisAngle(shape.axis, -shape.lifts * lifted(lid));
    }
    // (Rooms and furniture are placed on the way: new ones come at the end)
    for (u32 i = 0; i < m_placed.size(); ++i) {
        if (!world.alive(m_placed[i].entity)) { // somebody took it away
            m_placed[i] = move(m_placed.back()), m_placed.pop(), --i;
            continue;
        }
        if (m_placed[i].model) {
            if (m_placed[i].model.get()) {
                Placed one = move(m_placed[i]);
                m_placed[i] = Placed{}, m_placed[i].entity = one.entity;
                arrive(one);
                m_placed[i] = move(one);
            } else if (m_placed[i].model.state() == asset::AssetState::Failed) m_placed[i].model.reset();
            else ++m_waiting;
        }
        if (!m_placed[i].rooms && (!m_placed[i].distant || i % 16 != m_turn)) continue;
        const Placed& p = m_placed[i];
        const WorldTransform* const at = world.get<WorldTransform>(p.entity);
        const f32 far = at ? distance(at->matrix.transformPoint({}), seen) - p.reach : 1e9f;
        if (p.distant && at && (p.isFar ? far < farFrom : far > farFrom * 1.12f) && !p.model) {
            m_placed[i].isFar = !p.isFar;
            m_placed[i].model = load(p.kind, p.version, p.isFar ? StringView("_far") : StringView());
        }
        if (!p.rooms) continue;
        if (p.inside.isNull() && far < roomsNear) {
            const u32 kind = p.kind, version = p.version, luck = p.luck;
            const Entity inside = world.create(LocalTransform{}), house = p.entity;
            ecs::setParent(world, inside, house);
            Placed rooms;
            rooms.entity = inside, rooms.kind = kind, rooms.version = version, rooms.luck = luck, rooms.tints = p.tints, rooms.furnishes = true;
            rooms.model = load(kind, version, "_inside");
            m_placed[i].inside = inside;
            m_placed.push(move(rooms));
        } else if (!p.inside.isNull() && far > roomsFar) {
            if (world.alive(p.inside)) world.destroyRecursive(p.inside);
            m_placed[i].inside = {};
        }
    }
}

// --- Things -------------------------------------------------------------------------------------------------------------

asset::AssetHandle<Model> ModelLibrary::load(u32 kind, u32 version, StringView extra) {
    if (!m_engine || kind >= kKindCount || version == 0) return {};
    return m_engine->assets().load<Model>(String::format("Models/%s_%u%s.glb", kKinds[kind].name, version, String(extra).cStr()).view());
}

Entity ModelLibrary::place(u32 kind, u32 luck, const Transform& at, const Wish& wish) {
    if (!m_engine || kind >= kKindCount) return {};
    ecs::World& world = m_engine->world();
    Placed placed;
    placed.kind = kind, placed.luck = luck, placed.lit = wish.lit, placed.castShadows = wish.castShadows, placed.yields = wish.yields, placed.ceiling = wish.ceiling;
    placed.version = wish.version ? min(wish.version, versionsOf(kind)) : versionBy(kind, luck);
    placed.rooms = wish.rooms && hasExtra(kind, placed.version, Inside);
    placed.distant = wish.distant && wish.parent.isNull() && hasExtra(kind, placed.version, Far);
    for (const Tint& tint : wish.tints) placed.tints.push(tint);
    placed.entity = world.create(LocalTransform{at});
    if (!wish.parent.isNull()) ecs::setParent(world, placed.entity, wish.parent);
    const Aabb box = boundsOf(kind, placed.version);
    placed.reach = max(box.max.x - box.min.x, box.max.z - box.min.z) * 0.5f * at.scale.x;
    if (wish.collides) {
        if (hasExtra(kind, placed.version, Solid)) {
            ColliderAsset solid;
            solid.collider = m_engine->assets().load<physics::ShapeData>(String::format("Models/%s_%u.collider", kKinds[kind].name, placed.version).view());
            if (wish.yields) solid.filter.layers = kYieldingLayer;
            world.add(placed.entity, move(solid));
        } else {
            const Vec3 half = max(box.halfExtents() * at.scale, Vec3{0.02f}); // (shapes do not scale)
            Collider body{physics::Shape::makeBox(half), {}, {}, false};
            if (wish.yields) body.filter.layers = kYieldingLayer;
            const Entity block = world.create(LocalTransform{Transform{box.center(), Quat{}, Vec3{1.0f} / at.scale}}, body);
            ecs::setParent(world, block, placed.entity);
        }
    }
    placed.isFar = placed.distant && distance(at.translation, m_seen) - placed.reach > farFrom;
    placed.model = load(kind, placed.version, placed.isFar ? StringView("_far") : StringView());
    m_placed.push(move(placed));
    return m_placed.back().entity;
}

Entity ModelLibrary::placeBreakable(u32 kind, u32 luck, const Transform& at, const physics::DestructibleDesc& how, const Wish& wish) {
    if (!m_engine || kind >= kKindCount) return {};
    Breaking& b = m_breaking.emplace();
    b.entity = m_engine->world().create(LocalTransform{at});
    if (!wish.parent.isNull()) ecs::setParent(m_engine->world(), b.entity, wish.parent);
    b.luck = luck, b.how = how;
    for (const Tint& tint : wish.tints) b.tints.push(tint);
    const u32 version = wish.version ? min(wish.version, versionsOf(kind)) : versionBy(kind, luck);
    b.shape = m_engine->assets().load<BreakableShape>(String::format("Models/%s_%u%s.glb", kKinds[kind].name, version, hasExtra(kind, version, Shards) ? "_shards" : "").view());
    bool known = false;
    for (const asset::AssetHandle<BreakableShape>& shape : m_shapes) known = known || shape == b.shape;
    if (!known) m_shapes.push(b.shape);
    return b.entity;
}

bool ModelLibrary::open(Entity placed, f32 seconds) {
    if (!m_engine) return false;
    for (Breaking& b : m_breaking) {
        if (b.entity == placed) return b.opens = true; // (not there yet: it comes open)
    }
    ecs::World& world = m_engine->world();
    for (Lid& lid : m_lids) {
        if (lid.entity != placed) continue;
        Breakable* const breakable = world.alive(placed) ? world.getMut<Breakable>(placed) : nullptr;
        if (lid.up || !breakable) return false;
        const BreakableShape& shape = *lid.shape.get();
        // Only while it still is one thing. (What lay in it may have come loose, and is taken now)
        if (const physics::Destructible* const whole = m_engine->destructibleOf(placed)) {
            for (u32 piece = 0; piece < whole->data().pieces().size(); ++piece) {
                if (piece != shape.lootPiece && whole->groupOf(piece) != whole->groupOf(shape.lidPiece)) return false;
            }
        }
        lid.up = true, lid.seconds = max(seconds, 0.0f), lid.age = 0.0f;
        // The engine makes its body anew in the next step: as it breaks when it is open, and shown without the lid
        breakable->model = &shape.open;
        raise(lid, (breakable->materials.empty() ? shape.model.materials() : breakable->materials).span());
        return true;
    }
    return false;
}

bool ModelLibrary::opened(Entity placed) const {
    for (const Breaking& b : m_breaking) {
        if (b.entity == placed) return b.opens;
    }
    for (const Lid& lid : m_lids) {
        if (lid.entity == placed) return lid.up;
    }
    return false;
}

f32 ModelLibrary::lifted(Entity placed) const {
    for (const Lid& lid : m_lids) {
        if (lid.entity == placed) return lid.up ? lifted(lid) : 0.0f;
    }
    return opened(placed) ? 1.0f : 0.0f;
}

// Thrown open, and slower towards the end
f32 ModelLibrary::lifted(const Lid& lid) const {
    const f32 part = lid.seconds > 0.0f ? saturate(lid.age / lid.seconds) : 1.0f;
    return part * (2.0f - part);
}

// The lid alone, on the thing: it turns about its hinge. Without a picture only the time passes
void ModelLibrary::raise(Lid& lid, Span<const render::MaterialId> materials) {
    const BreakableShape& shape = *lid.shape.get();
    if (shape.lid == render::kInvalidMesh) return;
    ecs::World& world = m_engine->world();
    MeshRenderer alone;
    alone.mesh = shape.lid;
    for (const render::MaterialId material : materials) alone.materials.push(material);
    lid.shown = world.create(LocalTransform{Transform{shape.hinge, Quat::fromAxisAngle(shape.axis, -shape.lifts * lifted(lid)), Vec3{1.0f}}}, move(alone));
    ecs::setParent(world, lid.shown, lid.entity);
}

void ModelLibrary::remove(Entity entity) {
    for (u32 i = 0; i < m_placed.size(); ++i) {
        if (m_placed[i].entity != entity) continue;
        if (m_engine->world().alive(entity)) m_engine->world().destroyRecursive(entity);
        m_placed[i] = move(m_placed.back()), m_placed.pop();
        return;
    }
}

void ModelLibrary::arrive(Placed& placed) {
    ecs::World& world = m_engine->world();
    const Model& model = *placed.model.get();
    const bool first = !world.has<ModelAsset>(placed.entity);
    ModelAsset shown(placed.model);
    shown.looks = looksOf(model, placed.luck, placed.tints, placed.kind);
    shown.castShadows = placed.castShadows, shown.yields = placed.yields;
    world.add(placed.entity, move(shown));
    if (placed.lit && first) light(model, placed);
    if (placed.furnishes && first) furnish(model, placed.entity, placed.luck);
    placed.model.reset();
}

void ModelLibrary::light(const Model& model, const Placed& placed) {
    ecs::World& world = m_engine->world();
    const StringView whole = kindName(placed.kind), kind = whole.substr(static_cast<u32>(whole.find("/")) + 1);
    static constexpr const char* const kOpen[] = {"Campfire", "Hearth", "Forge", "CharcoalPile", "CookSpit", "Camp"};
    static constexpr const char* const kSmall[] = {"Candle", "Chandelier", "AlchemyTable", "BookPile", "Desk", "Scrolls", "Altar", "Shrine", "Temple"};
    const bool open = startsWithAny(kind, kOpen), small = startsWithAny(kind, kSmall), rooms = placed.furnishes;
    // Rooms have their ceilings over them: whatever burns in one burns under a roof
    const f32 ceiling = rooms ? kRoomHigh : placed.ceiling;
    u32 burning = 0;
    model.forEachNode([&](StringView name, const Transform& at) {
        const bool fire = name.startsWith("fire"), lamp = name.startsWith("light"), smoke = name.startsWith("smoke");
        if (!fire && !lamp && !smoke) return;
        const Entity here = world.create(LocalTransform{Transform::fromTranslation(at.translation)});
        ecs::setParent(world, here, placed.entity);
        if (smoke) {
            const Smoke rises = smokeUnder(ceiling, at.translation.y);
            m_lit.plumes += rises == Smoke::Plume, m_lit.wisps += rises == Smoke::Wisp;
            if (rises != Smoke::None && !m_engine->headless()) world.add(here, EffectPlayer{rises == Smoke::Plume ? &m_smoke : &m_wisp});
            return;
        }
        // A fire in the open has its own smoke and sparks that fly high: not below a ceiling
        const bool large = fire && !small && (open || rooms);
        m_lit.open += large && ceiling <= 0.0f, m_lit.roofed += large && ceiling > 0.0f;
        if (fire && !m_engine->headless()) world.add(here, EffectPlayer{small ? &m_candle : large ? (ceiling > 0.0f ? &m_hearth : &m_fire) : ceiling > 0.0f ? &m_calm : &m_flame});
        // One light is enough for all candles of a stand
        if (small && burning++ > 0) return;
        // Under the sky a night has a moon that one can see by, far brighter than a real one: beside it a fire of its real strength
        // would light nobody. By day it makes no difference
        const bool outside = ceiling <= 0.0f && !rooms;
        const f32 nits = (small ? 60.0f : fire && (open || rooms) ? 380.0f : fire ? 240.0f : 130.0f) * (outside ? 28.0f : 1.0f);
        LightSource glow;
        glow.light.color = fire ? LinearColor{1, 0.58f, 0.28f, 1} : LinearColor{1, 0.76f, 0.46f, 1};
        glow.light.range = (small ? 5.0f : fire ? 9.0f : 7.0f) * (outside ? 1.4f : 1.0f), glow.light.intensity = nits, glow.light.castShadows = false;
        // A candle that stands on the floor would burn a white spot into it: its light comes from over it, and is weaker
        const bool low = small && at.translation.y < 0.6f;
        if (low) glow.light.intensity *= 0.35f;
        const Entity from = low ? world.create(LocalTransform{Transform::fromTranslation({at.translation.x, 0.8f, at.translation.z})}) : here;
        if (low) ecs::setParent(world, from, placed.entity);
        world.add(from, glow);
        if (fire) world.add(from, LightFlicker{.intensity = glow.light.intensity, .amount = small ? 0.4f : 1.0f, .phase = static_cast<f32>(mixLuck(placed.luck, burning) % 100u)});
    });
}

// put_Table: a table of any kind stands here
void ModelLibrary::furnish(const Model& model, Entity parent, u32 luck) {
    struct Put {
        u32 kind;
        Transform at;
    };
    Array<Put> puts;
    model.forEachNode([&](StringView name, const Transform& at) {
        if (!name.startsWith("put_")) return;
        StringView kind = name.substr(4);
        if (const usize dot = kind.find("."); dot != StringView::kNotFound) kind = kind.substr(0, static_cast<u32>(dot));
        const u32 found = findKind(kind);
        if (found == kNoKind) return NT_LOG_WARNING("Models", "There is no '%s' to put into a room", String(kind).cStr());
        puts.push(Put{found, at});
    });
    for (u32 i = 0; i < puts.size(); ++i) place(puts[i].kind, mixLuck(luck, i + 1), puts[i].at, {.yields = true, .ceiling = kRoomHigh, .parent = parent});
}

} // namespace nt::packs::models
