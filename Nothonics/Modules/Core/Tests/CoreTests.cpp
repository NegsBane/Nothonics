#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Result.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/VirtualMemory.h>
#include <Nothonics/Test/Test.h>

#include "Tlsf.h"

using namespace nt;

namespace {

struct Tracked {
    static inline int alive = 0;
    int value = 0;
    Tracked() { ++alive; }
    explicit Tracked(int v) : value(v) { ++alive; }
    Tracked(const Tracked& other) : value(other.value) { ++alive; }
    Tracked(Tracked&& other) noexcept : value(other.value) { ++alive; }
    Tracked& operator=(const Tracked&) = default;
    Tracked& operator=(Tracked&&) noexcept = default;
    ~Tracked() { --alive; }
};

Result<int> parsePositive(int value) {
    if (value <= 0) {
        return makeError("not positive", 7);
    }
    return value;
}

// Formats into a buffer and compares with the expected text.
bool formats(const char* expected, const char* format, ...) NT_PRINTF_FORMAT(2, 3);
bool formats(const char* expected, const char* format, ...) {
    char buffer[256];
    VaList arguments;
    NT_VA_START(arguments, format);
    const usize length = formatStringV(buffer, sizeof(buffer), format, arguments);
    NT_VA_END(arguments);
    return stringEqual(buffer, expected) && length == stringLength(expected);
}

u32 nextRandom(u32& state) {
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

} // namespace

// --- Array ------------------------------------------------------------------------------------

NT_TEST(Array, PushGrowsAndKeepsOrder) {
    Array<int> values;
    for (int i = 0; i < 100; ++i) {
        values.push(i);
    }
    NT_EXPECT_EQ(values.size(), 100u);
    NT_EXPECT(values.capacity() >= 100u);
    for (u32 i = 0; i < values.size(); ++i) {
        NT_EXPECT_EQ(values[i], static_cast<int>(i));
    }
}

NT_TEST(Array, PushOfOwnElementSurvivesGrowth) {
    Array<int> values;
    values.pushAll(1, 2, 3, 4, 5, 6, 7, 8);
    NT_REQUIRE(values.size() == values.capacity());
    values.push(values[0]);
    NT_EXPECT_EQ(values.back(), 1);
    // Strings: the old elements are destroyed, not only released.
    Array<String> names;
    for (u32 i = 0; i < 100; ++i) {
        if (names.empty()) names.push(String("a string too long to be stored in place"));
        names.pushAll(names[0], names.back(), names[names.size() / 2]);
        NT_REQUIRE(names.back() == names[0] && names[names.size() - 2] == names[0]);
    }
    NT_EXPECT_EQ(names.size(), 301u);
}

NT_TEST(Array, ResizeAndRemove) {
    Array<int> values;
    values.resize(5);
    NT_EXPECT_EQ(values.size(), 5u);
    NT_EXPECT_EQ(values[4], 0);

    values.clear();
    values.pushAll(10, 20, 30, 40);
    values.removeAt(1);
    NT_EXPECT_EQ(values.size(), 3u);
    NT_EXPECT_EQ(values[1], 30);

    values.removeAtSwap(0);
    NT_EXPECT_EQ(values[0], 40);
    NT_EXPECT_EQ(values.size(), 2u);

    Array<String> names;
    for (int i = 0; i < 10; ++i) names.push(String::format("a name that needs memory of its own %d", i));
    NT_EXPECT_EQ(names.removeIf([](const String& name) { return name[name.size() - 1] % 3 == 0; }), 4u); // 0, 3, 6, 9
    NT_EXPECT_EQ(names.size(), 6u);
    NT_EXPECT(names[0].view().endsWith("1") && names[2].view().endsWith("4") && names[5].view().endsWith("8"));
    NT_EXPECT(names.removeIf([](const String&) { return false; }) == 0 && names.removeIf([](const String&) { return true; }) == 6 && names.empty());
}

NT_TEST(Array, ConstructsAndDestroysElements) {
    Tracked::alive = 0;
    {
        Array<Tracked> values;
        for (int i = 0; i < 20; ++i) {
            values.emplace(i);
        }
        NT_EXPECT_EQ(Tracked::alive, 20);
        Array<Tracked> copy = values;
        NT_EXPECT_EQ(Tracked::alive, 40);
        Array<Tracked> moved = nt::move(copy);
        NT_EXPECT_EQ(Tracked::alive, 40);
        NT_EXPECT_EQ(moved[19].value, 19);
        values.resize(5);
        NT_EXPECT_EQ(Tracked::alive, 25);
    }
    NT_EXPECT_EQ(Tracked::alive, 0);
}

// --- Result, Span, String, Atomic ---------------------------------------------------------------

NT_TEST(Result, ValueAndError) {
    Result<int> good = parsePositive(5);
    NT_REQUIRE(good.ok());
    NT_EXPECT_EQ(good.value(), 5);

    Result<int> bad = parsePositive(-1);
    NT_REQUIRE(!bad.ok());
    NT_EXPECT_EQ(bad.error().code, 7);

    Result<void> done;
    NT_EXPECT(done.ok());
    Result<void> failed = makeError("failed");
    NT_EXPECT(!failed.ok());
}

NT_TEST(Span, ViewsAndSlices) {
    int values[] = {1, 2, 3, 4, 5};
    Span<int> all = values;
    NT_EXPECT_EQ(all.size(), 5u);
    NT_EXPECT_EQ(all.sizeBytes(), sizeof(values));
    Span<const int> constant = all;
    NT_EXPECT_EQ(constant[4], 5);
    NT_EXPECT_EQ(all.subspan(1, 2)[1], 3);
    NT_EXPECT_EQ(all.subspan(3).size(), 2u);
    NT_EXPECT_EQ(all.first(2).back(), 2);
    int sum = 0;
    for (int v : constant) {
        sum += v;
    }
    NT_EXPECT_EQ(sum, 15);
}

NT_TEST(String, CompareAndParse) {
    NT_EXPECT_EQ(stringLength("hello"), 5u);
    NT_EXPECT(stringEqual("abc", "abc"));
    NT_EXPECT(stringCompare("abc", "abd") < 0);
    NT_EXPECT(stringStartsWith("--filter=x", "--filter="));
    NT_EXPECT(!stringStartsWith("--fil", "--filter="));
    u32 value = 0;
    NT_EXPECT(parseU32("4294967295", value) && value == 4294967295u);
    NT_EXPECT(!parseU32("4294967296", value));
    NT_EXPECT(!parseU32("12a", value));
}

NT_TEST(Atomic, Operations) {
    Atomic<int> counter{5};
    NT_EXPECT_EQ(counter.fetchAdd(3), 5);
    NT_EXPECT_EQ(counter.load(), 8);
    NT_EXPECT_EQ(counter.exchange(1), 8);
    int expected = 2;
    NT_EXPECT(!counter.compareExchange(expected, 9));
    NT_EXPECT_EQ(expected, 1);
    NT_EXPECT(counter.compareExchange(expected, 9));
    NT_EXPECT_EQ(counter.load(), 9);

    SpinLock lock;
    NT_EXPECT(lock.tryLock());
    NT_EXPECT(!lock.tryLock());
    lock.unlock();
    NT_EXPECT(lock.tryLock());
    lock.unlock();
}

// --- Format -------------------------------------------------------------------------------------

NT_TEST(Format, Integers) {
    NT_EXPECT(formats("42", "%d", 42));
    NT_EXPECT(formats("-42", "%i", -42));
    NT_EXPECT(formats("   42|42   |00042", "%5d|%-5d|%05d", 42, 42, 42));
    NT_EXPECT(formats("+7 -7  7", "%+d %+d % d", 7, -7, 7));
    NT_EXPECT(formats("00042", "%.5d", 42));
    NT_EXPECT(formats("4294967295", "%u", 4294967295u));
    NT_EXPECT(formats("-9223372036854775808", "%lld", kMinI64));
    NT_EXPECT(formats("18446744073709551615", "%llu", kMaxU64));
    NT_EXPECT(formats("ff FF 0xff 0XFF", "%x %X %#x %#X", 255u, 255u, 255u, 255u));
    NT_EXPECT(formats("17 017", "%o %#o", 15u, 15u));
    NT_EXPECT(formats("123456789", "%zu", static_cast<usize>(123456789)));
    NT_EXPECT(formats("-1 255", "%hhd %hhu", 255, 255));
    NT_EXPECT(formats("", "%.0d", 0));
}

NT_TEST(Format, Strings) {
    NT_EXPECT(formats("hi", "%s", "hi"));
    NT_EXPECT(formats("  hi|hi  |h", "%4s|%-4s|%.1s", "hi", "hi", "hi"));
    NT_EXPECT(formats("(null)", "%s", static_cast<const char*>(nullptr)));
    NT_EXPECT(formats("x|  y", "%c|%3c", 'x', 'y'));
    NT_EXPECT(formats("100%", "%d%%", 100));
    NT_EXPECT(formats("[Info   ]", "[%-7s]", "Info"));
}

NT_TEST(Format, Fixed) {
    NT_EXPECT(formats("3.141593", "%f", 3.14159265358979));
    NT_EXPECT(formats("3.14", "%.2f", 3.14159));
    NT_EXPECT(formats("-0.10", "%.2f", -0.1));
    NT_EXPECT(formats("2", "%.0f", 1.75));
    NT_EXPECT(formats("10.000", "%.3f", 9.9996));
    NT_EXPECT(formats("  1.50|1.50  |001.50", "%6.2f|%-6.2f|%06.2f", 1.5, 1.5, 1.5));
    NT_EXPECT(formats("+1.0", "%+.1f", 1.0));
    NT_EXPECT(formats("1234567890123.25", "%.2f", 1234567890123.25));
    NT_EXPECT(formats("100.50000000000000000", "%.17f", 100.5));
    NT_EXPECT(formats("0.000", "%.3f", 0.0));
    NT_EXPECT(formats("-0.000", "%.3f", -0.0));
    NT_EXPECT(formats("inf -inf nan", "%f %f %f", __builtin_inf(), -__builtin_inf(), __builtin_nan("")));
}

NT_TEST(Format, ExponentAndGeneral) {
    NT_EXPECT(formats("1.234568e+03", "%e", 1234.5678));
    NT_EXPECT(formats("1.23E-05", "%.2E", 0.0000123));
    NT_EXPECT(formats("6.674300e-11", "%e", 6.67430e-11));
    NT_EXPECT(formats("1e+100", "%.0e", 1e100));
    NT_EXPECT(formats("0.000000e+00", "%e", 0.0));
    NT_EXPECT(formats("1234.57", "%g", 1234.5678));
    NT_EXPECT(formats("0.0001", "%g", 0.0001));
    NT_EXPECT(formats("1e-05", "%g", 0.00001));
    NT_EXPECT(formats("1.23457e+06", "%g", 1234567.0));
    NT_EXPECT(formats("100", "%g", 100.0));
    NT_EXPECT(formats("0.5", "%g", 0.5));
    NT_EXPECT(formats("9.80665", "%.9g", 9.80665));
    NT_EXPECT(formats("0.1", "%.10g", 0.1));
    NT_EXPECT(formats("7.3420e+22", "%.4e", 7.342e22));
}

NT_TEST(Format, TruncatesAndReportsFullLength) {
    char buffer[6];
    const usize length = formatString(buffer, sizeof(buffer), "%s", "abcdefghij");
    NT_EXPECT_EQ(length, 10u);
    NT_EXPECT(stringEqual(buffer, "abcde"));
    NT_EXPECT_EQ(formatString(nullptr, 0, "%d", 12345), 5u);
}

// --- Memory -------------------------------------------------------------------------------------

NT_TEST(Memory, LargeBlocksAreReused) {
    // About 12 GB in total, but never more than 64 MB at once: a 32 bit Web build must reuse what is freed.
    constexpr u32 kLive = 4;
    u8* blocks[kLive] = {};
    usize sizes[kLive] = {};
    Allocator& heap = heapAllocator();
    for (u32 i = 0; i < 1500; ++i) {
        const u32 slot = (i * 7 + i / 5) % kLive;
        if (blocks[slot]) {
            NT_REQUIRE(blocks[slot][0] == slot + 1 && blocks[slot][sizes[slot] - 1] == slot + 1);
            heap.deallocate(blocks[slot], sizes[slot], 16);
        }
        sizes[slot] = (usize(1) << 20) + (i * 7919u % 15u) * (usize(1) << 20) + i;
        blocks[slot] = static_cast<u8*>(heap.allocate(sizes[slot], 16));
        NT_REQUIRE(blocks[slot] != nullptr);
        blocks[slot][0] = blocks[slot][sizes[slot] - 1] = static_cast<u8>(slot + 1);
    }
    for (u32 slot = 0; slot < kLive; ++slot) heap.deallocate(blocks[slot], sizes[slot], 16);
}

#if defined(__wasm32__)
NT_TEST(Memory, PointersAbove2GbReachJavaScript) {
    const usize bytes = usize(0x80000000u);
    char* block = static_cast<char*>(vm::reserve(bytes));
    if (!block) return; // the browser does not give this much
    char* text = block + bytes - 64;
    NT_EXPECT(reinterpret_cast<usize>(text) > bytes);
    const char message[] = "(text above 2 GB)\n";
    __builtin_memcpy(text, message, sizeof(message));
    consoleWrite(ConsoleStream::Output, text, sizeof(message) - 1); // crashed: a negative offset
    vm::release(block, bytes);
}
#endif

NT_TEST(VirtualMemory, ReserveCommitRelease) {
    const usize page = vm::pageSize();
    NT_REQUIRE(page >= 4096);
    void* address = vm::reserve(page * 4);
    NT_REQUIRE(address != nullptr);
    NT_EXPECT((reinterpret_cast<uptr>(address) % page) == 0);
    NT_REQUIRE(vm::commit(address, page * 2));
    auto* bytes = static_cast<u8*>(address);
    bytes[0] = 1;
    bytes[page * 2 - 1] = 2;
    NT_EXPECT_EQ(bytes[0] + bytes[page * 2 - 1], 3);
    vm::decommit(address, page * 2);
    vm::release(address, page * 4);
}

NT_TEST(Tlsf, AllocatesAlignedAndCoalesces) {
    alignas(64) static u8 pool[256 * 1024];
    Tlsf tlsf;
    tlsf.initialize();
    NT_REQUIRE(tlsf.addPool(pool, sizeof(pool)));

    void* a = tlsf.allocate(100, 16);
    void* b = tlsf.allocate(1000, 64);
    void* c = tlsf.allocate(10, 8);
    NT_REQUIRE(a && b && c);
    NT_EXPECT((reinterpret_cast<uptr>(a) % 16) == 0);
    NT_EXPECT((reinterpret_cast<uptr>(b) % 64) == 0);
    NT_EXPECT(Tlsf::blockSize(b) >= 1000u);
    NT_EXPECT(tlsf.checkPool(pool));

    tlsf.free(b);
    tlsf.free(a);
    tlsf.free(c);
    NT_EXPECT(tlsf.checkPool(pool));

    // Everything merged back: the whole pool is available again.
    void* big = tlsf.allocate(sizeof(pool) * 3 / 4, 16);
    NT_EXPECT(big != nullptr);
    tlsf.free(big);
    NT_EXPECT(tlsf.allocate(sizeof(pool) * 2, 16) == nullptr);
}

NT_TEST(Tlsf, RandomizedStress) {
    alignas(64) static u8 pool[1024 * 1024];
    Tlsf tlsf;
    tlsf.initialize();
    NT_REQUIRE(tlsf.addPool(pool, sizeof(pool)));

    constexpr u32 kSlots = 256;
    void* slots[kSlots] = {};
    u32 sizes[kSlots] = {};
    u32 random = 12345;
    for (u32 iteration = 0; iteration < 20000; ++iteration) {
        const u32 slot = nextRandom(random) % kSlots;
        if (slots[slot]) {
            // Verify the fill pattern survived, then free.
            const u8 expected = static_cast<u8>(slot);
            auto* bytes = static_cast<u8*>(slots[slot]);
            if (bytes[0] != expected || bytes[sizes[slot] - 1] != expected) {
                NT_EXPECT(false);
                return;
            }
            tlsf.free(slots[slot]);
            slots[slot] = nullptr;
        } else {
            const u32 size = 1 + nextRandom(random) % 4000;
            const usize alignment = usize(8) << (nextRandom(random) % 4); // 8..64
            void* pointer = tlsf.allocate(size, alignment);
            if (pointer) {
                NT_EXPECT((reinterpret_cast<uptr>(pointer) % alignment) == 0);
                setMemory(pointer, static_cast<u8>(slot), size);
                slots[slot] = pointer;
                sizes[slot] = size;
            }
        }
    }
    NT_EXPECT(tlsf.checkPool(pool));
    for (void* pointer : slots) {
        tlsf.free(pointer);
    }
    NT_EXPECT(tlsf.checkPool(pool));
}

NT_TEST(Heap, SmallAndLargeAllocations) {
    Allocator& heap = heapAllocator();
    void* small = heap.allocate(48, 16);
    void* aligned = heap.allocate(200, 128);
    void* large = heap.allocate(usize(32) << 20, 16); // above the large-allocation threshold
    NT_REQUIRE(small && aligned && large);
    NT_EXPECT((reinterpret_cast<uptr>(small) % 16) == 0);
    NT_EXPECT((reinterpret_cast<uptr>(aligned) % 128) == 0);
    static_cast<u8*>(large)[(usize(32) << 20) - 1] = 7;
    heap.deallocate(large, usize(32) << 20, 16);
    heap.deallocate(aligned, 200, 128);
    heap.deallocate(small, 48, 16);

    // Many allocations across pool growth.
    Array<Array<u32>> arrays;
    for (u32 i = 0; i < 200; ++i) {
        Array<u32>& array = arrays.emplace();
        array.resize(1000 + i * 10);
        array[array.size() - 1] = i;
    }
    for (u32 i = 0; i < 200; ++i) {
        NT_EXPECT_EQ(arrays[i].back(), i);
    }
}
