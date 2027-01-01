#pragma once

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Customization/Traits.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>

// People from the parts in this pack: heads, hair, bodies, clothes and what they carry on their belts, put together by the same
// words as the bodies that the engine grows (FolkLook). Chance chooses among the versions of each part. Animals and monsters
// (CreatureLook) come whole, in several versions too.
//
//   Wardrobe wardrobe;  wardrobe.create(engine);
//   PersonKit kit;
//   wardrobe.dress(look, luck, kit);                    // can be used at once
//   person.create(engine, kit, feet, yaw, look.height); // seen as soon as all parts have arrived
//   each frame:         wardrobe.update();
//
// Somebody may also have a configuration of their own (Customization/Config.h, as JSON): species, build, face, hair, skin and all
// the rest. The look then only says what they wear. The catalog of what can be chosen is in Assets/Customization.
//
//   wardrobe.dress(look, luck, kit, "{\"species\": \"elf\", \"sex\": \"female\", \"set\": {\"hair.style\": \"braid\"}}");
//
// Dressing the same kit again changes those who wear it, bones too: PersonKit::revision counts.
//
// Without the files of the pack, people get the bodies that the engine grows.
namespace nt::packs::models {

struct Belongings;
namespace skin { class Studio; }
struct CatalogText {
    String text;
};

class Wardrobe {
public:
    Wardrobe();
    ~Wardrobe();
    void create(runtime::Engine& engine);
    // The kit must stay where it is until it is complete, or forget() is called.
    void dress(const characters::FolkLook& look, u32 luck, characters::PersonKit& kit);
    void dress(const characters::CreatureLook& look, u32 luck, characters::CreatureKit& kit);
    void dress(const characters::FolkLook& look, u32 luck, characters::PersonKit& kit, StringView config);
    void forget(const void* kit);
    // Nobody wears it anymore: the materials and pictures that were made for this one go, too. Before the kit goes.
    void release(const characters::PersonKit& kit);
    // What can be chosen; null until its files are there
    const custom::Catalog* catalog();
    // What a game adds to the catalog, changes and turns off (Customization/Catalog.h), as JSON
    void extend(StringView json); // and what is drawn on skin, {"designs": {"myRose": "1s3 M…"}}: People/Stamps.h
    void update();
    u32 waiting() const { return m_orders.size() + (m_tailoring ? 1u : 0u); } // those who are not complete
    // Recorded walks, runs and blows for people (Motions/Human.motions); null until they have arrived. Every kit that is
    // dressed gets them.
    const characters::MotionSet* motions() const { return m_motions ? m_motions.get() : nullptr; }

private:
    struct Piece {
        u32 kind = kNoKind, version = 1;
        asset::AssetHandle<runtime::Model> model;
    };
    struct Order {
        characters::PersonKit* kit = nullptr; // one of the two
        characters::CreatureKit* creature = nullptr;
        characters::FolkLook look;
        u32 luck = 0;
        bool snake = false; // the beast is meant to have one for a tail: its bones are those of its breed
        Array<Piece> pieces;
        String config; // of somebody who has one, and what it comes to when the catalog is there
        UniquePtr<custom::Traits> traits;
    };
    struct Owned;
    struct Discarded;
    struct Tailoring;
    static constexpr f64 kTailorTime = 0.0018; // seconds of a frame, and the step that is being done then
    void begin(Order& order);
    bool tailor(Tailoring& all);
    Order giveUp(); // what is being tailored
    void forgetOrders(const void* kit);
    void discard(Belongings&& things);
    void sew(const Order& order);
    void raise(const Order& order);
    void show(const geometry::Mesh& mesh, const Array<render::MaterialId>& materials, f32 clear = 0.0f, f32 spirit = 0.0f);

    runtime::Engine* m_engine = nullptr;
    ModelLibrary m_library; // of its own: places let go of theirs when they end
    bool m_stocked = false;
    Array<Order> m_orders;
    UniquePtr<Tailoring> m_tailoring;
    asset::AssetHandle<characters::MotionSet> m_motions;
    animation::Skeleton m_made; // that all parts were modeled for
    Array<asset::AssetHandle<CatalogText>> m_catalogFiles;
    Array<String> m_additions;
    UniquePtr<custom::Catalog> m_catalog;
    bool m_catalogReady = false;
    Array<Owned> m_owned;
    Array<Discarded> m_discarded;
    Array<Piece> m_recent[2]; // the files of those who were made last: a slider that is dragged makes them again and again
    u32 m_latest = 0;
    UniquePtr<skin::Studio> m_studio; // skin and eyes of those who have a configuration
};

// What somebody would wear, as "People/TunicM_3": for tests, and to see what chance does
Array<String> outfitOf(const characters::FolkLook& look, u32 luck);
// Which body fits these words best, as "Beasts/Wolf"; empty: none. `rig` becomes the words that its bones were made with.
StringView breedOf(const characters::CreatureLook& look, u32 luck, characters::CreatureLook& rig);
// All that there are, with the words of their bones
void forEachBreed(FunctionRef<void(StringView kind, const characters::CreatureLook& rig)> each);

} // namespace nt::packs::models
