#pragma once

#include "Making.h"

// What a head is like, for those who put something on it: hairlines, beards, horns, piercings, paint.
//
// All heads for people with a configuration (People/HeadOwn…) are one net of triangles, laid over many faces by
// Blender/PeopleOwn.py. So a place in the picture of the face is the same place in every face (kFaceChart), and each head
// comes with a list of landmarks (Face). Dragon heads have a net of their own, and scales in meters instead of that picture.
//
//   const face::Face plain = face::faceOf(making.traits);        // as it was modeled: where grown things are put
//   const face::Face made = face::shapedFace(making);            // with all sliders, before shape::apply
//   face::Spot spot; face::onSkin(making, face::Place::Horn, 1.0f, spot); // where the right horn sits, and which way is out
//
// Everything is in the space of `made`: meters, y up, -z forward, the right side at +x.
namespace nt::packs::models::face {

struct Face {
    // The eye: middle of the ball, its radius, that of the lids over it, half the width of the opening, how far its outer
    // corner is lifted and how far it looks outwards (radians), and the edges of both lids over the middle at 9 places from the inner
    // corner to the outer one
    Vec3 eye;
    f32 ball, lid, half, tilt, out;
    f32 up[9], low[9];
    Vec3 brow[5]; // from the nose outwards
    f32 browHalf[5]; // half its width there
    Vec3 lips[7], lipTop[7], lipLow[7]; // from the middle to the corner: where they meet, the edge of the upper and of the lower lip
    Vec3 noseRoot, noseBridge, noseTip, noseBase, wing, nostril;
    Vec3 chin, chinLow, jaw, cheekbone, cheek, temple, ear, hairline, crown, back, nape;
    f32 snout; // 0: a face, 1: the head of a dragon
};

// Which head somebody has, and its landmarks as modeled
String headName(const custom::Traits& traits, u32& version);
Face faceOf(const custom::Traits& traits);
Face shapedFace(const Making& making);
// Where something on the head goes. `all`: with the features of the face; without them only the skull moves it, as it does hats
Vec3 moved(const Making& making, Vec3 at, bool all = true);

// A place on the skin of the head as it was modeled
struct Spot {
    Vec3 at, out; // out: a unit vector away from the skin
    Vec2 uv;
};
// The first skin that is met from outside
bool onSkin(const Making& making, Vec3 from, Vec3 towards, Spot& spot);
// Well-known places. side: 1 the right one, -1 the left one
enum class Place : u8 { Horn, HornSide, HornFore, Crown, Forehead, Temple, BrowEnd, NoseBridge, NoseWing, NoseTip, Septum, LipUpper, LipLower, LipCorner, Chin, JawCorner, Cheekbone, Cheek, EarLobe, EarRim, EarTip, Nape };
bool onSkin(const Making& making, Place place, f32 side, Spot& spot);

// The ears are made by the program, so they say themselves where they are (FaceEars.cpp, FaceCrest.cpp): on the edge of one of them,
// from its lowest place (0: the lobe) over the back of its rim to the highest, or to the tip of a pointed one (1)
struct EarSpot {
    Vec3 at;      // as the face finally is, before shape::apply: in the middle of the edge
    Vec3 out;     // away from the ear, in its plane
    Vec3 along;   // along the edge, upwards
    Vec3 face;    // what it turns to whoever looks at it
    f32 thick;    // meters, there
};
// False: there is no ear to be seen, as below a helmet
bool onEar(const Making& making, f32 side, f32 t, EarSpot& spot);
// A place on the upper side of the tongue, near its tip, as the face finally is. False: the mouth is closed
bool onTongue(const Making& making, Spot& spot);

// Where things are in the picture of a human-like face, People_FaceOwn: 0 … 1, from the upper left corner. The face looks out of
// the picture, its right side is on the right (u > 0.5), the left one is its mirror. Distances: Meters says how many meters one
// step from edge to edge is, across and down, at the middle of the face. The names are those of Face.
struct FaceChart {
    Vec2 eyeUp[9], eyeLow[9], eyeFold[9], brow[5], lips[7], lipTop[7], lipLow[7];
    Vec2 noseRoot, noseBridge, noseTip, noseBase, wing, nostril, chin, cheekbone, cheek, temple, ear, hairline, jaw;
    Vec2 meters;
};
extern const FaceChart kFaceChart;
inline constexpr const char* kFaceMaterial = "People_FaceOwn"; // of the slot "People_FaceOwn@skin"

} // namespace nt::packs::models::face
