#include "../SystemInfoInternal.h"
#include "WebImports.h"

extern "C" {
NT_WEB_IMPORT(cpuCount) int ntJsCpuCount();
NT_WEB_IMPORT(deviceMemoryMb) double ntJsDeviceMemoryMb();
NT_WEB_IMPORT(crossOriginIsolated) int ntJsCrossOriginIsolated();
NT_WEB_IMPORT(browserName) nt::usize ntJsBrowserName(char* buffer, nt::usize capacity, nt::u32* version);
// Writes source (0 unknown, 1 mains, 2 battery), percent, charging, seconds remaining.
NT_WEB_IMPORT(batteryStatus) void ntJsBatteryStatus(nt::i32* values);
NT_WEB_IMPORT(pressureState) int ntJsPressureState();
#if defined(__wasm_atomics__)
NT_WEB_IMPORT(threadPoolSize) int ntJsThreadPoolSize();
#endif
}

namespace nt::platform {

void detectCpu(CpuInfo& info) {
    const char vendor[] = "WebAssembly";
    for (u32 i = 0; i < sizeof(vendor); ++i) info.vendor[i] = vendor[i];
    const char brand[] = "WebAssembly virtual processor";
    for (u32 i = 0; i < sizeof(brand); ++i) info.brand[i] = brand[i];
    const int count = ntJsCpuCount();
    info.logicalProcessors = count > 0 ? static_cast<u32>(count) : 1;
    info.physicalCores = info.logicalProcessors; // the browser does not say
#if defined(__wasm_simd128__)
    info.features |= 1ull << static_cast<u32>(CpuFeature::WasmSimd128);
#endif
#if defined(__wasm_atomics__)
    if (ntJsThreadPoolSize() > 0) { // shared memory works and the worker pool started
        info.features |= 1ull << static_cast<u32>(CpuFeature::WasmThreads);
    }
#endif
}

MemoryStatus memoryStatus() {
    MemoryStatus status;
    status.totalPhysical = static_cast<u64>(ntJsDeviceMemoryMb() * 1024.0 * 1024.0);
    status.processUsage = static_cast<u64>(__builtin_wasm_memory_size(0)) * 65536u;
    return status;
}

PowerStatus powerStatus() {
    i32 values[4] = {0, -1, 0, -1};
    ntJsBatteryStatus(values);
    PowerStatus status;
    status.source = values[0] == 1 ? PowerSource::Mains : values[0] == 2 ? PowerSource::Battery : PowerSource::Unknown;
    status.batteryPercent = values[1];
    status.charging = values[2] != 0;
    status.secondsRemaining = values[3];
    return status;
}

ThermalState thermalState() {
    switch (ntJsPressureState()) {
    case 1: return ThermalState::Nominal;
    case 2: return ThermalState::Fair;
    case 3: return ThermalState::Serious;
    case 4: return ThermalState::Critical;
    default: return ThermalState::Unknown;
    }
}

const OsInfo& osInfo() {
    static OsInfo info;
    static bool detected = false;
    if (!detected) {
        detected = true;
        u32 version = 0;
        ntJsBrowserName(info.name, sizeof(info.name), &version);
        info.major = version;
    }
    return info;
}

} // namespace nt::platform

namespace nt::platform {
bool crossOriginIsolated() { return ntJsCrossOriginIsolated() != 0; }
} // namespace nt::platform
