#pragma once

#include <Nothonics/Core/Types.h>

namespace nt::platform {

// Monotonic high-resolution clock.
u64 ticks();
u64 ticksPerSecond();
f64 ticksToSeconds(u64 ticks);
f64 secondsNow();

void sleepSeconds(f64 seconds);

} // namespace nt::platform
