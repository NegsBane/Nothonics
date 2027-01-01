#pragma once

#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Render/Effects.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Breakable.h>
#include <Nothonics/Runtime/Engine.h>

// Models from files, several versions of each kind: a game says what it wants, and chance says how it looks.
//
//   ModelLibrary models;  models.create(engine);
//   Entity table = models.place("Breakables/Table", luck, Transform::fromTranslation({2, 0, 3}));
//   engine.scene().addInstance(floor, models.material("Ground_Planks_1"), ...);
//   each frame:           models.update(whereThePlayerIs);
//   at the end:           models.clear();                 // while the engine is still there
//
// Nothing waits: entities and materials are there at once, and look right as soon as their files have arrived. The same luck
// always gives the same version and colors. What there is, and the rules for more: README.md of this pack.
namespace nt::packs::models {

// What is known without loading anything
inline constexpr u32 kNoKind = 0xFFFFFFFFu;
u32 kinds();
u32 findKind(StringView name);        // "Trees/Oak"; also without the group, "Oak", if that is clear. kNoKind: there is none
StringView kindName(u32 kind);
u32 versionsOf(u32 kind);
Aabb boundsOf(u32 kind, u32 version); // versions start at 1
enum Extra : u32 { Far = 1, Inside = 2, Solid = 4, Shards = 8 };
bool hasExtra(u32 kind, u32 version, Extra extra); // a simpler one for the distance, rooms, a shape to walk on, or what it breaks into
u32 versionBy(u32 kind, u32 luck);
u32 mixLuck(u32 luck, u32 more); // another number that looks like chance

// The color of a part that is made to be colored: "Cloth@main" has the slot "main".
struct Tint {
    Name slot;
    u32 color; // sRGB; white leaves the material as it is
};

struct Wish {
    Span<const Tint> tints{}; // for slots that are not named, chance chooses among colors that fit the material
    u32 version = 0;         // 0: by chance
    bool collides = true;    // with the shape for it, or a box of the size of the model
    bool lit = true;         // fire burns and lamps shine where the model has a place for them
    bool rooms = true;       // buildings: rooms and furniture when somebody is near
    bool castShadows = true;
    bool distant = true;     // the simpler one takes its place in the distance, if there is one
    // It gives way where it hides whom a camera follows, and the camera passes it (Engine::seeThrough): for what stands about,
    // as tents, arches, posts and trees, and not for walls and rock
    bool yields = false;
    // Meters from its foot up to the ceiling or roof that it stands under; 0: under the sky. Under one, a fire burns small
    // and without a plume, and smoke is a wisp that is gone well below the ceiling, or none where there is no room for
    // that: nothing rises through a floor. (The smoke of a hearth leaves by the chimney: a `smoke` node on the roof.)
    f32 ceiling = 0.0f;
    ecs::Entity parent{};
};

// What a `smoke` node makes. Under the sky a plume. Under a ceiling a wisp, if it has room over the node to be gone below
// the ceiling, and nothing otherwise: the top of a stove's pipe, a forge's hood. Heights in meters over the thing's foot.
enum class Smoke : u8 { None, Wisp, Plume };
inline constexpr f32 kWispRoom = 1.1f; // how far over its node a wisp is seen at most
constexpr Smoke smokeUnder(f32 ceiling, f32 node) { return ceiling <= 0.0f ? Smoke::Plume : ceiling - node >= kWispRoom ? Smoke::Wisp : Smoke::None; }

struct BreakableShape;

class ModelLibrary {
public:
    static constexpr const char* const kWintered[] = {"Plants_Herb", "Plants_Heath", "Plants_Bloom", "Plants_Reed", "Plants_Grain", "Plants_Grass", "Plants_Frond", "Plants_TreesFar"}; // materials with a picture for the winter, <name>Winter
    static constexpr u32 kYieldingLayer = 8; // of the bodies of what yields; create() tells the engine
    // False if the files of the pack are not there; everything else works then, but nothing is seen.
    bool create(runtime::Engine& engine);
    // Takes away what was placed, and lets go of all materials: nothing may use them anymore.
    void clear();
    // Once per frame: what has arrived, and rooms around `seen`.
    void update(Vec3 seen);

    ecs::Entity place(u32 kind, u32 luck, const Transform& at, const Wish& wish = {});
    ecs::Entity place(StringView kind, u32 luck, const Transform& at, const Wish& wish = {}) { return place(findKind(kind), luck, at, wish); }
    // One that breaks into its boards, staves or shards. It gets its Breakable, as `how` says, when its file has arrived. If it
    // has a Smashable with a light, that light goes to where its fire is. Take it away with destroyRecursive.
    // Water in it, and the straw that apples lie on, are no pieces (README.md, rule 5): they are there while the thing is
    // whole. When the first piece comes off the water splashes away and the straw flies up, and both are gone.
    ecs::Entity placeBreakable(u32 kind, u32 luck, const Transform& at, const physics::DestructibleDesc& how, const Wish& wish = {});
    // A breakable with a lid, a chest, lifts it in so many seconds; 0: it stands open at once. What lay in it is gone with
    // that, and it breaks as before, open or shut. False: it has no lid, or is open or broken already.
    bool open(ecs::Entity placed, f32 seconds = 0.5f);
    bool opened(ecs::Entity placed) const; // its lid is up, or on its way there
    f32 lifted(ecs::Entity placed) const;  // how far, from 0 to 1
    void remove(ecs::Entity placed);
    // Of the library, by name ("WoodOak"), times a color. The same one for the same wish.
    render::MaterialId material(StringView name, u32 color = 0xFFFFFF) { return material(name, color, 0); }
    // The picture that all trees share in the distance (Plants_TreesFar), for one kind of them: oaks and firs have greens of their
    // own, and each becomes white in winter as it does nearby
    render::MaterialId farTrees(StringView kind, u32 color = 0xFFFFFF) { return material("Plants_TreesFar", color, leavesOf(kind)); }
    static u32 leavesOf(StringView kind); // which of its few sorts of leaves "Trees/Oak" has, from 1 on. 0: it is no tree
    static constexpr u32 kLeaves = 6;     // so many sorts, with 0
    // For a material of a model: its name with the slot, "Cloth@main".
    render::MaterialId materialFor(StringView named, u32 luck, Span<const Tint> tints);
    // A shader of this pack, which the renderer gets the first time it is asked for. The standard one if it cannot be used
    render::MaterialShaderId shader(const char* name, const render::MaterialShaderCode& code);
    // To show a model without entities, or many times
    asset::AssetHandle<runtime::Model> load(u32 kind, u32 version, StringView extra = {});
    Array<render::MaterialId> looksOf(const runtime::Model& model, u32 luck, Span<const Tint> tints = {}, u32 kind = kNoKind); // kind: of a tree, for its leaves far away

    u32 waiting() const { return m_waiting; } // models that have not arrived
    u32 painting() const { return m_painting; } // materials whose pictures have not arrived: they are plain until then
    u32 placed() const { return m_placed.size(); }
    // What has been lit since create(): smoke that rises into the sky and smoke that stays below a ceiling, fires with a
    // plume of their own (a campfire) and fires as they burn under a roof. Counted also when nothing is drawn.
    struct Lit {
        u32 plumes = 0, wisps = 0, open = 0, roofed = 0;
    };
    const Lit& lit() const { return m_lit; }
    // Snow on leaves and needles, from 0 to 1. Flowers and herbs are dry then, with snow on their heads, from half of it on
    void frost(f32 much);
    // How bright a material of the library glows, against how it was made: panes by day and by night. "Works_PaneDay"
    void shine(StringView material, f32 much);
    f32 farFrom = 70.0f;                     // where simpler ones take over
    f32 roomsNear = 26.0f, roomsFar = 40.0f; // where rooms appear and go again, meters from the middle of the building

private:
    render::MaterialId material(StringView name, u32 color, u32 leaves);
    struct Paint {
        String name;
        u32 color;
        u32 leaves; // of the trees far away: leavesOf()
        render::MaterialId id;
        asset::AssetHandle<runtime::RenderMaterial> file, winter; // winter: how it looks under snow, if it has a picture for that
        bool ready = false, wintry = false;                       // wintry: that is what is shown
    };
    struct Placed {
        ecs::Entity entity;
        u32 kind = kNoKind, version = 1, luck = 0;
        Array<Tint> tints;
        bool lit = true, rooms = false, castShadows = true, furnishes = false, yields = false;
        f32 ceiling = 0.0f; // Wish::ceiling
        asset::AssetHandle<runtime::Model> model; // until it has arrived
        ecs::Entity inside;
        f32 reach = 0.0f;
        bool distant = false, isFar = false; // has a simpler one, and it is shown or on its way
    };
    struct Breaking {
        ecs::Entity entity;
        u32 luck = 0;
        Array<Tint> tints;
        physics::DestructibleDesc how;
        asset::AssetHandle<BreakableShape> shape;
        bool opens = false; // as soon as it is there
    };
    struct Lid { // of a breakable that can be opened
        ecs::Entity entity, shown; // shown: the lid alone, once it is up or on its way
        asset::AssetHandle<BreakableShape> shape;
        f32 seconds = 0.0f, age = 0.0f;
        bool up = false; // open, or on its way
    };
    struct Filled { // a breakable with water or straw in it, until it breaks
        ecs::Entity entity;
        asset::AssetHandle<BreakableShape> shape;
    };
    struct Shine {
        String name;
        f32 much;
    };
    struct Shader {
        const char* name;
        render::MaterialShaderId id;
    };
    struct Retired {
        render::MaterialId material;
        u32 updates;
    };
    void arrive(Placed& placed);
    void paint(const Paint& paint);
    void chill(Paint& paint);
    void furnish(const runtime::Model& model, ecs::Entity parent, u32 luck);
    void light(const runtime::Model& model, const Placed& placed);
    void raise(Lid& lid, Span<const render::MaterialId> materials);
    f32 lifted(const Lid& lid) const;

    runtime::Engine* m_engine = nullptr;
    Array<Paint> m_paints;
    Array<Placed> m_placed;
    Array<Retired> m_retired;
    Array<Shader> m_shaders;
    Array<Breaking> m_breaking; // that have not arrived
    Array<Lid> m_lids;
    Array<Filled> m_filled;
    Array<asset::AssetHandle<BreakableShape>> m_shapes; // broken pieces show them until the end
    u32 m_waiting = 0, m_turn = 0, m_painting = 0;
    f32 m_frost = 0.0f;
    Array<Shine> m_shines;
    Vec3 m_seen{};
    Lit m_lit;
    render::EffectDesc m_fire, m_flame, m_candle, m_smoke, m_chaff;
    render::EffectDesc m_hearth, m_calm, m_wisp; // under a roof: a fire in its place, a flame without sparks, smoke that does not rise far
    audio::Sound m_splash; // of water that a broken barrel lets go
};

} // namespace nt::packs::models
