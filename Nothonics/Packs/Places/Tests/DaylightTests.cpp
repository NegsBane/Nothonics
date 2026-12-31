// The light of a day has no jumps, and its clock only goes forward. Without a GPU.

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Places/Daylight.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::places;

// Noon, afternoon and midnight look as they are known
NT_TEST(Daylight, DaysAreBrightAndNightsAreDark) {
    const Daylight noon = daylightAt(12.0f), night = daylightAt(0.0f), clouds = daylightAt(12.0f, 1.0f);
    NT_EXPECT_NEAR(noon.sun.illuminance, 90000.0f, 1.0f);
    NT_EXPECT(noon.night == 0.0f && noon.sun.direction.y > 0.9f && noon.sun.color.r > noon.sun.color.b);
    NT_EXPECT_NEAR(night.sun.illuminance, 900.0f, 1.0f);
    NT_EXPECT(night.night == 1.0f && night.sun.direction.y > 0.4f && night.sun.color.b > night.sun.color.r);
    NT_EXPECT(clouds.sun.illuminance < 0.4f * noon.sun.illuminance && clouds.compensation <= noon.compensation); // no brighter to the eye than a day in the sun
    // The camera must not make up for a storm: it is darker than rain, and still no night
    const Daylight storm = daylightAt(12.0f, 2.0f);
    NT_EXPECT(storm.sun.illuminance < 0.4f * clouds.sun.illuminance && storm.glow < 0.7f * clouds.glow && storm.compensation < clouds.compensation - 0.5f);
    NT_EXPECT(storm.compensation > night.compensation + 0.5f && storm.lamps > noon.lamps);
    NT_EXPECT(noon.panes > 100.0f * night.panes && night.lamps > noon.lamps && noon.ev > night.ev + 5.0f);
    NT_EXPECT(daylightAt(24.0f).sun.illuminance == night.sun.illuminance);
    // While the sky glows in the evening the sun is at the horizon, and warm
    NT_EXPECT(daylightAt(17.8f).sky.lights[0].direction.y < 0.1f && daylightAt(17.8f).warm > 0.9f);
}

// In no minute of the day anything jumps: neither the light on the ground, whose direction counts as much as there is of it,
// nor the haze, the windows, or what the camera does. Shadows turn only while next to nothing throws them
NT_TEST(Daylight, NothingJumpsAllDayAndAllNight) {
    for (u32 dull = 0; dull < 3; ++dull) {
        constexpr f32 kStep = 1.0f / 60.0f; // a minute
        Daylight before = daylightAt(-kStep, static_cast<f32>(dull));
        for (u32 i = 0; i < 24 * 60; ++i) {
            const f32 hour = static_cast<f32>(i) * kStep;
            const Daylight now = daylightAt(hour, static_cast<f32>(dull));
            const bool even = length(now.sun.direction * now.sun.illuminance - before.sun.direction * before.sun.illuminance) < 2000.0f; // of up to 90000
            const bool sky = length(now.sky.lights[0].direction - before.sky.lights[0].direction) < 0.01f && (now.sky.lights[1].illuminance <= 0.0f || length(now.sky.lights[1].direction - before.sky.lights[1].direction) < 0.01f);
            const bool rest = abs(log2(now.glow / before.glow)) < 0.16f && abs(log2(now.panes / before.panes)) < 0.25f && abs(now.compensation - before.compensation) < 0.06f && abs(now.ev - before.ev) < 0.2f && abs(now.lamps - before.lamps) < 0.03f;
            if (!NT_EXPECT(even && sky && rest)) NT_LOG_ERROR("PlacesTests", "at %.2f: %d %d %d", static_cast<f64>(hour), even, sky, rest);
            if (length(now.sun.direction - before.sun.direction) > 0.05f) NT_EXPECT(now.sun.illuminance < 60.0f && before.sun.illuminance < 1500.0f);
            before = now;
        }
    }
}

// It goes to the hour that it is set to, over midnight too, and never back
NT_TEST(Daylight, TheClockOnlyGoesForward) {
    constexpr f32 kFrame = 1.0f / 60.0f;
    DayClock clock;
    clock.jump(23.0f);
    clock.set(1.0f);
    f32 gone = 0.0f, last = clock.hour(), most = 0.0f, pace = 0.0f;
    const auto run = [&](f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds / kFrame); ++i) {
            clock.update(kFrame);
            const f32 step = clock.hour() - last, forward = step < -12.0f ? step + 24.0f : step;
            NT_EXPECT(forward >= -1e-5f);
            NT_EXPECT(abs(forward / kFrame - pace) < 0.12f + 0.02f * pace); // no start and no stop that one would see
            pace = forward / kFrame, most = max(most, forward), gone += forward, last = clock.hour();
        }
    };
    run(6.0f);
    NT_EXPECT_NEAR(gone, 2.0f, 0.02f);
    NT_EXPECT_NEAR(clock.hour(), 1.0f, 0.02f);
    // A clock that is a little behind holds it, and takes it along when it has caught up
    clock.set(0.5f), run(3.0f);
    NT_EXPECT_NEAR(clock.hour(), 1.0f, 0.02f);
    clock.set(1.25f), run(6.0f);
    NT_EXPECT_NEAR(clock.hour(), 1.25f, 0.02f);
    // A morning that is earlier in the day is the next one; and another place has its hour at once
    clock.jump(20.0f), last = 20.0f, gone = pace = 0.0f;
    clock.set(7.0f), run(9.0f);
    NT_EXPECT_NEAR(gone, 11.0f, 0.05f);
    clock.jump(3.0f);
    NT_EXPECT(clock.hour() == 3.0f && !clock.update(kFrame));
}

// A party that gallops through the night: the app says a new hour for each tile, two and a half on, and the sky keeps up evenly
NT_TEST(Daylight, TheSkyKeepsUpWithAGallop) {
    constexpr f32 kFrame = 1.0f / 60.0f;
    DayClock clock;
    clock.jump(18.0f);
    f32 told = 18.0f, slowest = 1e9f, fastest = 0.0f, behind = 0.0f;
    for (u32 i = 0; i < 60 * 12; ++i) {
        if (i % 100 == 0) told += 2.5f, clock.set(told - 24.0f * floor(told / 24.0f)); // 16 m in 1.7 s
        clock.update(kFrame);
        if (i < 200) continue;
        slowest = min(slowest, clock.pace()), fastest = max(fastest, clock.pace());
        f32 left = told - clock.hour();
        left -= 24.0f * floor(left / 24.0f), behind = max(behind, left);
    }
    NT_EXPECT(slowest > 0.8f && fastest < 2.2f);
    NT_EXPECT(behind < 5.0f);
}
