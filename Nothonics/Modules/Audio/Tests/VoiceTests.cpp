#include "Signals.h"

#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/LiveSound.h>
#include <Nothonics/Audio/VoiceCapture.h>
#include <Nothonics/Platform/Audio.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::audio;
using namespace nt::audio::test;

namespace {

Span<const f32> span(const Array<f32>& a, u32 from = 0, u32 count = kMaxU32) { return Span<const f32>(a.data() + from, min(count, a.size() - from)); }

// A simple head: the farther ear hears later and quieter, and from above there is an echo.
HeadMeasurements simpleHead() {
    HeadMeasurements all;
    for (i32 elevation = -40; elevation <= 90; elevation += 10) {
        for (u32 azimuth = 0; azimuth <= 180; azimuth += 10) {
            const f32 side = sin(static_cast<f32>(azimuth) * kDegreesToRadians) * cos(static_cast<f32>(elevation) * kDegreesToRadians);
            Array<f32> ears[2];
            for (u32 e = 0; e < 2; ++e) {
                ears[e].resize(128);
                for (f32& s : ears[e]) s = 0.0f;
                const u32 arrival = 20u + (e == 0 ? static_cast<u32>(28.0f * side) : 0u);
                ears[e][arrival] = e == 0 ? 0.8f - 0.5f * side : 0.8f;
                if (elevation > 0) ears[e][arrival + 12] = 0.4f * sin(static_cast<f32>(elevation) * kDegreesToRadians);
            }
            all.add(static_cast<f32>(azimuth), static_cast<f32>(elevation), span(ears[0]), span(ears[1]));
        }
    }
    all.mirror();
    return all;
}

} // namespace

NT_TEST(HeadData, BuildsAndSaves) {
    HeadData head, loaded;
    HeadMeasurements few;
    NT_EXPECT(!few.build(44100, head));
    NT_REQUIRE(simpleHead().build(44100, head));
    const u32 middle = HeadData::kElevations / 2 * HeadData::kAzimuths;
    const auto delay = [&](const HeadData& h, u32 azimuth, u32 ear) { return h.delays[(middle + azimuth) * 2 + ear]; };
    NT_EXPECT_NEAR(delay(head, 0, 0), 0.0f, 0.01f);
    NT_EXPECT_NEAR(delay(head, HeadData::kAzimuths / 4, 0), 28.0f, 0.1f); // from the right: later on the left
    NT_EXPECT_EQ(delay(head, HeadData::kAzimuths / 4, 1), 0.0f);
    NT_EXPECT_NEAR(delay(head, HeadData::kAzimuths * 3 / 4, 1), 28.0f, 0.1f);

    Array<u8> file;
    head.save(file);
    String error;
    NT_REQUIRE(HeadData::load(file, loaded, &error));
    f32 most = 0.0f;
    for (u32 i = 0; i < head.taps.size(); ++i) most = max(most, abs(head.taps[i] - loaded.taps[i]));
    NT_EXPECT(most < 1e-4f && loaded.sampleRate == 44100);
    file.pop();
    NT_EXPECT(!HeadData::load(file, loaded, &error) && !error.empty());

    // At another rate: the same delays in seconds, and as loud
    const HeadData faster = head.resampled(96000);
    NT_EXPECT_NEAR(delay(faster, HeadData::kAzimuths / 4, 0), 28.0f * 96000.0f / 44100.0f, 0.3f);
    f32 before = 0.0f, after = 0.0f;
    for (u32 t = 0; t < HeadData::kTaps; ++t) {
        before += head.taps[(middle * 2 + 1) * HeadData::kTaps + t];
        after += faster.taps[(middle * 2 + 1) * HeadData::kTaps + t];
    }
    NT_EXPECT_NEAR(after / before, 1.0f, 0.03f);
}

NT_TEST(HeadData, HeardFromEachSide) {
    HeadData head;
    NT_REQUIRE(simpleHead().build(48000, head));
    const Sound hiss = mono(noise(0.5f));
    const auto listen = [&](Vec3 position) {
        AudioSystem audio;
        audio.initialize({.device = false});
        audio.setHeadphones(true);
        audio.setHeadData(head);
        audio.play(hiss, {.spatial = true, .position = position, .falloff = Falloff::None});
        return record(audio, 0.4f);
    };
    // How well the left channel, `lag` samples later, fits the right one
    const auto fit = [](const Recording& r, i32 lag, u32 a, u32 b) {
        f64 sum = 0.0, x = 0.0, y = 0.0;
        for (u32 i = 4000; i < 12000; ++i) {
            const f64 l = static_cast<f64>(r.at(static_cast<u32>(static_cast<i32>(i) + lag), a)), q = static_cast<f64>(r.at(i, b));
            sum += l * q;
            x += l * l;
            y += q * q;
        }
        return sum / sqrt(x * y);
    };
    const Recording right = listen({5, 0, 0}), left = listen({-5, 0, 0}), front = listen({0, 0, -5}), above = listen({0, 5, 0});
    NT_EXPECT(fit(right, 28, 0, 1) > 0.98);
    NT_EXPECT(fit(left, -28, 0, 1) > 0.98);
    NT_EXPECT(fit(front, 0, 0, 1) > 0.999);
    NT_EXPECT_NEAR(right.rms(0, 4000, 12000) / right.rms(1, 4000, 12000), 0.3f / 0.8f, 0.02f);
    // The echo from above shows in one channel alone
    NT_EXPECT(fit(above, 12, 0, 0) > 0.3 && fit(front, 12, 0, 0) < 0.1);
    // About as loud as without data
    AudioSystem audio;
    audio.initialize({.device = false});
    audio.setHeadphones(true);
    audio.play(hiss, {.spatial = true, .position = {0, 0, -5}, .falloff = Falloff::None});
    NT_EXPECT_NEAR(front.rms(0, 4000, 12000) / record(audio, 0.4f).rms(0, 4000, 12000), 1.4f, 0.3f);
}

NT_TEST(HeadData, MovesWithoutClicks) {
    HeadData head;
    NT_REQUIRE(simpleHead().build(48000, head));
    AudioSystem audio;
    audio.initialize({.device = false});
    audio.setHeadphones(true);
    audio.setHeadData(head);
    const VoiceId voice = audio.play(mono(sine(300.0f, 2.0f)), {.spatial = true, .position = {0, 0, -3}, .falloff = Falloff::None, .doppler = 0.0f});
    Recording r;
    for (u32 i = 0; i < 90; ++i) {
        const f32 angle = static_cast<f32>(i) * 0.07f;
        audio.setPosition(voice, {3.0f * sin(angle), sin(angle * 3.0f), -3.0f * cos(angle)});
        if (i == 60) audio.setHeadData({}); // back to the simple head
        record(audio, r, 0.0167f);
    }
    f32 jump = 0.0f;
    for (u32 i = 2000; i < 45000; ++i) jump = max(jump, abs(r.at(i + 1, 0) - 2.0f * r.at(i, 0) + r.at(i - 1, 0)));
    NT_EXPECT(jump < 0.01f);
}

NT_TEST(LiveSound, PlaysWhatArrives) {
    AudioSystem audio;
    audio.initialize({.device = false});
    LiveSound live = LiveSound::create(1, 48000, 0.05f);
    NT_REQUIRE(live.valid());
    const VoiceId voice = audio.play(live.sound());
    NT_EXPECT_EQ(record(audio, 0.1f).peak(0, 0, 4800), 0.0f); // nothing yet
    NT_EXPECT(audio.isPlaying(voice));
    const Array<f32> tone = sine(480.0f, 1.0f);
    Recording r;
    for (u32 at = 0; at < 48000; at += 960) {
        NT_EXPECT(live.push(span(tone, at, 960)));
        record(audio, r, 0.02f);
    }
    f32 rest = 0.0f;
    NT_EXPECT_NEAR(r.tone(0, 480.0f, 48000, 9600, 40000, &rest), 0.5f * 0.7071f, 0.003f);
    NT_EXPECT(rest < 0.002f && live.gaps() == 0);
    NT_EXPECT_NEAR(live.buffered(), 0.05f, 0.025f);
    // They run out, and come back
    record(audio, 0.3f);
    NT_EXPECT_EQ(live.gaps(), 1u);
    NT_EXPECT_EQ(record(audio, 0.1f).peak(0, 0, 4800), 0.0f);
    NT_EXPECT(live.push(span(tone, 0, 4800)));
    NT_EXPECT(record(audio, 0.12f).peak(0, 0, 5760) > 0.3f);
    // Far too many are dropped instead of being heard late
    u32 taken = 0;
    while (taken < 200 && live.push(span(tone, 0, 960))) ++taken;
    NT_EXPECT(taken < 40 && live.buffered() < 0.6f);
    Array<i16> none;
    NT_EXPECT(!live.sound().decode(none));
}

NT_TEST(VoiceCapture, GateAndPackets) {
    VoiceCapture capture;
    NT_EXPECT(!capture.openWithoutDevice({.sampleRate = 100}));
    NT_REQUIRE(capture.openWithoutDevice());
    Array<u8> packet;
    const Array<f32> silence = noise(0.5f, 16000, 0.001f), speech = sine(440.0f, 1.0f, 16000, 0.05f);
    capture.feed(span(silence));
    NT_EXPECT(!capture.speaking() && !capture.nextPacket(packet) && capture.level() < 0.01f);
    capture.feed(span(speech));
    NT_EXPECT(capture.speaking());
    NT_EXPECT_NEAR(capture.level(), 0.05f, 0.005f);

    // At the other end, some of them get lost
    AudioSystem audio;
    audio.initialize({.device = false});
    LiveSound live = LiveSound::create(1, 16000);
    audio.play(live.sound());
    Recording r;
    u32 packets = 0, bytes = 0;
    while (capture.nextPacket(packet)) {
        ++packets;
        bytes += packet.size();
        if (packets != 10) NT_EXPECT(playVoicePacket(packet, live));
        record(audio, r, 0.02f);
    }
    NT_EXPECT_EQ(packets, 51u); // a second, and the one before it
    NT_EXPECT(bytes * 8 < 65000);
    NT_EXPECT(r.tone(0, 440.0f, 48000, 36000, 48000) > 0.08f); // louder than it was
    // Two silent seconds: the gate closes after a moment
    packets = 0;
    for (u32 i = 0; i < 4; ++i) capture.feed(span(silence));
    while (capture.nextPacket(packet)) ++packets;
    NT_EXPECT(!capture.speaking() && packets > 10 && packets < 25);

    LiveSound other = LiveSound::create(1, 24000);
    capture.feed(span(speech));
    NT_REQUIRE(capture.nextPacket(packet));
    NT_EXPECT(!playVoicePacket(packet, other)); // another rate
    nt::test::fuzz(packet, [&](Span<const u8> damaged) { playVoicePacket(damaged, live); });
}

NT_TEST(VoiceCapture, Outputs) {
    AudioSystem audio;
    audio.initialize({.device = false});
    NT_EXPECT(!audio.setOutput(nullptr)); // plays into nothing on purpose
    audio.shutdown();
    audio.initialize({.output = "no such device"}); // the default one, if there is any
    NT_EXPECT(audio.output() == "no such device"); // in case it comes back
#if !defined(__wasm__)
    Array<platform::AudioDeviceInfo> devices;
    platform::audioOutputs(devices);
    const bool has = audio.hasDevice();
    for (const platform::AudioDeviceInfo& d : devices) {
        if (!d.isDefault || !has) continue;
        NT_EXPECT(audio.setOutput(d.id.cStr()) && audio.output() == d.id.view() && audio.hasDevice());
        NT_EXPECT(audio.setOutput(nullptr) && audio.output().empty() && audio.hasDevice());
    }
#endif
}
