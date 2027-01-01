#pragma once

#include "Head.h"

// How a face is moved: all sliders of face.*, aging and the expression as one map of space. A point of the head, or of what lies
// on it, goes to where move() says. Points are handled in the space of a face: x away from its middle, y up, z forward, from the
// joint of the head; both sides are alike but for the asymmetry.
namespace nt::packs::models::face {

// All of them from -1 to 1, or 0 to 1 for what can only be added. Choices, age and expressions add to the sliders.
struct Knobs {
    f32 headSize = 0, headWidth = 0, headLength = 0, headHeight = 0, headBack = 0, forehead = 0, foreheadSlope = 0, temples = 0, brow = 0, width = 0, length = 0, fullness = 0, asymmetry = 0;
    f32 crest = 0, flatTop = 0, square = 0;
    f32 jawWidth = 0, jawHeight = 0, jawDefinition = 0, chinWidth = 0, chinLength = 0, chinForward = 0, cheekboneHeight = 0, cheekbones = 0, cheeks = 0, cheekHollow = 0, dimples = 0, cleft = 0, sag = 0;
    f32 eyeSize = 0, eyeWidth = 0, eyeHeight = 0, eyeSpacing = 0, eyeDepth = 0, eyeAngle = 0, eyeOpen = 0, lidUpper = 0, lidLower = 0, hood = 0, eyeRound = 0, eyeAlmond = 0, foldless = 0;
    f32 browHeight = 0, browAngle = 0, browArch = 0, browSpacing = 0;
    f32 noseLength = 0, noseWidth = 0, noseForward = 0, bridgeHeight = 0, bridgeWidth = 0, noseHump = 0, noseTip = 0, noseTipAngle = 0, nostrils = 0, nostrilWidth = 0, nostrilShape = 0, noseCrook = 0, noseHook = 0;
    f32 mouthWidth = 0, mouthHeight = 0, mouthPlace = 0, lipUpper = 0, lipLower = 0, lipFull = 0, mouthCorners = 0, smile = 0, bow = 0, heart = 0;
    f32 creases = 0, smileLines = 0, eyeBags = 0, crowsFeet = 0, foreheadLines = 0;
    f32 snoutLength = 0, snoutWidth = 0, snoutHeight = 0, snoutHook = 0, snoutBroadTip = 0, muzzle = 0, muzzleCat = 0, muzzleGoat = 0; // muzzle: how much of one a human-like face has
    // Of the expression: they may differ on both sides, first the right one
    f32 shut[2] = {}, wide[2] = {}, squint[2] = {}; // the upper lid down, both lids open, the lower one up
    f32 corner[2] = {}, stretch[2] = {}, cheek[2] = {}; // corners of the mouth up and outwards, and what they push up
    f32 browIn[2] = {}, browOut[2] = {}, browMid[2] = {}, knit = 0; // brows, up; knit: towards each other
    f32 jaw = 0, upperLip = 0, lowerLip = 0, sneer = 0, pout = 0, tight = 0; // the jaw open; the upper lip up, the lower one down
};
Knobs knobsOf(const custom::Traits& traits);

class Shaper {
public:
    Shaper(const custom::Traits& traits, const animation::Skeleton& made);

    // all: with the features of the face, for what is part of it. Without them only the skull counts, for hats and hair
    // lip: 1 for a point of the upper lip and what is behind it, -1 for the lower one: where they meet the place does not tell
    Vec3 move(Vec3 at, bool all, i32 lip = 0) const;
    // An eye is moved and becomes larger, but keeps its shape: for a point of the ball on this side
    Vec3 moveEye(Vec3 at) const;
    f32 eyeScale() const { return m_eyeScale; }
    // Where the edge of a lid lies on the ball of the right eye when all is done, for lashes: u from -1 to 1 across the opening. outwards: a direction away from the ball
    Vec3 lidEdge(f32 u, bool upper, f32 side, Vec3& outwards) const;
    // The lower jaw as a rigid thing: teeth and tongue
    Vec3 withJaw(Vec3 at) const;
    Shaper resting() const; // the same face without its expression
    f32 open() const; // how far the lips are apart in the middle, meters
    // Whether fine lines need more points than the net has, and how close together they are to be there; 0: it does as it is
    f32 needs(Vec3 at) const;
    f32 shade(Vec3 at) const; // how dark it is below a heavy brow, 0 to 1

    const Face& plain() const { return m; }
    Face shaped() const;
    const Knobs& knobs() const { return k; }
    Vec3 toFace(Vec3 at) const { return {at.x, at.y - m_joint.y, m_joint.z - at.z}; }
    Vec3 fromFace(Vec3 q) const { return {q.x, q.y + m_joint.y, m_joint.z - q.z}; }

private:
    struct Gaze {
        f32 u, v, r, near; // across the opening, above its middle, away from the middle of the ball; near: 1 on the lids, 0 far away
    };
    Vec3 skull(Vec3 q) const;
    Vec3 broad(Vec3 q, f32 side, i32 lip = 0) const; // everything but the opening of the eyes and the lips
    Vec3 nose(Vec3 q) const;
    Vec3 mouth(Vec3 q, u32 side, i32 lip) const;
    Vec3 snout(Vec3 q) const;
    Vec3 brows(Vec3 q, u32 side) const;
    Vec3 lines(Vec3 q) const;
    Vec3 lids(Vec3 q, u32 side) const;
    Gaze gaze(Vec3 q) const;
    void edges(f32 u, u32 side, f32& up, f32& low, f32& newUp, f32& newLow) const;
    f32 jawShare(Vec3 q, i32 lip) const;
    f32 slant(Vec3 q) const;
    void lipLines(f32 a, f32& t, f32& line, f32& top, f32& low, f32& front) const;

    Face m;  // in the space of the head: from its joint, z forward
    Knobs k;
    bool m_female;
    f32 m_heavy; // 1 for the heads of orc men: below the brow broader than above it
    Vec3 m_joint;
    f32 m_eyeScale = 1.0f, m_wry = 0.0f; // the last: chance, -1 … 1, which way an uneven face leans
    f32 m_eyeSlant = 0.0f;
    Vec3 m_eyeAt[2], m_eyeBy[2]; // where the middles of the eyes go, and where they would go with the face alone
};

} // namespace nt::packs::models::face
