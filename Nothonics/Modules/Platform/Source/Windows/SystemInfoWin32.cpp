#include "Win32Common.h"

#include "../SystemInfoInternal.h"

#include <Nothonics/Core/Allocator.h>

#include <psapi.h>

namespace nt::platform {
namespace {

u32 popcount(KAFFINITY mask) { return static_cast<u32>(__builtin_popcountll(static_cast<u64>(mask))); }

void detectTopology(CpuInfo& info) {
    DWORD size = 0;
    GetLogicalProcessorInformationEx(RelationAll, nullptr, &size);
    if (size == 0) {
        return;
    }
    u8* buffer = static_cast<u8*>(heapAllocator().allocate(size, 16));
    if (!GetLogicalProcessorInformationEx(RelationAll, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer),
                                          &size)) {
        heapAllocator().deallocate(buffer, size, 16);
        return;
    }

    u32 cores = 0;
    u32 logical = 0;
    u32 packages = 0;
    u32 coresPerClass[8] = {};
    BYTE maxClass = 0;
    for (DWORD offset = 0; offset < size;) {
        const auto* entry = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer + offset);
        switch (entry->Relationship) {
        case RelationProcessorCore:
            ++cores;
            for (WORD g = 0; g < entry->Processor.GroupCount; ++g) {
                logical += popcount(entry->Processor.GroupMask[g].Mask);
            }
            coresPerClass[entry->Processor.EfficiencyClass & 7] += 1;
            maxClass = entry->Processor.EfficiencyClass > maxClass ? entry->Processor.EfficiencyClass : maxClass;
            break;
        case RelationProcessorPackage:
            ++packages;
            break;
        case RelationCache: {
            const CACHE_RELATIONSHIP& cache = entry->Cache;
            CacheInfo* target = nullptr;
            if (cache.Level == 1 && cache.Type == CacheData) target = &info.l1Data;
            if (cache.Level == 1 && cache.Type == CacheInstruction) target = &info.l1Instruction;
            if (cache.Level == 2) target = &info.l2;
            if (cache.Level == 3) target = &info.l3;
            if (target && target->sizeBytes == 0) {
                target->sizeBytes = cache.CacheSize;
                target->lineSize = cache.LineSize;
                target->sharedByLogicalProcessors = popcount(cache.GroupMask.Mask);
            }
            break;
        }
        default:
            break;
        }
        offset += entry->Size;
    }
    heapAllocator().deallocate(buffer, size, 16);

    info.physicalCores = cores ? cores : 1;
    info.logicalProcessors = logical ? logical : 1;
    info.packages = packages ? packages : 1;
    // Hybrid processors report several efficiency classes: everything below the highest class is
    // an efficiency core.
    if (maxClass > 0) {
        info.efficiencyCores = cores - coresPerClass[maxClass & 7];
    }
    if (info.l1Data.lineSize) {
        info.cacheLineSize = info.l1Data.lineSize;
    }
}

} // namespace

void detectCpu(CpuInfo& info) {
    detectX64(info);
    detectTopology(info);
}

MemoryStatus memoryStatus() {
    MemoryStatus status;
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        status.totalPhysical = memory.ullTotalPhys;
        status.availablePhysical = memory.ullAvailPhys;
    }
    PROCESS_MEMORY_COUNTERS counters{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) {
        status.processUsage = counters.WorkingSetSize;
    }
    return status;
}

PowerStatus powerStatus() {
    PowerStatus status;
    SYSTEM_POWER_STATUS power{};
    if (!GetSystemPowerStatus(&power)) {
        return status;
    }
    status.source = power.ACLineStatus == 1 ? PowerSource::Mains
                    : power.ACLineStatus == 0 ? PowerSource::Battery
                                              : PowerSource::Unknown;
    const bool hasBattery = power.BatteryFlag != 128 && power.BatteryFlag != 255;
    status.batteryPercent = hasBattery && power.BatteryLifePercent <= 100 ? power.BatteryLifePercent : -1;
    status.charging = hasBattery && (power.BatteryFlag & 8) != 0;
    status.batterySaver = power.SystemStatusFlag == 1;
    status.secondsRemaining = power.BatteryLifeTime == static_cast<DWORD>(-1) ? -1 : static_cast<i32>(power.BatteryLifeTime);
    return status;
}

ThermalState thermalState() { return ThermalState::Unknown; }

bool crossOriginIsolated() { return true; }

const OsInfo& osInfo() {
    static OsInfo info;
    static bool detected = false;
    if (!detected) {
        detected = true;
        const char name[] = "Windows";
        for (u32 i = 0; i < sizeof(name); ++i) info.name[i] = name[i];
        // GetVersionEx reports the version the manifest claims; RtlGetVersion reports the real one.
        using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
        const auto rtlGetVersion = reinterpret_cast<RtlGetVersionFn>(
            reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
        OSVERSIONINFOW version{};
        version.dwOSVersionInfoSize = sizeof(version);
        if (rtlGetVersion && rtlGetVersion(&version) == 0) {
            info.major = version.dwMajorVersion;
            info.minor = version.dwMinorVersion;
            info.build = version.dwBuildNumber;
        }
    }
    return info;
}

} // namespace nt::platform
