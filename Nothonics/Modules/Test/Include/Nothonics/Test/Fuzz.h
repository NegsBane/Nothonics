#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Span.h>

// Fuzzing for parsers: feeds damaged copies of a valid file to a function, which must reject or
// accept each of them without reading or writing out of bounds. The sanitizer build
// (windows-x64-sanitize) catches what a normal build only sometimes crashes on, and runs more inputs.
// Every run uses the same inputs, so a failure repeats.

namespace nt::test {

#if __has_feature(address_sanitizer)
inline constexpr u32 kFuzzInputs = 20000;
#else
inline constexpr u32 kFuzzInputs = 1000;
#endif

// Overwrites, flips, cuts and copies a few random places of `data`.
inline void damage(Array<u8>& data, Pcg32& random) {
    const u32 edits = 1 + random.nextU32() % 6;
    for (u32 e = 0; e < edits && !data.empty(); ++e) {
        const u32 at = random.nextU32() % data.size();
        switch (random.nextU32() % 7) {
        case 0: data[at] = static_cast<u8>(random.nextU32()); break;
        case 1: data[at] = static_cast<u8>(data[at] ^ (1u << (random.nextU32() % 8))); break;
        case 2: {
            const u8 values[] = {0, 0xFF, 0x7F, 0x80, '-', '9', '"', '}'};
            data[at] = values[random.nextU32() % 8];
            break;
        }
        case 3: { // a digit in text: counts, offsets and indices
            for (u32 i = 0; i < data.size(); ++i) {
                u8& c = data[(at + i) % data.size()];
                if (c < '0' || c > '9') continue;
                c = static_cast<u8>('0' + random.nextU32() % 10);
                break;
            }
            break;
        }
        case 4:
            if (random.nextU32() % 4 == 0) data.resize(at + 1);
            break;
        case 5:
            if (at + 4 <= data.size()) {
                const u32 value = (random.nextU32() & 1) ? 0xFFFFFFFFu : 0x7FFFFFF0u;
                __builtin_memcpy(&data[at], &value, 4);
            }
            break;
        default: {
            const u32 from = random.nextU32() % data.size(), count = random.nextU32() % 16;
            for (u32 i = 0; i < count && from + i < data.size() && at + i < data.size(); ++i) data[at + i] = data[from + i];
            break;
        }
        }
    }
}

// Calls parse(Span<const u8>) with damaged copies of `valid`.
template <typename Parse>
void fuzz(Span<const u8> valid, Parse&& parse, u32 inputs = kFuzzInputs) {
    Pcg32 random(1);
    for (u32 i = 0; i < inputs; ++i) {
        Array<u8> work;
        work.resize(static_cast<u32>(valid.size()));
        if (!valid.empty()) __builtin_memcpy(work.data(), valid.data(), valid.size());
        damage(work, random);
        u8* exact = static_cast<u8*>(heapAllocator().allocate(work.size(), 1)); // no slack: overreads show
        if (!work.empty()) __builtin_memcpy(exact, work.data(), work.size());
        parse(Span<const u8>(exact, work.size()));
        heapAllocator().deallocate(exact, work.size(), 1);
    }
}

} // namespace nt::test
