#include <Nothonics/Gameplay/FixedTimestep.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::gameplay;

NT_TEST(FixedTimestep, AccumulatesPartialFrames) {
    FixedTimestep timestep(0.01);
    NT_EXPECT_EQ(timestep.advance(0.004), 0u);
    NT_EXPECT_NEAR(timestep.alpha(), 0.4, 1e-9);
    NT_EXPECT_EQ(timestep.advance(0.007), 1u);
    NT_EXPECT_NEAR(timestep.alpha(), 0.1, 1e-9);
}

NT_TEST(FixedTimestep, SimulatedTimeTracksRealTime) {
    FixedTimestep timestep(1.0 / 240.0);
    u32 steps = 0;
    for (int frame = 0; frame < 600; ++frame) {
        steps += timestep.advance(1.0 / 60.0); // 10 seconds at 60 fps
    }
    NT_EXPECT_NEAR(steps * timestep.stepSeconds() + timestep.alpha() * timestep.stepSeconds(), 10.0, 1e-9);
}

NT_TEST(FixedTimestep, DropsBacklogAfterStall) {
    FixedTimestep timestep(0.01, 5);
    NT_EXPECT_EQ(timestep.advance(1.0), 5u);
    NT_EXPECT_NEAR(timestep.alpha(), 0.0, 1e-12);
}
