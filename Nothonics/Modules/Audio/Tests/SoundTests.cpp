#include "Signals.h"

#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::audio;
using namespace nt::audio::test;

namespace {

void put(Array<u8>& out, u64 value, u32 bytes) {
    for (u32 i = 0; i < bytes; ++i) out.push(static_cast<u8>(value >> (8 * i)));
}
void put(Array<u8>& out, const char* text) {
    for (u32 i = 0; i < 4; ++i) out.push(static_cast<u8>(text[i]));
}
// A WAV file of any format, with an unknown chunk before the samples and loop points after them.
Array<u8> wavFile(u32 format, u32 channels, u32 bits, Span<const u8> data, u32 loopStart = 0, u32 loopEnd = 0) {
    Array<u8> f;
    put(f, "RIFF"), put(f, 0, 4), put(f, "WAVE"), put(f, "fmt "), put(f, 16, 4), put(f, format, 2), put(f, channels, 2), put(f, 44100, 4);
    put(f, 44100 * channels * bits / 8, 4), put(f, channels * bits / 8, 2), put(f, bits, 2);
    put(f, "LIST"), put(f, 3, 4), put(f, 0, 4);
    put(f, "data"), put(f, data.size(), 4);
    for (const u8 b : data) f.push(b);
    if (data.size() % 2) f.push(0);
    if (loopEnd > 0) {
        put(f, "smpl"), put(f, 60, 4);
        for (u32 i = 0; i < 7; ++i) put(f, 0, 4);
        put(f, 1, 4), put(f, 0, 4), put(f, 0, 4), put(f, 0, 4), put(f, loopStart, 4), put(f, loopEnd - 1, 4), put(f, 0, 4), put(f, 0, 4);
    }
    return f;
}
Array<i16> decoded(const Sound& sound) {
    Array<i16> samples;
    sound.decode(samples);
    return samples;
}
bool same(const Array<i16>& a, const Array<i16>& b) {
    if (a.size() != b.size()) return false;
    for (u32 i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}
// Noise that is `n` decibels below the signal
f32 signalToNoise(const Array<i16>& original, const Array<i16>& got) {
    f64 signal = 0.0, error = 0.0;
    for (u32 i = 0; i < original.size(); ++i) {
        const f64 a = original[i], e = a - got[i];
        signal += a * a;
        error += e * e;
    }
    return toDecibels(static_cast<f32>(sqrt(signal / max(error, 1e-9))));
}

} // namespace

NT_TEST(Sound, WavFormats) {
    const u8 eight[] = {128, 255, 0, 192};
    Sound sound;
    String error;
    NT_REQUIRE(Sound::load(wavFile(1, 1, 8, eight, 1, 3), sound, &error));
    NT_EXPECT_EQ(sound.info().sampleRate, 44100u);
    NT_EXPECT_EQ(sound.info().channels, 1u);
    NT_EXPECT_EQ(sound.info().frames, 4u);
    NT_EXPECT(sound.info().loopStart == 1 && sound.info().loopEnd == 3);
    Array<i16> s = decoded(sound);
    NT_EXPECT(s[0] == 0 && s[1] == 127 * 256 && s[2] == -32768 && s[3] == 64 * 256);

    const u8 sixteen[] = {0x34, 0x12, 0xFF, 0xFF, 0x00, 0x80, 0xFF, 0x7F};
    NT_REQUIRE(Sound::load(wavFile(1, 2, 16, sixteen), sound, &error));
    s = decoded(sound);
    NT_EXPECT(sound.info().channels == 2 && sound.info().frames == 2);
    NT_EXPECT(s[0] == 0x1234 && s[1] == -1 && s[2] == -32768 && s[3] == 32767);
    NT_EXPECT(sound.info().loopStart == 0 && sound.info().loopEnd == 2); // all of it

    const u8 twentyFour[] = {0x99, 0x34, 0x12, 0x00, 0x00, 0x80};
    NT_REQUIRE(Sound::load(wavFile(1, 1, 24, twentyFour), sound, &error));
    s = decoded(sound);
    NT_EXPECT(s[0] == 0x1234 && s[1] == -32768);

    const f32 floats[] = {0.5f, -1.0f, 3.0f, __builtin_nanf("")};
    NT_REQUIRE(Sound::load(wavFile(3, 1, 32, {reinterpret_cast<const u8*>(floats), 16}), sound, &error));
    s = decoded(sound);
    NT_EXPECT(s[0] == 16384 && s[1] == -32767 && s[2] == 32767 && s[3] == 0);

    // 5.1: the center is in both, the left side only on the left
    i16 wide[6] = {0, 0, 10000, 0, 10000, 0};
    NT_REQUIRE(Sound::load(wavFile(1, 6, 16, {reinterpret_cast<const u8*>(wide), 12}), sound, &error));
    s = decoded(sound);
    NT_EXPECT_EQ(sound.info().channels, 2u);
    NT_EXPECT(s[0] > 5000 && s[1] > 2500 && s[0] - 2 * s[1] < 3 && s[0] - 2 * s[1] > -3);

    NT_EXPECT(!Sound::load(wavFile(85, 1, 16, sixteen), sound, &error)); // MP3 in a WAV file
    NT_EXPECT(!error.empty());
    NT_EXPECT(!Sound::load(wavFile(1, 0, 16, sixteen), sound, &error));
    NT_EXPECT(!Sound::load(wavFile(1, 1, 16, {}), sound, &error));
    NT_EXPECT(!Sound::load({}, sound, &error));

    Array<u8> file;
    encodeWav(decoded(sound), 2, 22050, file);
    const Array<i16> before = decoded(sound);
    NT_REQUIRE(Sound::load(file, sound, &error));
    NT_EXPECT(sound.info().sampleRate == 22050 && decoded(sound)[0] == before[0]);
}

NT_TEST(Sound, Qoa) {
    // Chords, as music has them, in stereo
    Array<i16> music;
    const u32 frames = 12345;
    for (u32 i = 0; i < frames; ++i) {
        const f64 t = i / 48000.0;
        const f64 left = 0.3 * sin(kTwoPiF64 * 220.0 * t) + 0.2 * sin(kTwoPiF64 * 554.4 * t), right = 0.3 * sin(kTwoPiF64 * 329.6 * t) + 0.05 * sin(kTwoPiF64 * 3000.0 * t);
        music.push(static_cast<i16>(left * 32767.0));
        music.push(static_cast<i16>(right * 32767.0));
    }
    Array<u8> file;
    encodeQoa(music, 2, 48000, file);
    NT_EXPECT(file.size() < frames * 4 / 4); // less than a quarter
    Sound sound;
    String error;
    NT_REQUIRE(Sound::load(file, sound, &error));
    NT_EXPECT(sound.info().frames == frames && sound.info().channels == 2 && sound.info().sampleRate == 48000);
    const Array<i16> got = decoded(sound);
    NT_REQUIRE(got.size() == music.size());
    NT_EXPECT(signalToNoise(music, got) > 45.0f);

    // Noise is the hardest
    Array<i16> hiss;
    for (const f32 s : noise(0.3f)) hiss.push(static_cast<i16>(s * 32767.0f));
    encodeQoa(hiss, 1, 44100, file);
    NT_REQUIRE(Sound::load(file, sound, &error));
    NT_EXPECT(signalToNoise(hiss, decoded(sound)) > 10.0f);

    // Full scale does not wrap around
    Array<i16> square;
    for (u32 i = 0; i < 6000; ++i) square.push(i / 50 % 2 ? i16{32767} : i16{-32768});
    encodeQoa(square, 1, 48000, file);
    NT_REQUIRE(Sound::load(file, sound, &error));
    const Array<i16> loud = decoded(sound);
    u32 wrong = 0;
    for (u32 i = 0; i < loud.size(); ++i) wrong += i % 50 >= 8 && (loud[i] > 0) != (square[i] > 0); // it takes some samples from one end to the other
    NT_EXPECT_EQ(wrong, 0u);

    file.resize(file.size() - 9);
    NT_EXPECT(!Sound::load(file, sound, &error));
}

NT_TEST(Sound, DamagedFiles) {
    Array<i16> samples;
    for (const f32 s : noise(0.13f)) samples.push(static_cast<i16>(s * 32767.0f));
    const auto parse = [](Span<const u8> file) {
        Sound sound;
        if (Sound::load(file, sound)) decoded(sound);
    };
    Array<u8> file;
    encodeQoa(samples, 2, 48000, file);
    nt::test::fuzz(file, parse);
    file = wavFile(1, 2, 24, Span<const u8>(reinterpret_cast<const u8*>(samples.data()), 1200), 10, 100);
    nt::test::fuzz(file, parse);
}

NT_TEST(Sound, FilesAndAssets) {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsAudioTests");
    platform::createDirectory(folder.cStr());
    Array<i16> samples;
    for (const f32 s : sine(300.0f, 1.0f)) samples.push(static_cast<i16>(s * 32767.0f));
    Array<u8> wav, qoa;
    encodeWav(samples, 1, 48000, wav);
    encodeQoa(samples, 1, 48000, qoa);
    const String wavPath = platform::pathJoin(folder, "Tone.wav"), qoaPath = platform::pathJoin(folder, "Tone.qoa");
    platform::writeFile(wavPath.cStr(), wav.data(), wav.size());
    platform::writeFile(qoaPath.cStr(), qoa.data(), qoa.size());

    Sound streamed, loaded;
    NT_REQUIRE(Sound::openStream(wavPath.cStr(), streamed));
    NT_EXPECT_EQ(streamed.info().frames, 48000u);
    NT_EXPECT(same(decoded(streamed), samples));
    NT_REQUIRE(Sound::openStream(qoaPath.cStr(), streamed) && Sound::load(qoa, loaded));
    NT_EXPECT(same(decoded(streamed), decoded(loaded)));
#if !defined(__wasm__)
    NT_EXPECT(streamed.streams() && streamed.memoryUse() < 1000);
#endif
    String error;
    NT_EXPECT(!Sound::openStream(platform::pathJoin(folder, "Missing.wav").cStr(), streamed, &error) && !error.empty());

    asset::AssetManager assets;
    registerLoaders(assets);
    NT_REQUIRE(assets.mountDirectory(folder));
    const asset::AssetHandle<Sound> handle = assets.load<Sound>("Tone.wav");
    NT_REQUIRE(assets.finishLoading());
    NT_REQUIRE(handle.get() != nullptr);
    NT_EXPECT_EQ(handle.get()->info().frames, 48000u);
}
