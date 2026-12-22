#include <Nothonics/Platform/SystemInfo.h>

#include "SystemInfoInternal.h"

namespace nt::platform {

const char* cpuFeatureName(CpuFeature feature) {
    static const char* const kNames[] = {
        "SSE2",   "SSE3",    "SSSE3",    "SSE4.1",   "SSE4.2", "POPCNT",     "AVX",         "AVX2",
        "FMA",    "F16C",    "BMI1",     "BMI2",     "LZCNT",  "AVX-512F",   "AVX-512BW",   "AVX-512VL",
        "SIMD128", "Threads",
    };
    static_assert(sizeof(kNames) / sizeof(kNames[0]) == static_cast<u32>(CpuFeature::Count));
    const u32 index = static_cast<u32>(feature);
    return index < static_cast<u32>(CpuFeature::Count) ? kNames[index] : "?";
}

const CpuInfo& cpuInfo() {
    static CpuInfo info;
    static bool detected = false;
    if (!detected) {
        detectCpu(info);
        detected = true;
    }
    return info;
}

#if NT_ARCH_X64

namespace {

struct Registers {
    u32 eax, ebx, ecx, edx;
};

Registers cpuid(u32 leaf, u32 subleaf = 0) {
    Registers r;
    __asm__ volatile("cpuid" : "=a"(r.eax), "=b"(r.ebx), "=c"(r.ecx), "=d"(r.edx) : "a"(leaf), "c"(subleaf));
    return r;
}

u64 xgetbv0() {
    u32 low, high;
    __asm__ volatile("xgetbv" : "=a"(low), "=d"(high) : "c"(0));
    return (static_cast<u64>(high) << 32) | low;
}

void copyRegister(char* out, u32 value) {
    for (u32 i = 0; i < 4; ++i) {
        out[i] = static_cast<char>((value >> (8 * i)) & 0xFF);
    }
}

void set(CpuInfo& info, CpuFeature feature, bool present) {
    if (present) {
        info.features |= 1ull << static_cast<u32>(feature);
    }
}

} // namespace

void detectX64(CpuInfo& info) {
    const Registers leaf0 = cpuid(0);
    copyRegister(info.vendor + 0, leaf0.ebx);
    copyRegister(info.vendor + 4, leaf0.edx);
    copyRegister(info.vendor + 8, leaf0.ecx);
    info.vendor[12] = '\0';

    const u32 maxExtended = cpuid(0x80000000).eax;
    if (maxExtended >= 0x80000004) {
        for (u32 i = 0; i < 3; ++i) {
            const Registers r = cpuid(0x80000002 + i);
            copyRegister(info.brand + i * 16 + 0, r.eax);
            copyRegister(info.brand + i * 16 + 4, r.ebx);
            copyRegister(info.brand + i * 16 + 8, r.ecx);
            copyRegister(info.brand + i * 16 + 12, r.edx);
        }
        info.brand[48] = '\0';
        // Trim the leading spaces some processors pad the brand string with.
        u32 start = 0;
        while (info.brand[start] == ' ') ++start;
        u32 i = 0;
        for (; info.brand[start + i] != '\0'; ++i) info.brand[i] = info.brand[start + i];
        while (i > 0 && info.brand[i - 1] == ' ') --i; // and trailing ones
        info.brand[i] = '\0';
    }

    const Registers leaf1 = cpuid(1);
    info.cacheLineSize = ((leaf1.ebx >> 8) & 0xFF) * 8;
    set(info, CpuFeature::Sse2, leaf1.edx & (1u << 26));
    set(info, CpuFeature::Sse3, leaf1.ecx & (1u << 0));
    set(info, CpuFeature::Ssse3, leaf1.ecx & (1u << 9));
    set(info, CpuFeature::Sse41, leaf1.ecx & (1u << 19));
    set(info, CpuFeature::Sse42, leaf1.ecx & (1u << 20));
    set(info, CpuFeature::Popcnt, leaf1.ecx & (1u << 23));

    // AVX state must be enabled by the OS (XCR0 bits 1-2), AVX-512 state too (bits 5-7).
    const bool osxsave = (leaf1.ecx & (1u << 27)) != 0;
    const u64 xcr0 = osxsave ? xgetbv0() : 0;
    const bool avxState = (xcr0 & 0x6) == 0x6;
    const bool avx512State = (xcr0 & 0xE6) == 0xE6;
    set(info, CpuFeature::Avx, avxState && (leaf1.ecx & (1u << 28)));
    set(info, CpuFeature::Fma, avxState && (leaf1.ecx & (1u << 12)));
    set(info, CpuFeature::F16c, avxState && (leaf1.ecx & (1u << 29)));

    if (leaf0.eax >= 7) {
        const Registers leaf7 = cpuid(7, 0);
        set(info, CpuFeature::Bmi1, leaf7.ebx & (1u << 3));
        set(info, CpuFeature::Avx2, avxState && (leaf7.ebx & (1u << 5)));
        set(info, CpuFeature::Bmi2, leaf7.ebx & (1u << 8));
        set(info, CpuFeature::Avx512F, avx512State && (leaf7.ebx & (1u << 16)));
        set(info, CpuFeature::Avx512Bw, avx512State && (leaf7.ebx & (1u << 30)));
        set(info, CpuFeature::Avx512Vl, avx512State && (leaf7.ebx & (1u << 31)));
    }
    if (maxExtended >= 0x80000001) {
        set(info, CpuFeature::Lzcnt, cpuid(0x80000001).ecx & (1u << 5));
    }
}

#endif

} // namespace nt::platform
