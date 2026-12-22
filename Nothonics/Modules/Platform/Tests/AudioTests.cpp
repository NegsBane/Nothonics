#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Audio.h>
#include <Nothonics/Platform/Window.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::platform;

namespace {

struct ToneState {
    f64 phase = 0.0;
    u32 calls = 0;
    u32 channels = 0;
    bool badChannels = false;
};

// A silent sine (amplitude 0): exercises the whole path without making noise in a test run.
void renderTone(f32* samples, u32 frames, u32 channels, void* user) {
    ToneState* state = static_cast<ToneState*>(user);
    ++state->calls;
    state->badChannels = state->badChannels || channels != state->channels;
    for (u32 f = 0; f < frames; ++f) {
        const f32 value = 0.0f * static_cast<f32>(state->phase);
        state->phase += 440.0 / 48000.0;
        for (u32 c = 0; c < channels; ++c) {
            samples[f * channels + c] = value;
        }
    }
}

} // namespace

NT_ASYNC_TEST(Audio, OutputDevice) {
    static AudioDevice device;
    static ToneState tone;
    static Instant start;
    if (step == 0) {
        tone = ToneState{};
        tone.channels = 2;
        AudioDesc desc;
        desc.sampleRate = 48000;
        desc.channels = 2;
        desc.callback = &renderTone;
        desc.user = &tone;
        if (!device.open(desc)) {
            consolePrint(ConsoleStream::Output, "    no audio output device: skipped\n");
            return true;
        }
        NT_EXPECT(device.isOpen());
        NT_EXPECT(device.format().sampleRate >= 8000);
        NT_EXPECT_EQ(device.format().channels, 2u);
        start = Instant::now();
        return false;
    }
    pumpEvents(); // the Web renders audio here
    const u64 target = device.format().sampleRate / 20; // 50 ms
    const bool waiting = NT_PLATFORM_WEB ? step < 100000 : start.elapsed().seconds() < 5.0;
    if (device.framesRendered() < target && waiting) {
        return false;
    }
    NT_EXPECT(device.framesRendered() >= target);
    NT_EXPECT(tone.calls > 0);
    NT_EXPECT(!tone.badChannels);
    consolePrint(ConsoleStream::Output, "    %u Hz, %u channels, %llu frames in %u callbacks\n", device.format().sampleRate,
                 device.format().channels, static_cast<unsigned long long>(device.framesRendered()), tone.calls);
    device.close();
    NT_EXPECT(!device.isOpen());
    return true;
}
