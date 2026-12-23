#pragma once

#include <Nothonics/Core/Types.h>

namespace nt::gameplay {

// Converts variable frame times into a whole number of fixed simulation steps.
// Simulation time then advances in exact multiples of the step, independent of frame rate;
// alpha() gives the fraction of a step left over, for interpolating rendered state.
class FixedTimestep {
public:
    explicit FixedTimestep(f64 stepSeconds, u32 maxStepsPerFrame = 16);

    // Adds a frame's elapsed time and returns how many steps to simulate now. If more than
    // maxStepsPerFrame are due (after a stall), the excess is dropped so the simulation slows
    // down rather than spiraling.
    u32 advance(f64 frameSeconds) { return advance(frameSeconds, m_maxSteps); }
    // The same with fewer steps at most, at least 1, for games that see that they have no time for more.
    u32 advance(f64 frameSeconds, u32 maxSteps);
    // Whether the last advance() has dropped time.
    bool dropped() const { return m_dropped; }

    // Leftover time as a fraction of a step, in [0, 1).
    f64 alpha() const { return m_accumulator / m_step; }

    f64 stepSeconds() const { return m_step; }
    void reset() { m_accumulator = 0.0; }

private:
    f64 m_step;
    f64 m_accumulator = 0.0;
    u32 m_maxSteps;
    bool m_dropped = false;
};

} // namespace nt::gameplay
