#include <Nothonics/Packs/Places/Daylight.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::places {

namespace {
constexpr f32 kMoon = 900.0f;     // lux: far more than a real one. One has to see where one goes
constexpr f32 kMoonHigh = 0.6f;   // radians
constexpr f32 kLowest = 0.14f;    // radians: a sun that is lower throws no longer shadows
constexpr f32 kStarts = 4.0f;     // hours in a second, each second: a clock that is far behind gets going softly
constexpr f32 kTurned = 0.6f;     // of the whole sky, so that no shadow lies along the streets
LinearColor mix(LinearColor a, LinearColor b, f32 t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), 1}; }
// Between two brightnesses as an eye has them: half way is as many stops from the one as from the other
f32 between(f32 a, f32 b, f32 t) { return a * pow(b / a, t); }
Quat toward(f32 yaw, f32 high) { return Quat::fromAxisAngle({0, 1, 0}, yaw) * Quat::fromAxisAngle({1, 0, 0}, -high); }
Vec3 from(Quat rotation) { return rotation.rotate({0, 0, 1}); }
} // namespace

Daylight daylightAt(f32 hour, f32 dull) {
    Daylight d;
    const f32 storm = saturate(dull - 1.0f);
    hour = hour - 24.0f * floor(hour / 24.0f), dull = saturate(dull);
    d.high = sin((hour - 6.0f) / 12.0f * kPi);
    d.night = smoothstep(0.12f, -0.22f, d.high);
    d.warm = 1.0f - saturate(d.high * 1.6f);
    const f32 up = saturate(d.high), clouds = lerp(1.0f, 0.35f, dull) * lerp(1.0f, 0.3f, storm);
    // What comes through them comes from everywhere: a street in the rain is no brighter than the wall beside it, and next to
    // no shadow lies on it. (With a third of the sun left, an eye used to the wall saw the street burn out to white)
    const f32 through = lerp(1.0f, 0.3f, dull);
    const f32 yaw = (hour - 12.0f) / 12.0f * kPi + kTurned, angle = asin(clamp(d.high, -1.0f, 0.96f));
    // The moon wanders much slower: nights that pass in a few seconds would swing every shadow around
    const f32 late = hour < 12.0f ? hour : hour - 24.0f, moonYaw = kTurned + kPi + late / 12.0f * kPi * 0.2f;
    const Quat moon = toward(moonYaw, kMoonHigh);
    const LinearColor pale = colorFromHex(0x9DB4E8), gold = mix(colorFromHex(0xFFF0DC), colorFromHex(0xFFB27A), d.warm);
    // The sun is gone from the ground when it reaches the horizon, and the moon comes after that
    const f32 day = lerp(30000.0f, 90000.0f, up) * clouds, sunShines = smoothstep(0.0f, 0.13f, d.high), moonShines = smoothstep(-0.03f, -0.2f, d.high);
    if (d.high > -0.015f) d.rotation = toward(yaw, max(angle, kLowest)), d.sun.color = gold, d.sun.illuminance = day * through * sunShines;
    else d.rotation = moon, d.sun.color = pale, d.sun.illuminance = kMoon * clouds * moonShines;
    d.sun.direction = from(d.rotation);
    d.sky.own = true;
    d.sky.lights[0].direction = from(toward(yaw, angle)), d.sky.lights[0].color = gold;
    d.sky.lights[0].illuminance = day * smoothstep(-0.36f, -0.2f, d.high); // far below the horizon it has nothing left to light
    d.sky.lights[1].direction = from(moon), d.sky.lights[1].color = pale, d.sky.lights[1].illuminance = kMoon * clouds * smoothstep(0.1f, -0.12f, d.high);
    // The air is dark sooner than the picture as a whole: haze that outshines the ground would look like thick fog
    d.glow = between(lerp(0.45f, 1.0f, up) * lerp(1.0f, 0.6f, dull) * lerp(1.0f, 0.55f, storm), 0.004f, smoothstep(0.2f, -0.18f, d.high)); // (more, and mountains shine at night over dark meadows)
    const LinearColor haze = mix(mix({13000, 16000, 19500, 1}, {15500, 14500, 13500, 1}, d.warm), {9000, 13500, 23000, 1}, d.night);
    d.haze = {haze.r * d.glow, haze.g * d.glow, haze.b * d.glow, 1};
    d.panes = between(lerp(0.25f, 1.0f, up) * lerp(1.0f, 0.5f, dull) * lerp(1.0f, 0.6f, storm), 0.004f, d.night);
    d.lamps = lerp(lerp(0.2f, 0.6f, storm), 1.0f, d.night); // in a storm people light them by day
    // While it gets dark within seconds an eye is behind: the picture is made dark only when the moon is there
    d.compensation = lerp(lerp(0.5f, 0.35f, dull) - 0.55f * storm, -1.1f, smoothstep(-0.05f, -0.32f, d.high));
    d.ev = log2(between(day, kMoon * clouds, d.night) * 0.36f);
    return d;
}

void DayClock::jump(f32 hour) { m_now = m_to = hour - 24.0f * floor(hour / 24.0f), m_pace = 0.0f; }

bool DayClock::update(f32 dt) {
    if (dt <= 0.0f) return false;
    f32 left = m_to - m_now;
    left -= 24.0f * floor(left / 24.0f); // forward: 0 to 24
    if (left > 24.0f - kBack) left = 0.0f; // the game's clock is behind: it waits for it
    if (left <= 1e-4f && m_pace <= 1e-4f) return m_pace = 0.0f, false;
    // A spring that does not swing, solved exactly, so that long frames do no harm
    const f32 stiff = 2.0f / max(lag, 0.05f), fades = exp(-stiff * dt), pull = m_pace - stiff * left; // (left shrinks at the pace)
    const f32 rest = (left - pull * dt) * fades, before = m_pace;
    m_pace = max((m_pace - stiff * pull * dt) * fades, 0.0f);
    f32 step = left - rest;
    if (step >= left) step = left, m_pace = 0.0f; // never beyond, and so never back
    step = max(step, 0.0f);
    if (const f32 fastest = min(before + kStarts * dt, most); step > fastest * dt) step = fastest * dt, m_pace = fastest; // a whole night at once
    m_now += step, m_now -= 24.0f * floor(m_now / 24.0f);
    return step > 0.0f;
}

} // namespace nt::packs::places
