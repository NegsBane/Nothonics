#include <Nothonics/Packs/Basics/Sounds.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::basics {

namespace {
constexpr u32 kRate = 48000;

struct Tape {
    Array<f32> samples;
    explicit Tape(f32 seconds) {
        samples.resize(static_cast<u32>(seconds * static_cast<f32>(kRate)));
        for (f32& s : samples) s = 0.0f;
    }
    // Adds shape(seconds since the start of the note); past the end it goes on at the beginning, for loops.
    template <typename Shape>
    void add(f32 at, f32 length, Shape&& shape) {
        const u32 first = static_cast<u32>(at * static_cast<f32>(kRate)), count = static_cast<u32>(length * static_cast<f32>(kRate));
        for (u32 i = 0; i < count; ++i) samples[(first + i) % samples.size()] += shape(static_cast<f32>(i) / static_cast<f32>(kRate));
    }
    audio::Sound sound(f32 peak) const {
        f32 most = 1e-6f;
        for (const f32 s : samples) most = max(most, abs(s));
        Array<f32> scaled = samples;
        for (f32& s : scaled) s *= peak / most;
        return audio::Sound::fromSamples(Span<const f32>(scaled.data(), scaled.size()), 1, kRate);
    }
};

f32 wave(f32 frequency, f32 t) { return sin(kTwoPi * fract(frequency * t)); }
f32 random(Pcg32& rng) { return static_cast<f32>(rng.nextU32() >> 8) / 8388608.0f - 1.0f; }
f32 note(i32 semitonesFromA4) { return 440.0f * pow(2.0f, static_cast<f32>(semitonesFromA4) / 12.0f); }

} // namespace

audio::Sound makeKnock(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.35f);
    const f32 tones[] = {190.0f, 412.0f, 733.0f, 1180.0f};
    for (u32 i = 0; i < 4; ++i) {
        const f32 frequency = tones[i] * pitch * (1.0f + 0.05f * random(rng)), decay = 18.0f + 14.0f * static_cast<f32>(i);
        tape.add(0.0f, 0.35f, [&](f32 t) { return wave(frequency, t) * exp(-decay * t) / static_cast<f32>(i + 1); });
    }
    tape.add(0.0f, 0.03f, [&](f32 t) { return random(rng) * exp(-180.0f * t); });
    return tape.sound(0.8f);
}

audio::Sound makePing(f32 frequency) {
    Tape tape(1.6f);
    const f32 parts[] = {1.0f, 2.76f, 5.4f, 8.93f};
    for (u32 i = 0; i < 4; ++i) {
        tape.add(0.0f, 1.6f, [&](f32 t) { return wave(frequency * parts[i], t) * exp(-(3.0f + 3.5f * static_cast<f32>(i)) * t) * (1.6f - t) / static_cast<f32>(1u << i); });
    }
    return tape.sound(0.6f);
}

audio::Sound makeSlide(f32 from, f32 to, f32 seconds) {
    Tape tape(seconds);
    f32 turns = 0.0f, before = 0.0f;
    tape.add(0.0f, seconds, [&](f32 t) {
        turns += (from + (to - from) * t / seconds) * (t - before);
        before = t;
        const f32 fade = min(t * 200.0f, 1.0f) * (1.0f - t / seconds);
        return (wave(1.0f, turns) + 0.35f * wave(2.0f, turns) + 0.2f * wave(3.0f, turns)) * fade;
    });
    return tape.sound(0.5f);
}

audio::Sound makeClang(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.9f);
    const f32 parts[] = {1.0f, 1.62f, 2.41f, 3.37f, 4.18f, 5.63f, 7.11f};
    for (u32 i = 0; i < 7; ++i) {
        const f32 frequency = 520.0f * pitch * parts[i] * (1.0f + 0.03f * random(rng)), decay = 5.0f + 3.2f * static_cast<f32>(i);
        tape.add(0.0f, 0.9f, [&](f32 t) { return wave(frequency, t) * exp(-decay * t) * (0.9f - t) / (1.0f + 0.35f * static_cast<f32>(i)); });
    }
    tape.add(0.0f, 0.04f, [&](f32 t) { return 1.6f * random(rng) * exp(-120.0f * t); });
    return tape.sound(0.8f);
}

audio::Sound makeWhoosh(f32 seconds, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(seconds);
    f32 low = 0.0f, band = 0.0f; // a filter that opens and closes
    tape.add(0.0f, seconds, [&](f32 t) {
        const f32 part = t / seconds, swell = sin(kPi * part), open = 0.05f + 0.16f * swell;
        low += open * band;
        band += open * (random(rng) - low - 0.55f * band);
        return band * swell * swell;
    });
    return tape.sound(0.5f);
}

audio::Sound makeThud(u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.3f);
    f32 low = 0.0f;
    tape.add(0.0f, 0.3f, [&](f32 t) { return wave(82.0f - 90.0f * t, t) * exp(-15.0f * t) * 1.4f; });
    tape.add(0.0f, 0.12f, [&](f32 t) {
        low += 0.12f * (random(rng) - low);
        return 5.0f * low * exp(-32.0f * t);
    });
    return tape.sound(0.85f);
}

audio::Sound makeTwang(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.45f);
    f32 low = 0.0f, band = 0.0f;
    // The string, the limbs that stop, and the air
    tape.add(0.0f, 0.4f, [&](f32 t) { return (0.6f * wave(98.0f * pitch, t) + 0.35f * wave(197.0f * pitch, t) + 0.18f * wave(331.0f * pitch, t)) * exp(-14.0f * t) * min(t * 1500.0f, 1.0f); });
    tape.add(0.0f, 0.06f, [&](f32 t) {
        low += 0.35f * (random(rng) - low);
        return 2.2f * low * exp(-90.0f * t);
    });
    tape.add(0.01f, 0.3f, [&](f32 t) {
        const f32 open = 0.35f * exp(-7.0f * t);
        low += open * band;
        band += open * (random(rng) - low - 0.6f * band);
        return 0.7f * band * exp(-11.0f * t);
    });
    return tape.sound(0.6f);
}

audio::Sound makeStuck(u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.4f);
    const f32 pitch = 0.9f + 0.2f * random(rng);
    f32 low = 0.0f;
    tape.add(0.0f, 0.1f, [&](f32 t) {
        low += 0.3f * (random(rng) - low);
        return (3.0f * low + 0.9f * wave(170.0f * pitch, t)) * exp(-48.0f * t);
    });
    tape.add(0.01f, 0.36f, [&](f32 t) { return 0.3f * wave(74.0f * pitch, t) * (0.6f + 0.4f * wave(15.0f, t)) * exp(-9.0f * t); });
    return tape.sound(0.7f);
}

audio::Sound makeStep(u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.13f);
    f32 low = 0.0f;
    tape.add(0.0f, 0.13f, [&](f32 t) {
        low += 0.22f * (random(rng) - low);
        return (2.4f * low + 0.5f * wave(130.0f, t)) * exp(-42.0f * t) * min(t * 900.0f, 1.0f);
    });
    return tape.sound(0.45f);
}

audio::Sound makeCrack(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.55f);
    // One hard break, then fibers that give way one after the other, and the boards ring a little
    const f32 tones[] = {240.0f, 390.0f, 655.0f};
    for (const f32 tone : tones) {
        const f32 frequency = tone * pitch * (1.0f + 0.08f * random(rng));
        tape.add(0.0f, 0.3f, [&](f32 t) { return 0.5f * wave(frequency, t) * exp(-26.0f * t); });
    }
    f32 at = 0.0f;
    for (u32 i = 0; i < 16; ++i) {
        const f32 strength = i == 0 ? 1.6f : 0.35f + 0.5f * abs(random(rng)), sharp = 90.0f + 160.0f * abs(random(rng));
        f32 low = 0.0f;
        tape.add(at, 0.05f, [&](f32 t) {
            low += 0.55f * (random(rng) - low);
            return strength * low * exp(-sharp * t);
        });
        at += 0.004f + 0.034f * abs(random(rng));
        if (at > 0.45f) break;
    }
    return tape.sound(0.85f);
}

audio::Sound makeShatter(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(0.9f);
    tape.add(0.0f, 0.05f, [&](f32 t) { return 1.3f * random(rng) * exp(-70.0f * t); });
    for (u32 i = 0; i < 26; ++i) {
        // Shards that jump: later ones are quieter
        const f32 at = i < 8 ? 0.012f * abs(random(rng)) : 0.62f * square(abs(random(rng))), strength = (i < 8 ? 0.6f : 0.4f) * exp(-3.0f * at);
        const f32 frequency = (1500.0f + 2900.0f * abs(random(rng))) * pitch, decay = 38.0f + 40.0f * abs(random(rng));
        tape.add(at, 0.2f, [&](f32 t) { return strength * (wave(frequency, t) + 0.5f * wave(frequency * 1.83f, t)) * exp(-decay * t); });
    }
    return tape.sound(0.7f);
}

audio::Sound makeCrumble(f32 seconds, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(seconds);
    f32 low = 0.0f;
    tape.add(0.0f, seconds, [&](f32 t) {
        low += 0.05f * (random(rng) - low);
        return 5.0f * low * exp(-3.5f / seconds * t) * min(t * 80.0f, 1.0f) * (1.0f - t / seconds);
    });
    const u32 stones = static_cast<u32>(22.0f * seconds);
    for (u32 i = 0; i < stones; ++i) {
        const f32 at = seconds * 0.8f * square(abs(random(rng))), frequency = 85.0f + 210.0f * abs(random(rng)), strength = 0.5f + 0.6f * abs(random(rng));
        f32 grit = 0.0f;
        tape.add(at, 0.12f, [&](f32 t) {
            grit += 0.3f * (random(rng) - grit);
            return strength * (0.7f * wave(frequency, t) + 1.4f * grit) * exp(-40.0f * t) * (1.0f - at / seconds);
        });
    }
    return tape.sound(0.9f);
}

audio::Sound makeCoins(u32 seed) {
    Pcg32 rng{seed};
    Tape tape(1.3f);
    for (u32 i = 0; i < 34; ++i) {
        const f32 at = 0.95f * abs(random(rng)) * abs(random(rng)), frequency = 3300.0f + 2600.0f * abs(random(rng)), strength = 0.3f + 0.5f * abs(random(rng));
        tape.add(at, 0.3f, [&](f32 t) { return strength * (wave(frequency, t) + 0.6f * wave(frequency * 1.52f, t)) * exp(-24.0f * t); });
    }
    return tape.sound(0.5f);
}

audio::Sound makeCannon(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(3.2f);
    f32 low = 0.0f, mid = 0.0f, far = 0.0f;
    // The crack of the powder, a blow that is felt more than heard, and what comes back over the water
    tape.add(0.0f, 0.12f, [&](f32 t) { return 1.1f * random(rng) * exp(-55.0f * t); });
    tape.add(0.0f, 0.9f, [&](f32 t) { return 1.9f * wave(pitch * (58.0f - 24.0f * min(t * 3.0f, 1.0f)), t) * exp(-5.5f * t); });
    tape.add(0.0f, 1.6f, [&](f32 t) {
        low += 0.035f * pitch * (random(rng) - low), mid += 0.14f * pitch * (random(rng) - mid);
        return (7.0f * low * exp(-3.4f * t) + 1.6f * mid * exp(-9.0f * t)) * min(t * 400.0f, 1.0f);
    });
    tape.add(0.35f, 2.8f, [&](f32 t) {
        far += 0.018f * (random(rng) - far);
        return 3.2f * far * min(t * 6.0f, 1.0f) * exp(-1.7f * t) * (1.0f - t / 2.8f) * (1.0f + 0.4f * wave(2.3f, t));
    });
    return tape.sound(0.95f);
}

audio::Sound makeSplash(f32 seconds, u32 seed) {
    Pcg32 rng{seed};
    Tape tape(seconds);
    f32 low = 0.0f, band = 0.0f;
    tape.add(0.0f, min(seconds, 0.25f), [&](f32 t) { return 0.9f * wave(95.0f - 120.0f * t, t) * exp(-18.0f * t); });
    tape.add(0.0f, seconds, [&](f32 t) {
        const f32 open = 0.35f * exp(-2.2f * t / seconds) + 0.05f;
        low += open * band, band += open * (random(rng) - low - 0.8f * band);
        return band * min(t * 60.0f, 1.0f) * exp(-3.6f * t / seconds) * (1.0f - t / seconds);
    });
    const u32 drops = static_cast<u32>(26.0f * seconds);
    for (u32 i = 0; i < drops; ++i) {
        const f32 at = seconds * (0.15f + 0.6f * abs(random(rng))), frequency = 700.0f + 1700.0f * abs(random(rng)), strength = 0.05f + 0.1f * abs(random(rng));
        tape.add(at, 0.05f, [&](f32 t) { return strength * wave(frequency * (1.0f + 6.0f * t), t) * exp(-70.0f * t); });
    }
    return tape.sound(0.8f);
}

audio::Sound makeCreak(f32 pitch, u32 seed) {
    Pcg32 rng{seed};
    const f32 seconds = 1.1f + 0.5f * abs(random(rng));
    Tape tape(seconds);
    // It sticks and slips, faster and slower, and the board rings each time
    f32 at = 0.03f;
    while (at < seconds - 0.12f) {
        const f32 part = at / seconds, strength = sin(kPi * part) * (0.6f + 0.4f * abs(random(rng)));
        const f32 frequency = pitch * (310.0f + 120.0f * sin(4.0f * part)) * (1.0f + 0.02f * random(rng));
        tape.add(at, 0.09f, [&](f32 t) { return strength * (wave(frequency, t) + 0.6f * wave(frequency * 2.31f, t) + 0.3f * wave(frequency * 3.9f, t)) * exp(-60.0f * t); });
        at += (0.011f + 0.02f * square(2.0f * part - 0.9f)) * (1.0f + 0.25f * random(rng));
    }
    return tape.sound(0.5f);
}

audio::Sound makeSea() {
    Pcg32 rng{77};
    constexpr f32 kSeconds = 12.0f;
    Tape tape(kSeconds);
    // Waves that roll by, each going over into the next, and the wind above them
    const f32 starts[] = {0.0f, 2.7f, 5.1f, 8.2f, 10.0f};
    for (const f32 start : starts) {
        const f32 length = 5.0f + 1.5f * random(rng), strength = 0.7f + 0.3f * random(rng);
        f32 low = 0.0f, high = 0.0f;
        tape.add(start, length, [&](f32 t) {
            const f32 part = t / length, swell = square(sin(kPi * pow(part, 0.7f)));
            low += (0.03f + 0.12f * swell) * (random(rng) - low), high += 0.5f * (random(rng) - high);
            return strength * swell * (1.8f * low + 0.1f * swell * high);
        });
    }
    f32 low = 0.0f, band = 0.0f;
    tape.add(0.0f, kSeconds, [&](f32 t) {
        const f32 open = 0.045f + 0.02f * wave(1.0f / 6.0f, t) + 0.012f * wave(0.25f, t);
        low += open * band, band += open * (random(rng) - low - 0.25f * band);
        return 0.32f * band * min(min(t, kSeconds - t) * 4.0f, 1.0f);
    });
    return tape.sound(0.5f);
}

audio::Sound makeFire() {
    Pcg32 rng{19};
    Tape tape(4.0f);
    f32 low = 0.0f, slow = 0.0f;
    tape.add(0.0f, 4.0f, [&](f32 t) {
        low += 0.035f * (random(rng) - low);
        slow += 0.0004f * (random(rng) - slow);
        return 1.6f * low * (1.0f + 20.0f * slow) * min(min(t, 4.0f - t) * 8.0f, 1.0f); // no seam
    });
    for (u32 i = 0; i < 30; ++i) {
        const f32 at = 1.95f * (random(rng) + 1.0f), strength = 0.15f + 0.5f * square(random(rng));
        tape.add(at, 0.02f, [&](f32 t) { return strength * random(rng) * exp(-300.0f * t); });
    }
    return tape.sound(0.35f);
}

audio::Sound makeEngine() {
    // Whole periods in two seconds, so that the loop has no seam
    Tape tape(2.0f);
    tape.add(0.0f, 2.0f, [&](f32 t) {
        f32 sum = 0.0f;
        for (u32 k = 1; k < 14; ++k) sum += wave(55.0f * static_cast<f32>(k), t) / static_cast<f32>(k);
        return sum * (0.8f + 0.2f * wave(13.5f, t));
    });
    return tape.sound(0.5f);
}

audio::Sound makeSpeech() {
    // A buzz through two moving resonances
    Tape tape(3.0f);
    Pcg32 rng{11};
    f32 low[2] = {}, band[2] = {}, phase = 0.0f;
    const f32 vowels[][2] = {{730, 1090}, {270, 2290}, {570, 840}, {440, 1020}, {300, 870}, {530, 1840}};
    f32 now[2] = {500, 1500};
    u32 vowel = 0;
    for (u32 i = 0; i < tape.samples.size(); ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(kRate);
        if (i % 7200 == 0) vowel = rng.nextU32() % 6;
        phase = fract(phase + (115.0f + 18.0f * wave(1.3f, t) + 9.0f * wave(0.4f, t)) / static_cast<f32>(kRate));
        const f32 buzz = phase * 2.0f - 1.0f, open = max(sin(kPi * fract(t / 0.15f)), 0.0f) * (fract(t / 1.5f) < 0.8f ? 1.0f : 0.0f);
        f32 out = 0.0f;
        for (u32 k = 0; k < 2; ++k) {
            now[k] += (vowels[vowel][k] - now[k]) * 0.0008f;
            const f32 step = 2.0f * sin(kPi * now[k] / static_cast<f32>(kRate));
            low[k] += step * band[k];
            band[k] += step * (buzz - low[k] - 0.12f * band[k]);
            out += band[k] * (k == 0 ? 1.0f : 0.6f);
        }
        tape.samples[i] = out * open;
    }
    return tape.sound(0.7f);
}

audio::Sound makeMusic(u32 layer) {
    // Am F C G, two seconds each
    const i32 chords[4][3] = {{0, 3, 7}, {-4, 0, 3}, {-9, -5, -2}, {-2, 2, 5}};
    Tape tape(8.0f);
    Pcg32 rng{5};
    for (u32 bar = 0; bar < 4; ++bar) {
        const f32 start = static_cast<f32>(bar) * 2.0f;
        if (layer == 0) {
            for (const i32 tone : chords[bar]) {
                const f32 f = note(tone - 12);
                tape.add(start, 3.0f, [&](f32 t) { return (wave(f, t) + 0.5f * wave(f * 1.003f, t) + 0.25f * wave(f * 2.0f, t)) * min(min(t * 2.0f, (3.0f - t) * 1.0f), 1.0f); });
            }
        } else if (layer == 1) {
            for (u32 k = 0; k < 4; ++k) {
                const f32 f = note(chords[bar][0] - 24 + (k == 3 ? 7 : 0));
                tape.add(start + 0.5f * static_cast<f32>(k), 0.48f, [&](f32 t) { return (wave(f, t) + 0.4f * wave(2.0f * f, t) + 0.2f * wave(3.0f * f, t)) * min(t * 200.0f, 1.0f) * exp(-4.0f * t) * min((0.48f - t) * 50.0f, 1.0f); });
            }
        } else if (layer == 2) {
            const u32 pattern[] = {0, 1, 2, 1, 2, 0, 1, 2};
            for (u32 k = 0; k < 8; ++k) {
                const f32 f = note(chords[bar][pattern[k]] + (k % 3 == 2 ? 24 : 12));
                tape.add(start + 0.25f * static_cast<f32>(k), 0.9f, [&](f32 t) { return (wave(f, t) + 0.3f * wave(3.0f * f, t) * exp(-9.0f * t)) * min(t * 400.0f, 1.0f) * exp(-5.0f * t) * (0.9f - t); });
            }
        } else {
            for (u32 k = 0; k < 8; ++k) {
                const f32 at = start + 0.25f * static_cast<f32>(k);
                if (k % 2 == 0 && (k / 2) % 2 == 0) tape.add(at, 0.3f, [&](f32 t) { return 1.6f * sin(kTwoPi * (45.0f * t + 6.0f * (1.0f - exp(-30.0f * t)))) * exp(-12.0f * t); });
                if (k % 4 == 2) tape.add(at, 0.2f, [&](f32 t) { return (0.7f * random(rng) + 0.5f * wave(190.0f, t)) * exp(-24.0f * t); });
                tape.add(at, 0.05f, [&](f32 t) { return 0.35f * random(rng) * exp(-90.0f * t); });
            }
        }
    }
    const f32 peaks[] = {0.35f, 0.5f, 0.35f, 0.5f};
    return tape.sound(peaks[min(layer, 3u)]);
}

} // namespace nt::packs::basics
