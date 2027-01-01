#include <Nothonics/Characters/Humanoid.h>

#include "BodyShapes.h"

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Characters/Figure.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using animation::Pose;
using animation::Skeleton;

namespace {
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
using shapes::mirrored;
} // namespace

Skeleton makeHumanSkeleton() { return makeHumanSkeleton(Proportions{}); }

Skeleton makeHumanSkeleton(const Proportions& built) {
    struct Joint {
        const char* name;
        i32 parent;
        Vec3 at;
    };
    static constexpr Joint kJoints[kJointCount] = {
        {"hips", -1, {0, 0.96f, 0}}, {"spine", kHips, {0, 1.08f, 0.005f}}, {"chest", kSpine, {0, 1.26f, 0.01f}}, {"neck", kChest, {0, 1.49f, 0.015f}}, {"head", kNeck, {0, 1.58f, 0.005f}},
        {"shoulder.l", kChest, {-0.185f, 1.425f, 0.01f}}, {"elbow.l", kShoulderL, {-0.185f, 1.14f, 0.01f}}, {"wrist.l", kElbowL, {-0.185f, 0.885f, 0.01f}},
        {"shoulder.r", kChest, {0.185f, 1.425f, 0.01f}}, {"elbow.r", kShoulderR, {0.185f, 1.14f, 0.01f}}, {"wrist.r", kElbowR, {0.185f, 0.885f, 0.01f}},
        {"thigh.l", kHips, {-0.095f, 0.92f, 0}}, {"knee.l", kThighL, {-0.095f, 0.5f, 0}}, {"ankle.l", kKneeL, {-0.095f, kAnkleHeight, 0}},
        {"thigh.r", kHips, {0.095f, 0.92f, 0}}, {"knee.r", kThighR, {0.095f, 0.5f, 0}}, {"ankle.r", kKneeR, {0.095f, kAnkleHeight, 0}},
    };
    Skeleton skeleton;
    const bool usual = built == Proportions{};
    const f32 animal = saturate(built.animal);
    for (u32 i = 0; i < kJointCount; ++i) {
        const Joint& joint = kJoints[i];
        Vec3 from = joint.at - (joint.parent < 0 ? Vec3{} : kJoints[joint.parent].at);
        if (!usual) {
            switch (i) {
            case kHips: from.y = 0.0f; break; // when the legs are known
            case kSpine: case kChest: case kNeck: from.y *= built.torso; break;
            case kHead: from.y *= built.neck; break;
            case kShoulderL: case kShoulderR: from.x *= built.shoulders, from.y = from.y * built.torso - built.lowered; break;
            case kElbowL: case kElbowR: from.y *= built.upperArm; break;
            case kWristL: case kWristR: from.y *= built.forearm; break;
            case kThighL: case kThighR: from.x *= built.hips, from.y *= built.torso; break;
            // Legs of animals are bent when they stand: the knee is before the hip, and the heel behind it
            case kKneeL: case kKneeR: from = lerp(from, kAnimalThigh, animal) * built.thigh; break;
            case kAnkleL: case kAnkleR: from = lerp(from, kAnimalShin, animal) * built.shin; break;
            default: break;
            }
        }
        skeleton.addJoint(Name(joint.name), joint.parent, Transform::fromTranslation(from));
    }
    if (!usual) skeleton.rest[kHips].translation.y = lerp(kAnkleHeight, kAnimalHeel, animal) * built.foot - skeleton.rest[kThighL].translation.y - skeleton.rest[kKneeL].translation.y - skeleton.rest[kAnkleL].translation.y;
    // The mesh is modeled with arms and legs apart, so that they do not grow together.
    Array<Transform> model;
    model.resize(kJointCount);
    Pose pose = skeleton.restPose();
    pose.joints[kShoulderL].rotation = about(kZ, -0.9f);
    pose.joints[kShoulderR].rotation = about(kZ, 0.9f);
    pose.joints[kThighL].rotation = about(kZ, -0.12f);
    pose.joints[kThighR].rotation = about(kZ, 0.12f);
    animation::localToModel(skeleton, pose.joints.span(), model.span());
    for (u32 i = 0; i < kJointCount; ++i) skeleton.inverseBind[i] = inverse(model[i]).toMat4();
    return skeleton;
}

Lengths lengthsOf(const Skeleton& skeleton, const Proportions& built) {
    Lengths l;
    l.torso = built.torso, l.hand = built.hand, l.head = built.head, l.deep = 0.11f * max(built.chest - 1.0f, 0.0f), l.belly = 0.10f * max(built.waist - 1.0f, 0.0f) + max(built.belly, 0.0f);
    if (skeleton.jointCount() < kJointCount) return l;
    const auto at = [&](u32 joint) { return skeleton.rest[joint].translation; };
    const Vec3 thigh = at(kThighR), knee = at(kKneeR), ankle = at(kAnkleR), shoulder = at(kShoulderR);
    l.thigh = length(knee), l.shin = length(ankle), l.high = -knee.y - ankle.y, l.aside = thigh.x, l.below = -thigh.y;
    l.ankle = at(kHips).y + thigh.y + knee.y + ankle.y;
    l.upperArm = -at(kElbowR).y, l.forearm = -at(kWristR).y, l.shoulder = shoulder.x, l.raised = shoulder.y;
    // The heel of an animal is high above the ball of the foot, that of people nearly as near to the ground as that
    const f32 animal = saturate(knee.z / min(knee.y, -0.01f) / (kAnimalThigh.z / kAnimalThigh.y)), large = l.ankle / lerp(kAnkleHeight, kAnimalHeel, animal);
    l.ball = lerp(0.1f, -kAnimalFoot.z, animal) * large;
    l.usual = abs(l.thigh - 0.42f) + abs(l.shin - 0.415f) + abs(l.ankle - kAnkleHeight) + abs(l.aside - 0.095f) + abs(l.below - 0.04f) + abs(l.upperArm - 0.285f) + abs(l.forearm - 0.255f) + abs(l.shoulder - 0.185f) + abs(l.raised - 0.165f) < 1e-4f;
    return l;
}

Vec3 Lengths::ankleFrom(Vec3 at, Quat turn, Quat facing) const {
    if (usual) return at;
    // The ball of the foot is on the ground where it was, but for half of what this foot is longer: the middle of the foot stays below the body
    const f32 r = legs();
    Vec3 there = (at + turn.rotate({0, -kAnkleHeight, -0.1f})) * r - turn.rotate({0, -ankle, -ball}) + facing.rotate({0, 0, -0.5f * (ball - 0.1f * r)});
    // Large toes and heels do not go deeper than small ones
    const f32 large = ball > 0.0f ? ankle / (ankle > 2.2f * ball ? kAnimalHeel : kAnkleHeight) : 1.0f;
    const f32 toes = (at.y + turn.rotate({0, -kAnkleHeight, -0.17f}).y) * r - there.y - turn.rotate({0, -ankle, -ball - 0.07f * large}).y;
    const f32 heel = ankle > 2.2f * ball ? 0.0f : (at.y + turn.rotate({0, -kAnkleHeight, 0.05f}).y) * r - there.y - turn.rotate({0, -ankle, 0.05f * large}).y;
    there.y += max(max(toes, heel), 0.0f);
    return there;
}
Vec3 Lengths::hipsFrom(Vec3 at, Quat turn) const {
    if (usual) return at;
    const f32 r = legs();
    const Vec3 legs_ = at + turn.rotate({0, -0.04f, 0});
    return Vec3{legs_.x * r, ankle + (legs_.y - kAnkleHeight) * r, legs_.z * r} + turn.rotate({0, below, 0});
}

Vec3 Lengths::reach(Vec3 fromChest) const {
    if (usual) return fromChest;
    // Each side has its shoulder; what is before the chest belongs to both
    const f32 side = clamp(fromChest.x / 0.185f, -1.0f, 1.0f);
    const Vec3 was{side * 0.185f, 0.165f, 0.0f}, is{side * shoulder, raised, 0.0f};
    Vec3 there = is + (fromChest - was) * arms();
    // Before a broad chest or a round belly, not in it
    there.z -= lerp(deep, belly, smoothstep(0.05f, -0.25f, fromChest.y)) * smoothstep(-0.05f, -0.22f, fromChest.z) * 1.3f;
    return there;
}

// --- Growing a body ---------------------------------------------------------------------------------------------------------------

namespace shapes {

void weighBody(const void* user, Vec3 at, geometry::JointIndices& joints, Vec4& weights) { weighHuman(static_cast<const Skeleton*>(user)->inverseBind.span(), at, 0, joints, weights); }

void addArm(Layer& layer, u32 side, bool upper, bool lower) {
    const u32 s = side ? kShoulderR : kShoulderL, e = side ? kElbowR : kElbowL;
    if (upper) {
        layer.ball(s, {0, -0.012f, 0}, 0.063f, 0.05f);
        layer.cone(s, {0, -0.02f, 0}, 0.052f, {0, -0.285f, 0}, 0.04f, 0.03f);
        layer.egg(s, {0, -0.15f, -0.014f}, {0.042f, 0.09f, 0.042f});
        layer.egg(s, {0, -0.13f, 0.018f}, {0.042f, 0.09f, 0.038f});
    }
    if (lower) {
        layer.cone(e, {}, 0.04f, {0, -0.255f, 0}, 0.027f, 0.02f);
        layer.egg(e, {0, -0.075f, 0}, {0.047f, 0.085f, 0.044f});
    }
}

void addHand(Layer& layer, u32 side, bool fist) {
    const u32 w = side ? kWristR : kWristL;
    const f32 in = -mirrored(side); // towards the palm
    layer.egg(w, {0, -0.045f, 0}, {0.017f, 0.048f, 0.041f}, 0.03f);
    for (u32 i = 0; i < 4; ++i) {
        const f32 z = -0.031f + 0.0205f * static_cast<f32>(i), l = i == 1 ? 1.0f : i == 3 ? 0.78f : 0.92f;
        const Vec3 knuckle{0, -0.082f, z};
        if (fist) {
            const Vec3 middle{in * 0.034f, -0.108f, z}, tip{in * 0.046f, -0.072f, z};
            layer.cone(w, knuckle, 0.0115f, middle, 0.0105f, 0.008f);
            layer.cone(w, middle, 0.0105f, tip, 0.009f, 0.004f);
        } else {
            const Vec3 middle{in * 0.008f, -0.082f - 0.045f * l, z}, tip{in * 0.026f, -0.082f - 0.082f * l, z};
            layer.cone(w, knuckle, 0.0105f, middle, 0.0095f, 0.008f);
            layer.cone(w, middle, 0.0095f, tip, 0.0075f, 0.004f);
        }
    }
    const Vec3 thumb[3] = {{in * 0.008f, -0.025f, -0.032f}, fist ? Vec3{in * 0.032f, -0.052f, -0.046f} : Vec3{in * 0.014f, -0.062f, -0.055f}, fist ? Vec3{in * 0.05f, -0.078f, -0.028f} : Vec3{in * 0.02f, -0.094f, -0.056f}};
    layer.cone(w, thumb[0], 0.015f, thumb[1], 0.0115f, 0.015f);
    layer.cone(w, thumb[1], 0.0115f, thumb[2], 0.009f, 0.004f);
}

void addTorso(Layer& layer, f32 build) {
    layer.egg(kChest, {0, 0.055f, 0.002f}, {0.158f * build, 0.185f, 0.112f * build});
    layer.cone(kChest, {-0.14f * build, 0.158f, 0.004f}, 0.052f, {0.14f * build, 0.158f, 0.004f}, 0.052f, 0.07f);
    layer.egg(kSpine, {0, 0.03f, 0}, {0.132f * build, 0.17f, 0.095f * build}, 0.06f);
    layer.egg(kHips, {0, 0.0f, 0.004f}, {0.152f * build, 0.115f, 0.108f * build}, 0.06f);
    for (u32 side = 0; side < 2; ++side) layer.egg(kChest, {mirrored(side) * 0.072f, 0.085f, -0.075f * build}, {0.082f, 0.06f, 0.042f}, 0.03f);
}

void addLeg(Layer& layer, u32 side) {
    const u32 t = side ? kThighR : kThighL, k = side ? kKneeR : kKneeL;
    layer.cone(t, {0, -0.02f, 0.002f}, 0.084f, {0, -0.42f, 0}, 0.052f, 0.05f);
    layer.egg(t, {0, -0.17f, -0.022f}, {0.07f, 0.15f, 0.066f});
    layer.egg(t, {0, 0.0f, 0.05f}, {0.082f, 0.1f, 0.075f}, 0.05f);
    layer.cone(k, {0, 0, -0.004f}, 0.05f, {0, -0.415f, 0}, 0.036f, 0.03f);
    layer.egg(k, {0, -0.12f, 0.024f}, {0.05f, 0.115f, 0.048f});
}

void addHead(Layer& layer) {
    layer.egg(kHead, {0, 0.125f, 0.008f}, {0.074f, 0.092f, 0.093f});
    layer.egg(kHead, {0, 0.055f, -0.03f}, {0.055f, 0.055f, 0.058f}, 0.05f);
    layer.ball(kHead, {0, 0.014f, -0.068f}, 0.017f, 0.035f);
}

} // namespace shapes

void makeHumanMesh(const Skeleton& skeleton, const HumanoidLook& look, geometry::Mesh& mesh) {
    using namespace shapes;
    Sculptor sculptor(skeleton, &weighBody, &skeleton);
    const auto layer = [&](Part part, f32 step, f32 thicker) -> Layer& { return sculptor.layer(static_cast<u32>(part), step, thicker); };

    { // Face
        Layer& face = layer(Part::Skin, 0.0055f, 0.0f);
        addHead(face);
        face.cone(kNeck, {0, -0.05f, 0.012f}, 0.058f, {0, 0.1f, 0.006f}, 0.05f, 0.035f);
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            face.cone(kHead, {m * 0.016f, 0.121f, -0.083f}, 0.009f, {m * 0.045f, 0.12f, -0.07f}, 0.008f, 0.02f); // brows
            face.ball(kHead, {m * 0.036f, 0.076f, -0.062f}, 0.016f, 0.03f);                                        // cheeks
            face.ball(kHead, {m * 0.031f, 0.102f, -0.092f}, 0.012f, -0.014f);                                      // sockets
            face.egg(kHead, {m * 0.076f, 0.092f, 0.012f}, {0.009f, 0.03f, 0.018f}, 0.008f);                        // ears
        }
        face.cone(kHead, {0, 0.107f, -0.086f}, 0.0065f, {0, 0.072f, -0.103f}, 0.0105f, 0.016f); // nose
        face.cone(kHead, {-0.017f, 0.0445f, -0.0885f}, 0.0065f, {0.017f, 0.0445f, -0.0885f}, 0.0065f, 0.01f); // lips
        face.cone(kHead, {-0.02f, 0.0445f, -0.097f}, 0.0022f, {0.02f, 0.0445f, -0.097f}, 0.0022f, -0.004f);
        face.cut(kNeck, {0, -0.03f, 0}, {0, -1, 0});
        Layer& eyes = layer(Part::Eyes, 0.004f, 0.0f);
        for (u32 side = 0; side < 2; ++side) eyes.ball(kHead, {mirrored(side) * 0.031f, 0.102f, -0.0775f}, 0.0125f, 0.0f);
        eyes.rigid = kHead;
    }
    if (look.armor) {
        Layer& helmet = layer(Part::Metal, 0.006f, 0.02f);
        addHead(helmet);
        helmet.egg(kHead, {0, 0.055f, 0.03f}, {0.072f, 0.09f, 0.07f});
        // Open at the face, but for a bar over the nose
        helmet.egg(kHead, {0, 0.045f, -0.11f}, {0.047f, 0.092f, 0.095f}, -0.006f);
        helmet.cone(kHead, {0, 0.14f, -0.108f}, 0.0f, {0, 0.07f, -0.128f}, 0.0f, 0.004f);
        helmet.cone(kHead, {0, 0.225f, 0.075f}, 0.0f, {0, 0.2f, -0.065f}, 0.0f, 0.012f); // a crest
        helmet.cut(kHead, {0, -0.015f, 0}, {0, -1, 0});
        helmet.rigid = kHead;
    } else {
        Layer& hair = layer(Part::Hair, 0.007f, 0.011f);
        addHead(hair);
        hair.cut(kHead, {0, 0.152f, -0.062f}, {0, -0.62f, -0.78f});
        hair.cut(kHead, {0, 0.045f, 0.0f}, {0, -1, -0.25f});
        hair.rigid = kHead;
    }
    if (look.longHair) {
        Layer& locks = layer(Part::Hair, 0.0075f, 0.0f);
        locks.egg(kHead, {0, 0.1f, 0.045f}, {0.083f, 0.1f, 0.068f});
        for (u32 i = 0; i < 7; ++i) { // strands that fall to the shoulders
            const f32 a = (static_cast<f32>(i) - 3.0f) * 0.46f, wave = i % 2 ? 0.012f : -0.004f;
            locks.cone(kHead, {sin(a) * 0.07f, 0.07f, 0.02f + cos(a) * 0.072f}, 0.028f, {sin(a) * 0.08f, -0.05f - wave, 0.016f + cos(a) * 0.08f + wave}, 0.019f, 0.03f);
        }
        locks.cut(kHead, {0, 0, -0.012f}, {0, 0.1f, -1});
    }
    if (look.beard) {
        Layer& beard = layer(Part::Hair, 0.005f, 0.0f);
        beard.egg(kHead, {0, 0.032f, -0.045f}, {0.0625f, 0.048f, 0.055f});
        beard.cone(kHead, {0, 0.008f, -0.078f}, 0.034f, {0, -0.062f, -0.092f}, 0.011f, 0.03f);
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            beard.cone(kHead, {m * 0.066f, 0.095f, -0.012f}, 0.011f, {m * 0.052f, 0.035f, -0.045f}, 0.018f, 0.02f);     // to the ears
            beard.cone(kHead, {m * 0.005f, 0.0605f, -0.1f}, 0.0075f, {m * 0.034f, 0.05f, -0.088f}, 0.008f, 0.006f);     // the moustache
            beard.cone(kHead, {m * 0.034f, 0.05f, -0.088f}, 0.008f, {m * 0.057f, 0.057f, -0.075f}, 0.0035f, 0.006f);
        }
        beard.ball(kHead, {0, 0.0445f, -0.108f}, 0.0125f, -0.006f); // the mouth
        beard.cut(kHead, {0, 0.066f, -0.06f}, {0, 0.93f, -0.36f});
        beard.rigid = kHead;
    }

    { // Body
        Layer& shirt = layer(Part::Shirt, 0.013f, 0.008f);
        addTorso(shirt, look.build);
        for (u32 side = 0; side < 2; ++side) {
            addArm(shirt, side, true, false);
            shirt.cut(side ? kShoulderR : kShoulderL, {0, -0.2f, 0}, {0, -1, 0});
        }
        shirt.cut(kHips, {0, -0.045f, 0}, {0, -1, 0});
        if (look.coat) { // the rest is not seen
            for (u32 side = 0; side < 2; ++side) shirt.cut(kChest, {mirrored(side) * 0.115f, 0, 0}, {mirrored(side), 0, 0});
            shirt.cut(kChest, {0, 0, 0.0f}, {0, -0.9f, 1});
        }
        Layer& trousers = layer(Part::Trousers, 0.013f, 0.006f);
        trousers.egg(kHips, {0, 0.0f, 0.004f}, {0.15f * look.build, 0.115f, 0.106f * look.build});
        for (u32 side = 0; side < 2; ++side) {
            addLeg(trousers, side);
            trousers.cut(side ? kKneeR : kKneeL, {0, -0.27f, 0}, {0, -1, 0});
        }
        trousers.cut(kHips, {0, 0.05f, 0}, {0, 1, 0});
        Layer& belt = layer(Part::Leather, 0.008f, 0.017f);
        belt.egg(kHips, {0, 0.0f, 0.004f}, {0.152f * look.build, 0.115f, 0.108f * look.build});
        belt.egg(kSpine, {0, 0.03f, 0}, {0.132f * look.build, 0.17f, 0.095f * look.build}, 0.06f);
        belt.cut(kHips, {0, 0.045f, 0}, {0, 1, 0});
        belt.cut(kHips, {0, 0.0f, 0}, {0, -1, 0});
        Layer& buckle = layer(Part::Metal, 0.006f, 0.004f);
        buckle.egg(kHips, {0, 0.022f, -0.127f * look.build}, {0.026f, 0.02f, 0.006f});
        buckle.rigid = kHips;
    }
    for (u32 side = 0; side < 2; ++side) {
        const u32 s = side ? kShoulderR : kShoulderL, e = side ? kElbowR : kElbowL, w = side ? kWristR : kWristL, k = side ? kKneeR : kKneeL, a = side ? kAnkleR : kAnkleL;
        const f32 out = mirrored(side);
        Layer& arm = layer(Part::Skin, 0.0065f, 0.0f);
        addArm(arm, side, true, true);
        addHand(arm, side, look.fists);
        if (look.coat) arm.cut(e, {0, -0.1f, 0}, {0, 1, 0});
        else arm.cut(s, {0, -0.17f, 0}, {0, 1, 0});
        Layer& boot = layer(Part::Leather, 0.0085f, 0.012f);
        boot.cone(k, {0, -0.12f, 0.01f}, 0.048f, {0, -0.415f, 0}, 0.036f);
        boot.ball(a, {0, -0.042f, 0.025f}, 0.032f);
        boot.cone(a, {0, -0.02f, -0.01f}, 0.032f, {out * 0.004f, -0.055f, -0.125f}, 0.028f, 0.03f);
        boot.egg(a, {out * 0.004f, -0.06f, -0.09f}, {0.037f, 0.028f, 0.07f}, 0.02f);
        boot.cut(k, {0, -0.21f, 0}, {0, 1, 0});
        boot.cut(a, {0, -kAnkleHeight, 0}, {0, -1, 0});
        if (look.coat) {
            Layer& cuff = layer(Part::Cloth, 0.0075f, 0.0f);
            cuff.cone(e, {0, -0.135f, 0}, 0.062f, {0, -0.245f, 0}, 0.069f);
            cuff.cut(e, {0, -0.14f, 0}, {0, 1, 0}), cuff.cut(e, {0, -0.232f, 0}, {0, -1, 0});
            cuff.rigid = static_cast<i32>(e);
            Layer& braid = layer(Part::Trim, 0.006f, 0.0025f);
            braid.cone(e, {0, -0.135f, 0}, 0.062f, {0, -0.245f, 0}, 0.069f);
            braid.cut(e, {0, -0.139f, 0}, {0, 1, 0}), braid.cut(e, {0, -0.153f, 0}, {0, -1, 0});
            braid.rigid = static_cast<i32>(e);
            Layer& top = layer(Part::Leather, 0.0085f, 0.0f); // the boot, turned over at the knee
            top.cone(k, {0, -0.07f, 0.004f}, 0.078f, {0, -0.21f, 0.008f}, 0.06f);
            top.cut(k, {0, -0.075f, 0}, {0, 1, 0}), top.cut(k, {0, -0.17f, 0}, {0, -1, 0});
            top.rigid = static_cast<i32>(k);
        }
        if (!look.armor) continue;

        Layer& pauldron = layer(Part::Metal, 0.008f, 0.0f);
        pauldron.egg(s, {out * 0.012f, 0.0f, 0}, {0.088f, 0.095f, 0.09f});
        pauldron.cut(s, {0, -0.055f, 0}, {-out * 0.25f, -1, 0});
        pauldron.cut(s, {-out * 0.055f, 0, 0}, {-out, -0.4f, 0});
        Layer& bracer = layer(Part::Leather, 0.0075f, 0.0125f);
        addArm(bracer, side, false, true);
        bracer.cut(e, {0, -0.045f, 0}, {0, 1, 0});
        bracer.cut(e, {0, -0.235f, 0}, {0, -1, 0});
        bracer.rigid = static_cast<i32>(e);
        Layer& greave = layer(Part::Metal, 0.0085f, 0.022f);
        greave.cone(k, {0, 0.01f, -0.006f}, 0.05f, {0, -0.415f, 0}, 0.036f);
        greave.cut(k, {0, 0.045f, 0}, {0, 1, 0.3f});
        greave.cut(k, {0, -0.35f, 0}, {0, -1, 0});
        greave.cut(k, {0, 0, 0.01f}, {0, 0, 1});
        greave.rigid = static_cast<i32>(k);
        static_cast<void>(w);
    }
    if (look.armor) {
        Layer& cuirass = layer(Part::Metal, 0.011f, 0.024f);
        addTorso(cuirass, look.build);
        cuirass.cut(kHips, {0, 0.06f, 0}, {0, -1, 0});
        cuirass.cut(kChest, {0, 0.185f, 0}, {0, 1, 0});
        for (u32 side = 0; side < 2; ++side) cuirass.cut(kChest, {mirrored(side) * 0.158f * look.build, 0.1f, 0}, {mirrored(side), 0.12f, 0});
        // A skirt of cloth in the fighter's color
        Layer& skirt = layer(Part::Cloth, 0.011f, 0.03f);
        skirt.egg(kHips, {0, -0.03f, 0.004f}, {0.156f * look.build, 0.16f, 0.112f * look.build});
        for (u32 side = 0; side < 2; ++side) skirt.cone(side ? kThighR : kThighL, {0, -0.02f, 0.0f}, 0.092f, {mirrored(side) * 0.01f, -0.3f, 0.0f}, 0.092f, 0.1f);
        skirt.cut(kHips, {0, 0.01f, 0}, {0, 1, 0});
        for (u32 side = 0; side < 2; ++side) skirt.cut(side ? kThighR : kThighL, {0, -0.17f, 0}, {0, -1, 0});
    }

    if (look.coat) {
        const f32 b = look.build;
        const auto opened = [&](Layer& of) { // in front, wider towards the ground
            of.egg(kChest, {0, 0.02f, -0.19f}, {0.105f, 0.32f, 0.155f}, -0.008f);
            of.cone(kHips, {0, 0.06f, -0.175f}, 0.082f, {0, -0.62f, -0.24f}, 0.2f, -0.012f);
        };
        Layer& coat = layer(Part::Cloth, 0.0115f, 0.024f);
        addTorso(coat, b);
        coat.cone(kChest, {0, 0.17f, 0.012f}, 0.075f, {0, 0.275f, 0.024f}, 0.07f, 0.03f); // the collar
        coat.egg(kHips, {0, -0.02f, 0.006f}, {0.16f * b, 0.14f, 0.118f * b}, 0.06f);
        for (u32 side = 0; side < 2; ++side) {
            const u32 t = side ? kThighR : kThighL;
            coat.cone(t, {0, -0.02f, 0.01f}, 0.1f, {mirrored(side) * 0.045f, -0.4f, 0.03f}, 0.135f, 0.12f);
            addArm(coat, side, true, true);
        }
        coat.cone(kHips, {0, -0.05f, 0.05f}, 0.1f, {0, -0.45f, 0.1f}, 0.13f, 0.1f); // behind
        coat.cone(kNeck, {0, -0.05f, 0.0f}, 0.052f, {0, 0.2f, -0.02f}, 0.066f, -0.008f);
        opened(coat);
        coat.cut(kChest, {0, 0.285f, 0.02f}, {0, 1, -0.45f});
        for (u32 side = 0; side < 2; ++side) {
            coat.cut(side ? kElbowR : kElbowL, {0, -0.19f, 0}, {0, -1, 0});
            coat.cut(side ? kThighR : kThighL, {0, -0.4f, 0}, {0, -1, 0});
        }
        // Gold along both edges
        Layer& braid = layer(Part::Trim, 0.0075f, 0.0275f);
        addTorso(braid, b);
        braid.egg(kHips, {0, -0.02f, 0.006f}, {0.16f * b, 0.14f, 0.118f * b}, 0.06f);
        opened(braid);
        braid.cut(kChest, {0, 0.13f, 0}, {0, 1, 0}), braid.cut(kHips, {0, -0.02f, 0}, {0, -1, 0});
        braid.cut(kChest, {0, 0, -0.045f}, {0, 0, 1});
        braid.cone(kChest, {-0.215f * b, 0.2f, -0.08f}, 0.125f, {-0.215f * b, -0.4f, -0.08f}, 0.12f, -0.001f);
        braid.cone(kChest, {0.215f * b, 0.2f, -0.08f}, 0.125f, {0.215f * b, -0.4f, -0.08f}, 0.12f, -0.001f);
        Layer& sash = layer(Part::Sash, 0.0085f, 0.021f);
        sash.egg(kHips, {0, 0.0f, 0.004f}, {0.152f * b, 0.115f, 0.108f * b});
        sash.egg(kSpine, {0, 0.03f, 0}, {0.132f * b, 0.17f, 0.095f * b}, 0.06f);
        sash.cut(kHips, {0, 0.085f, 0}, {0, 1, 0.1f}), sash.cut(kHips, {0, -0.012f, 0}, {0, -1, 0.1f});
        Layer& ends = layer(Part::Sash, 0.0075f, 0.0f);
        ends.cone(kHips, {-0.062f, 0.03f, -0.128f * b}, 0.024f, {-0.07f, -0.17f, -0.135f * b}, 0.03f, 0.01f);
        ends.cone(kHips, {-0.045f, 0.03f, -0.13f * b}, 0.02f, {-0.03f, -0.12f, -0.14f * b}, 0.026f, 0.006f);
    }

    sculptor.grow(mesh);
}

void makeHumanBones(const Skeleton& skeleton, Array<physics::RagdollBone>& bones, Array<physics::Pose>& poses, Array<u32>& joints, const Proportions& built, f32 size) {
    using physics::Shape;
    const f32 torso = size * built.torso, chests = size * built.chest, waist = size * built.waist, arms = size * built.arm, legs = size * built.leg, head_ = size * built.head, hand = size * built.hand, foot_ = size * built.foot;
    const f32 upperArm = size * built.upperArm, lowerArm = size * built.forearm, upperLeg = size * built.thigh, lowerLeg = size * built.shin;
    bones.clear(), poses.clear(), joints.clear();
    Array<Transform> model;
    model.resize(kJointCount);
    animation::localToModel(skeleton, skeleton.rest.span(), model.span());
    const auto add = [&](u32 joint, i32 parent, const Shape& shape, Vec3 offset, f32 mass) -> physics::RagdollBone& {
        physics::RagdollBone bone;
        bone.parent = parent;
        bone.shape = shape;
        bone.shapeOffset = {offset, {}};
        bone.mass = mass * size * size * size;
        bones.push(bone);
        poses.push({model[joint].translation * size, {}});
        joints.push(joint);
        return bones.back();
    };
    add(kHips, -1, Shape::makeBox({0.14f * waist, 0.09f * torso, 0.095f * waist}), {0, 0, 0}, 14.0f);
    physics::RagdollBone& chest = add(kChest, 0, Shape::makeBox({0.15f * chests, 0.16f * torso, 0.1f * chests}), {0, 0.03f * torso, 0}, 26.0f);
    chest.swingY = chest.swingZ = 0.45f;
    physics::RagdollBone& head = add(kHead, 1, Shape::makeCapsule(0.035f * head_, 0.085f * head_), {0, 0.1f * head_, 0}, 5.0f);
    head.swingY = head.swingZ = 0.6f, head.twistLower = -0.9f, head.twistUpper = 0.9f;
    for (u32 side = 0; side < 2; ++side) {
        const i32 first = static_cast<i32>(bones.size());
        physics::RagdollBone& arm = add(side ? kShoulderR : kShoulderL, 1, Shape::makeCapsule(0.1f * upperArm, 0.05f * arms), {0, -0.145f * upperArm, 0}, 2.4f);
        arm.swingY = arm.swingZ = 1.5f, arm.twistLower = -1.0f, arm.twistUpper = 1.0f;
        physics::RagdollBone& forearm = add(side ? kElbowR : kElbowL, first, Shape::makeCapsule(0.0875f * lowerArm + 0.0425f * hand, 0.04f * arms), {0, -0.1275f * lowerArm - 0.0425f * hand, 0}, 1.9f);
        forearm.hinge = true, forearm.hingeLower = 0.0f, forearm.hingeUpper = 2.5f;
    }
    for (u32 side = 0; side < 2; ++side) {
        const i32 first = static_cast<i32>(bones.size());
        if (built.animal > 0.01f) { // along the bones, which are bent
            const Vec3 knee = skeleton.rest[side ? kKneeR : kKneeL].translation * size, ankle = skeleton.rest[side ? kAnkleR : kAnkleL].translation * size, ball{0, -0.12f * foot_, -0.06f * foot_};
            const auto along = [&](u32 joint, i32 parent, Vec3 to, f32 radius, f32 mass) -> physics::RagdollBone& {
                physics::RagdollBone& bone = add(joint, parent, Shape::makeCapsule(max(length(to) * 0.5f - radius * 0.5f, 0.02f), radius), to * 0.5f, mass);
                bone.shapeOffset.rotation = Quat::fromTo({0, -1, 0}, normalize(to));
                return bone;
            };
            physics::RagdollBone& thigh = along(side ? kThighR : kThighL, 0, knee, 0.075f * legs, 9.5f);
            thigh.swingY = 1.1f, thigh.swingZ = 0.6f, thigh.twistLower = -0.4f, thigh.twistUpper = 0.4f;
            physics::RagdollBone& shin = along(side ? kKneeR : kKneeL, first, ankle, 0.045f * legs, 4.0f);
            shin.hinge = true, shin.hingeLower = -1.5f, shin.hingeUpper = 0.8f;
            physics::RagdollBone& foot = along(side ? kAnkleR : kAnkleL, first + 1, ball * 2.0f, 0.04f * foot_, 1.2f);
            foot.hinge = true, foot.hingeLower = -0.8f, foot.hingeUpper = 0.8f;
            continue;
        }
        physics::RagdollBone& thigh = add(side ? kThighR : kThighL, 0, Shape::makeCapsule(0.14f * upperLeg, 0.075f * legs), {0, -0.2f * upperLeg, 0}, 9.5f);
        thigh.swingY = 1.1f, thigh.swingZ = 0.6f, thigh.twistLower = -0.4f, thigh.twistUpper = 0.4f;
        physics::RagdollBone& shin = add(side ? kKneeR : kKneeL, first, Shape::makeCapsule(0.165f * lowerLeg, 0.05f * legs), {0, -0.215f * lowerLeg, 0}, 4.0f);
        shin.hinge = true, shin.hingeLower = -2.5f, shin.hingeUpper = 0.0f;
        physics::RagdollBone& foot = add(side ? kAnkleR : kAnkleL, first + 1, Shape::makeBox(Vec3{0.042f, 0.038f, 0.11f} * foot_), Vec3{0, -0.045f, -0.045f} * foot_, 1.2f);
        foot.hinge = true, foot.hingeLower = -0.8f, foot.hingeUpper = 0.5f;
    }
}

// --- Walking ----------------------------------------------------------------------------------------------------------------------

namespace {
constexpr f32 kHipHeight = 0.92f, kLeg = kHipHeight - kAnkleHeight;
constexpr f32 kTwist = 0.9f; // of a foot against the body, radians
Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }
f32 toward(f32 value, f32 goal, f32 rate, f32 dt) { return goal + (value - goal) * exp(-rate * dt); }
// Part of the cycle in which a foot is on the ground: more than half when walking, less when running.
f32 stancePart(f32 speed) { return speed < 2.2f ? lerp(0.66f, 0.56f, saturate(speed / 2.2f)) : lerp(0.56f, 0.3f, saturate((speed - 2.2f) / 2.4f)); }
} // namespace

f32 Gait::period() const { return 0.5f + 0.9f / (1.0f + 0.7f * length(m_velocity)); }

Vec3 Gait::home(u32 side) const {
    const f32 ahead = settings.stagger * (side ? -0.5f : 0.5f);
    return m_body + about(kY, m_yaw).rotate({mirrored(side) * (settings.spread + (m_lengths.usual ? 0.0f : m_lengths.apart() - 0.095f)), 0, -ahead});
}

void Gait::use(const Lengths& lengths) {
    scale(m_lengths.legs() / lengths.legs());
    m_lengths = lengths;
}
void Gait::scale(f32 by) {
    m_body *= by, m_height *= by;
    for (Foot& foot : m_feet) foot.at *= by, foot.from *= by, foot.to *= by;
}

void Gait::reset(Vec3 feet, f32 yaw) {
    if (!m_lengths.usual) feet = feet / m_lengths.legs();
    m_body = feet;
    m_yaw = yaw;
    m_height = feet.y;
    m_velocity = m_slow = m_lean = {};
    m_drop = m_bounce = m_bounceSpeed = m_air = m_fall = 0.0f;
    m_walks = false;
    m_grounded = true;
    for (u32 side = 0; side < 2; ++side) {
        m_feet[side] = {};
        m_feet[side].at = home(side);
        m_feet[side].yaw = yaw;
    }
}

void Gait::translate(Vec3 offset) {
    if (!m_lengths.usual) offset = offset / m_lengths.legs();
    m_body += offset;
    m_height += offset.y;
    for (Foot& foot : m_feet) foot.at += offset, foot.from += offset, foot.to += offset;
}

void Gait::carry(const Transform& before, const Transform& after) {
    const f32 size = m_lengths.legs();
    const auto carried = [&](Vec3 point) { return after.transformPoint(inverse(before).transformPoint(point * size)) / size; };
    const Vec3 was = m_body;
    m_body = carried(m_body);
    m_height += m_body.y - was.y;
    const Vec3 ahead = (after.rotation * conjugate(before.rotation)).rotate({0, 0, -1});
    const f32 turn = atan2(-ahead.x, -ahead.z);
    m_yaw += turn;
    for (Foot& foot : m_feet) {
        foot.at = carried(foot.at), foot.from = carried(foot.from), foot.to = carried(foot.to);
        foot.yaw += turn, foot.fromYaw += turn;
    }
}

void Gait::begin(u32 side, f32 seconds, f32 height) {
    Foot& foot = m_feet[side];
    foot.swings = true;
    foot.t = 0.0f;
    foot.seconds = max(seconds, 0.08f);
    foot.height = height;
    foot.from = foot.at;
    foot.fromYaw = foot.yaw;
    foot.fromPitch = foot.pitch;
}

void Gait::leap(f32 seconds, f32 height) {
    for (u32 side = 0; side < 2; ++side) begin(side, seconds * (side ? 1.0f : 0.92f), height);
}

void Gait::update(f32 dt, Vec3 feet, f32 yaw, Vec3 velocity, Ground below, bool grounded) {
    if (dt <= 0.0f) return;
    // All of it is done with the legs of a grown human, for whom the world is as much larger as these are shorter
    const f32 legs = m_lengths.legs();
    if (!m_lengths.usual) feet = feet / legs, velocity = velocity / legs;
    const auto ground = [&](Vec3 at) { return m_lengths.usual ? below(at) : below(at * legs) / legs; };
    m_time += dt;
    m_body = feet;
    m_yaw = yaw;
    const f32 fall = velocity.y;
    velocity.y = 0.0f;
    // The velocity changes with the steps of the simulation, which are seldom those of the pictures.
    const Vec3 acceleration = (velocity - m_slow) * 25.0f;
    m_slow = m_slow + (velocity - m_slow) * (1.0f - exp(-25.0f * dt));
    m_velocity = velocity;
    const f32 speed = length(velocity);
    m_height = grounded ? toward(m_height, feet.y, 14.0f, dt) : feet.y;

    // The body leans into where it goes, and more so while it gets faster.
    const Vec3 wanted = velocity * 0.028f + acceleration * (0.012f * min(1.0f, 12.0f / max(length(acceleration), 0.01f)));
    m_lean = m_lean + (wanted * settings.lean - m_lean) * (1.0f - exp(-9.0f * dt));

    // Landing goes into the knees.
    if (grounded && !m_grounded) {
        m_bounceSpeed -= clamp(-m_fall * 0.35f, 0.3f, 2.5f);
        for (u32 side = 0; side < 2; ++side) {
            Foot& foot = m_feet[side];
            foot.swings = false;
            foot.at.y = ground(foot.at);
            ++m_steps;
        }
        m_phase = 0.0f;
    }
    m_fall = fall;
    m_grounded = grounded;
    m_air = toward(m_air, grounded ? 0.0f : 1.0f, grounded ? 18.0f : 12.0f, dt);
    m_bounceSpeed += (-m_bounce * 160.0f - m_bounceSpeed * 20.0f) * dt;
    m_bounce = clamp(m_bounce + m_bounceSpeed * dt, -0.32f, 0.1f);

    if (!grounded) {
        // One knee up, the other leg trails.
        for (u32 side = 0; side < 2; ++side) {
            Foot& foot = m_feet[side];
            const Vec3 tuck = about(kY, yaw).rotate({mirrored(side) * settings.spread, side ? 0.06f : 0.26f, side ? 0.2f : -0.16f});
            const Vec3 goal = feet + tuck * saturate(1.0f - max(-fall - 3.0f, 0.0f) * 0.12f);
            foot.at = foot.at + (goal - foot.at) * (1.0f - exp(-14.0f * dt));
            foot.yaw = yaw;
            foot.swings = false;
            foot.lift = 0.0f;
            foot.pitch = toward(foot.pitch, side ? 0.7f : 0.25f, 10.0f, dt);
        }
        return;
    }

    const f32 stance = stancePart(speed), cycle = period();
    const bool walks = speed > 0.25f;
    if (walks) {
        if (!m_walks) { // starts with the foot that is behind
            const f32 left = dot(m_feet[0].at - home(0), velocity), right = dot(m_feet[1].at - home(1), velocity);
            m_phase = left <= right ? 0.999f : 0.499f;
        }
        const f32 before = m_phase;
        m_phase += dt / cycle;
        for (u32 side = 0; side < 2; ++side) {
            const f32 start = side ? 0.5f : 1.0f;
            const bool due = before < start && m_phase >= start;
            if (due && !m_feet[side].swings) begin(side, (1.0f - stance) * cycle, 0.05f + 0.025f * min(speed, 5.0f));
        }
        if (m_phase >= 1.0f) m_phase -= 1.0f;
        // After a turn on the spot a foot can be where the leg does not reach.
        for (u32 side = 0; side < 2; ++side) {
            if (!m_feet[side].swings && !m_feet[1 - side].swings && length(flat(m_feet[side].at - home(side))) > 0.68f) begin(side, (1.0f - stance) * cycle * 0.7f, 0.08f);
        }
    } else if (!m_feet[0].swings && !m_feet[1].swings) { // stands: puts right what is out of place
        f32 worst = 0.0f;
        u32 which = 0;
        for (u32 side = 0; side < 2; ++side) {
            const f32 off = length(flat(m_feet[side].at - home(side))) / 0.09f, turned = abs(wrapAngle(m_feet[side].yaw - yaw + mirrored(side) * settings.turnOut)) / 0.45f;
            if (max(off, turned) > worst) worst = max(off, turned), which = side;
        }
        if (worst > 1.0f) begin(which, 0.24f, 0.05f);
    }
    m_walks = walks;

    for (u32 side = 0; side < 2; ++side) {
        Foot& foot = m_feet[side];
        const f32 ownYaw = yaw - mirrored(side) * settings.turnOut;
        // A foot turns on the ground rather than to stay behind a body that turns fast: no leg is twisted, and none swings
        // around the wrong way.
        foot.yaw = ownYaw + clamp(wrapAngle(foot.yaw - ownYaw), -kTwist, kTwist);
        foot.fromYaw = ownYaw + clamp(wrapAngle(foot.fromYaw - ownYaw), -kTwist, kTwist);
        if (foot.swings) {
            foot.t += dt / foot.seconds;
            const f32 t = min(foot.t, 1.0f), s = smoothstep(0.0f, 1.0f, t);
            const f32 remaining = (1.0f - t) * foot.seconds, half = walks ? stance * cycle * 0.5f : 0.0f;
            const f32 reach = min(speed * half, 0.46f);
            foot.to = home(side) + velocity * remaining + (speed > 0.01f ? velocity / speed * reach : Vec3{});
            foot.to.y = ground(foot.to);
            const Vec3 way = foot.from + (foot.to - foot.from) * s;
            foot.at = {way.x, max(lerp(foot.from.y, foot.to.y, s), ground(way)), way.z};
            foot.lift = foot.height * 4.0f * t * (1.0f - t) * (1.0f + 0.35f * (0.5f - t));
            foot.yaw = foot.fromYaw + wrapAngle(ownYaw - foot.fromYaw) * s;
            // The heel leads out, the toes come up before the foot comes down.
            const f32 forward = speed > 0.1f ? dot(velocity / speed, about(kY, yaw).rotate({0, 0, -1})) : 0.0f, much = saturate(speed / 1.4f);
            const f32 swingPitch = t < 0.5f ? lerp(foot.fromPitch + 0.35f * much * max(forward, 0.0f), 0.0f, smoothstep(0.1f, 0.5f, t)) : lerp(0.0f, -0.28f * much * forward, smoothstep(0.5f, 0.95f, t));
            foot.pitch = t < 0.15f ? lerp(foot.fromPitch, swingPitch, t / 0.15f) : swingPitch;
            if (foot.t >= 1.0f) {
                foot.swings = false;
                foot.lift = 0.0f;
                foot.at = foot.to;
                ++m_steps;
            }
        } else {
            // Flat once it carries, and up on the toes when the body has gone ahead of it.
            const f32 behind = speed > 0.1f ? dot(home(side) - foot.at, velocity / speed) : 0.0f;
            const f32 forward = speed > 0.1f ? dot(velocity / speed, about(kY, foot.yaw).rotate({0, 0, -1})) : 0.0f;
            const f32 up = smoothstep(0.1f, 0.42f, behind) * 0.75f * max(forward, 0.0f) + smoothstep(0.2f, 0.5f, behind) * 0.35f * max(-forward, 0.0f);
            foot.pitch = toward(foot.pitch, up, 22.0f, dt);
        }
    }

    // As low as the legs need, with something left to bend.
    f32 drop = 0.018f + settings.crouch + 0.03f * saturate((speed - 2.0f) / 2.5f);
    for (u32 side = 0; side < 2; ++side) {
        const Foot& foot = m_feet[side];
        if (foot.swings) continue;
        const Vec3 hip = m_body + about(kY, yaw).rotate({mirrored(side) * m_lengths.apart(), 0, 0});
        const f32 raised = sin(max(foot.pitch, 0.0f)) * 0.13f, across = max(length(flat(foot.at - hip)) - raised * 0.4f, 0.0f);
        const f32 high = sqrt(max(kLeg * kLeg * 0.985f - across * across, 0.2f)) + kAnkleHeight + raised + foot.at.y - m_height;
        drop = max(drop, kHipHeight - high);
    }
    m_drop = toward(m_drop, min(drop, max(0.42f, settings.crouch + 0.05f)), 16.0f, dt);
}

void Gait::poseLegs(const Skeleton& skeleton, Pose& pose, Span<Transform> model) const {
    const Quat back = about(kY, -m_yaw);
    for (u32 side = 0; side < 2; ++side) {
        const Foot& foot = m_feet[side];
        const Quat turn = about(kY, foot.yaw - m_yaw), rotation = turn * about(kX, -foot.pitch);
        // Turns about the ball of the foot when the heel is up, about the heel when the toes are.
        const Vec3 sole = back.rotate(foot.at - m_body) + Vec3{0, foot.lift, 0};
        const Vec3 pivot = foot.pitch > 0.0f ? Vec3{0, 0, -0.1f} : Vec3{0, 0, 0.045f};
        const Vec3 ankle = m_lengths.ankleFrom(sole + turn.rotate(pivot) + rotation.rotate(Vec3{0, kAnkleHeight, 0} - pivot), rotation, turn);
        const u32 end = side ? kAnkleR : kAnkleL, hip = side ? kThighR : kThighL;
        const Vec3 pole = (model[hip].translation + ankle) * 0.5f + (turn.rotate({mirrored(side) * 0.12f, 0, -1}) + model[kHips].rotation.rotate({0, 0, -1})) * 0.5f;
        animation::applyTwoBone(skeleton, pose, model, end, ankle, pole, 1.0f, &rotation);
    }
}

void Gait::pose(const Skeleton& skeleton, Pose& pose, Span<Transform> model) const {
    pose = skeleton.restPose();
    const Quat back = about(kY, -m_yaw);
    const Vec3 v = back.rotate(m_velocity), lean = back.rotate(m_lean);
    const f32 speed = length(v), much = saturate(speed / 1.4f), run = saturate((speed - 2.0f) / 2.5f), ground = 1.0f - m_air;
    // Which leg is ahead: 1 the left one, -1 the right one, from where the feet are.
    const f32 ahead = clamp(back.rotate(m_feet[1].at - m_feet[0].at).z / 0.7f, -1.0f, 1.0f) * (settings.stagger != 0.0f ? 0.35f : 1.0f);
    const f32 wave = m_phase * kTwoPi;
    const f32 breath = sin(m_time * 1.7f);

    Transform& hips = pose.joints[kHips];
    const f32 bob = cos(2.0f * wave) * lerp(-0.014f, 0.032f, run) * much, sway = sin(wave) * 0.018f * much * (1.0f - run * 0.5f);
    const Vec3 middle = back.rotate((m_feet[0].at + m_feet[1].at) * 0.5f - m_body);
    hips.translation += Vec3{sway + clamp(middle.x, -0.1f, 0.1f) * 0.25f * ground, m_height - m_body.y - m_drop * ground + m_bounce + bob * ground, clamp(middle.z, -0.1f, 0.1f) * 0.15f * ground};
    const f32 forward = clamp(-lean.z, -0.3f, 0.4f), sideways = clamp(lean.x, -0.3f, 0.3f), low = max(m_drop - 0.2f, 0.0f), bent = m_drop * 0.6f + low * 2.1f - m_bounce * 1.2f;
    hips.translation.z += low * 0.75f; // stays above the feet
    hips.rotation = about(kZ, -sideways * 0.6f - sin(wave) * 0.045f * much) * about(kX, -(forward * 0.7f + bent * 0.4f)) * about(kY, -ahead * 0.16f * much);
    pose.joints[kSpine].rotation = about(kX, -(forward * 0.3f + bent * 0.5f)) * about(kZ, sin(wave) * 0.035f * much) * about(kY, ahead * 0.14f * much);
    pose.joints[kChest].rotation = about(kX, 0.012f * breath - bent * 0.3f) * about(kY, ahead * 0.17f * much);
    pose.joints[kNeck].rotation = about(kX, (forward + bent * 1.2f) * 0.45f);
    pose.joints[kHead].rotation = about(kX, (forward + bent * 1.2f) * 0.45f - 0.006f * breath) * about(kY, -ahead * 0.15f * much) * about(kZ, sideways * 0.5f);

    for (u32 side = 0; side < 2; ++side) {
        const f32 m = mirrored(side), with = (side ? ahead : -ahead) * settings.armSwing; // against its leg
        const f32 swing = with * lerp(0.38f, 0.75f, run) * much, elbow = lerp(0.16f + 0.14f * much, 1.45f, run) + max(with, 0.0f) * 0.25f * much;
        const f32 out = 0.13f + 0.05f * run + 0.01f * breath + m_air * 0.65f;
        pose.joints[side ? kShoulderR : kShoulderL].rotation = about(kZ, m * out) * about(kX, swing - 0.05f + low * 2.6f + forward * 0.5f - run * 0.15f + m_air * 0.35f);
        pose.joints[side ? kElbowR : kElbowL].rotation = about(kY, m * (0.15f + 0.35f * run)) * about(kX, elbow + low * 2.0f + m_air * 0.4f);
    }
    if (!m_lengths.usual) hips.translation = m_lengths.hipsFrom(hips.translation - skeleton.rest[kHips].translation + Vec3{0, 0.96f, 0}, hips.rotation);
    animation::localToModel(skeleton, pose.joints.span(), model);
    poseLegs(skeleton, pose, model);
}

void bakeGait(const Skeleton& skeleton, Vec3 velocity, animation::KeyframeClip& clip) {
    constexpr f32 kStep = 1.0f / 120.0f;
    Gait gait;
    gait.use(lengthsOf(skeleton));
    gait.reset({}, 0.0f);
    Pose pose;
    Array<Transform> model;
    model.resize(kJointCount);
    clip.joints.clear();
    clip.joints.resize(kJointCount);
    clip.loops = true;
    const auto key = [&](f32 time) {
        gait.pose(skeleton, pose, model.span());
        clip.joints[kHips].translation.key(time, pose.joints[kHips].translation);
        for (u32 i = 0; i < kJointCount; ++i) clip.joints[i].rotation.key(time, pose.joints[i].rotation);
    };
    const auto flatGround = [](Vec3) { return 0.0f; };
    Vec3 at{};
    if (length(velocity) < 0.01f) {
        const f32 breath = kTwoPi / 1.7f;
        const u32 frames = 28;
        for (u32 i = 0; i <= frames; ++i) key(breath * static_cast<f32>(i) / static_cast<f32>(frames)), gait.update(breath / static_cast<f32>(frames), at, 0.0f, {}, flatGround);
    } else {
        // Some rounds to get going, then one that is kept.
        u32 rounds = 0, count = 0;
        f32 before = 0.0f, time = 0.0f;
        while (rounds < 6) {
            at += velocity * kStep;
            gait.update(kStep, at, 0.0f, velocity, flatGround);
            const bool begins = gait.phase() < before;
            before = gait.phase();
            rounds += begins;
            if (rounds == 5) {
                if (count++ % 4 == 0) key(time);
                time += kStep;
            }
        }
        for (animation::JointTracks& joint : clip.joints) { // the end is the beginning
            const Quat first = joint.rotation.values[0];
            joint.rotation.key(time, first);
            if (!joint.translation.empty()) {
                const Vec3 start = joint.translation.values[0];
                joint.translation.key(time, start);
            }
        }
        clip.events.clear();
        const f32 land = 1.0f - stancePart(length(velocity));
        clip.events.push({land * time, Name("step"), 0.0f});
        clip.events.push({modulo(land + 0.5f, 1.0f) * time, Name("step"), 1.0f});
        if (clip.events[1].time < clip.events[0].time) swap(clip.events[0], clip.events[1]);
    }
    clip.updateDuration();
}

} // namespace nt::characters
