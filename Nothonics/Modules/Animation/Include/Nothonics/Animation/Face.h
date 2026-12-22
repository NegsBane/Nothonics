#pragma once

#include <Nothonics/Animation/LipSync.h>
#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Core/Random.h>

// Faces: expressions, speech, blinking and eyes that look at things, on top of whatever moves the body.
//
//   FaceRig rig;                                                // one per model
//   rig.setMorphNames(names);                                   // mesh.morphs' names, for the lookups
//   const FaceRig::Part parts[] = {{"mouthSmileLeft", 1}, {"mouthSmileRight", 1}, {"cheekSquint", 0.4f}};
//   const u32 smile = rig.addExpression("smile", parts);
//   rig.findVisemes("viseme_");  rig.setBlink("eyesClosed");  rig.setEyes(leftEyeJoint, rightEyeJoint, headJoint);
//
//   Face face(rig);                                             // one per character
//   face.setExpression(smile, 0.8f, 0.3f);
//   face.speak(track);                                          // together with the voice
//   face.lookAt(playersEyes);
//   each frame: face.update(dt); face.apply(skeleton, characterTransform, pose);
namespace nt::animation {

class FaceRig {
public:
    struct Part { // of an expression, given by name
        const char* morph;
        f32 weight;
    };
    void setMorphNames(Span<const Name> names);
    u32 morph(StringView name) const; // kNoJoint if there is none; capitals do not matter

    // Unknown morphs are left out.
    u32 addExpression(StringView name, Span<const Part> parts);
    u32 expression(StringView name) const; // kNoJoint if there is none

    // Morph targets called prefix + "PP" and so on. Returns how many there are.
    u32 findVisemes(StringView prefix = "viseme_");
    void setViseme(Viseme viseme, u32 morph) { m_visemes[static_cast<u32>(viseme)] = morph; }
    // For models without such targets: the jaw turns around its x axis with open vowels.
    void setJaw(u32 joint, f32 openAngle = 0.3f) { m_jaw = joint, m_jawAngle = openAngle; }

    // One morph target for both eyes, or one for each.
    bool setBlink(StringView left, StringView right = {});
    // Eyes look along -z of the head when they rest. The angles limit how far they turn, in radians.
    void setEyes(u32 left, u32 right, u32 head, f32 sideways = 0.6f, f32 upDown = 0.4f);

private:
    friend class Face;
    struct MorphWeight {
        u32 morph;
        f32 weight;
    };
    struct Expression {
        Name name;
        Array<MorphWeight> parts;
    };
    Array<Name> m_names;
    Array<Expression> m_expressions;
    u32 m_visemes[kVisemeCount];
    u32 m_blink[2] = {kNoJoint, kNoJoint};
    u32 m_jaw = kNoJoint;
    f32 m_jawAngle = 0.0f;
    u32 m_eyes[2] = {kNoJoint, kNoJoint};
    u32 m_head = kNoJoint;
    f32 m_eyeLimit[2] = {0.6f, 0.4f};

public:
    FaceRig();
};

class Face {
public:
    explicit Face(const FaceRig& rig, u64 seed = 1);

    // Moves to a new strength in some time. Expressions add up.
    void setExpression(u32 expression, f32 weight, f32 seconds = 0.25f);
    void clearExpressions(f32 seconds = 0.25f); // all but none

    // The track must outlive the speech. `at`: seconds into it.
    void speak(const LipSyncTrack& track, f32 at = 0.0f);
    void setSpeechTime(f32 seconds) { m_speechTime = seconds; } // to follow the voice exactly: AudioSystem::position
    void silence() { m_speech = nullptr; }
    bool speaking() const { return m_speech != nullptr; }
    void setVisemes(Span<const f32> weights); // directly, e.g. from a LipSyncAnalyzer; until the next speak()

    void lookAt(Vec3 worldPosition) { m_target = worldPosition, m_looks = true; }
    void lookAhead() { m_looks = false; }

    f32 blinksPerMinute = 15.0f; // 0: never
    f32 restlessness = 1.0f;     // of the eyes: small jumps, as living ones make
    f32 speechStrength = 1.0f;
    void blink() { m_blink = 0.0f; }

    void update(f32 dt);
    // Adds morph weights, and turns the eyes and the jaw. `character` places it in the world.
    void apply(const Skeleton& skeleton, const Transform& character, Pose& pose);

    f32 eyesClosed() const; // 0 to 1

private:
    struct State {
        f32 weight = 0.0f, target = 0.0f, rate = 0.0f;
    };
    const FaceRig& m_rig;
    Array<State> m_states; // per expression
    const LipSyncTrack* m_speech = nullptr;
    f32 m_speechTime = 0.0f;
    bool m_direct = false;
    f32 m_visemes[kVisemeCount] = {};
    f32 m_shown[kVisemeCount] = {};
    f32 m_blink = 1e9f;     // seconds since it began
    f32 m_nextBlink = 2.0f; // seconds
    Vec3 m_target{};
    bool m_looks = false;
    Vec2 m_gaze{};          // angles now: to the left, up
    Vec2 m_drift{};
    f32 m_nextJump = 0.5f;
    f32 m_dt = 0.0f;
    Pcg32 m_random;
    Array<Transform> m_model;
};

} // namespace nt::animation
