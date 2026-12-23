#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Waves.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

NT_TEST(Waves, OneWaveTravels) {
    const WaterWave wave{.direction = {2, 0}, .height = 0.5f, .length = 10.0f, .speed = 5.0f};
    const WaveField now({&wave, 1}, 0.0), later({&wave, 1}, 0.5), muchLater({&wave, 1}, 3600.0 * 1000.0 + 0.5), shifted({&wave, 1}, 0.0, 1002.5);
    NT_EXPECT_NEAR(now.heightAt({2.5f, 7.0f}), 0.5f, 1e-5f); // the crest
    NT_EXPECT_NEAR(later.heightAt({5.0f, -3.0f}), 0.5f, 1e-5f);
    NT_EXPECT_NEAR(muchLater.heightAt({5.0f, 0.0f}), 0.5f, 1e-4f);
    NT_EXPECT_NEAR(shifted.heightAt({0.0f, 0.0f}), 0.5f, 1e-5f);
    NT_EXPECT_NEAR(now.highest(), 0.5f, 1e-6f);
}

NT_TEST(Waves, SeaIsAsHighAsItSaysAndNeverRepeats) {
    WaterWave waves[kMaxWaves];
    const SeaState state{.height = 0.6f, .length = 20.0f};
    makeSea(waves, state);
    const WaveField sea(waves, 12.0);
    NT_EXPECT_EQ(sea.count, kMaxWaves);
    f32 squares = 0.0f, mean = 0.0f, same = 0.0f, most = 0.0f;
    const auto at = [&](u32 i) { return Vec2{static_cast<f32>(i % 100) * 3.7f, static_cast<f32>(i / 100) * 4.3f}; };
    for (u32 i = 0; i < 10000; ++i) {
        const f32 h = sea.heightAt(at(i));
        mean += h / 10000.0f;
        squares += h * h / 10000.0f;
        most = max(most, abs(h));
        same += h * sea.heightAt(at(i) + Vec2{20.0f, 0.0f}) / 10000.0f; // one wave further on
    }
    NT_EXPECT_NEAR(mean, 0.0f, 0.03f);
    NT_EXPECT_NEAR(2.0f * sqrt(squares), 0.6f, 0.08f);
    NT_EXPECT(most <= sea.highest() && most > 0.5f);
    NT_EXPECT(abs(same) < 0.75f * squares); // a single wave would be the same again
    // The surface is where its points have gone to
    for (u32 i = 0; i < 200; ++i) {
        const Vec3 moved = sea.offset(at(i * 7));
        NT_EXPECT_NEAR(sea.heightAt(at(i * 7) + Vec2{moved.x, moved.z}), moved.y, 0.02f);
    }
}

NT_TEST(Waves, RowsOfLargeWavesComeAndGo) {
    WaterWave waves[kMaxWaves];
    makeSea(waves, {.height = 0.6f, .length = 25.0f, .variation = 1.0f});
    // How far the surface is off its level, minute by minute
    f32 least = 1e9f, most = 0.0f, mean = 0.0f;
    for (u32 i = 0; i < 120; ++i) {
        const WaveField sea(waves, static_cast<f64>(i) * 5.0);
        f32 squares = 0.0f;
        for (u32 k = 0; k < 200; ++k) squares += square(sea.heightAt({static_cast<f32>(k % 20) * 9.1f, static_cast<f32>(k / 20) * 11.3f})) / 200.0f;
        const f32 height = 2.0f * sqrt(squares);
        least = min(least, height), most = max(most, height), mean += height / 120.0f;
    }
    NT_EXPECT(least < 0.42f && most > 0.9f);
    NT_EXPECT(mean > 0.5f && mean < 0.9f);
    // And smoothly: no jumps from one step to the next
    const WaveField a(waves, 100.0), b(waves, 100.0 + 1.0 / 60.0);
    for (u32 k = 0; k < 50; ++k) NT_EXPECT_NEAR(a.heightAt({static_cast<f32>(k) * 3.0f, 0}), b.heightAt({static_cast<f32>(k) * 3.0f, 0}), 0.08f);
}
