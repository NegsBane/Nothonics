// The mixer without a device: what it would play is recorded and measured.

#include "Signals.h"

#include <Nothonics/Audio/Music.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::audio;
using namespace nt::audio::test;

namespace {

constexpr AudioSystemDesc kOffline{.device = false};
constexpr f32 kCenter = 0.70710678f; // a mono sound in each of two speakers

struct Offline : AudioSystem {
    explicit Offline(u32 channels = 2, u32 maxVoices = 64, u32 maxAudible = 32) {
        AudioSystemDesc desc = kOffline;
        desc.channels = channels;
        desc.maxVoices = maxVoices;
        desc.maxAudible = maxAudible;
        initialize(desc);
    }
};

// Seconds by which the right ear hears it later
f32 lag(const Recording& r, u32 from, u32 to) {
    f64 best = -1e9;
    i32 at = 0;
    for (i32 d = -60; d <= 60; ++d) {
        f64 sum = 0.0;
        for (u32 i = from; i < to; ++i) sum += static_cast<f64>(r.at(i, 0)) * static_cast<f64>(r.at(static_cast<u32>(static_cast<i32>(i) + d), 1));
        if (sum > best) best = sum, at = d;
    }
    return static_cast<f32>(at) / 48000.0f;
}

} // namespace

NT_TEST(Mixer, PlaysSamplesUnchanged) {
    Offline audio;
    const Array<f32> samples = noise(0.1f);
    const VoiceId voice = audio.play(mono(samples));
    NT_EXPECT(audio.isPlaying(voice));
    const Recording r = record(audio, 0.16f); // whole blocks of the mixer: voices start with one
    f32 worst = 0.0f;
    for (u32 i = 0; i < samples.size(); ++i) worst = max(worst, abs(r.at(i + kLatency, 0) - samples[i] * kCenter));
    NT_EXPECT(worst < 1e-4f);
    NT_EXPECT(r.at(kLatency - 1, 0) == 0.0f && r.peak(0, samples.size() + kLatency, r.frames()) == 0.0f);
    NT_EXPECT(!audio.isPlaying(voice));
    NT_EXPECT_EQ(audio.stats().voices, 0u);

    // Panned and in stereo
    Array<f32> both;
    for (const f32 s : samples) both.push(s), both.push(-0.5f * s);
    audio.play(Sound::fromSamples(Span<const f32>(both.data(), both.size()), 2, 48000));
    const Recording stereo = record(audio, 0.08f);
    NT_EXPECT_NEAR(stereo.at(kLatency + 500, 0), samples[500], 1e-4f);
    NT_EXPECT_NEAR(stereo.at(kLatency + 500, 1), -0.5f * samples[500], 1e-4f);
    record(audio, 0.048f);
    audio.play(mono(samples), {.pan = -1.0f});
    const Recording left = record(audio, 0.1f);
    NT_EXPECT_NEAR(left.at(kLatency + 500, 0), samples[500], 1e-4f);
    NT_EXPECT(left.peak(1, 0, left.frames()) < 1e-4f);
}

NT_TEST(Mixer, Resampling) {
    // Other rates and pitches: the right tone, and little besides it
    const struct {
        u32 rate;
        f32 pitch, tone, expected, limit; // decibels under the tone
    } cases[] = {{44100, 1.0f, 1000.0f, 1000.0f, -75.0f}, {22050, 1.0f, 1000.0f, 1000.0f, -75.0f}, {48000, 0.5f, 3000.0f, 1500.0f, -75.0f}, {48000, 1.5f, 1000.0f, 1500.0f, -70.0f}, {96000, 1.0f, 2000.0f, 2000.0f, -70.0f}};
    for (const auto& c : cases) {
        Offline audio;
        audio.play(mono(sine(c.tone, 1.0f, c.rate), c.rate), {.pitch = c.pitch});
        const Recording r = record(audio, 0.45f);
        f32 rest = 0.0f;
        const f32 tone = r.tone(0, c.expected, 48000, 2000, 18000, &rest);
        NT_EXPECT_NEAR(tone, 0.5f * kCenter, 0.01f);
        if (toDecibels(rest / tone) > c.limit) NT_LOG_WARNING("AudioTests", "%u Hz x %.1f: %.1f dB", c.rate, static_cast<f64>(c.pitch), static_cast<f64>(toDecibels(rest / tone)));
        NT_EXPECT(toDecibels(rest / tone) <= c.limit);
    }
    // Tones that the output cannot hold do not come back as others
    Offline audio;
    audio.play(mono(sine(17000.0f, 1.0f)), {.pitch = 2.0f});
    const Recording r = record(audio, 0.4f);
    NT_EXPECT_NEAR(toDecibels(r.rms(0, 2000, 18000)), -80.0f, 30.0f);
}

NT_TEST(Mixer, Loops) {
    // 480 Hz: 100 samples a period. A loop of 10 periods after a start of 5 has no seams.
    const Array<f32> samples = sine(480.0f, 0.05f);
    const Sound plain = mono(samples).withLoop(500, 1500);
    for (u32 pass = 0; pass < 2; ++pass) {
        Offline audio;
        const VoiceId voice = audio.play(plain, {.pitch = pass == 0 ? 1.0f : 0.77f, .loop = true});
        const Recording r = record(audio, 1.0f);
        f32 rest = 0.0f;
        const f32 frequency = pass == 0 ? 480.0f : 480.0f * 0.77f;
        NT_EXPECT_NEAR(r.tone(0, frequency, 48000, 4000, 44000, &rest), 0.5f * kCenter, 0.005f);
        NT_EXPECT(rest < 0.001f);
        NT_EXPECT(audio.isPlaying(voice));
        NT_EXPECT(audio.position(voice) < 1500.0 / 48000.0);
        audio.stop(voice, 0.02f);
        const Recording end = record(audio, 0.1f);
        NT_EXPECT(!audio.isPlaying(voice));
        NT_EXPECT_EQ(end.peak(0, 3000, end.frames()), 0.0f);
        // No click: neighbors stay close
        f32 jump = 0.0f;
        for (u32 i = 1; i < end.frames(); ++i) jump = max(jump, abs(end.at(i, 0) - end.at(i - 1, 0)));
        NT_EXPECT(jump < 0.03f);
    }
}

NT_TEST(Mixer, PackedAndStreamed) {
    // Longer than all buffers, with a loop over the ends of blocks
    Array<i16> samples;
    const Array<f32> hiss = noise(1.4f, 48000, 0.2f), tone = sine(700.0f, 1.4f);
    for (u32 i = 0; i < tone.size(); ++i) samples.push(static_cast<i16>((tone[i] + 0.1f * hiss[i]) * 32767.0f));
    Array<u8> qoa, wav;
    encodeQoa(samples, 1, 48000, qoa);
    encodeWav(samples, 1, 48000, wav);
    Sound packed;
    NT_REQUIRE(Sound::load(qoa, packed));
    Array<i16> unpacked;
    packed.decode(unpacked);
    const Sound plain = Sound::fromSamples(Span<const i16>(unpacked.data(), unpacked.size()), 1, 48000);
    const VoiceDesc loop{.pitch = 1.01f, .loop = true};
    Offline a, b;
    a.play(plain.withLoop(7000, 60000), loop);
    b.play(packed.withLoop(7000, 60000), loop);
    const Recording ra = record(a, 3.0f), rb = record(b, 3.0f);
    f32 worst = 0.0f;
    for (u32 i = 0; i < ra.frames(); ++i) worst = max(worst, abs(ra.at(i, 0) - rb.at(i, 0)));
    NT_EXPECT_EQ(worst, 0.0f);

    String path;
    platform::knownFolderPath(platform::KnownFolder::Temp, path);
    path = platform::pathJoin(path, "NothonicsAudioStream.wav");
    platform::writeFile(path.cStr(), wav.data(), wav.size());
    Sound stream;
    NT_REQUIRE(Sound::openStream(path.cStr(), stream));
    Offline c, d;
    c.play(Sound::fromSamples(Span<const i16>(samples.data(), samples.size()), 1, 48000).withLoop(7000, 60000), loop);
    const VoiceId voice = d.play(stream.withLoop(7000, 60000), loop);
    Recording rc, rd;
    // Ten times as fast as in reality; the file has to keep up
    for (u32 i = 0; i < 60; ++i) {
        record(c, rc, 0.05f);
        record(d, rd, 0.05f);
        platform::sleepSeconds(0.005);
    }
    NT_EXPECT_EQ(d.stats().streamGaps, 0u);
    worst = 0.0f;
    for (u32 i = 0; i < rc.frames(); ++i) worst = max(worst, abs(rc.at(i, 0) - rd.at(i, 0)));
    NT_EXPECT_EQ(worst, 0.0f);
    d.seek(voice, 0.5);
    for (u32 i = 0; i < 10; ++i) {
        record(d, 0.02f);
        platform::sleepSeconds(0.01);
    }
    NT_EXPECT_NEAR(static_cast<f32>(d.position(voice)), 0.5f + 0.2f * 1.01f, 0.02f);
    NT_EXPECT(record(d, 0.02f).rms(0, 0, 900) > 0.1f);
    d.shutdown(); // while it plays
    platform::deleteFile(path.cStr());
}

NT_TEST(Mixer, VoicesAndPriorities) {
    Offline audio(2, 8, 2);
    const Sound tone = mono(sine(500.0f, 0.5f)), other = mono(sine(2000.0f, 0.5f)), third = mono(sine(5000.0f, 0.5f));
    audio.play(tone, {.volume = 0.2f});
    audio.play(other, {.volume = 0.05f, .priority = 1});
    const VoiceId loser = audio.play(third, {.volume = 0.1f});
    Recording r = record(audio, 0.2f);
    NT_EXPECT_EQ(audio.stats().voices, 3u);
    NT_EXPECT_EQ(audio.stats().audible, 2u);
    NT_EXPECT(r.tone(0, 500.0f, 48000, 1000, 9000) > 0.05f && r.tone(0, 2000.0f, 48000, 1000, 9000) > 0.01f);
    NT_EXPECT(r.tone(0, 5000.0f, 48000, 1000, 9000) < 1e-3f);
    NT_EXPECT_NEAR(static_cast<f32>(audio.position(loser)), 0.2f, 0.01f); // goes on unheard
    audio.setVolume(loser, 1.0f);
    record(audio, 0.05f);
    r = record(audio, 0.15f);
    NT_EXPECT(r.tone(0, 5000.0f, 48000, 0, 7000) > 0.3f && r.tone(0, 500.0f, 48000, 0, 7000) < 1e-3f);

    // No more voices than there are; ids of ended ones do nothing
    VoiceId last;
    for (u32 i = 0; i < 20; ++i) last = audio.play(tone);
    NT_EXPECT(!last.valid());
    record(audio, 0.6f);
    NT_EXPECT_EQ(audio.stats().voices, 0u);
    const VoiceId again = audio.play(tone);
    NT_EXPECT(again.valid() && !audio.isPlaying(loser));
    audio.stop(loser);
    audio.setVolume(loser, 0.0f);
    record(audio, 0.1f);
    NT_EXPECT(audio.isPlaying(again));

    audio.setPaused(again, true);
    record(audio, 0.05f);
    const f64 at = audio.position(again);
    NT_EXPECT_EQ(record(audio, 0.5f).peak(0, 0, 24000), 0.0f);
    NT_EXPECT(audio.position(again) == at);
    audio.setPaused(again, false);
    NT_EXPECT(record(audio, 0.1f).rms(0, 1000, 4000) > 0.1f);
    audio.stopAll();
    record(audio, 0.2f);
    NT_EXPECT_EQ(audio.stats().voices, 0u);
}

NT_TEST(Mixer, Spatial) {
    const Sound tone = mono(sine(1000.0f, 1.0f)).withLoop(0, 48000);
    const auto listen = [&](Vec3 position, Vec3 velocity = {}, u32 channels = 2) {
        Offline audio(channels);
        audio.play(tone, {.loop = true, .spatial = true, .position = position, .velocity = velocity, .minDistance = 2.0f, .maxDistance = 50.0f});
        return record(audio, 0.5f);
    };
    const u32 from = 2000, to = 22000;
    Recording r = listen({5, 0, 0});
    NT_EXPECT(r.rms(1, from, to) > 5.0f * r.rms(0, from, to));
    r = listen({0, 0, -4});
    NT_EXPECT_NEAR(r.rms(0, from, to), r.rms(1, from, to), 1e-3f);
    const f32 atFour = r.rms(0, from, to), atEight = listen({0, 0, -8}).rms(0, from, to), atOne = listen({0, 0, -1}).rms(0, from, to);
    NT_EXPECT_NEAR(atEight / atFour, 0.5f, 0.03f);
    NT_EXPECT_NEAR(atFour / atOne, 0.5f, 0.03f); // within minDistance it gets no louder
    NT_EXPECT_EQ(listen({0, 0, -51}).peak(0, 0, 20000), 0.0f);
    // Coming nearer at a tenth of the speed of sound
    r = listen({0, 0, -30}, {0, 0, 34.3f});
    NT_EXPECT(r.tone(0, 1000.0f / 0.9f, 48000, from, to) > 10.0f * r.tone(0, 1000.0f, 48000, from, to));

    // The listener turns: what was in front is now on the right
    Offline audio;
    audio.setListener({{10, 0, 0}, {}, Quat::fromAxisAngle({0, 1, 0}, kHalfPi)}); // looks along -x
    const VoiceId voice = audio.play(tone, {.loop = true, .spatial = true, .position = {10, 0, -5}});
    r = record(audio, 0.3f);
    NT_EXPECT(r.rms(1, from, 14000) > 5.0f * r.rms(0, from, 14000));
    // A wall
    const f32 clear = r.rms(1, from, 14000);
    audio.setOcclusion(voice, 1.0f);
    record(audio, 0.3f);
    NT_EXPECT(record(audio, 0.2f).rms(1, 0, 9000) < 0.4f * clear);
    // Sources that point away
    audio.stopAll();
    record(audio, 0.2f);
    audio.play(tone, {.loop = true, .spatial = true, .position = {10, 0, -5}, .direction = {0, 0, -1}, .coneInner = 1.0f, .coneOuter = 2.0f, .coneVolume = 0.1f});
    NT_EXPECT_NEAR(record(audio, 0.3f).rms(1, from, 14000) / clear, 0.1f, 0.02f);

    // Speakers all around: 7.1
    const struct {
        Vec3 position;
        u32 channel;
    } speakers[] = {{{0, 0, -5}, 2}, {{5, 0, 0}, 7}, {{-5, 0, 0}, 6}, {{-2.5f, 0, 4.330127f}, 4}, {{2.5f, 0, 4.330127f}, 5}};
    for (const auto& s : speakers) {
        r = listen(s.position, {}, 8);
        for (u32 c = 0; c < 8; ++c) NT_EXPECT(c == s.channel ? r.rms(c, from, to) > 0.1f : r.rms(c, from, to) < 0.01f);
    }
}

NT_TEST(Mixer, Headphones) {
    const Sound hiss = mono(noise(0.5f));
    const auto listen = [&](Vec3 position) {
        Offline audio;
        audio.setHeadphones(true);
        audio.play(hiss, {.spatial = true, .position = position, .falloff = Falloff::None});
        return record(audio, 0.4f);
    };
    Recording r = listen({-5, 0, 0});
    NT_EXPECT_NEAR(lag(r, 4000, 12000), 0.00066f, 0.00008f); // the way around the head
    NT_EXPECT(r.rms(0, 4000, 12000) > 1.5f * r.rms(1, 4000, 12000));
    r = listen({0, 0, -5});
    NT_EXPECT_EQ(lag(r, 4000, 12000), 0.0f);
    NT_EXPECT_NEAR(r.rms(0, 4000, 12000), r.rms(1, 4000, 12000), 1e-4f);
    r = listen({5, 0, 0});
    NT_EXPECT_NEAR(lag(r, 4000, 12000), -0.00066f, 0.00008f);
}

NT_TEST(Mixer, Buses) {
    Offline audio;
    const BusId world = audio.createBus("World"), steps = audio.createBus("Steps", world), speech = audio.createBus("Speech");
    NT_EXPECT(audio.findBus("steps") == kNoBus && audio.findBus("Steps") == steps && audio.busCount() == 4);
    const Sound tone = mono(sine(1000.0f, 1.0f)).withLoop(0, 48000), voice = mono(sine(3000.0f, 0.3f));
    audio.play(tone, {.bus = steps, .loop = true});
    const f32 full = record(audio, 0.2f).rms(0, 4000, 9000);
    NT_EXPECT(audio.busPeak(steps) > 0.3f && audio.busPeak(world) > 0.3f && audio.busPeak(speech) == 0.0f);
    audio.setBusVolume(world, 0.5f);
    record(audio, 0.1f);
    NT_EXPECT_NEAR(record(audio, 0.1f).rms(0, 0, 4800), 0.5f * full, 0.002f);
    audio.setBusMuted(steps, true);
    record(audio, 0.1f);
    NT_EXPECT(record(audio, 0.1f).peak(0, 0, 4800) < 1e-5f);
    audio.setBusMuted(steps, false);
    audio.setBusVolume(world, 1.0f);
    audio.setBusPaused(world, true);
    record(audio, 0.1f);
    NT_EXPECT_EQ(record(audio, 0.1f).peak(0, 0, 4800), 0.0f);
    audio.setBusPaused(world, false);

    // Speech makes the world quieter for as long as it lasts
    audio.duck(world, speech, -12.0f, -30.0f, 0.02f, 0.1f);
    record(audio, 0.3f);
    audio.play(voice, {.bus = speech});
    Recording r = record(audio, 0.3f);
    NT_EXPECT_NEAR(toDecibels(r.tone(0, 1000.0f, 48000, 6000, 14000) / (full * 1.41421f)), -12.0f, 0.7f);
    record(audio, 0.6f);
    r = record(audio, 0.2f);
    NT_EXPECT_NEAR(r.rms(0, 0, 9000), full, 0.01f);
}

NT_TEST(Mixer, Effects) {
    const Sound low = mono(sine(200.0f, 1.0f)).withLoop(0, 48000), high = mono(sine(8000.0f, 1.0f)).withLoop(0, 48000);
    {
        Offline audio;
        const BusId bus = audio.createBus("Filtered");
        const EffectId filter = audio.addEffect(bus, FilterDesc{.type = FilterType::LowPass, .frequency = 1000.0f});
        audio.play(low, {.bus = bus, .volume = 0.5f, .loop = true});
        audio.play(high, {.bus = bus, .volume = 0.5f, .loop = true});
        Recording r = record(audio, 0.3f);
        NT_EXPECT_NEAR(r.tone(0, 200.0f, 48000, 4000, 14000), 0.25f * kCenter, 0.005f);
        NT_EXPECT_NEAR(toDecibels(r.tone(0, 8000.0f, 48000, 4000, 14000) / (0.25f * kCenter)), -37.0f, 2.5f); // 12 dB an octave
        audio.setEffect(filter, FilterDesc{.type = FilterType::HighPass, .frequency = 1500.0f});
        audio.setEffect(filter, DelayDesc{}); // of another kind: ignored
        record(audio, 0.1f);
        r = record(audio, 0.3f);
        NT_EXPECT(r.tone(0, 200.0f, 48000, 0, 14000) < 0.01f && r.tone(0, 8000.0f, 48000, 0, 14000) > 0.16f);
        audio.removeEffect(filter);
        audio.removeEffect(filter);
        record(audio, 0.1f);
        NT_EXPECT(record(audio, 0.3f).tone(0, 200.0f, 48000, 0, 14000) > 0.17f);
    }
    Array<f32> click;
    click.resize(480);
    for (u32 i = 0; i < click.size(); ++i) click[i] = i < 48 ? 0.5f * sin(kPi * static_cast<f32>(i) / 8.0f) : 0.0f;
    {
        Offline audio;
        const BusId bus = audio.createBus("Echo");
        audio.addEffect(bus, DelayDesc{.time = 0.1f, .feedback = 0.5f, .damping = 0.0f, .wet = 1.0f, .pingPong = true});
        audio.play(mono(click), {.bus = bus});
        const Recording r = record(audio, 0.5f);
        // Left, right, left at half the strength
        const f32 first = r.peak(0, 4800, 5400), second = r.peak(1, 9600, 10200), third = r.peak(0, 14400, 15000);
        NT_EXPECT(first > 0.2f && r.peak(1, 4800, 5400) < 0.001f && r.peak(0, 6000, 9500) < 0.001f);
        NT_EXPECT_NEAR(second, first, 0.03f);
        NT_EXPECT_NEAR(third, first * 0.5f, 0.03f);
    }
    {
        Offline audio;
        const BusId room = audio.createBus("Room");
        audio.addEffect(room, ReverbDesc{.decay = 1.0f, .damping = 0.0f, .preDelay = 0.0f, .wet = 1.0f, .dry = 0.0f});
        audio.play(mono(noise(0.1f)), {.sendBus = room, .send = 1.0f});
        const Recording r = record(audio, 1.3f);
        // 60 dB in a second: 30 dB in half of one
        const f32 early = r.rms(0, 10000, 14800), late = r.rms(0, 34000, 38800);
        NT_EXPECT(early > 0.005f);
        NT_EXPECT_NEAR(toDecibels(late / early), -30.0f, 3.0f);
        // Wide, not the same in both ears
        f64 together = 0.0;
        for (u32 i = 10000; i < 20000; ++i) together += static_cast<f64>(r.at(i, 0) * r.at(i, 1));
        NT_EXPECT(abs(together / 10000.0) < 0.35 * static_cast<f64>(r.rms(0, 10000, 20000) * r.rms(1, 10000, 20000)));
        record(audio, 2.0f);
        NT_EXPECT_EQ(record(audio, 0.1f).peak(0, 0, 4800), 0.0f); // asleep
    }
    {
        // Far too loud: the limiter on the master bus keeps it below -0.5 dB without breaking the wave
        Offline audio;
        for (u32 i = 0; i < 8; ++i) audio.play(low, {.volume = 2.0f, .loop = true});
        const Recording r = record(audio, 0.5f);
        NT_EXPECT(r.peak(0, 0, r.frames()) <= fromDecibels(-0.5f) + 1e-5f);
        f32 rest = 0.0f;
        const f32 tone = r.tone(0, 200.0f, 48000, 4000, 23000, &rest);
        NT_EXPECT(tone > 0.8f && rest < 0.05f * tone);
    }
    {
        Offline audio;
        const BusId bus = audio.createBus("Squeezed");
        audio.addEffect(bus, CompressorDesc{.threshold = -20.0f, .ratio = 4.0f, .attack = 0.001f, .release = 0.2f});
        audio.play(high, {.bus = bus, .pan = -1.0f, .loop = true}); // 6 samples a period: their peak is -7.3 dB, 12.7 above the threshold
        const Recording r = record(audio, 0.5f);
        NT_EXPECT_NEAR(toDecibels(r.tone(0, 8000.0f, 48000, 10000, 22000)), -6.0f - 12.7f * 0.75f, 0.3f);
    }
}

NT_TEST(Mixer, EventsAndMusic) {
    Offline audio;
    SoundEvent steps;
    for (u32 i = 0; i < 3; ++i) steps.sounds.push(mono(sine(1000.0f * static_cast<f32>(i + 1), 0.05f)));
    steps.pitchLow = steps.pitchHigh = 1.0f;
    i32 last = -1;
    for (u32 i = 0; i < 20; ++i) {
        NT_EXPECT(audio.play(steps).valid());
        const Recording r = record(audio, 0.1f);
        i32 which = 0;
        for (i32 k = 1; k < 3; ++k) {
            if (r.tone(0, 1000.0f * static_cast<f32>(k + 1), 48000, 300, 2300) > r.tone(0, 1000.0f * static_cast<f32>(which + 1), 48000, 300, 2300)) which = k;
        }
        NT_EXPECT(which != last);
        last = which;
    }
    steps.cooldown = 1.0f;
    NT_EXPECT(!audio.play(steps).valid());
    audio.update(1.5);
    NT_EXPECT(audio.play(steps).valid());
    SoundEvent alarm;
    alarm.sounds.push(mono(sine(500.0f, 2.0f)));
    alarm.maxPlaying = 2;
    for (u32 i = 0; i < 5; ++i) {
        audio.play(alarm);
        record(audio, 0.05f);
    }
    record(audio, 0.1f);
    NT_EXPECT_EQ(audio.stats().voices, 2u);
    audio.stopAll();
    record(audio, 0.1f);

    // Two layers that cancel each other out: only when they run together to the sample
    Array<f32> up = noise(1.0f), down;
    for (const f32 s : up) down.push(-s);
    Track track;
    track.layers.push(mono(up));
    track.layers.push(mono(down));
    track.beatsPerMinute = 120.0f;
    MusicPlayer music(audio);
    music.play(track);
    record(audio, 0.5f);
    NT_EXPECT(record(audio, 0.1f).rms(0, 0, 4000) > 0.05f);
    music.setLayer(1, 1.0f, 0.1f);
    record(audio, 0.7f); // past the first loop
    NT_EXPECT(record(audio, 0.1f).peak(0, 0, 4800) < 1e-3f);

    // The next track comes in on the bar: 2 seconds after the start of this one
    const f64 beat = music.beat();
    NT_EXPECT(beat > 2.4 && beat < 2.9);
    Track next;
    next.layers.push(mono(sine(1000.0f, 1.0f)));
    music.play(next, 0.05f, MusicChange::NextBar);
    Recording r;
    for (u32 i = 0; i < 100; ++i) {
        record(audio, r, 0.01f);
        music.update();
    }
    const u32 due = static_cast<u32>((4.0 - beat) * 0.5 * 48000.0) + kLatency;
    NT_EXPECT(r.peak(0, 0, due - 600) < 1e-3f);
    NT_EXPECT_NEAR(r.tone(0, 1000.0f, 48000, due + 6000, due + 12000), 0.5f * kCenter, 0.01f);
    NT_EXPECT_EQ(audio.stats().voices, 1u);
    music.stop(0.0f);
    record(audio, 0.05f);
    NT_EXPECT(!music.playing() && audio.stats().voices == 0);
}

NT_TEST(Mixer, WithoutOutput) {
    // Time passes in update, so that sounds end
    AudioSystem audio;
    NT_REQUIRE(audio.initialize(kOffline));
    const VoiceId voice = audio.play(mono(sine(500.0f, 0.5f)));
    for (u32 i = 0; i < 20; ++i) audio.update(1.0 / 60.0);
    NT_EXPECT(audio.isPlaying(voice));
    NT_EXPECT_NEAR(static_cast<f32>(audio.position(voice)), 20.0f / 60.0f, 0.01f);
    for (u32 i = 0; i < 20; ++i) audio.update(1.0 / 60.0);
    NT_EXPECT(!audio.isPlaying(voice));
    NT_EXPECT(!audio.initialize({.channels = 3}));
    NT_EXPECT(!audio.play(mono(sine(500.0f, 0.1f))).valid());
}

NT_TEST(Mixer, Device) {
    AudioSystem audio;
    NT_REQUIRE(audio.initialize());
    const Sound quiet = mono(sine(500.0f, 0.2f, 48000, 0.0005f));
    VoiceId voice = audio.play(quiet);
#if defined(__wasm__)
    constexpr f64 kStep = 0.05; // the page's time stands still during a test
#else
    constexpr f64 kStep = 0.01;
#endif
    for (u32 i = 0; i < 300 && audio.isPlaying(voice); ++i) {
        audio.update(kStep);
#if !defined(__wasm__)
        platform::sleepSeconds(kStep);
#endif
    }
    NT_EXPECT(!audio.isPlaying(voice));
    voice = audio.play(quiet); // and is destroyed while it plays
    NT_EXPECT(audio.isPlaying(voice));
}
