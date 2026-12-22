#include <Nothonics/Animation/Actions.h>
#include <Nothonics/Animation/Face.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::animation;

namespace {

Transform at(Vec3 p, Quat r = {}) { return Transform{p, r, {1, 1, 1}}; }

// Every joint of the clip moves along y to `height`; the root goes along -z at `speed`.
KeyframeClip lift(f32 height, f32 duration, f32 speed = 0.0f) {
    KeyframeClip clip;
    clip.loops = false;
    clip.joints.resize(3);
    clip.joints[0].translation.key(0.0f, {});
    clip.joints[0].translation.key(duration, Vec3{0, 0, -speed * duration});
    for (u32 j = 1; j < 3; ++j) {
        clip.joints[j].translation.key(0.0f, Vec3{0, height, 0});
        clip.joints[j].translation.key(duration, Vec3{0, height, 0});
    }
    clip.updateDuration();
    return clip;
}

// A voice: pulses (or noise) through resonances, as in a throat.
struct Voice {
    Array<f32> samples;
    f32 phase = 0.0f, state[4][2] = {}, slope = 0.0f;
    u32 seed = 1;
    static constexpr f32 kRate = 48000.0f;

    f32 noise() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<f32>(seed >> 8) * 0x1p-23f - 1.0f;
    }
    void silence(f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds * kRate); ++i) samples.push(0.0005f * noise());
    }
    void vowel(f32 seconds, f32 f1, f32 f2, f32 f3, f32 loudness = 1.0f, f32 pitch = 120.0f) {
        const f32 formants[] = {f1, f2, f3, 3500.0f}, widths[] = {70.0f, 90.0f, 130.0f, 200.0f};
        const u32 count = static_cast<u32>(seconds * kRate);
        const u32 first = samples.size();
        f32 peak = 1e-6f;
        for (u32 i = 0; i < count; ++i) {
            phase += pitch / kRate;
            f32 x = phase >= 1.0f ? 1.0f : 0.0f;
            phase -= floor(phase);
            slope = slope * 0.96f + x; // the glottis' dull sound
            x = slope;
            for (u32 k = 0; k < 4; ++k) {
                const f32 r = static_cast<f32>(exp(-static_cast<f64>(kPi * widths[k] / kRate))), w = kTwoPi * formants[k] / kRate;
                const f32 gain = 1.0f - 2.0f * r * cos(w) + r * r;
                const f32 y = gain * x + 2.0f * r * cos(w) * state[k][0] - r * r * state[k][1];
                state[k][1] = state[k][0];
                state[k][0] = y;
                x = y;
            }
            samples.push(x);
            peak = max(peak, abs(x));
        }
        for (u32 i = first; i < samples.size(); ++i) {
            const f32 t = static_cast<f32>(i - first) / kRate;
            const f32 edge = saturate(min(t, seconds - t) / 0.01f);
            samples[i] *= 0.5f * loudness * edge / peak;
        }
    }
    void hiss(f32 seconds, f32 loudness = 0.25f) { // an S
        f32 last = 0.0f, before = 0.0f;
        for (u32 i = 0; i < static_cast<u32>(seconds * kRate); ++i) {
            const f32 x = noise(), high = x - 2.0f * last + before; // +12 dB per octave
            before = last;
            last = x;
            samples.push(high * 0.25f * loudness);
        }
    }
};

} // namespace

NT_TEST(Actions, SectionsFadesAndEvents) {
    Skeleton s;
    s.addJoint(Name("root"), -1, at({}));
    s.addJoint(Name("spine"), 0, at({}));
    s.addJoint(Name("arm"), 1, at({}));
    KeyframeClip windup = lift(1.0f, 0.5f), strike = lift(2.0f, 0.25f), recover = lift(3.0f, 0.5f);
    strike.events.push(ClipEvent{0.0f, Name("swing"), 0.0f});
    strike.events.push(ClipEvent{0.125f, Name("hit"), 1.0f});
    Action attack;
    attack.fadeIn = 0.1f;
    attack.fadeOut = 0.2f;
    attack.slot = Name("body");
    const u32 a = attack.addSection("windup", windup), b = attack.addSection("strike", strike), c = attack.addSection("recover", recover);
    NT_EXPECT(attack.section("strike") == b && attack.section("nothing") == Action::kEnd);

    constexpr f32 kDt = 1.0f / 64.0f;
    ActionPlayer player;
    Pose pose;
    Array<Name> events;
    const auto step = [&] {
        pose = s.restPose();
        player.update(kDt, s, pose, [&](const ClipEvent& e) { events.push(e.name); });
        return pose.joints[2].translation.y;
    };
    // Held: the wind-up goes round until it is let go.
    const ActionId id = player.play(attack);
    player.setNext(id, a, a);
    f32 last = 0.0f;
    for (u32 i = 0; i < 7; ++i) {
        const f32 y = step();
        NT_EXPECT(y > last && y <= 1.0f);
        last = y;
    }
    for (u32 i = 0; i < 100; ++i) NT_EXPECT_NEAR(step(), 1.0f, 1e-5f);
    NT_EXPECT(player.section(id) == a && player.isPlaying(id) && events.empty());
    player.setNext(id, a, b);
    u32 guard = 0;
    while (player.section(id) == a && guard++ < 100) step();
    NT_EXPECT_NEAR(pose.joints[2].translation.y, 2.0f, 1e-5f);
    NT_REQUIRE(events.size() == 1);
    NT_EXPECT(events[0] == Name("swing"));
    while (player.section(id) == b && guard++ < 200) step();
    NT_EXPECT_EQ(events.size(), 2u);
    NT_EXPECT_EQ(player.section(id), c);
    // The whole recovery takes half a second, and its end fades to nothing.
    u32 frames = 0;
    f32 y = 3.0f;
    while (player.active() && frames++ < 100) {
        const f32 now = step();
        NT_EXPECT(now <= y + 1e-5f);
        NT_EXPECT(player.active() || now < 0.3f);
        y = now;
    }
    NT_EXPECT_NEAR(static_cast<f32>(frames) * kDt, 0.5f, 0.05f);
    NT_REQUIRE(player.ended().size() == 1);
    NT_EXPECT(player.ended()[0].id == id && !player.ended()[0].interrupted);

    // Only the upper body, over what is there
    JointMask upper;
    upper.weights.resize(3);
    upper.weights[2] = 1.0f;
    attack.mask = &upper;
    const ActionId second = player.play(attack);
    for (u32 i = 0; i < 20; ++i) step();
    NT_EXPECT_NEAR(pose.joints[2].translation.y, 1.0f, 1e-5f);
    NT_EXPECT_NEAR(pose.joints[1].translation.y, 0.0f, 1e-5f);
    // Another one in the slot takes over, one in another slot does not.
    Action wave, flinch;
    wave.slot = Name("body");
    wave.addSection("wave", recover);
    flinch.slot = Name("add");
    flinch.additive = true;
    flinch.addSection("flinch", windup);
    player.play(flinch);
    step();
    NT_EXPECT(player.isPlaying(second));
    player.play(wave);
    NT_EXPECT(!player.isPlaying(second));
    bool interrupted = false;
    for (u32 i = 0; i < 16; ++i) {
        const f32 height = step();
        NT_EXPECT(height > 1.0f && height <= 4.0f);
        for (const ActionPlayer::End& end : player.ended()) interrupted |= end.id == second && end.interrupted;
    }
    NT_EXPECT(interrupted);
    NT_EXPECT_NEAR(pose.joints[1].translation.y, 4.0f, 1e-4f); // 3 plus the additive 1
    player.stopAll(0.0f);
    step();
    NT_EXPECT(!player.active());
}

NT_TEST(Actions, RootMotionReplacesTheMovement) {
    Skeleton s;
    s.addJoint(Name("root"), -1, at({}));
    s.addJoint(Name("spine"), 0, at({}));
    s.addJoint(Name("arm"), 1, at({}));
    const KeyframeClip lunge = lift(0.0f, 1.0f, 4.0f);
    Action action;
    action.rootMotion = true;
    action.fadeIn = action.fadeOut = 0.0f;
    action.addSection("first", lunge, 0.0f, 0.5f);
    action.addSection("second", lunge, 0.5f, 1.0f, 2.0f);
    ActionPlayer player;
    player.play(action);
    Vec3 moved{};
    Pose pose;
    for (u32 i = 0; i < 60; ++i) {
        pose = s.restPose();
        player.update(1.0f / 48.0f, s, pose);
        if (!player.moves()) break;
        moved += player.rootMotion(Transform{}).translation;
        NT_EXPECT(length(pose.joints[0].translation) < 1e-4f);
    }
    NT_EXPECT_NEAR(moved.z, -4.0f, 0.2f); // but for the last part of a frame
    const Transform walking = at({0, 0, -1});
    NT_EXPECT(player.rootMotion(walking).translation == walking.translation);
}

NT_TEST(LipSync, FindsVowelsAndHisses) {
    struct Part {
        Viseme viseme;
        f32 seconds;
    };
    const Part parts[] = {{Viseme::Silence, 0.3f}, {Viseme::AA, 0.25f}, {Viseme::I, 0.2f}, {Viseme::O, 0.25f}, {Viseme::Silence, 0.08f}, {Viseme::SS, 0.15f},
                          {Viseme::U, 0.25f},      {Viseme::E, 0.2f},   {Viseme::Silence, 0.4f}};
    Voice voice;
    for (const Part& p : parts) {
        switch (p.viseme) {
        case Viseme::AA: voice.vowel(p.seconds, 750, 1250, 2500); break;
        case Viseme::I: voice.vowel(p.seconds, 300, 2300, 3000, 0.7f, 130.0f); break;
        case Viseme::O: voice.vowel(p.seconds, 500, 900, 2400, 0.9f, 110.0f); break;
        case Viseme::U: voice.vowel(p.seconds, 330, 850, 2300, 0.7f); break;
        case Viseme::E: voice.vowel(p.seconds, 550, 1850, 2500, 0.8f, 125.0f); break;
        case Viseme::SS: voice.hiss(p.seconds); break;
        default: voice.silence(p.seconds); break;
        }
    }
    const auto truth = [&](f32 time) {
        f32 end = 0.0f;
        for (const Part& p : parts) {
            end += p.seconds;
            if (time < end) return p.viseme;
        }
        return Viseme::Silence;
    };
    const auto shapeAt = [](const LipSyncTrack& track, f32 time) {
        Viseme now = Viseme::Silence;
        for (const LipSyncTrack::Key& key : track.keys) {
            if (key.time <= time) now = key.viseme;
        }
        return now;
    };
    const StringView texts[] = {"", "/AA IY O S U E/"};
    f32 right[3] = {};
    for (u32 k = 0; k < 2; ++k) {
        const LipSyncTrack track = makeLipSync(voice.samples.span(), 48000, texts[k]);
        NT_EXPECT_NEAR(track.duration, 2.08f, 0.01f);
        u32 good = 0, count = 0;
        for (f32 t = 0.0f; t < track.duration; t += 0.01f, ++count) good += shapeAt(track, t) == truth(t) ? 1 : 0;
        right[k] = static_cast<f32>(good) / static_cast<f32>(count);
        for (const LipSyncTrack::Key& key : track.keys) {
            NT_LOG_INFO("AnimationTests", "%s %.2f %s (%.2f)", k ? "text " : "sound", static_cast<f64>(key.time), visemeName(key.viseme).data(), static_cast<f64>(key.strength));
        }
        // Weights add up to about one mouth.
        f32 weights[kVisemeCount];
        for (f32 t = 0.0f; t < track.duration; t += 0.013f) {
            track.sample(t, weights);
            f32 sum = 0.0f;
            for (const f32 w : weights) sum += w;
            NT_EXPECT(sum > 0.6f && sum < 1.1f);
        }
        track.sample(0.42f, weights);
        NT_EXPECT(weights[static_cast<u32>(Viseme::AA)] > 0.6f);
    }
    // As it comes, in pieces of any size
    LipSyncAnalyzer live(48000);
    u32 good = 0, count = 0;
    for (u32 i = 0; i + 441 <= voice.samples.size(); i += 441) {
        live.push(Span<const f32>(&voice.samples[i], 441));
        const Span<const f32> weights = live.weights();
        u32 best = 0;
        for (u32 v = 1; v < kVisemeCount; ++v) best = weights[v] > weights[best] ? v : best;
        ++count;
        good += static_cast<Viseme>(best) == truth(static_cast<f32>(i) / 48000.0f - 0.03f) ? 1 : 0;
    }
    right[2] = static_cast<f32>(good) / static_cast<f32>(count);
    NT_LOG_INFO("AnimationTests", "Right mouth shape: %.0f %% of the time from sound, %.0f %% with text, %.0f %% live", static_cast<f64>(right[0] * 100), static_cast<f64>(right[1] * 100),
                static_cast<f64>(right[2] * 100));
    NT_EXPECT(right[0] > 0.8f && right[1] > 0.88f && right[2] > 0.65f);
}

NT_TEST(LipSync, EnglishSpelling) {
    struct Case {
        const char* text;
        const char* shapes;
    };
    const Case cases[] = {{"Hello", "E DD O"}, {"ship", "CH I PP"}, {"five", "FF aa I FF"}, {"name", "nn E I PP"}, {"think", "TH I nn kk"}, {"boot", "PP U DD"},
                          {"Yes, no.", "I E SS sil nn O sil"}, {"/HH AH0 L OW1/", "aa DD O U"}, {"mission", "PP I SS CH E nn"}, {"don't", "DD O nn DD"}};
    for (const Case& c : cases) {
        Array<Viseme> found;
        visemesOf(c.text, found);
        String shapes;
        for (const Viseme v : found) {
            if (!shapes.empty()) shapes.append(" ");
            shapes.append(visemeName(v));
        }
        if (!(shapes.view() == StringView(c.shapes))) NT_LOG_INFO("AnimationTests", "%s: %s", c.text, shapes.cStr());
        NT_EXPECT(shapes.view() == StringView(c.shapes));
    }
}

NT_TEST(Face, ExpressionsSpeechBlinksAndEyes) {
    Skeleton s;
    s.addJoint(Name("neck"), -1, at({0, 1.6f, 0}));
    const u32 head = s.addJoint(Name("head"), 0, at({0, 0.1f, 0}));
    const Quat odd = Quat::fromAxisAngle({1, 0, 0}, 1.2f); // eye joints of real models point anywhere
    const u32 left = s.addJoint(Name("eyeL"), static_cast<i32>(head), at({-0.03f, 0.05f, -0.08f}, odd)), right = s.addJoint(Name("eyeR"), static_cast<i32>(head), at({0.03f, 0.05f, -0.08f}, odd));
    const u32 jaw = s.addJoint(Name("jaw"), static_cast<i32>(head), at({0, -0.05f, 0}));
    const Name morphs[] = {Name("smileL"), Name("smileR"), Name("viseme_AA"), Name("viseme_PP"), Name("viseme_sil"), Name("blink")};
    FaceRig rig;
    rig.setMorphNames(morphs);
    const FaceRig::Part parts[] = {{"SmileL", 1.0f}, {"smileR", 0.5f}, {"unknown", 1.0f}};
    const u32 smile = rig.addExpression("smile", parts);
    NT_EXPECT_EQ(rig.expression("smile"), smile);
    NT_EXPECT_EQ(rig.findVisemes("viseme_"), 3u);
    NT_EXPECT(rig.setBlink("blink"));
    NT_EXPECT(!rig.setBlink("nothing"));
    NT_EXPECT(rig.setBlink("blink"));
    rig.setJaw(jaw);
    rig.setEyes(left, right, head);

    Face face(rig, 5);
    constexpr f32 kDt = 1.0f / 100.0f;
    Pose pose;
    const Transform character = at({10, 0, 5}, Quat::fromAxisAngle({0, 1, 0}, 0.7f));
    const auto step = [&] {
        pose = s.restPose();
        face.update(kDt);
        face.apply(s, character, pose);
        while (pose.morphs.size() < 6) pose.morphs.push(0.0f);
    };
    face.setExpression(smile, 0.8f, 0.2f);
    for (u32 i = 0; i < 10; ++i) step();
    NT_EXPECT_NEAR(pose.morphs[0], 0.4f, 0.01f);
    for (u32 i = 0; i < 20; ++i) step();
    NT_EXPECT_NEAR(pose.morphs[0], 0.8f, 1e-5f);
    NT_EXPECT_NEAR(pose.morphs[1], 0.4f, 1e-5f);

    LipSyncTrack track;
    track.duration = 0.6f;
    track.keys.push({0.0f, Viseme::Silence, 1.0f});
    track.keys.push({0.1f, Viseme::AA, 1.0f});
    track.keys.push({0.35f, Viseme::PP, 1.0f});
    face.speak(track);
    for (u32 i = 0; i < 25; ++i) step();
    NT_EXPECT(pose.morphs[2] > 0.95f && pose.morphs[3] < 0.05f);
    NT_EXPECT(distance(pose.joints[jaw].rotation.rotate({0, 0, -1}), Vec3{0, 0, -1}) > 0.2f);
    for (u32 i = 0; i < 25; ++i) step();
    NT_EXPECT(pose.morphs[3] > 0.95f && pose.morphs[2] < 0.05f);
    for (u32 i = 0; i < 40; ++i) step();
    NT_EXPECT(!face.speaking() && pose.morphs[3] < 0.05f);

    // A minute: about 15 blinks, each closes the eyes.
    u32 blinks = 0;
    bool closed = false;
    for (u32 i = 0; i < 6000; ++i) {
        step();
        const bool now = pose.morphs[5] > 0.95f;
        blinks += now && !closed ? 1 : 0;
        closed = now;
    }
    NT_EXPECT(blinks >= 9 && blinks <= 24);

    // Both eyes meet at what they look at.
    face.restlessness = 0.0f;
    const auto gaze = [&](u32 eye, Vec3& from) {
        Array<Transform> model;
        model.resize(s.jointCount());
        localToModel(s, pose.joints.span(), model.span());
        from = (character * model[eye]).translation;
        // The eye's forward is what was the head's -z at rest.
        return (character.rotation * model[eye].rotation * conjugate(odd)).rotate({0, 0, -1});
    };
    const Vec3 target = character.transformPoint({0.15f, 1.85f, -0.7f});
    face.lookAt(target);
    for (u32 i = 0; i < 300; ++i) step();
    const u32 eyes[] = {left, right};
    for (const u32 eye : eyes) {
        Vec3 from;
        const Vec3 along = gaze(eye, from);
        NT_EXPECT(distance(from + along * distance(from, target), target) < 0.01f);
    }
    // Not farther than eyes can turn
    face.lookAt(character.transformPoint({5, 1.7f, -0.5f}));
    for (u32 i = 0; i < 100; ++i) step();
    Vec3 from;
    const Vec3 ahead = character.rotation.rotate({0, 0, -1});
    NT_EXPECT_NEAR(acos(clamp(dot(gaze(left, from), ahead), -1.0f, 1.0f)), 0.6f, 0.02f);
    face.lookAhead();
    for (u32 i = 0; i < 100; ++i) step();
    NT_EXPECT(dot(gaze(left, from), ahead) > 0.999f);
}
