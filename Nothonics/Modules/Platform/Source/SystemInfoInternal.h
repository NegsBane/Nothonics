#pragma once

#include <Nothonics/Platform/SystemInfo.h>

namespace nt::platform {

// Per platform: fills in everything it can detect.
void detectCpu(CpuInfo& info);

#if NT_ARCH_X64
// Vendor, brand, features and cache line size from CPUID.
void detectX64(CpuInfo& info);
#endif

} // namespace nt::platform
