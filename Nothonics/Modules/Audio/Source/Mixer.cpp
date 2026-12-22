#include "Mixer.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Math/Simd.h>

#if defined(__x86_64__)
    #include <xmmintrin.h>
#endif

namespace nt::audio {

namespace {

constexpr f32 kBlockPart = 1.0f / static_cast<f32>(kMixFrames);
constexpr f32 kSpeedOfSound = 343.0f;
constexpr f32 kInaudible = 0.0003f; // -70 dB

// Sounds that die away reach numbers so small that processors become slow with them.
struct FlushTinyNumbers {
#if defined(__x86_64__)
    u32 before = _mm_getcsr();
    FlushTinyNumbers() { _mm_setcsr(before | 0x8040); }
    ~FlushTinyNumbers() { _mm_setcsr(before); }
#endif
};

f32 approach(f32 value, f32 target, f32 step) { return value < target ? min(value + step, target) : max(value - step, target); }
f32 perBlock(f32 seconds, f32 distance, u32 sampleRate) {
    const f32 blocks = seconds * static_cast<f32>(sampleRate) * kBlockPart;
    return blocks <= 1.0f ? 1e9f : distance / blocks;
}

// out += in * gain, from one gain to the other
void addRamped(f32* out, const f32* in, f32 from, f32 to) {
    if (from == 0.0f && to == 0.0f) return;
    const f32 step = (to - from) * kBlockPart;
    simd::f32x4 gain = simd::f32x4::set(from + step, from + 2.0f * step, from + 3.0f * step, from + 4.0f * step);
    const simd::f32x4 add = simd::f32x4::splat(4.0f * step);
    for (u32 i = 0; i < kMixFrames; i += 4) {
        simd::madd(simd::f32x4::loadUnaligned(in + i), gain, simd::f32x4::loadUnaligned(out + i)).storeUnaligned(out + i);
        gain = gain + add;
    }
}

f32 peakOf(const f32* samples) {
    simd::f32x4 peak = simd::f32x4::zero();
    for (u32 i = 0; i < kMixFrames; i += 4) peak = simd::max(peak, simd::abs(simd::f32x4::loadUnaligned(samples + i)));
    alignas(16) f32 v[4];
    peak.store(v);
    return max(max(v[0], v[1]), max(v[2], v[3]));
}

} // namespace

// --- Resampler ---------------------------------------------------------------------------------------------------

namespace {
// The modified Bessel function I0, for the Kaiser window
f64 bessel(f64 x) {
    f64 sum = 1.0, term = 1.0;
    for (u32 k = 1; k < 30; ++k) {
        term *= x * x / (4.0 * k * k);
        sum += term;
    }
    return sum;
}
constexpr f32 kFilterRatios[Resampler::kFilters] = {1.0f, 1.25f, 1.6f, 2.0f, 3.0f, 4.0f, 6.0f, 9.0f}; // up to which each is good
} // namespace

void Resampler::initialize() {
    table.resize(kFilters * (kPhases + 1) * kTaps);
    f32* to = table.data();
    for (const f32 ratio : kFilterRatios) {
        // Higher ratios trade depth for a steeper edge: tones beyond it would come back as others
        const f64 cutoff = (ratio == 1.0f ? 0.92 : 0.8) / static_cast<f64>(ratio), kaiser = ratio == 1.0f ? 8.5 : 6.0;
        for (u32 p = 0; p <= kPhases; ++p, to += kTaps) {
            f64 sum = 0.0, values[kTaps];
            for (u32 t = 0; t < kTaps; ++t) {
                const f64 x = static_cast<f64>(t) - kBefore - static_cast<f64>(p) / kPhases, w = x / (kTaps / 2.0);
                const f64 window = abs(w) >= 1.0 ? 0.0 : bessel(kaiser * sqrt(1.0 - w * w)) / bessel(kaiser);
                values[t] = window * (abs(x) < 1e-9 ? 1.0 : sin(kPiF64 * x * cutoff) / (kPiF64 * x * cutoff));
                sum += values[t];
            }
            for (u32 t = 0; t < kTaps; ++t) to[t] = static_cast<f32>(values[t] / sum);
        }
    }
}

const f32* Resampler::filterFor(f32 ratio) const {
    u32 filter = 0;
    while (filter + 1 < kFilters && ratio > kFilterRatios[filter] * 1.001f) ++filter;
    return table.data() + filter * (kPhases + 1) * kTaps;
}

// --- Streams -----------------------------------------------------------------------------------------------------

void fillStream(const Sound::Data& data, const PlayOrder& order, BlockCache& cache, u32 most) {
    const u32 jumps = cache.jumps.load(MemoryOrder::Acquire), wanted = cache.wanted.load(MemoryOrder::Acquire);
    cache.jumpsSeen.store(jumps, MemoryOrder::Release);
    for (u32 place = wanted; place < wanted + min(cache.slotCount, most); ++place) {
        BlockCache::Slot& slot = cache.slots[place % cache.slotCount];
        if (slot.tag.load(MemoryOrder::Relaxed) == place) continue;
        const u32 block = order.blockAt(place);
        if (block >= data.blockCount()) return;
        slot.tag.store(kMaxU32, MemoryOrder::Release);
        data.decodeBlock(block, slot.samples.data(), &cache.file, cache.scratch);
        slot.tag.store(place, MemoryOrder::Release);
    }
}

void Mixer::fetch(Voice& v, i64 from, u32 count, f32* const* out) {
    const Sound::Data& data = *v.sound.data();
    const u32 sourceChannels = data.info.channels;
    constexpr f32 kScale = 1.0f / 32768.0f;
    u32 done = 0;
    const auto silence = [&](u32 frames) {
        for (u32 c = 0; c < sourceChannels; ++c) zeroMemory(out[c] + done, frames * sizeof(f32));
        done += frames;
    };
    if (from < 0) silence(static_cast<u32>(min(static_cast<i64>(count), -from)));
    if (data.encoding == Sound::Data::Encoding::Live) {
        const u64 written = data.liveWritten.load(MemoryOrder::Acquire);
        const u32 ring = data.samples.size() / sourceChannels;
        const bool dry = static_cast<u64>(max(from, i64{0})) + Resampler::kBefore >= written;
        if (dry && !data.liveDry && written > 0) data.liveGaps.fetchAdd(1, MemoryOrder::Relaxed);
        data.liveDry = dry;
        for (; done < count; ++done) {
            const u64 frame = static_cast<u64>(from + static_cast<i64>(done));
            const i16* at = data.samples.data() + frame % ring * sourceChannels;
            const bool there = frame < written && frame + ring >= written;
            for (u32 c = 0; c < sourceChannels; ++c) out[c][done] = there ? static_cast<f32>(at[c]) * kScale : 0.0f;
        }
        return;
    }
    BlockCache* cache = v.cache;
    const bool stream = data.isFile(), ready = !stream || cache->jumps.load(MemoryOrder::Relaxed) == cache->jumpsSeen.load(MemoryOrder::Acquire);
    while (done < count) {
        const u64 place = static_cast<u64>(from + static_cast<i64>(done));
        const u64 frame = v.order.frameAt(place), end = v.order.loop ? v.order.loopEnd : v.order.frames;
        if (frame >= end) return silence(count - done);
        u32 run = static_cast<u32>(min(static_cast<u64>(count - done), end - frame));
        const i16* samples = nullptr;
        if (!cache) {
            samples = data.samples.data() + frame * sourceChannels;
        } else {
            const u32 block = static_cast<u32>(frame / kBlockFrames), first = static_cast<u32>(frame % kBlockFrames);
            run = min(run, kBlockFrames - first);
            const u32 tag = stream ? v.order.blockPlaceAt(place) : block;
            BlockCache::Slot& slot = cache->slots[tag % cache->slotCount];
            if (!stream && slot.tag.load(MemoryOrder::Relaxed) != tag) {
                data.decodeBlock(block, slot.samples.data(), nullptr, cache->scratch);
                slot.tag.store(tag, MemoryOrder::Relaxed);
            }
            if (!ready || slot.tag.load(MemoryOrder::Acquire) != tag) {
                if (ready) streamGaps.fetchAdd(1, MemoryOrder::Relaxed);
                silence(run);
                continue;
            }
            samples = slot.samples.data() + first * sourceChannels;
        }
        if (sourceChannels == 1) {
            for (u32 i = 0; i < run; ++i) out[0][done + i] = static_cast<f32>(samples[i]) * kScale;
        } else {
            for (u32 i = 0; i < run; ++i) {
                out[0][done + i] = static_cast<f32>(samples[i * 2]) * kScale;
                out[1][done + i] = static_cast<f32>(samples[i * 2 + 1]) * kScale;
            }
        }
        done += run;
    }
}

// --- Setup and commands ------------------------------------------------------------------------------------------

void Mixer::initialize(u32 rate, u32 channelCount, u32 maxVoices, u32 audible) {
    sampleRate = rate;
    channels = channelCount;
    maxAudible = max(audible, 1u);
    voices.reserve(maxVoices);
    for (u32 i = 0; i < maxVoices; ++i) voices.push(makeUnique<Voice>());
    m_candidates.reserve(maxVoices);
    m_busMemory.resize(kMaxBuses * channels * kMixFrames);
    for (u32 b = 0; b < kMaxBuses; ++b) {
        for (u32 c = 0; c < channels; ++c) buses[b].channels[c] = m_busMemory.data() + (b * channels + c) * kMixFrames;
    }
    buses[kMasterBus].used = true;
    m_resampler.initialize();
}

Voice* Mixer::find(const Command& command) {
    Voice& v = *voices[command.index];
    return v.active && v.generation == command.generation ? &v : nullptr;
}

void Mixer::execute(const Command& c) {
    using Type = Command::Type;
    const f32* x = c.values;
    switch (c.type) {
    case Type::Start: {
        Voice& v = *voices[c.index];
        const SoundInfo& info = v.sound.info();
        v.active = v.fresh = true;
        v.stopping = v.sounding = v.muffled = v.binaural = false;
        v.order = PlayOrder(info, v.desc.loop);
        v.part = max(v.desc.start, 0.0) * info.sampleRate;
        v.place = static_cast<u64>(v.part);
        v.part -= static_cast<f64>(v.place);
        v.fade = v.desc.fadeIn > 0.0f ? 0.0f : 1.0f;
        v.fadeStep = perBlock(v.desc.fadeIn, 1.0f, sampleRate);
        v.volume = v.desc.volume;
        v.volumeStep = 1e9f;
        v.occlusion = 0.0f;
        v.wantedOcclusion = 0.0f;
        zeroMemory(v.gains, sizeof(v.gains));
        zeroMemory(v.sendGains, sizeof(v.sendGains));
        zeroMemory(v.history, sizeof(v.history));
        for (BiquadState& s : v.muffleState) s = {};
        for (Voice::Ear& e : v.ears) e = {};
        break;
    }
    case Type::Stop:
        if (Voice* v = find(c)) {
            v->stopping = true;
            v->fadeStep = perBlock(x[0], 1.0f, sampleRate);
        }
        break;
    case Type::StopAll:
        for (const UniquePtr<Voice>& v : voices) {
            v->stopping = true;
            v->fadeStep = perBlock(x[0], 1.0f, sampleRate);
        }
        break;
    case Type::Volume:
        if (Voice* v = find(c)) {
            v->desc.volume = x[0];
            v->volumeStep = perBlock(x[1], abs(x[0] - v->volume), sampleRate);
        }
        break;
    case Type::Pitch:
        if (Voice* v = find(c)) v->desc.pitch = x[0];
        break;
    case Type::Pan:
        if (Voice* v = find(c)) v->desc.pan = x[0];
        break;
    case Type::Pause:
        if (Voice* v = find(c)) v->desc.paused = c.other != 0;
        break;
    case Type::Position:
        if (Voice* v = find(c)) {
            v->desc.position = {x[0], x[1], x[2]};
            v->desc.velocity = {x[3], x[4], x[5]};
            v->desc.direction = {x[6], x[7], x[8]};
        }
        break;
    case Type::Occlusion:
        if (Voice* v = find(c)) {
            v->wantedOcclusion = x[0];
            if (v->fresh) v->occlusion = x[0];
        }
        break;
    case Type::Send:
        if (Voice* v = find(c)) v->desc.send = x[0];
        break;
    case Type::Seek:
        if (Voice* v = find(c)) {
            v->place = static_cast<u64>(max(x[0], 0.0f) * static_cast<f32>(v->sound.info().sampleRate));
            v->part = 0.0;
            // From silence, against a click
            zeroMemory(v->gains, sizeof(v->gains));
            for (Voice::Ear& e : v->ears) e.gain = 0.0f;
            if (v->sound.streams()) {
                v->cache->wanted.store(v->order.blockPlaceAt(v->place > Resampler::kBefore ? v->place - Resampler::kBefore : 0), MemoryOrder::Release);
                v->cache->jumps.fetchAdd(1, MemoryOrder::Release);
            }
        }
        break;
    case Type::SetListener:
        m_listener = {{x[0], x[1], x[2]}, {x[3], x[4], x[5]}, Quat{x[6], x[7], x[8], x[9]}};
        break;
    case Type::ShiftOrigin:
        m_listener.position -= Vec3{x[0], x[1], x[2]};
        for (UniquePtr<Voice>& v : voices) v->desc.position -= Vec3{x[0], x[1], x[2]};
        break;
    case Type::Headphones: m_headphones = c.other != 0; break;
    case Type::Head: m_head = c.head; break;
    case Type::CreateBus:
        buses[c.index].parent = c.other;
        buses[c.index].used = true;
        break;
    case Type::BusVolume:
        buses[c.index].gainTarget = x[0];
        buses[c.index].gainStep = perBlock(x[1], abs(x[0] - buses[c.index].gain), sampleRate);
        break;
    case Type::BusPause: buses[c.index].paused = c.other != 0; break;
    case Type::Duck: {
        Bus& b = buses[c.index];
        b.duckedBy = c.other;
        b.duckDepth = fromDecibels(x[0]);
        b.duckThreshold = fromDecibels(x[1]);
        const f32 block = static_cast<f32>(kMixFrames) / static_cast<f32>(sampleRate);
        b.duckAttack = 1.0f - exp(-block / max(x[2], 1e-3f));
        b.duckRelease = 1.0f - exp(-block / max(x[3], 1e-3f));
        break;
    }
    case Type::AddEffect:
        for (EffectUnit*& slot : buses[c.index].effects) {
            if (slot) continue;
            slot = c.effect;
            break;
        }
        break;
    case Type::SetEffect: c.effect->set(c.values); break;
    case Type::RemoveEffect: {
        EffectUnit** effects = buses[c.index].effects;
        u32 kept = 0;
        for (u32 i = 0; i < kMaxBusEffects; ++i) {
            if (effects[i] && effects[i] != c.effect) effects[kept++] = effects[i];
        }
        for (; kept < kMaxBusEffects; ++kept) effects[kept] = nullptr;
        removedEffects.push(c.effect);
        break;
    }
    }
}

// --- Voices ------------------------------------------------------------------------------------------------------

void Mixer::pan(Vec3 local, f32 spread, f32* gains) const {
    for (u32 c = 0; c < kMaxChannels; ++c) gains[c] = 0.0f;
    if (channels == 2) {
        const f32 x = clamp(local.x * (1.0f - spread), -1.0f, 1.0f);
        gains[0] = sqrt((1.0f - x) * 0.5f);
        gains[1] = sqrt((1.0f + x) * 0.5f);
        return;
    }
    // Between the two speakers on either side of the direction. In a circle, by angle in degrees:
    struct Speaker {
        f32 angle;
        u32 channel;
    };
    constexpr Speaker k4[] = {{-135, 2}, {-45, 0}, {45, 1}, {135, 3}};
    constexpr Speaker k6[] = {{-110, 4}, {-30, 0}, {0, 2}, {30, 1}, {110, 5}};
    constexpr Speaker k8[] = {{-150, 4}, {-90, 6}, {-30, 0}, {0, 2}, {30, 1}, {90, 7}, {150, 5}};
    const Speaker* speakers = channels == 4 ? k4 : channels == 6 ? k6 : k8;
    const u32 count = channels == 4 ? 4 : channels == 6 ? 5 : 7;
    const f32 angle = atan2(local.x, -local.z) * (180.0f / kPi);
    u32 next = 0;
    while (next < count && speakers[next].angle <= angle) ++next;
    const Speaker &a = speakers[(next + count - 1) % count], &b = speakers[next % count];
    const f32 between = modulo(b.angle - a.angle, 360.0f), t = modulo(angle - a.angle, 360.0f) / between * kHalfPi;
    // Above, below and close by: from everywhere
    const f32 level = sqrt(local.x * local.x + local.z * local.z), everywhere = 1.0f - (1.0f - spread) * min(level, 1.0f);
    gains[a.channel] = cos(t);
    gains[b.channel] = sin(t);
    for (u32 i = 0; i < count; ++i) {
        f32& g = gains[speakers[i].channel];
        g = sqrt(lerp(g * g, 1.0f / static_cast<f32>(count), everywhere));
    }
}

// How loud the voice is and from where it comes.
void Mixer::prepareVoice(Voice& v) {
    const VoiceDesc& d = v.desc;
    const f32 fadeTarget = v.stopping ? 0.0f : 1.0f;
    v.fade = approach(v.fade, fadeTarget, v.fadeStep);
    v.volume = approach(v.volume, d.volume, v.volumeStep);
    v.occlusion = v.fresh ? v.wantedOcclusion : approach(v.occlusion, v.wantedOcclusion, 0.05f);
    v.gain = v.volume * v.fade * (1.0f - 0.65f * v.occlusion);
    v.speed = 1.0f;
    v.spread = 0.0f;
    v.distance = 0.0f;
    if (!d.spatial) return;

    const Vec3 toSource = d.position - m_listener.position;
    v.distance = length(toSource);
    const Vec3 direction = v.distance > 1e-4f ? toSource / v.distance : Vec3{0, 0, -1};
    v.local = conjugate(m_listener.rotation).rotate(direction);
    const f32 nearest = max(d.minDistance, 1e-3f), farthest = max(d.maxDistance, nearest + 1e-3f);
    v.spread = clamp(1.0f - v.distance / nearest, 0.0f, 1.0f);
    if (d.falloff != Falloff::None) {
        const f32 beyond = clamp((v.distance - nearest) / (farthest - nearest), 0.0f, 1.0f);
        if (d.falloff == Falloff::Linear) {
            v.gain *= 1.0f - beyond;
        } else {
            // Goes to zero over the last fifth
            v.gain *= nearest / (nearest + d.rolloff * max(v.distance - nearest, 0.0f)) * min((1.0f - beyond) * 5.0f, 1.0f);
        }
    }
    if (d.coneOuter < kTwoPi - 1e-3f || d.coneInner < kTwoPi - 1e-3f) {
        const f32 angle = 2.0f * acos(clamp(dot(normalize(d.direction), -direction), -1.0f, 1.0f));
        const f32 out = clamp((angle - d.coneInner) / max(d.coneOuter - d.coneInner, 1e-3f), 0.0f, 1.0f);
        v.gain *= lerp(1.0f, d.coneVolume, out);
    }
    if (d.doppler > 0.0f) {
        const f32 most = 0.7f * kSpeedOfSound;
        const f32 listener = clamp(dot(m_listener.velocity, direction), -most, most), source = clamp(-dot(d.velocity, direction), -most, most);
        v.speed = clamp(1.0f + ((kSpeedOfSound + listener) / (kSpeedOfSound - source) - 1.0f) * d.doppler, 0.25f, 4.0f);
    }
}

bool Mixer::advance(Voice& v, f64 frames) {
    v.part += frames;
    const u64 whole = static_cast<u64>(v.part);
    v.place += whole;
    v.part -= static_cast<f64>(whole);
    if (v.cache && v.sound.streams()) v.cache->wanted.store(v.order.blockPlaceAt(v.place > Resampler::kBefore ? v.place - Resampler::kBefore : 0), MemoryOrder::Release);
    if (const Sound::Data& data = *v.sound.data(); data.encoding == Sound::Data::Encoding::Live) data.liveRead.store(v.place > Resampler::kBefore ? v.place - Resampler::kBefore : 0, MemoryOrder::Release);
    const u64 frame = v.order.loop ? v.order.frameAt(v.place) : min(v.place, v.order.frames);
    v.seconds.store(static_cast<f64>(frame) / v.sound.info().sampleRate, MemoryOrder::Relaxed);
    return v.order.loop || v.place < v.order.frames + Resampler::kBefore;
}

void Mixer::finish(Voice& v) {
    v.active = false;
    for (u32 i = 0; i < voices.size(); ++i) {
        if (voices[i].get() == &v) finished.push(i);
    }
}

// A model of the head as a ball (Brown and Duda, 1998): sound reaches the far ear later and duller.
void Mixer::mixBinaural(Voice& v, const f32* samples, f32 gain, f32* const* out) {
    constexpr f32 kRadius = 0.0875f, kCorner = 2.0f * kSpeedOfSound / kRadius;
    const f32 rate = static_cast<f32>(sampleRate), k = 2.0f * rate;
    f32 line[Voice::kHistory + kMixFrames];
    copyMemory(line, v.history, sizeof(v.history));
    copyMemory(line + Voice::kHistory, samples, kMixFrames * sizeof(f32));
    const f32 side = clamp(v.local.x * (1.0f - v.spread), -1.0f, 1.0f);
    for (u32 e = 0; e < 2; ++e) {
        const f32 cosine = e == 0 ? -side : side, angle = acos(cosine);
        const f32 way = kRadius / kSpeedOfSound * (angle < kHalfPi ? 1.0f - cosine : 1.0f + angle - kHalfPi);
        const f32 high = 1.05f + 0.95f * cos(angle * (180.0f / 150.0f)); // of high tones against low ones
        Voice::Ear target;
        target.delay = min(way * rate, static_cast<f32>(Voice::kHistory - 4));
        target.gain = gain * 0.7071f;
        target.b0 = (kCorner + high * k) / (kCorner + k);
        target.b1 = (kCorner - high * k) / (kCorner + k);
        target.a1 = (kCorner - k) / (kCorner + k);
        Voice::Ear now = v.ears[e];
        if (!v.binaural) {
            now.delay = target.delay;
            now.b0 = target.b0, now.b1 = target.b1, now.a1 = target.a1;
            now.gain = v.fresh && v.place == 0 ? target.gain : 0.0f;
        }
        const f32 delayStep = (target.delay - now.delay) * kBlockPart, gainStep = (target.gain - now.gain) * kBlockPart;
        const f32 b0Step = (target.b0 - now.b0) * kBlockPart, b1Step = (target.b1 - now.b1) * kBlockPart;
        for (u32 i = 0; i < kMixFrames; ++i) {
            now.delay += delayStep;
            now.gain += gainStep;
            now.b0 += b0Step;
            now.b1 += b1Step;
            const f32 at = static_cast<f32>(Voice::kHistory + i) - now.delay;
            const u32 whole = static_cast<u32>(at);
            const f32 part = at - static_cast<f32>(whole), x = whole + 1 < Voice::kHistory + kMixFrames ? line[whole] + (line[whole + 1] - line[whole]) * part : line[whole];
            const f32 y = now.b0 * x + now.b1 * now.in - now.a1 * now.out;
            now.in = x;
            now.out = y;
            out[e][i] += y * now.gain;
        }
        target.in = now.in;
        target.out = now.out;
        v.ears[e] = target;
    }
    copyMemory(v.history, line + kMixFrames, sizeof(v.history));
    v.binaural = true;
}

// With the measured responses of both ears.
void Mixer::mixMeasured(Voice& v, const f32* samples, f32 gain, f32* const* out) {
    constexpr u32 kTaps = HeadData::kTaps, kAzimuths = HeadData::kAzimuths, kElevations = HeadData::kElevations;
    f32 line[Voice::kHistory + kMixFrames + 2];
    copyMemory(line, v.history, sizeof(v.history));
    copyMemory(line + Voice::kHistory, samples, kMixFrames * sizeof(f32));
    line[Voice::kHistory + kMixFrames] = line[Voice::kHistory + kMixFrames + 1] = samples[kMixFrames - 1];
    // Between the four nearest directions. What surrounds the listener comes from the front
    const Vec3 from{v.local.x * (1.0f - v.spread), v.local.y * (1.0f - v.spread), lerp(v.local.z, -1.0f, v.spread)};
    const f32 level = sqrt(from.x * from.x + from.z * from.z);
    const f32 azimuth = modulo(atan2(from.x, -from.z) / kTwoPi, 1.0f) * static_cast<f32>(kAzimuths);
    const f32 elevation = (atan2(from.y, level) / kPi + 0.5f) * static_cast<f32>(kElevations - 1);
    const u32 a0 = static_cast<u32>(azimuth) % kAzimuths, a1 = (a0 + 1) % kAzimuths, e0 = min(static_cast<u32>(max(elevation, 0.0f)), kElevations - 2);
    const f32 at = azimuth - floor(azimuth), et = clamp(elevation - static_cast<f32>(e0), 0.0f, 1.0f);
    const u32 corners[4] = {e0 * kAzimuths + a0, e0 * kAzimuths + a1, (e0 + 1) * kAzimuths + a0, (e0 + 1) * kAzimuths + a1};
    const f32 weights[4] = {(1.0f - at) * (1.0f - et), at * (1.0f - et), (1.0f - at) * et, at * et};
    for (u32 e = 0; e < 2; ++e) {
        f32 taps[kTaps] = {}, delay = 0.0f;
        for (u32 c = 0; c < 4; ++c) {
            const u32 index = corners[c] * 2 + e;
            const f32* response = m_head->taps.data() + static_cast<usize>(index) * kTaps;
            for (u32 t = 0; t < kTaps; ++t) taps[kTaps - 1 - t] += weights[c] * response[t];
            delay += weights[c] * m_head->delays[index];
        }
        for (f32& t : taps) t *= gain;
        Voice::Ear& ear = v.ears[e];
        delay = min(delay, static_cast<f32>(Voice::kHistory - 4));
        if (!v.measured) {
            ear.delay = delay;
            zeroMemory(v.headTail[e], sizeof(v.headTail[e]));
            if (v.fresh && v.place == 0) copyMemory(v.headTaps[e], taps, sizeof(taps));
            else zeroMemory(v.headTaps[e], sizeof(taps));
        }
        // What reaches the ear, by cubics between the samples
        f32 heard[kTaps + kMixFrames];
        copyMemory(heard, v.headTail[e], sizeof(v.headTail[e]));
        const f32 step = (delay - ear.delay) * kBlockPart;
        for (u32 i = 0; i < kMixFrames; ++i) {
            ear.delay += step;
            const f32 place = static_cast<f32>(Voice::kHistory + i) - ear.delay;
            const u32 whole = static_cast<u32>(place);
            const f32 t = place - static_cast<f32>(whole), *s = line + whole - 1;
            heard[kTaps + i] = t == 0.0f ? s[1] : s[1] + 0.5f * t * (s[2] - s[0] + t * (2.0f * s[0] - 5.0f * s[1] + 4.0f * s[2] - s[3] + t * (3.0f * (s[1] - s[2]) + s[3] - s[0])));
        }
        ear.delay = delay;
        // From the last block's response to this one's
        const f32* before = v.headTaps[e];
        for (u32 i = 0; i < kMixFrames; ++i) {
            const f32* s = heard + i + 1;
            simd::f32x4 old = simd::f32x4::zero(), now = simd::f32x4::zero();
            for (u32 t = 0; t < kTaps; t += 4) {
                const simd::f32x4 x = simd::f32x4::loadUnaligned(s + t);
                old = simd::madd(x, simd::f32x4::loadUnaligned(before + t), old);
                now = simd::madd(x, simd::f32x4::loadUnaligned(taps + t), now);
            }
            const f32 a = simd::sum(old), b = simd::sum(now);
            out[e][i] += a + (b - a) * static_cast<f32>(i + 1) * kBlockPart;
        }
        copyMemory(v.headTaps[e], taps, sizeof(taps));
        copyMemory(v.headTail[e], heard + kMixFrames, sizeof(v.headTail[e]));
    }
    copyMemory(v.history, line + kMixFrames, sizeof(v.history));
    v.measured = true;
}

void Mixer::mixVoice(Voice& v, bool audible) {
    const VoiceDesc& d = v.desc;
    const SoundInfo& info = v.sound.info();
    Bus& bus = buses[d.bus];
    const bool paused = d.paused || bus.pausedNow;
    const f32 ratio = clamp(d.pitch * v.speed * static_cast<f32>(info.sampleRate) / static_cast<f32>(sampleRate), 0.001f, static_cast<f32>(kMaxRatio));
    if (v.fresh) v.ratio = ratio;
    const f32 gain = audible && !paused ? v.gain : 0.0f;
    const u64 now = time.load(MemoryOrder::Relaxed);
    const u32 offset = v.fresh && d.startTime > now ? static_cast<u32>(d.startTime - now) : 0; // within this block
    const u32 frames = kMixFrames - offset;
    const f64 from = static_cast<f64>(v.ratio), step = (static_cast<f64>(ratio) - from) / static_cast<f64>(frames);
    const f64 way = from * frames + step * 0.5 * static_cast<f64>(frames) * static_cast<f64>(frames - 1);

    if (gain == 0.0f && !v.sounding) {
        // Goes on without being heard
        v.binaural = v.measured = false;
        v.ratio = ratio;
        if (v.stopping && v.fade <= 0.0f) return finish(v);
        if (paused) return;
        v.fresh = false;
        if (!advance(v, way)) finish(v);
        return;
    }

    // Samples at the mixer's rate
    alignas(16) f32 mixed[2][kMixFrames];
    const u32 sourceChannels = info.channels;
    f32* const source[2] = {m_source[0], m_source[1]};
    fetch(v, static_cast<i64>(v.place) - Resampler::kBefore, static_cast<u32>(v.part + way) + Resampler::kTaps + 2, source);
    const bool straight = ratio == 1.0f && v.ratio == 1.0f && v.part == 0.0;
    const f32* filter = m_resampler.filterFor(max(ratio, v.ratio));
    for (u32 c = 0; c < sourceChannels; ++c) {
        f32* to = mixed[c];
        for (u32 i = 0; i < offset; ++i) to[i] = 0.0f;
        if (straight) {
            copyMemory(to + offset, source[c] + Resampler::kBefore, frames * sizeof(f32));
            continue;
        }
        f64 at = v.part, speed = from;
        for (u32 i = 0; i < frames; ++i) {
            const u32 whole = static_cast<u32>(at);
            const f32 phase = static_cast<f32>(at - whole) * static_cast<f32>(Resampler::kPhases);
            const u32 row = static_cast<u32>(phase);
            const simd::f32x4 blend = simd::f32x4::splat(phase - static_cast<f32>(row));
            const f32 *k = filter + row * Resampler::kTaps, *s = source[c] + whole;
            simd::f32x4 sum = simd::f32x4::zero();
            for (u32 t = 0; t < Resampler::kTaps; t += 4) {
                const simd::f32x4 a = simd::f32x4::loadUnaligned(k + t), b = simd::f32x4::loadUnaligned(k + Resampler::kTaps + t);
                sum = simd::madd(simd::madd(b - a, blend, a), simd::f32x4::loadUnaligned(s + t), sum);
            }
            to[offset + i] = simd::sum(sum);
            at += speed;
            speed += step;
        }
    }
    v.ratio = ratio;

    if (d.spatial && sourceChannels == 2) {
        for (u32 i = 0; i < kMixFrames; ++i) mixed[0][i] = (mixed[0][i] + mixed[1][i]) * 0.5f;
    }
    // Walls, air and one's own ears take away high tones
    f32 cutoff = 20000.0f * exp(-3.2f * v.occlusion);
    if (d.spatial) {
        cutoff /= 1.0f + 0.01f * max(v.distance - d.minDistance, 0.0f);
        if (channels == 2 && !(m_headphones && m_head)) cutoff *= 1.0f - 0.45f * max(v.local.z, 0.0f) * (1.0f - v.spread); // behind
    }
    if (cutoff < 17000.0f || v.muffled) {
        v.muffle = designFilter({.type = FilterType::LowPass, .frequency = cutoff, .q = 0.6f}, static_cast<f32>(sampleRate));
        const u32 count = d.spatial ? 1 : sourceChannels;
        for (u32 c = 0; c < count; ++c) {
            for (f32& s : mixed[c]) s = v.muffleState[c].run(v.muffle, s);
        }
        v.muffled = true;
    }

    // Sounds begin at full strength; all other changes are ramps.
    const bool begins = v.fresh && v.place == 0 && v.part == 0.0 && v.fade >= 1.0f;
    f32 gains[2][kMaxChannels] = {};
    bus.heard = true;
    if (d.spatial) pan(v.local, v.spread, gains[0]);
    if (d.spatial && m_headphones && channels == 2) {
        if (m_head) {
            v.binaural = false;
            mixMeasured(v, mixed[0], gain, bus.channels);
        } else {
            v.measured = false;
            mixBinaural(v, mixed[0], gain, bus.channels);
        }
        for (u32 c = 0; c < channels; ++c) gains[0][c] *= gain;
    } else {
        v.binaural = v.measured = false;
        const f32 p = clamp(d.pan, -1.0f, 1.0f);
        if (!d.spatial && sourceChannels == 1) {
            gains[0][0] = cos((p + 1.0f) * 0.25f * kPi);
            gains[0][1] = sin((p + 1.0f) * 0.25f * kPi);
        } else if (!d.spatial) {
            gains[0][0] = min(1.0f - p, 1.0f);
            gains[1][1] = min(1.0f + p, 1.0f);
        }
        for (u32 s = 0; s < 2; ++s) {
            for (u32 c = 0; c < channels; ++c) {
                gains[s][c] *= gain;
                if (gains[s][c] != 0.0f || v.gains[s][c] != 0.0f) addRamped(bus.channels[c], mixed[s], begins ? gains[s][c] : v.gains[s][c], gains[s][c]);
            }
        }
    }
    if (d.sendBus != kNoBus) {
        buses[d.sendBus].heard = true;
        for (u32 c = 0; c < channels; ++c) {
            const f32 target = max(gains[0][c], gains[1][c]) * d.send;
            const u32 s = !d.spatial && sourceChannels == 2 ? min(c, 1u) : 0;
            addRamped(buses[d.sendBus].channels[c], mixed[s], begins ? target : v.sendGains[c], target);
            v.sendGains[c] = target;
        }
    }
    copyMemory(v.gains, gains, sizeof(gains));
    v.sounding = gain != 0.0f;
    v.fresh = false;
    const bool more = advance(v, way);
    if (!more || (v.stopping && v.fade <= 0.0f)) finish(v);
}

// --- Buses -------------------------------------------------------------------------------------------------------

void Mixer::processBus(Bus& bus) {
    const f32 blockSeconds = static_cast<f32>(kMixFrames) / static_cast<f32>(sampleRate);
    f32 peak = 0.0f;
    if (bus.heard) {
        for (u32 c = 0; c < channels; ++c) peak = max(peak, peakOf(bus.channels[c]));
    }
    for (EffectUnit* effect : bus.effects) {
        if (!effect) break;
        if (peak > 1e-5f) effect->silence = 0.0f;
        if (effect->silence > effect->tail()) continue;
        effect->process(bus.channels, channels);
        bus.heard = true;
        peak = 0.0f;
        for (u32 c = 0; c < channels; ++c) peak = max(peak, peakOf(bus.channels[c]));
        effect->silence = peak > 1e-5f ? 0.0f : effect->silence + blockSeconds;
    }
    bus.level = peak;
    bus.gain = approach(bus.gain, bus.gainTarget, bus.gainStep);
    if (bus.duckedBy != kNoBus) {
        const f32 wanted = buses[bus.duckedBy].level > bus.duckThreshold ? bus.duckDepth : 1.0f;
        bus.duckGain += (wanted - bus.duckGain) * (wanted < bus.duckGain ? bus.duckAttack : bus.duckRelease);
    } else {
        bus.duckGain += (1.0f - bus.duckGain) * 0.1f;
    }
    const f32 before = bus.applied;
    bus.applied = bus.gain * bus.duckGain;
    if (bus.heard && !(before == 1.0f && bus.applied == 1.0f)) {
        const f32 step = (bus.applied - before) * kBlockPart;
        for (u32 c = 0; c < channels; ++c) {
            f32 gain = before;
            for (u32 i = 0; i < kMixFrames; ++i) bus.channels[c][i] *= gain += step;
        }
    }
    const f32 heard = peak * max(before, bus.applied), last = bus.peak.load(MemoryOrder::Relaxed);
    bus.peak.store(max(heard, last * 0.97f), MemoryOrder::Relaxed);
}

void Mixer::mixBlock() {
    NT_PROFILE_ZONE("Audio mixer");
    [[maybe_unused]] const FlushTinyNumbers flush;
    Command command;
    while (commands.pop(command)) execute(command);

    // Parents come before their children
    for (Bus& bus : buses) {
        if (!bus.used) continue;
        const Bus* parent = &bus == buses ? nullptr : &buses[bus.parent];
        bus.pausedNow = bus.paused || (parent && parent->pausedNow);
        bus.gainNow = max(bus.applied, bus.gainTarget) * (parent ? parent->gainNow : 1.0f);
        bus.heard = false;
        for (u32 c = 0; c < channels; ++c) zeroMemory(bus.channels[c], kMixFrames * sizeof(f32));
    }

    // Who will be heard?
    const u64 now = time.load(MemoryOrder::Relaxed);
    m_candidates.clear();
    u32 playing = 0;
    for (u32 i = 0; i < voices.size(); ++i) {
        Voice& v = *voices[i];
        if (!v.active) continue;
        ++playing;
        if (v.fresh && v.desc.startTime >= now + kMixFrames) { // later, or never
            if (v.stopping) finish(v);
            continue;
        }
        prepareVoice(v);
        const f32 loudness = v.gain * buses[v.desc.bus].gainNow;
        const bool silent = v.desc.paused || buses[v.desc.bus].pausedNow || loudness < kInaudible;
        m_candidates.push({i, silent ? -0x7FFFFFFF : v.desc.priority, loudness});
    }
    if (m_candidates.size() > maxAudible) {
        sort(m_candidates.span(), [](const Candidate& a, const Candidate& b) { return a.priority != b.priority ? a.priority > b.priority : a.loudness > b.loudness; });
    }
    u32 audible = 0;
    for (u32 i = 0; i < m_candidates.size(); ++i) {
        const bool heard = i < maxAudible && m_candidates[i].priority != -0x7FFFFFFF;
        audible += heard;
        voices[m_candidates[i].voice]->loudness.store(heard ? m_candidates[i].loudness : 0.0f, MemoryOrder::Relaxed);
        mixVoice(*voices[m_candidates[i].voice], heard);
    }
    playingCount.store(playing, MemoryOrder::Relaxed);
    audibleCount.store(audible, MemoryOrder::Relaxed);

    for (u32 b = kMaxBuses; b-- > 0;) {
        Bus& bus = buses[b];
        if (!bus.used) continue;
        processBus(bus);
        if (b == kMasterBus || !bus.heard) continue;
        Bus& parent = buses[bus.parent];
        parent.heard = true;
        for (u32 c = 0; c < channels; ++c) addRamped(parent.channels[c], bus.channels[c], 1.0f, 1.0f);
    }
    const Bus& master = buses[kMasterBus];
    for (u32 c = 0; c < channels; ++c) {
        for (u32 i = 0; i < kMixFrames; ++i) m_block[i * channels + c] = master.channels[c][i];
    }
    time.store(now + kMixFrames, MemoryOrder::Release);
}

void Mixer::render(f32* out, u32 frames) {
    const Instant start = Instant::now();
    u32 done = 0;
    while (done < frames) {
        if (m_left == 0) {
            mixBlock();
            m_left = kMixFrames;
        }
        const u32 count = min(m_left, frames - done);
        if (out) copyMemory(out + done * channels, m_block + (kMixFrames - m_left) * channels, count * channels * sizeof(f32));
        done += count;
        m_left -= count;
    }
    const f32 part = static_cast<f32>(start.elapsed().seconds() * sampleRate / max(frames, 1u));
    load.store(lerp(load.load(MemoryOrder::Relaxed), part, 0.05f), MemoryOrder::Relaxed);
}

} // namespace nt::audio
