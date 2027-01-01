#pragma once

#include "Making.h"

// What others may ask about hair: where stubble and fine hair on the body are, so that skin can be painted with them, and what
// hair makes room for.
namespace nt::packs::models::hair {

// A place on the head that hair stays away from: the foot of a horn, an ear. In the space of `made`: 1.8 m high, looking to -z.
struct Room {
    Vec3 at;
    f32 radius;
    f32 out = 0.0f; // 0: a ball. An ear or a horn: a line from there, that long, to the side
    bool cuts = false; // short hair that grows down to it ends there
    Vec3 tip{};        // of a long ear, if `leaf`: hair lies below it, between the ear and the head
    bool leaf = false;
    bool above = false; // of a ball: it floats over the head, as the turn of a horn does, and hair lies below it
};
// What a game adds to species.horns may say it itself: "room": [[x, y, z, radius], …], one half of the head, the other is mirrored. Ears
// and the horns of this pack are looked up where they are (Hair.cpp)
void roomsOf(const custom::Traits& traits, Array<Room>& rooms);
// Hair that is there already, of any mesh in that space: what lies in a room is pushed aside, or cut where there is no way around.
void makeRoom(geometry::Mesh& mesh, Span<const Room> rooms);

// How much short hair the skin shows at a place of the head, 0 to 1: the shadow of a beard that was shaved, stubble, a shaved head.
// `at` as above. `color`: linear, to be mixed into the skin by that share; in drawn styles as one flat tone.
f32 stubbleAt(const custom::Traits& traits, Vec3 at, Vec3& color);

// Fine hair on the body. Skin paints it as thin strokes; nobody has cards for it.
struct Fine {
    f32 density = 0.0f; // 0 to 1: strokes per area, and how dark they are together
    f32 length = 0.0f;  // of a stroke, meters
    f32 curl = 0.0f;    // 0: straight; 1: a hook
    Vec3 along;         // the direction in which it lies, on the skin
};
Fine fineAt(const custom::Traits& traits, Vec3 at, Vec3 normal);
Vec3 beardColor(const custom::Traits& traits), bodyColor(const custom::Traits& traits); // linear
u32 chestShape(const custom::Traits& traits);  // the number of hair.bodyHairStyle: 0 natural, 1 trail, 2 patch, 3 full
f32 chestAt(u32 shape, Vec3 at);               // how much grows there, from the chest down to the belly

// HairPaint.cpp: gives all that is that short to those who paint skin
void paint(const Making& making);

} // namespace nt::packs::models::hair
