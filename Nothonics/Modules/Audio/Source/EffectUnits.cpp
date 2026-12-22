#include "EffectUnits.h"

namespace nt::audio {

BiquadCoefficients designFilter(const FilterDesc& desc, f32 sampleRate) {
    // R. Bristow-Johnson's audio EQ cookbook
    const f32 w = kTwoPi * clamp(desc.frequency, 10.0f, sampleRate * 0.49f) / sampleRate;
    const f32 c = cos(w), s = sin(w), alpha = s / (2.0f * max(desc.q, 0.05f)), a = exp(desc.gain * 0.0575646273f); // 10^(gain / 40)
    f32 b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a0 = 1.0f, a1 = -2.0f * c, a2 = 1.0f - alpha;
    switch (desc.type) {
    case FilterType::LowPass:
        b0 = b2 = (1.0f - c) * 0.5f, b1 = 1.0f - c, a0 = 1.0f + alpha;
        break;
    case FilterType::HighPass:
        b0 = b2 = (1.0f + c) * 0.5f, b1 = -(1.0f + c), a0 = 1.0f + alpha;
        break;
    case FilterType::BandPass:
        b0 = alpha, b1 = 0.0f, b2 = -alpha, a0 = 1.0f + alpha;
        break;
    case FilterType::Notch:
        b0 = b2 = 1.0f, b1 = -2.0f * c, a0 = 1.0f + alpha;
        break;
    case FilterType::Peak:
        b0 = 1.0f + alpha * a, b1 = -2.0f * c, b2 = 1.0f - alpha * a, a0 = 1.0f + alpha / a, a2 = 1.0f - alpha / a;
        break;
    case FilterType::LowShelf: {
        const f32 r = 2.0f * sqrt(a) * alpha;
        b0 = a * ((a + 1.0f) - (a - 1.0f) * c + r), b1 = 2.0f * a * ((a - 1.0f) - (a + 1.0f) * c), b2 = a * ((a + 1.0f) - (a - 1.0f) * c - r);
        a0 = (a + 1.0f) + (a - 1.0f) * c + r, a1 = -2.0f * ((a - 1.0f) + (a + 1.0f) * c), a2 = (a + 1.0f) + (a - 1.0f) * c - r;
        break;
    }
    case FilterType::HighShelf: {
        const f32 r = 2.0f * sqrt(a) * alpha;
        b0 = a * ((a + 1.0f) + (a - 1.0f) * c + r), b1 = -2.0f * a * ((a - 1.0f) + (a + 1.0f) * c), b2 = a * ((a + 1.0f) + (a - 1.0f) * c - r);
        a0 = (a + 1.0f) - (a - 1.0f) * c + r, a1 = 2.0f * ((a - 1.0f) - (a + 1.0f) * c), a2 = (a + 1.0f) - (a - 1.0f) * c - r;
        break;
    }
    }
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}

namespace {

// A ring of samples, read between them.
class DelayLine {
public:
    void initialize(u32 most) {
        u32 size = 16;
        while (size < most + 4) size *= 2;
        m_samples.resize(size);
        for (f32& s : m_samples) s = 0.0f;
        m_mask = size - 1;
    }
    void write(f32 value) { m_samples[m_at++ & m_mask] = value; }
    // The sample written `delay` writes ago; at least 1.
    f32 read(f32 delay) const {
        const u32 whole = static_cast<u32>(delay);
        const f32 part = delay - static_cast<f32>(whole);
        const f32 a = m_samples[(m_at - whole) & m_mask], b = m_samples[(m_at - whole - 1) & m_mask];
        return a + (b - a) * part;
    }
    f32 readWhole(u32 delay) const { return m_samples[(m_at - delay) & m_mask]; }

private:
    Array<f32> m_samples;
    u32 m_mask = 0, m_at = 0;
};

class FilterUnit final : public EffectUnit {
public:
    FilterUnit(f32 sampleRate) : EffectUnit(EffectKind::Filter), m_rate(sampleRate) {}
    void set(const void* desc) override {
        m_target = designFilter(*static_cast<const FilterDesc*>(desc), m_rate);
        if (m_first) m_now = m_target;
        m_changing = !m_first;
        m_first = false;
    }
    void process(f32* const* channels, u32 channelCount) override {
        // New settings blend in over a block
        BiquadCoefficients step{0, 0, 0, 0, 0};
        if (m_changing) {
            constexpr f32 kPart = 1.0f / static_cast<f32>(kMixFrames);
            step = {(m_target.b0 - m_now.b0) * kPart, (m_target.b1 - m_now.b1) * kPart, (m_target.b2 - m_now.b2) * kPart, (m_target.a1 - m_now.a1) * kPart,
                    (m_target.a2 - m_now.a2) * kPart};
        }
        for (u32 c = 0; c < channelCount; ++c) {
            BiquadCoefficients k = m_now;
            BiquadState state = m_state[c];
            f32* samples = channels[c];
            for (u32 i = 0; i < kMixFrames; ++i) {
                samples[i] = state.run(k, samples[i]);
                k.b0 += step.b0, k.b1 += step.b1, k.b2 += step.b2, k.a1 += step.a1, k.a2 += step.a2;
            }
            m_state[c] = state;
        }
        m_now = m_target;
        m_changing = false;
    }

private:
    f32 m_rate;
    BiquadCoefficients m_now, m_target;
    BiquadState m_state[kMaxChannels];
    bool m_first = true, m_changing = false;
};

// A feedback delay network: eight delay lines that feed each other, behind four all-pass filters that smear the input.
class ReverbUnit final : public EffectUnit {
public:
    ReverbUnit(f32 sampleRate) : EffectUnit(EffectKind::Reverb), m_rate(sampleRate) {
        m_preDelay.initialize(static_cast<u32>(0.2f * sampleRate) + 2);
        for (u32 i = 0; i < kLines; ++i) m_lines[i].initialize(static_cast<u32>(kSeconds[i] * kMaxSize * sampleRate) + 2);
        for (u32 i = 0; i < kSmears; ++i) {
            m_smears[i].initialize(static_cast<u32>(kSmearSeconds[i] * sampleRate) + 2);
            m_smearLength[i] = static_cast<u32>(kSmearSeconds[i] * sampleRate);
        }
    }
    void set(const void* desc) override {
        m_desc = *static_cast<const ReverbDesc*>(desc);
        const f32 size = clamp(m_desc.size, 0.1f, kMaxSize), decay = max(m_desc.decay, 0.05f);
        for (u32 i = 0; i < kLines; ++i) {
            m_targetLength[i] = floor(kSeconds[i] * size * m_rate); // whole samples: reading between them would dampen high tones
            if (m_first) m_length[i] = m_targetLength[i];
            m_feedback[i] = exp(-6.9077553f * kSeconds[i] * size / decay); // -60 dB
        }
        m_damping = clamp(m_desc.damping, 0.0f, 1.0f) * 0.85f;
        m_targetPreDelay = clamp(m_desc.preDelay, 0.0f, 0.2f) * m_rate + 1.0f;
        if (m_first) {
            m_preLength = m_targetPreDelay;
            m_wet = m_desc.wet;
            m_dry = m_desc.dry;
        }
        m_first = false;
    }
    f32 tail() const override { return 0.35f; }
    void process(f32* const* channels, u32 channelCount) override {
        const f32 wetStep = (m_desc.wet - m_wet) / static_cast<f32>(kMixFrames), dryStep = (m_desc.dry - m_dry) / static_cast<f32>(kMixFrames);
        const f32 inScale = channelCount > 1 ? 0.5f : 1.0f;
        for (u32 i = 0; i < kMixFrames; ++i) {
            f32 in = 0.0f;
            for (u32 c = 0; c < channelCount; ++c) in += channels[c][i];
            m_preDelay.write(in * inScale);
            m_preLength += (m_targetPreDelay - m_preLength) * 0.0005f;
            f32 x = m_preDelay.read(m_preLength);
            for (u32 s = 0; s < kSmears; ++s) {
                const f32 old = m_smears[s].readWhole(m_smearLength[s]), fed = x + old * 0.6f;
                m_smears[s].write(fed);
                x = old - fed * 0.6f;
            }
            f32 out[kLines], sum = 0.0f;
            for (u32 l = 0; l < kLines; ++l) {
                m_length[l] += (m_targetLength[l] - m_length[l]) * 0.0005f;
                m_low[l] += (m_lines[l].read(m_length[l]) - m_low[l]) * (1.0f - m_damping);
                out[l] = m_low[l] * m_feedback[l];
                sum += out[l];
            }
            const f32 reflected = sum * (2.0f / static_cast<f32>(kLines));
            for (u32 l = 0; l < kLines; ++l) m_lines[l].write(x + out[l] - reflected);
            const f32 left = (out[0] - out[1] + out[2] - out[3] + out[4] - out[5] + out[6] - out[7]) * 0.5f;
            const f32 right = (out[0] + out[1] - out[2] - out[3] + out[4] + out[5] - out[6] - out[7]) * 0.5f;
            m_wet += wetStep;
            m_dry += dryStep;
            for (u32 c = 0; c < channelCount; ++c) {
                const bool silent = channelCount >= 6 && (c == 2 || c == 3); // center and bass
                channels[c][i] = channels[c][i] * m_dry + (silent ? 0.0f : c % 2 ? right : left) * m_wet;
            }
        }
        m_wet = m_desc.wet;
        m_dry = m_desc.dry;
    }

private:
    static constexpr u32 kLines = 8, kSmears = 4;
    static constexpr f32 kMaxSize = 2.0f;
    static constexpr f32 kSeconds[kLines] = {0.02971f, 0.03377f, 0.03713f, 0.04129f, 0.04391f, 0.04817f, 0.05333f, 0.05927f};
    static constexpr f32 kSmearSeconds[kSmears] = {0.00477f, 0.00359f, 0.01273f, 0.00931f};
    f32 m_rate;
    ReverbDesc m_desc;
    DelayLine m_preDelay, m_lines[kLines], m_smears[kSmears];
    u32 m_smearLength[kSmears] = {};
    f32 m_length[kLines] = {}, m_targetLength[kLines] = {}, m_feedback[kLines] = {}, m_low[kLines] = {};
    f32 m_preLength = 1.0f, m_targetPreDelay = 1.0f, m_damping = 0.0f, m_wet = 0.0f, m_dry = 1.0f;
    bool m_first = true;
};

class DelayUnit final : public EffectUnit {
public:
    DelayUnit(u32 channels, f32 sampleRate) : EffectUnit(EffectKind::Delay), m_rate(sampleRate) {
        for (u32 c = 0; c < channels; ++c) m_lines[c].initialize(static_cast<u32>(kMost * sampleRate) + 2);
    }
    void set(const void* desc) override {
        m_desc = *static_cast<const DelayDesc*>(desc);
        m_desc.feedback = clamp(m_desc.feedback, 0.0f, 0.95f);
        m_target = clamp(m_desc.time, 0.001f, kMost) * m_rate;
        if (m_first) {
            m_length = m_target;
            m_wet = m_desc.wet;
            m_dry = m_desc.dry;
        }
        m_first = false;
    }
    f32 tail() const override { return m_desc.time + 0.1f; }
    void process(f32* const* channels, u32 channelCount) override {
        const f32 wetStep = (m_desc.wet - m_wet) / static_cast<f32>(kMixFrames), dryStep = (m_desc.dry - m_dry) / static_cast<f32>(kMixFrames);
        const f32 keep = 1.0f - clamp(m_desc.damping, 0.0f, 1.0f) * 0.85f;
        const bool cross = m_desc.pingPong && channelCount >= 2;
        for (u32 i = 0; i < kMixFrames; ++i) {
            m_length += (m_target - m_length) * 0.0005f;
            m_wet += wetStep;
            m_dry += dryStep;
            f32 echo[kMaxChannels];
            for (u32 c = 0; c < channelCount; ++c) {
                m_low[c] += (m_lines[c].read(m_length) - m_low[c]) * keep;
                echo[c] = m_low[c];
            }
            for (u32 c = 0; c < channelCount; ++c) {
                f32 in = channels[c][i];
                if (cross) in = c == 0 ? (channels[0][i] + channels[1][i]) * 0.5f : c == 1 ? 0.0f : in; // starts on the left
                const f32 back = cross && c < 2 ? echo[1 - c] : echo[c];
                m_next[c] = in + back * (cross && c == 1 ? 1.0f : m_desc.feedback);
            }
            for (u32 c = 0; c < channelCount; ++c) {
                m_lines[c].write(m_next[c]);
                channels[c][i] = channels[c][i] * m_dry + echo[c] * m_wet;
            }
        }
        m_wet = m_desc.wet;
        m_dry = m_desc.dry;
    }

private:
    static constexpr f32 kMost = 2.0f;
    f32 m_rate;
    DelayDesc m_desc;
    DelayLine m_lines[kMaxChannels];
    f32 m_low[kMaxChannels] = {}, m_next[kMaxChannels] = {};
    f32 m_length = 1.0f, m_target = 1.0f, m_wet = 0.0f, m_dry = 1.0f;
    bool m_first = true;
};

class CompressorUnit final : public EffectUnit {
public:
    CompressorUnit(f32 sampleRate) : EffectUnit(EffectKind::Compressor), m_rate(sampleRate) {}
    void set(const void* desc) override {
        m_desc = *static_cast<const CompressorDesc*>(desc);
        m_attack = 1.0f - exp(-static_cast<f32>(kStep) / (max(m_desc.attack, 1e-4f) * m_rate));
        m_release = 1.0f - exp(-static_cast<f32>(kStep) / (max(m_desc.release, 1e-3f) * m_rate));
    }
    void process(f32* const* channels, u32 channelCount) override {
        const f32 slope = 1.0f - 1.0f / max(m_desc.ratio, 1.0f), makeup = fromDecibels(m_desc.makeup);
        for (u32 start = 0; start < kMixFrames; start += kStep) {
            f32 peak = 0.0f;
            for (u32 c = 0; c < channelCount; ++c) {
                for (u32 i = 0; i < kStep; ++i) peak = max(peak, abs(channels[c][start + i]));
            }
            const f32 wanted = min((m_desc.threshold - toDecibels(peak)) * slope, 0.0f); // dB
            m_reduction += (wanted - m_reduction) * (wanted < m_reduction ? m_attack : m_release);
            const f32 next = fromDecibels(m_reduction) * makeup, step = (next - m_gain) / static_cast<f32>(kStep);
            for (u32 c = 0; c < channelCount; ++c) {
                f32 gain = m_gain;
                for (u32 i = 0; i < kStep; ++i) channels[c][start + i] *= gain += step;
            }
            m_gain = next;
        }
    }

private:
    static constexpr u32 kStep = 8;
    f32 m_rate;
    CompressorDesc m_desc;
    f32 m_attack = 0.0f, m_release = 0.0f, m_reduction = 0.0f, m_gain = 1.0f;
};

class LimiterUnit final : public EffectUnit {
public:
    LimiterUnit(u32 channels, f32 sampleRate) : EffectUnit(EffectKind::Limiter), m_rate(sampleRate), m_ahead(max(static_cast<u32>(sampleRate * 0.005f), 8u)) {
        for (u32 c = 0; c < channels; ++c) m_lines[c].initialize(m_ahead + 2);
        m_held.resize(m_ahead);
        m_minima.resize(m_ahead + 1);
        for (f32& h : m_held) h = 1.0f;
        m_sum = static_cast<f64>(m_ahead);
    }
    void set(const void* desc) override {
        const LimiterDesc& d = *static_cast<const LimiterDesc*>(desc);
        m_ceiling = fromDecibels(d.ceiling);
        m_release = 1.0f - exp(-1.0f / (max(d.release, 1e-3f) * m_rate));
    }
    void process(f32* const* channels, u32 channelCount) override {
        for (u32 i = 0; i < kMixFrames; ++i, ++m_time) {
            f32 peak = 0.0f;
            for (u32 c = 0; c < channelCount; ++c) peak = max(peak, abs(channels[c][i]));
            const f32 needed = peak > m_ceiling ? m_ceiling / peak : 1.0f;
            // The least of the last m_ahead: a queue in which each is greater than the one before
            const u32 size = m_minima.size();
            while (m_count > 0 && m_minima[(m_first + m_count - 1) % size].gain >= needed) --m_count;
            m_minima[(m_first + m_count++) % size] = {needed, m_time};
            if (m_time - m_minima[m_first].time >= m_ahead) {
                m_first = (m_first + 1) % size;
                --m_count;
            }
            // Down at once, up slowly; then the mean of the last m_ahead, which is there when the peak comes out
            const f32 least = m_minima[m_first].gain;
            m_gain = min(least, m_gain + (1.0f - m_gain) * m_release);
            f32& oldest = m_held[m_time % m_ahead];
            m_sum += static_cast<f64>(m_gain) - static_cast<f64>(oldest);
            oldest = m_gain;
            const f32 gain = static_cast<f32>(m_sum / static_cast<f64>(m_ahead));
            for (u32 c = 0; c < channelCount; ++c) {
                m_lines[c].write(channels[c][i]);
                channels[c][i] = clamp(m_lines[c].readWhole(m_ahead) * gain, -m_ceiling, m_ceiling); // against rounding
            }
        }
    }

private:
    struct Minimum {
        f32 gain = 1.0f;
        u32 time = 0;
    };
    f32 m_rate;
    u32 m_ahead;
    DelayLine m_lines[kMaxChannels];
    Array<f32> m_held;
    Array<Minimum> m_minima;
    u32 m_first = 0, m_count = 0, m_time = 0;
    f64 m_sum = 0.0;
    f32 m_ceiling = 1.0f, m_release = 0.0f, m_gain = 1.0f;
};

} // namespace

EffectUnit* makeEffect(EffectKind kind, const void* desc, u32 channels, f32 sampleRate) {
    Allocator& heap = heapAllocator();
    EffectUnit* unit = nullptr;
    switch (kind) {
    case EffectKind::Filter: unit = newObject<FilterUnit>(heap, sampleRate); break;
    case EffectKind::Reverb: unit = newObject<ReverbUnit>(heap, sampleRate); break;
    case EffectKind::Delay: unit = newObject<DelayUnit>(heap, channels, sampleRate); break;
    case EffectKind::Compressor: unit = newObject<CompressorUnit>(heap, sampleRate); break;
    case EffectKind::Limiter: unit = newObject<LimiterUnit>(heap, channels, sampleRate); break;
    }
    unit->set(desc);
    return unit;
}

void destroyEffect(EffectUnit* unit) {
    if (!unit) return;
    Allocator& heap = heapAllocator();
    switch (unit->kind()) {
    case EffectKind::Filter: deleteObject(heap, static_cast<FilterUnit*>(unit)); break;
    case EffectKind::Reverb: deleteObject(heap, static_cast<ReverbUnit*>(unit)); break;
    case EffectKind::Delay: deleteObject(heap, static_cast<DelayUnit*>(unit)); break;
    case EffectKind::Compressor: deleteObject(heap, static_cast<CompressorUnit*>(unit)); break;
    case EffectKind::Limiter: deleteObject(heap, static_cast<LimiterUnit*>(unit)); break;
    }
}

} // namespace nt::audio
