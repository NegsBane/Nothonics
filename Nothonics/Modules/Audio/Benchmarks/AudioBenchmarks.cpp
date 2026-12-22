#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::audio;

namespace {

constexpr u32 kFrames = 480; // 10 ms

// Mixes 10 ms of sources in a circle. In real time that must take far less than 10 ms.
void mix(bench::State& state, u32 voices, u32 maxAudible, bool headphones, bool compressed, bool room) {
    AudioSystem audio;
    if (!audio.initialize({.device = false, .maxVoices = max(voices, 1u), .maxAudible = maxAudible})) return;
    Array<f32> wave;
    for (u32 i = 0; i < 44100; ++i) wave.push(0.1f * sin(kTwoPi * static_cast<f32>(i % 100) / 100.0f));
    Sound sound = Sound::fromSamples(Span<const f32>(wave.data(), wave.size()), 1, 44100); // 44.1 kHz: always resampled
    if (compressed) {
        Array<u8> file;
        if (!compressSound(sound, file) || !Sound::load(file, sound)) return;
    }
    BusId bus = kMasterBus;
    if (room) {
        bus = audio.createBus("Room");
        audio.addEffect(bus, ReverbDesc{.decay = 2.0f, .wet = 1.0f, .dry = 0.0f});
    }
    audio.setHeadphones(headphones);
    for (u32 i = 0; i < voices; ++i) {
        const f32 angle = kTwoPi * static_cast<f32>(i) / static_cast<f32>(voices), distance = 1.0f + 0.05f * static_cast<f32>(i);
        VoiceDesc desc;
        desc.loop = true;
        desc.spatial = true;
        desc.position = Vec3{sin(angle), 0.0f, cos(angle)} * distance;
        desc.sendBus = bus;
        desc.send = room ? 0.3f : 0.0f;
        audio.play(sound, desc);
    }
    f32 out[kFrames * 2];
    audio.render(out, kFrames);
    while (state.keepRunning()) {
        audio.render(out, kFrames);
        bench::doNotOptimize(out[0]);
    }
    state.setItemsProcessed(max(voices, 1u));
}

} // namespace

NT_BENCHMARK(Audio, Mix64Voices) { mix(state, 64, 64, false, false, false); }
NT_BENCHMARK(Audio, Mix64VoicesQoa) { mix(state, 64, 64, false, true, false); }
NT_BENCHMARK(Audio, Mix64VoicesHeadphones) { mix(state, 64, 64, true, false, false); }
NT_BENCHMARK(Audio, Mix64Of1024Voices) { mix(state, 1024, 64, false, false, false); }
NT_BENCHMARK(Audio, Reverb) { mix(state, 1, 1, false, false, true); }
