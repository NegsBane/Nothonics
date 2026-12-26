#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/AdaptiveScale.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::render;

// Computers whose frames take a fixed time, and one for the pixels, and screens that make both longer
NT_TEST(AdaptiveScale, FindsWhatAComputerCanDo) {
    const struct {
        f32 fixed, pixels, beat; // milliseconds; beat 0: no vertical sync
        f32 low, high;           // the scale that is right
    } kComputers[] = {
        {3.0f, 5.0f, 16.667f, 1.0f, 1.0f},   // fast
        {3.0f, 26.0f, 0.0f, 0.7f, 0.85f},    // slow, for this many pixels
        {3.0f, 26.0f, 16.667f, 0.6f, 0.75f}, // the same, but its screen has only 60 or 30 frames
        {40.0f, 2.0f, 0.0f, 1.0f, 1.0f},     // pixels are not the reason
        {5.0f, 90.0f, 0.0f, 0.5f, 0.5f},     // much too slow
    };
    for (const auto& c : kComputers) {
        AdaptiveScale scale;
        u32 changes = 0;
        f32 seconds = 0.0f, last = 1.0f;
        while (seconds < 300.0f) {
            f32 time = c.fixed + c.pixels * scale.scale() * scale.scale();
            if (c.beat > 0.0f) time = ceil(time / c.beat) * c.beat;
            const f32 now = scale.update(time * 0.001f);
            changes += seconds > 100.0f && now != last, last = now, seconds += time * 0.001f;
        }
        NT_EXPECT(last >= c.low - 0.001f && last <= c.high + 0.001f);
        NT_EXPECT(changes <= 8); // it does not go up and down all the time
        const f32 before = scale.scale();
        for (u32 i = 0; i < 200; ++i) scale.update(0.1f, false), scale.update(2.0f); // loading, and pauses
        NT_EXPECT_EQ(scale.scale(), before);
    }
}
