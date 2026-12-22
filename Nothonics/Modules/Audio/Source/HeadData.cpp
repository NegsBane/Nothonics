#include <Nothonics/Audio/HeadData.h>

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

namespace nt::audio {

namespace {

constexpr u32 kMagic = 0x4448544E, kVersion = 1; // "NTHD"
constexpr u32 kLead = 4;                         // samples kept before the sound arrives

Vec3 directionOf(f32 azimuth, f32 elevation) {
    const f32 a = azimuth * kDegreesToRadians, e = elevation * kDegreesToRadians;
    return {sin(a) * cos(e), sin(e), -cos(a) * cos(e)};
}

// Between samples, by a windowed sinc. `cutoff`: 1 keeps everything
f32 sampleAt(const f32* samples, u32 count, f32 at, f32 cutoff) {
    constexpr i32 kReach = 16;
    const i32 whole = static_cast<i32>(floor(at));
    f32 sum = 0.0f;
    for (i32 i = whole - kReach + 1; i <= whole + kReach; ++i) {
        if (i < 0 || i >= static_cast<i32>(count)) continue;
        const f32 x = at - static_cast<f32>(i), p = kPi * x * cutoff, window = 0.5f + 0.5f * cos(kPi * x / static_cast<f32>(kReach));
        sum += samples[i] * window * (abs(p) < 1e-4f ? cutoff : cutoff * sin(p) / p);
    }
    return sum;
}

} // namespace

bool HeadData::load(Span<const u8> file, HeadData& out, String* error) {
    const auto fail = [&](const char* message) {
        if (error) *error = String(message);
        return false;
    };
    const auto word = [&](usize at) { return static_cast<u32>(file[at]) | static_cast<u32>(file[at + 1]) << 8 | static_cast<u32>(file[at + 2]) << 16 | static_cast<u32>(file[at + 3]) << 24; };
    constexpr u32 kEars = kDirections * 2;
    if (file.size() < 16 || word(0) != kMagic) return fail("not a file of head data");
    if (word(4) != kVersion) return fail("the head data is of another version: cook it again");
    const u32 rate = word(8), scale = word(12);
    if (rate < 8000 || rate > 192000 || file.size() != 16u + kEars * (kTaps + 1) * 2) return fail("the head data is damaged");
    out = HeadData();
    out.sampleRate = rate;
    out.delays.resize(kEars);
    out.taps.resize(kEars * kTaps);
    usize at = 16;
    const auto number = [&] {
        const i16 v = static_cast<i16>(file[at] | file[at + 1] << 8);
        at += 2;
        return static_cast<f32>(v);
    };
    for (f32& d : out.delays) d = abs(number()) / 128.0f;
    for (f32& t : out.taps) t = number() * static_cast<f32>(scale) / (32767.0f * 65536.0f);
    return true;
}

void HeadData::save(Array<u8>& file) const {
    file.clear();
    f32 most = 1e-6f;
    for (const f32 t : taps) most = max(most, abs(t));
    const u32 scale = static_cast<u32>(ceil(most * 65536.0f));
    const auto put = [&](u32 value, u32 bytes) {
        for (u32 i = 0; i < bytes; ++i) file.push(static_cast<u8>(value >> (8 * i)));
    };
    put(kMagic, 4), put(kVersion, 4), put(sampleRate, 4), put(scale, 4);
    for (const f32 d : delays) put(static_cast<u32>(clamp(roundEven(d * 128.0f), 0.0f, 32767.0f)), 2);
    for (const f32 t : taps) put(static_cast<u32>(static_cast<i32>(roundEven(t * 65536.0f / static_cast<f32>(scale) * 32767.0f))), 2);
}

HeadData HeadData::resampled(u32 rate) const {
    if (rate == sampleRate || !valid()) return *this;
    HeadData out;
    out.sampleRate = rate;
    const f32 step = static_cast<f32>(sampleRate) / static_cast<f32>(rate);
    out.delays.resize(delays.size());
    out.taps.resize(taps.size());
    for (u32 i = 0; i < delays.size(); ++i) out.delays[i] = delays[i] / step;
    for (u32 i = 0; i < delays.size(); ++i) {
        for (u32 t = 0; t < kTaps; ++t) {
            const f32 fade = t + 8 < kTaps ? 1.0f : static_cast<f32>(kTaps - t) / 9.0f;
            // The same place of arrival, and the same loudness with more or fewer samples
            const f32 at = static_cast<f32>(kLead) + (static_cast<f32>(t) - static_cast<f32>(kLead)) * step;
            out.taps[i * kTaps + t] = sampleAt(taps.data() + static_cast<usize>(i) * kTaps, kTaps, at, min(1.0f / step, 1.0f)) * min(step, 1.0f) * fade;
        }
    }
    return out;
}

void HeadMeasurements::add(f32 azimuth, f32 elevation, Span<const f32> left, Span<const f32> right) {
    NT_ASSERT(left.size() == right.size());
    Item item{modulo(azimuth, 360.0f), clamp(elevation, -90.0f, 90.0f), {}};
    for (const f32 s : left) item.ears[0].push(s);
    for (const f32 s : right) item.ears[1].push(s);
    m_items.push(move(item));
}

void HeadMeasurements::mirror() {
    for (u32 i = 0, count = m_items.size(); i < count; ++i) {
        const f32 azimuth = m_items[i].azimuth;
        if (azimuth < 0.01f || abs(azimuth - 180.0f) < 0.01f) continue;
        const Array<f32> left = m_items[i].ears[1], right = m_items[i].ears[0];
        add(360.0f - azimuth, m_items[i].elevation, Span<const f32>(left.data(), left.size()), Span<const f32>(right.data(), right.size()));
    }
}

bool HeadMeasurements::build(u32 rate, HeadData& out) const {
    if (m_items.size() < 4 || rate == 0) return false;
    constexpr u32 kTaps = HeadData::kTaps;
    // When the sound arrives and what follows. Aligned, neighbors can be blended without echoes.
    struct Aligned {
        Vec3 direction;
        f32 arrival[2];
        f32 taps[2][kTaps];
    };
    Array<Aligned> all;
    all.resize(m_items.size());
    for (u32 i = 0; i < m_items.size(); ++i) {
        const Item& item = m_items[i];
        all[i].direction = directionOf(item.azimuth, item.elevation);
        for (u32 e = 0; e < 2; ++e) {
            const Array<f32>& s = item.ears[e];
            f32 peak = 0.0f;
            for (const f32 v : s) peak = max(peak, abs(v));
            u32 first = 0;
            while (first < s.size() && abs(s[first]) < 0.15f * peak) ++first;
            if (first == s.size() || peak == 0.0f) return false;
            const f32 before = first > 0 ? abs(s[first - 1]) : 0.0f;
            const f32 arrival = static_cast<f32>(first) - 1.0f + (0.15f * peak - before) / max(abs(s[first]) - before, 1e-9f);
            all[i].arrival[e] = arrival;
            for (u32 t = 0; t < kTaps; ++t) {
                const f32 fade = t + 16 < kTaps ? 1.0f : 0.5f + 0.5f * cos(kPi * static_cast<f32>(t + 16 - kTaps) / 16.0f);
                all[i].taps[e][t] = fade * sampleAt(s.data(), s.size(), arrival - static_cast<f32>(kLead) + static_cast<f32>(t), 1.0f);
            }
        }
    }
    out = HeadData();
    out.sampleRate = rate;
    out.delays.resize(HeadData::kDirections * 2);
    out.taps.resize(HeadData::kDirections * 2 * kTaps);
    zeroMemory(out.taps.data(), sizeof(f32) * out.taps.size());
    f64 level = 0.0;
    for (u32 d = 0; d < HeadData::kDirections; ++d) {
        const u32 ring = d / HeadData::kAzimuths;
        const Vec3 direction = directionOf(360.0f * static_cast<f32>(d % HeadData::kAzimuths) / HeadData::kAzimuths, -90.0f + 10.0f * static_cast<f32>(ring));
        // From the three nearest
        u32 nearest[3] = {kMaxU32, kMaxU32, kMaxU32};
        f32 closeness[3] = {-2.0f, -2.0f, -2.0f};
        for (u32 i = 0; i < all.size(); ++i) {
            f32 c = dot(all[i].direction, direction);
            u32 item = i;
            for (u32 n = 0; n < 3; ++n) {
                if (c <= closeness[n]) continue;
                swap(c, closeness[n]);
                swap(item, nearest[n]);
            }
        }
        f32 weights[3], total = 0.0f;
        for (u32 n = 0; n < 3; ++n) {
            const f32 away = max(2.0f - 2.0f * closeness[n], 0.0f); // squared
            weights[n] = 1.0f / (away + 1e-5f);
            total += weights[n];
        }
        f32 arrivals[2] = {};
        for (u32 n = 0; n < 3; ++n) {
            const Aligned& a = all[nearest[n]];
            for (u32 e = 0; e < 2; ++e) {
                arrivals[e] += a.arrival[e] * weights[n] / total;
                f32* to = out.taps.data() + (static_cast<usize>(d) * 2 + e) * kTaps;
                for (u32 t = 0; t < kTaps; ++t) to[t] += a.taps[e][t] * weights[n] / total;
            }
        }
        const f32 first = min(arrivals[0], arrivals[1]);
        for (u32 e = 0; e < 2; ++e) out.delays[d * 2 + e] = arrivals[e] - first;
        if (ring != HeadData::kElevations / 2) continue;
        for (u32 t = 0; t < 2 * kTaps; ++t) level += square(static_cast<f64>(out.taps[d * 2 * kTaps + t]));
    }
    // About as loud as the other way to play on headphones
    const f32 scale = static_cast<f32>(sqrt(0.3 * 2.0 * HeadData::kAzimuths / max(level, 1e-12)));
    for (f32& t : out.taps) t *= scale;
    return true;
}

} // namespace nt::audio
