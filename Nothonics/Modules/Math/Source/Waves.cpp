#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Waves.h>

namespace nt {

void makeSea(Span<WaterWave> out, const SeaState& state) {
    const u32 count = static_cast<u32>(out.size());
    if (count == 0) return;
    Pcg32 random(state.seed);
    const f32 heading = lengthSquared(state.wind) > 0.0f ? atan2(state.wind.y, state.wind.x) : 0.0f;
    // From the longest down to a twelfth of it, in steps that no two share a multiple of.
    const f32 ratio = count > 1 ? pow(1.0f / 12.0f, 1.0f / static_cast<f32>(count - 1)) : 1.0f;
    f32 length = state.length, energy = 0.0f;
    for (u32 i = 0; i < count; ++i, length *= ratio) {
        WaterWave& wave = out[i];
        wave.length = max(length * (0.88f + 0.24f * random.nextFloat()), 0.01f);
        // Short waves spread more than long ones.
        const f32 aside = (random.nextFloat() + random.nextFloat() - 1.0f) * state.spread * (0.75f + 0.65f * static_cast<f32>(i) / static_cast<f32>(count)) * kPi;
        wave.direction = {cos(heading + aside), sin(heading + aside)};
        wave.height = pow(wave.length / max(state.length, 0.01f), 1.15f) * (0.75f + 0.5f * random.nextFloat());
        wave.speed = 0.0f;
        wave.steepness = saturate(state.steepness);
        wave.phase = random.nextFloat() * kTwoPi;
        energy += wave.height * wave.height * 0.5f;
    }
    // Larger waves are twice as high as the surface is off its level on average.
    const f32 scale = energy > 0.0f ? state.height / (2.0f * sqrt(energy)) : 0.0f;
    for (WaterWave& wave : out) wave.height *= scale;
}

WaveField::WaveField(Span<const WaterWave> waves, f64 seconds, f64 x, f64 z) {
    for (const WaterWave& wave : waves) {
        if (wave.height == 0.0f || wave.length <= 0.0f || count >= kMaxWaves) continue;
        Part& part = parts[count++];
        part.direction = lengthSquared(wave.direction) > 0.0f ? normalize(wave.direction) : Vec2{1, 0};
        part.number = kTwoPi / wave.length;
        part.height = wave.height;
        part.length = wave.length;
        const f64 speed = static_cast<f64>(wave.speed != 0.0f ? wave.speed : sqrt(9.80665f / part.number));
        // What grows without end is taken modulo a wave in double precision.
        const f64 far = (x * static_cast<f64>(part.direction.x) + z * static_cast<f64>(part.direction.y) - speed * seconds) / static_cast<f64>(wave.length);
        part.phase = kTwoPi * static_cast<f32>(far - floor(far)) + wave.phase;
        part.swing = wave.steepness;
    }
    // All together they must not fold over.
    for (u32 i = 0; i < count; ++i) parts[i].swing /= parts[i].number * static_cast<f32>(count);
}

Vec3 WaveField::offset(Vec2 rest) const {
    Vec3 sum{};
    for (u32 i = 0; i < count; ++i) {
        const Part& p = parts[i];
        const f32 angle = p.number * dot(p.direction, rest) + p.phase, along = p.swing * cos(angle);
        sum += Vec3{p.direction.x * along, p.height * sin(angle), p.direction.y * along};
    }
    return sum;
}

f32 WaveField::heightAt(Vec2 at) const {
    // Points move sideways: which one is above this place?
    bool swings = false;
    for (u32 i = 0; i < count; ++i) swings = swings || parts[i].swing != 0.0f;
    Vec2 rest = at;
    for (u32 i = 0; swings && i < 3; ++i) {
        const Vec3 moved = offset(rest);
        rest = at - Vec2{moved.x, moved.z};
    }
    return offset(rest).y;
}

f32 WaveField::highest() const {
    f32 sum = 0.0f;
    for (u32 i = 0; i < count; ++i) sum += abs(parts[i].height);
    return sum;
}

} // namespace nt
