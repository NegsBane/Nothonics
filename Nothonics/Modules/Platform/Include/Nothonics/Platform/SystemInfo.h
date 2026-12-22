#pragma once

#include <Nothonics/Core/Types.h>

// Processor, memory, power and thermal information.
namespace nt::platform {

// --- CPU -------------------------------------------------------------------------------------

enum class CpuFeature : u32 {
    // x64
    Sse2,
    Sse3,
    Ssse3,
    Sse41,
    Sse42,
    Popcnt,
    Avx,
    Avx2,
    Fma,
    F16c,
    Bmi1,
    Bmi2,
    Lzcnt,
    Avx512F,
    Avx512Bw,
    Avx512Vl,
    // WebAssembly (what the module was built with and the page provides)
    WasmSimd128,
    WasmThreads,
    Count,
};

struct CacheInfo {
    u32 sizeBytes = 0; // per instance; 0 if unknown
    u32 lineSize = 0;
    u32 sharedByLogicalProcessors = 0; // how many logical processors share one instance
};

struct CpuInfo {
    char vendor[16] = {};
    char brand[64] = {};
    u32 logicalProcessors = 1;
    u32 physicalCores = 1;
    u32 packages = 1;
    // Cores with lower performance (hybrid designs: E-cores); 0 if none or unknown.
    u32 efficiencyCores = 0;
    CacheInfo l1Data, l1Instruction, l2, l3;
    u32 cacheLineSize = 64;
    u64 features = 0; // bit per CpuFeature

    bool has(CpuFeature feature) const { return (features >> static_cast<u32>(feature)) & 1u; }
};

// Detected once, on first use.
const CpuInfo& cpuInfo();
const char* cpuFeatureName(CpuFeature feature);

// --- Memory, power, thermal ------------------------------------------------------------------

struct MemoryStatus {
    u64 totalPhysical = 0;     // bytes; 0 if unknown (on the Web, an approximate device figure)
    u64 availablePhysical = 0; // 0 if unknown
    u64 processUsage = 0;      // this process's resident memory (the Web: the module's memory)
};

enum class PowerSource : u8 { Unknown, Mains, Battery };

struct PowerStatus {
    PowerSource source = PowerSource::Unknown;
    i32 batteryPercent = -1; // -1 if unknown or no battery
    bool charging = false;
    bool batterySaver = false;      // the OS asks apps to reduce power use
    i32 secondsRemaining = -1;      // -1 if unknown
};

// How hot the device is running; reduce work as it rises.
enum class ThermalState : u8 { Unknown, Nominal, Fair, Serious, Critical };

struct OsInfo {
    char name[64] = {}; // "Windows", "Web (Edge 159)", ...
    u32 major = 0;
    u32 minor = 0;
    u32 build = 0;
};

MemoryStatus memoryStatus();
PowerStatus powerStatus();
// Windows has no thermal API for applications: Unknown there. The Web: the Compute Pressure API
// where available.
ThermalState thermalState();
const OsInfo& osInfo();

// The Web: whether the page is cross-origin isolated (served with Cross-Origin-Opener-Policy:
// same-origin and Cross-Origin-Embedder-Policy: require-corp), which the threaded build needs for
// shared memory. Desktop: always true.
bool crossOriginIsolated();

} // namespace nt::platform
