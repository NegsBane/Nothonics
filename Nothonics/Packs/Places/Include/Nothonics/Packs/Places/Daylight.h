#pragma once

#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Render/Scene.h>

// The light of a day under the open sky, from its hour: sun and moon, the color of the haze, how bright windows are, and
// how a camera has to see it. It changes without a jump all day and all night: the sun goes down behind the horizon while
// its light runs out, and only then does the moon begin to shine, from elsewhere, so that no shadow ever turns around.
//
//   DayClock clock;  clock.jump(17.0f);                 // a new place
//   clock.set(19.5f);                                   // later: it glides there
//   each frame: if (clock.update(dt)) { const Daylight light = daylightAt(clock.hour(), dull); ... }
namespace nt::packs::places {

struct Daylight {
    // What lights the ground and throws shadows: the sun, or the moon. For an entity with a runtime::SunLight
    Quat rotation{};
    render::SunDesc sun;
    // What lights the sky meanwhile: Scene::skyLights
    render::SkyLights sky;
    f32 high = 1.0f;    // how high the sun stands: 1 at noon, 0 at the horizon, -1 at midnight
    f32 night = 0.0f;   // 0 by day, 1 at night, and between them at dusk and dawn
    f32 glow = 1.0f;    // of the air, as a part of noon
    LinearColor haze{}; // for FogDesc::color, nits: warm while the sun is low
    f32 warm = 0.0f;    // 0 to 1: how much of that
    f32 panes = 1.0f;   // of the daylight in windows, seen from within
    f32 lamps = 0.0f;   // of the light in windows, seen from without
    // For the camera: with auto exposure, the compensation that lets a night look like one, and what the open ground
    // measures under this light, about (EV100)
    f32 compensation = 0.5f, ev = 0.0f;
};
// hour: 0 to 24. dull: 0 without clouds, 1 under clouds that hide the sun, 2 under those of a storm, where noon is a dusk
Daylight daylightAt(f32 hour, f32 dull = 0.0f);

// The hour, which glides to where a game sets it: always forward, over midnight too, and as fast as the game's own clock
// goes, without a start or a stop that one would see. An hour that is a little earlier than its own only holds it.
class DayClock {
public:
    void jump(f32 hour);    // at once: another place, or a night that nobody saw
    void set(f32 hour) { m_to = hour; }
    bool update(f32 dt);    // whether it has changed
    f32 hour() const { return m_now; }
    f32 pace() const { return m_pace; } // hours in a second
    f32 lag = 1.6f;         // s: about so far it is behind a clock that goes on
    f32 most = 3.0f;        // hours in a second: no faster, also when a whole night is said at once
    static constexpr f32 kBack = 3.0f; // hours: an earlier hour within so many is no new day, but a clock that is behind

private:
    f32 m_now = 12.0f, m_to = 12.0f, m_pace = 0.0f;
};

} // namespace nt::packs::places
