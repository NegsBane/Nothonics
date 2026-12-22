#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Core/TypeId.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

struct Counted {
    static inline int alive = 0;
    int value;
    explicit Counted(int v) : value(v) { ++alive; }
    Counted(const Counted& other) : value(other.value) { ++alive; }
    Counted(Counted&& other) noexcept : value(other.value) { ++alive; }
    ~Counted() { --alive; }
};

enum class Flags : u32 { None = 0, A = 1, B = 2, C = 4 };
NT_ENUM_FLAGS(Flags)

int addOne(int x) { return x + 1; }

int apply(FunctionRef<int(int)> function, int value) { return function(value); }

struct Point {
    int x;
};

} // namespace

NT_TEST(Optional, ValueLifecycle) {
    Counted::alive = 0;
    {
        Optional<Counted> empty;
        NT_EXPECT(!empty.hasValue());
        Optional<Counted> full = Counted(7);
        NT_EXPECT(full.hasValue());
        NT_EXPECT_EQ(full->value, 7);
        Optional<Counted> copy = full;
        NT_EXPECT_EQ(Counted::alive, 2);
        copy.reset();
        NT_EXPECT_EQ(Counted::alive, 1);
        copy.emplace(9);
        NT_EXPECT_EQ(copy.value().value, 9);
        empty = kNullOptional;
        NT_EXPECT_EQ(Optional<int>().valueOr(5), 5);
    }
    NT_EXPECT_EQ(Counted::alive, 0);
}

NT_TEST(Utility, ScopeGuardAndDefer) {
    int calls = 0;
    {
        NT_DEFER { ++calls; };
        ScopeGuard guard([&] { calls += 10; });
        guard.dismiss();
    }
    NT_EXPECT_EQ(calls, 1);
}

NT_TEST(Utility, EnumFlags) {
    Flags flags = Flags::A | Flags::C;
    NT_EXPECT(hasAllFlags(flags, Flags::A));
    NT_EXPECT(!hasAllFlags(flags, Flags::A | Flags::B));
    NT_EXPECT(hasAnyFlag(flags, Flags::B | Flags::C));
    flags &= ~Flags::A;
    NT_EXPECT(flags == Flags::C);
    NT_EXPECT(!hasAllFlags(flags, Flags::None));
}

NT_TEST(Function, FunctionRefAndDelegate) {
    int base = 10;
    NT_EXPECT_EQ(apply([&](int v) { return v + base; }, 5), 15);
    NT_EXPECT_EQ(apply(addOne, 5), 6);

    Counted::alive = 0;
    {
        Counted captured(3);
        Delegate<int(int)> delegate = [captured](int v) { return v * captured.value; };
        NT_EXPECT_EQ(delegate(4), 12);
        Delegate<int(int)> moved = nt::move(delegate);
        NT_EXPECT(!delegate);
        NT_EXPECT_EQ(moved(2), 6);
        Delegate<int(int)> function = addOne;
        NT_EXPECT_EQ(function(1), 2);
    }
    NT_EXPECT_EQ(Counted::alive, 0);
}

NT_TEST(UniquePtr, OwnsAndReleases) {
    Counted::alive = 0;
    {
        UniquePtr<Counted> owner = makeUnique<Counted>(5);
        NT_EXPECT_EQ(owner->value, 5);
        UniquePtr<Counted> moved = nt::move(owner);
        NT_EXPECT(!owner);
        NT_EXPECT_EQ(Counted::alive, 1);
        Counted* raw = moved.release();
        NT_EXPECT_EQ(Counted::alive, 1);
        deleteObject(heapAllocator(), raw);
    }
    NT_EXPECT_EQ(Counted::alive, 0);
}

NT_TEST(TypeId, NamesAndIds) {
    NT_EXPECT(typeName<int>() == "int");
    NT_EXPECT(typeName<Point>().contains("Point"));
    static_assert(typeIdOf<int>() == typeIdOf<int>());
    static_assert(typeIdOf<int>() != typeIdOf<float>());
    NT_EXPECT(typeIdOf<Point>().valid());
}

NT_TEST(Hash, KnownValues) {
    NT_EXPECT_EQ(hash64("", 0), 0xEF46DB3751D8E999ull);
    NT_EXPECT_EQ(hash64("abc", 3), 0x44BC2CF5AD770999ull);
    NT_EXPECT_EQ(crc32("123456789", 9), 0xCBF43926u);
    NT_EXPECT_EQ(crc32("", 0), 0u);
    // Running CRC equals the CRC of the whole.
    NT_EXPECT_EQ(crc32("6789", 4, crc32("12345", 5)), 0xCBF43926u);
    static_assert(NT_HASH("abc") == fnv1a64("abc", 3));
    NT_EXPECT_EQ(fnv1a64(""), 0xCBF29CE484222325ull);
    NT_EXPECT_EQ(fnv1a64("a"), 0xAF63DC4C8601EC8Cull);

    // Long input exercises the 32-byte stripe loop; different seeds differ.
    char data[100];
    for (int i = 0; i < 100; ++i) {
        data[i] = static_cast<char>(i);
    }
    NT_EXPECT(hash64(data, 100) != hash64(data, 100, 1));
    NT_EXPECT(hash64(data, 100) != hash64(data, 99));
}
