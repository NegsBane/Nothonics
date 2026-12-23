#include <Nothonics/Core/Assert.h>
#include <Nothonics/Gameplay/FixedTimestep.h>

namespace nt::gameplay {

FixedTimestep::FixedTimestep(f64 stepSeconds, u32 maxStepsPerFrame) : m_step(stepSeconds), m_maxSteps(maxStepsPerFrame) {
    NT_ASSERT(stepSeconds > 0.0, "Step must be positive");
    NT_ASSERT(maxStepsPerFrame > 0, "maxStepsPerFrame must be positive");
}

u32 FixedTimestep::advance(f64 frameSeconds, u32 maxSteps) {
    maxSteps = maxSteps < 1 ? 1 : maxSteps > m_maxSteps ? m_maxSteps : maxSteps;
    if (frameSeconds > 0.0) {
        m_accumulator += frameSeconds;
    }
    u32 steps = 0;
    while (m_accumulator >= m_step && steps < maxSteps) {
        m_accumulator -= m_step;
        ++steps;
    }
    m_dropped = m_accumulator >= m_step;
    if (m_dropped) {
        m_accumulator = 0.0; // drop the backlog after a stall
    }
    return steps;
}

} // namespace nt::gameplay
