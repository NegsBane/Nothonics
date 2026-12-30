#pragma once

#include <Nothonics/Packs/Medieval/Breakables.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::packs::medieval {

// Everything that can be smashed, ready to be placed: with the sounds and the dust of its material, and torches that burn.
//
//   MedievalKit kit;                       // must outlive what it has placed
//   kit.make(engine);
//   each frame:  kit.update();             // what has been placed is seen when its model has arrived
//   const Entity crate = kit.place(Kind::Crate, {2, 0, -3}, 0.4f);
//   engine.smashing().strike(crate, {...});  // or a SmashingBlade in the hand of a Fighter
class MedievalKit {
public:
    // The layer of parts that do not stop anybody: for Character::desc.kickLayers and for cameras.
    static constexpr u32 kDebrisLayer = 2;

    bool make(runtime::Engine& engine);
    void update();
    u32 waiting() const { return m_shapes.waiting(); }
    // anchors: what touches this box, in the thing's space, is fixed to the world: the foot of a wall, the back of a torch.
    // luck: which of the models it is; 0: any.
    // A light with its fire is a child of the thing, Smashable::light, and goes where that goes: destroyRecursive takes both.
    runtime::Entity place(Kind kind, Vec3 at, f32 yaw = 0.0f, const Aabb& anchors = Aabb::empty(), u32 luck = 0);
    Aabb boundsOf(Kind kind, u32 luck) const; // of what place() makes with this luck
    Kind kindOf(runtime::Entity entity) const; // of one that is there
    // A chest lifts its lid, and its hinges creak; in 0 seconds it stands open at once, without a sound. What lay in it is
    // gone, and it breaks as before. False: it is no chest of the models, or is open or broken already.
    bool open(runtime::Entity chest, f32 seconds = 0.5f);
    bool opened(runtime::Entity chest) const { return m_shapes.opened(chest); }
    f32 lifted(runtime::Entity chest) const { return m_shapes.lifted(chest); } // how far its lid is up, from 0 to 1

    BreakableKit models;
    runtime::SmashStyle styles[4]; // by Stuff
    runtime::SmashStyle masonry;   // of walls that hold: sparks, and a blade that rings

    render::EffectDesc flame, fire, candle, sparks, burst, splinters, shards, dust, cloud;
    audio::Sound crack[3], shatter[3], crumble[2], clang[2], knock, burning, creak;

private:
    struct Placed { // on the entity
        Kind kind;
    };
    runtime::Engine* m_engine = nullptr;
    models::ModelLibrary m_shapes;
    bool m_stocked = false;
    u32 m_count = 0;
};

} // namespace nt::packs::medieval
