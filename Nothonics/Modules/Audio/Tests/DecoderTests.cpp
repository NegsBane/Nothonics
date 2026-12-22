#include "../Source/Decoders.h"
#include "Mp3Files.h"
#include "Signals.h"
#include "VorbisWriter.h"

#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::audio;
using namespace nt::audio::test;

namespace {

Recording recording(const DecodedSound& sound) {
    Recording r;
    r.channels = sound.channels;
    for (const i16 s : sound.samples) r.samples.push(static_cast<f32>(s) / 32768.0f);
    return r;
}
template <usize kCount>
Span<const u8> span(const u8 (&bytes)[kCount]) {
    return Span<const u8>(bytes, kCount);
}
// Tones with a click, which short blocks are for
Array<f32> music(f32 frequency, u32 frames, u32 rate) {
    Array<f32> s = sine(frequency, static_cast<f32>(frames + 1) / static_cast<f32>(rate), rate, 0.3f);
    s.resize(frames);
    for (u32 i = 0; i < 40; ++i) s[frames / 2 + i] += 0.3f * exp(-0.2f * static_cast<f32>(i)) * (i % 2 ? 1.0f : -1.0f);
    return s;
}

} // namespace

NT_TEST(Decoders, Mp3) {
    DecodedSound sound;
    String error;
    NT_EXPECT(isMp3(span(kStereoMp3)) && !isVorbis(span(kStereoMp3)));
    NT_REQUIRE(decodeMp3(span(kStereoMp3), sound, &error));
    NT_EXPECT_EQ(sound.channels, 2u);
    NT_EXPECT_EQ(sound.sampleRate, 44100u);
    Recording r = recording(sound);
    NT_REQUIRE(r.frames() > 11025 && r.frames() < 16000);
    f32 rest = 0.0f;
    NT_EXPECT_NEAR(r.tone(0, 500.0f, 44100, 3000, 10000, &rest), 0.4f, 0.004f);
    NT_EXPECT(rest < 0.004f);
    NT_EXPECT_NEAR(r.tone(1, 1250.0f, 44100, 3000, 10000, &rest), 0.3f, 0.003f);
    NT_EXPECT(rest < 0.004f);

    NT_REQUIRE(decodeMp3(span(kLowMp3), sound, &error));
    NT_EXPECT_EQ(sound.channels, 1u);
    NT_EXPECT_EQ(sound.sampleRate, 16000u);
    r = recording(sound);
    NT_REQUIRE(r.frames() > 3400);
    NT_EXPECT_NEAR(r.tone(0, 500.0f, 16000, 1400, 3400, &rest), 0.4f, 0.004f);
    NT_EXPECT(rest < 0.006f);
}

NT_TEST(Decoders, Mp3TagsAndDamage) {
    DecodedSound plain, sound;
    NT_REQUIRE(decodeMp3(span(kStereoMp3), plain, nullptr));
    // Behind a tag with a picture, say, and before one of the old kind
    Array<u8> file;
    constexpr u8 kTag[] = {0x49, 0x44, 0x33, 4, 0, 0, 0, 0, 2, 0};
    for (const u8 b : kTag) file.push(b);
    for (u32 i = 0; i < 256; ++i) file.push(static_cast<u8>(i % 3 ? 0xFF : 0xFB));
    for (const u8 b : kStereoMp3) file.push(b);
    const u32 audioEnd = file.size();
    for (u32 i = 0; i < 128; ++i) file.push(static_cast<u8>(i < 3 ? "TAG"[i] : 0));
    NT_REQUIRE(isMp3(file) && decodeMp3(file, sound, nullptr));
    NT_EXPECT_EQ(sound.samples.size(), plain.samples.size());
    bool same = true;
    for (u32 i = 0; i < min(sound.samples.size(), plain.samples.size()); ++i) same &= sound.samples[i] == plain.samples[i];
    NT_EXPECT(same);
    // A frame is lost: what follows plays on
    const u32 frame = 144 * 96000 / 44100;
    file.clear();
    for (u32 i = 0; i < sizeof(kStereoMp3); ++i) {
        if (i < 4 * frame + 20 || i >= 5 * frame + 20) file.push(kStereoMp3[i]);
    }
    NT_EXPECT(decodeMp3(file, sound, nullptr) && sound.samples.size() < plain.samples.size());
    NT_EXPECT(audioEnd > frame);

    String error;
    NT_EXPECT(!decodeMp3(Span<const u8>(file.data(), 50), sound, &error) && !error.empty());
    nt::test::fuzz(span(kLowMp3), [](Span<const u8> bytes) {
        DecodedSound s;
        decodeMp3(bytes, s, nullptr);
    });
}

NT_TEST(Decoders, VorbisTransform) {
    constexpr u32 kSizes[] = {32, 64, 512, 4096};
    for (const u32 size : kSizes) {
        Array<f32> in, out;
        for (const f32 v : noise(static_cast<f32>(size + 1) / 48000.0f)) in.push(v);
        out.resize(size * 2);
        vorbis::Imdct transform;
        transform.initialize(size);
        transform.run(in.data(), out.data());
        f64 most = 0.0;
        for (u32 i = 0; i < size * 2; i += size > 512 ? 97 : 1) {
            f64 sum = 0.0;
            for (u32 k = 0; k < size; ++k) sum += static_cast<f64>(in[k]) * cos(kPiF64 / size * (i + 0.5 + size / 2.0) * (k + 0.5));
            most = max(most, abs(sum - static_cast<f64>(out[i])));
        }
        NT_EXPECT(most < 1e-6 * size);
    }
}

NT_TEST(Decoders, Vorbis) {
    constexpr u32 kFrames = 3001, kRate = 32000;
    const VorbisWriter::Options options[] = {
        {.channels = 1, .sampleRate = kRate, .residueType = 0},
        {.channels = 1, .sampleRate = kRate, .residueType = 1, .skipFront = 23, .packetsPerPage = 6},
        {.channels = 2, .sampleRate = kRate, .residueType = 1, .coupled = true},
        {.channels = 2, .sampleRate = kRate, .residueType = 2, .coupled = true, .packetsPerPage = 20, .comments = {"TITLE=Tones", "loopstart=100"}},
        {.channels = 3, .sampleRate = kRate, .residueType = 2, .comments = {"LOOPSTART=1000", "LOOPLENGTH=500"}},
    };
    for (const VorbisWriter::Options& o : options) {
        Array<Array<f32>> samples;
        for (u32 c = 0; c < o.channels; ++c) samples.push(music(400.0f + 350.0f * static_cast<f32>(c), kFrames, kRate));
        const Array<u8> file = VorbisWriter::write(samples, o);
        DecodedSound sound;
        String error;
        NT_EXPECT(isVorbis(file) && !isMp3(file));
        NT_REQUIRE(decodeVorbis(file, sound, &error));
        NT_EXPECT_EQ(sound.sampleRate, kRate);
        NT_REQUIRE(sound.channels == o.channels && sound.samples.size() == kFrames * o.channels);
        f64 signal = 0.0, wrong = 0.0;
        for (u32 c = 0; c < o.channels; ++c) {
            const u32 from = o.channels == 3 && c > 0 ? 3 - c : c; // Vorbis has the center second, we have it last
            for (u32 i = 0; i < kFrames; ++i) {
                const f64 a = static_cast<f64>(samples[from][i]), b = sound.samples[i * o.channels + c] / 32768.0;
                signal += a * a;
                wrong += square(a - b);
            }
        }
        NT_EXPECT(signal > 10000.0 * wrong); // 40 decibels
        NT_EXPECT_EQ(sound.loopStart, o.channels == 3 ? 1000u : 0u);
        NT_EXPECT_EQ(sound.loopEnd, o.channels == 3 ? 1500u : 0u);
    }
}

NT_TEST(Decoders, DamagedVorbis) {
    Array<Array<f32>> samples;
    samples.push(music(440.0f, 1500, 32000));
    samples.push(music(660.0f, 1500, 32000));
    Array<u8> file = VorbisWriter::write(samples, {.channels = 2, .sampleRate = 32000, .residueType = 2, .coupled = true, .packetsPerPage = 1});
    const auto pages = [](Array<u8>& f, auto&& change) {
        for (u32 at = 0; at + 27 <= f.size();) {
            u32 size = 27 + f[at + 26], body = 0;
            for (u32 i = 0; i < f[at + 26]; ++i) body += f[at + 27 + i];
            size += body;
            change(at, size);
            u32 sum = 0;
            for (u32 i = 0; i < 4; ++i) f[at + 22 + i] = 0;
            for (u32 i = at; i < at + size; ++i) {
                sum ^= static_cast<u32>(f[i]) << 24;
                for (u32 b = 0; b < 8; ++b) sum = sum << 1 ^ (sum >> 31 ? 0x04C11DB7u : 0u);
            }
            for (u32 i = 0; i < 4; ++i) f[at + 22 + i] = static_cast<u8>(sum >> (8 * i));
            at += size;
        }
    };
    // A page with a wrong sum is left out, the rest plays
    DecodedSound whole, cut;
    NT_REQUIRE(decodeVorbis(file, whole, nullptr));
    Array<u8> damaged = file;
    damaged[file.size() * 3 / 4] ^= 0x10;
    NT_EXPECT(decodeVorbis(damaged, cut, nullptr) && cut.samples.size() < whole.samples.size());
    nt::test::fuzz(file, [](Span<const u8> bytes) {
        DecodedSound s;
        decodeVorbis(bytes, s, nullptr);
    }, nt::test::kFuzzInputs / 10); // (each takes a while, and most fail at a sum)
    // Damage that the sums do not show, in the headers above all
    Pcg32 random{3};
    for (u32 round = 0; round < 400; ++round) {
        damaged = file;
        pages(damaged, [&](u32 at, u32 size) {
            const u32 head = 27u + damaged[at + 26];
            if (size > head && random.nextU32() % 4 == 0) damaged[at + head + random.nextU32() % (size - head)] ^= static_cast<u8>(1u << (random.nextU32() % 8));
        });
        decodeVorbis(damaged, cut, nullptr);
    }
}

NT_TEST(Decoders, LoadedLikeOthers) {
    Sound sound;
    NT_REQUIRE(isSoundFile(span(kStereoMp3)) && Sound::load(span(kStereoMp3), sound));
    NT_EXPECT_EQ(sound.info().channels, 2u);
    Array<Array<f32>> samples;
    for (u32 c = 0; c < 3; ++c) samples.push(music(400.0f, 2000, 32000));
    const Array<u8> file = VorbisWriter::write(samples, {.channels = 3, .sampleRate = 32000, .comments = {"LOOPSTART=300", "LOOPEND=1800"}});
    NT_REQUIRE(isSoundFile(file) && Sound::load(file, sound));
    NT_EXPECT_EQ(sound.info().channels, 2u);
    NT_EXPECT_EQ(sound.info().frames, 2000u);
    NT_EXPECT_EQ(sound.info().loopStart, 300u);
    NT_EXPECT_EQ(sound.info().loopEnd, 1800u);
    Array<u8> packed;
    Sound again;
    NT_REQUIRE(compressSound(sound, packed) && Sound::load(packed, again));
    NT_EXPECT_EQ(again.info().loopEnd, 1800u);
}
