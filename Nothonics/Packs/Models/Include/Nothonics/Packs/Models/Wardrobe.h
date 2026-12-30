#pragma once

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Folk.h>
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
// Without the files of the pack, people get the bodies that the engine grows.
namespace nt::packs::models {

class Wardrobe {
public:
    void create(runtime::Engine& engine);
    // The kit must stay where it is until it is complete, or forget() is called.
    void dress(const characters::FolkLook& look, u32 luck, characters::PersonKit& kit);
    void dress(const characters::CreatureLook& look, u32 luck, characters::CreatureKit& kit);
    void forget(const void* kit);
    void update();
    u32 waiting() const { return m_orders.size(); } // those who are not complete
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
    };
    void sew(const Order& order);
    void raise(const Order& order);
    void show(const geometry::Mesh& mesh, const Array<render::MaterialId>& materials);

    runtime::Engine* m_engine = nullptr;
    ModelLibrary m_library; // of its own: places let go of theirs when they end
    bool m_stocked = false;
    Array<Order> m_orders;
    asset::AssetHandle<characters::MotionSet> m_motions;
};

// What somebody would wear, as "People/TunicM_3": for tests, and to see what chance does
Array<String> outfitOf(const characters::FolkLook& look, u32 luck);
// Which body fits these words best, as "Beasts/Wolf"; empty: none. `rig` becomes the words that its bones were made with.
StringView breedOf(const characters::CreatureLook& look, u32 luck, characters::CreatureLook& rig);
// All that there are, with the words of their bones
void forEachBreed(FunctionRef<void(StringView kind, const characters::CreatureLook& rig)> each);

} // namespace nt::packs::models
