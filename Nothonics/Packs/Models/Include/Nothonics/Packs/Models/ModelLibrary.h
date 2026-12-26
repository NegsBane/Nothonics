#pragma once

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
    ecs::Entity parent{};
};

struct BreakableShape;

class ModelLibrary {
public:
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
    ecs::Entity placeBreakable(u32 kind, u32 luck, const Transform& at, const physics::DestructibleDesc& how, const Wish& wish = {});
    void remove(ecs::Entity placed);
    // Of the library, by name ("WoodOak"), times a color. The same one for the same wish.
    render::MaterialId material(StringView name, u32 color = 0xFFFFFF);
    // For a material of a model: its name with the slot, "Cloth@main".
    render::MaterialId materialFor(StringView named, u32 luck, Span<const Tint> tints);
    // To show a model without entities, or many times
    asset::AssetHandle<runtime::Model> load(u32 kind, u32 version, StringView extra = {});
    Array<render::MaterialId> looksOf(const runtime::Model& model, u32 luck, Span<const Tint> tints = {});

    u32 waiting() const { return m_waiting; } // models that have not arrived
    u32 placed() const { return m_placed.size(); }
    // Snow on leaves and needles, from 0 to 1
    void frost(f32 much);
    // How bright a material of the library glows, against how it was made: panes by day and by night. "Works_PaneDay"
    void shine(StringView material, f32 much);
    f32 farFrom = 70.0f;                     // where simpler ones take over
    f32 roomsNear = 26.0f, roomsFar = 40.0f; // where rooms appear and go again, meters from the middle of the building

private:
    struct Paint {
        String name;
        u32 color;
        render::MaterialId id;
        asset::AssetHandle<runtime::RenderMaterial> file;
        bool ready = false;
    };
    struct Placed {
        ecs::Entity entity;
        u32 kind = kNoKind, version = 1, luck = 0;
        Array<Tint> tints;
        bool lit = true, rooms = false, castShadows = true, furnishes = false;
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
    };
    struct Shine {
        String name;
        f32 much;
    };
    struct Retired {
        render::MaterialId material;
        u32 updates;
    };
    void arrive(Placed& placed);
    void paint(const Paint& paint);
    void furnish(const runtime::Model& model, ecs::Entity parent, u32 luck);
    void light(const runtime::Model& model, const Placed& placed);

    runtime::Engine* m_engine = nullptr;
    Array<Paint> m_paints;
    Array<Placed> m_placed;
    Array<Retired> m_retired;
    Array<Breaking> m_breaking; // that have not arrived
    Array<asset::AssetHandle<BreakableShape>> m_shapes; // broken pieces show them until the end
    u32 m_waiting = 0, m_turn = 0;
    f32 m_frost = 0.0f;
    Array<Shine> m_shines;
    Vec3 m_seen{};
    render::EffectDesc m_fire, m_flame, m_candle, m_smoke;
};

} // namespace nt::packs::models
