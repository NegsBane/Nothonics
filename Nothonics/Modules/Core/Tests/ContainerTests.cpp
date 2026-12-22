#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/BitSet.h>
#include <Nothonics/Core/Deque.h>
#include <Nothonics/Core/FixedArray.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/IntrusiveList.h>
#include <Nothonics/Core/RingBuffer.h>
#include <Nothonics/Core/SlotMap.h>
#include <Nothonics/Core/SmallArray.h>
#include <Nothonics/Core/SparseSet.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

u32 lcg(u32& state) {
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

struct Task : IntrusiveListNode<Task> {
    int id;
    explicit Task(int i) : id(i) {}
};

} // namespace

NT_TEST(FixedArray, InlineStorage) {
    FixedArray<int, 4> values;
    values.push(1);
    values.push(2);
    values.push(3);
    NT_EXPECT_EQ(values.size(), 3u);
    values.removeAt(0);
    NT_EXPECT_EQ(values[0], 2);
    FixedArray<int, 4> copy = values;
    NT_EXPECT_EQ(copy.size(), 2u);
    values.resize(4);
    NT_EXPECT(values.full());
    NT_EXPECT_EQ(values[3], 0);
}

NT_TEST(SmallArray, SpillsToHeap) {
    SmallArray<int, 4> values;
    for (int i = 0; i < 4; ++i) {
        values.push(i);
    }
    NT_EXPECT(values.isInline());
    values.push(4);
    NT_EXPECT(!values.isInline());
    NT_EXPECT_EQ(values.size(), 5u);
    NT_EXPECT_EQ(values[4], 4);
    SmallArray<int, 4> moved = nt::move(values);
    NT_EXPECT_EQ(moved[2], 2);
    NT_EXPECT(values.empty());
    SmallArray<int, 4> small;
    small.push(9);
    SmallArray<int, 4> smallMoved = nt::move(small);
    NT_EXPECT(smallMoved.isInline());
    NT_EXPECT_EQ(smallMoved[0], 9);
}

NT_TEST(HashMap, InsertFindRemove) {
    HashMap<u32, u32> map;
    for (u32 i = 0; i < 1000; ++i) {
        NT_EXPECT(map.insert(i, i * 10).inserted);
    }
    NT_EXPECT_EQ(map.size(), 1000u);
    NT_EXPECT(!map.insert(5, 0).inserted);
    NT_EXPECT_EQ(*map.find(5u), 50u);
    for (u32 i = 0; i < 1000; i += 2) {
        NT_EXPECT(map.remove(i));
    }
    NT_EXPECT_EQ(map.size(), 500u);
    for (u32 i = 0; i < 1000; ++i) {
        const u32* value = map.find(i);
        if ((i % 2 == 0) != (value == nullptr)) {
            NT_EXPECT(false);
            return;
        }
    }
    u64 sum = 0;
    for (const auto& entry : map) {
        sum += entry.key;
    }
    NT_EXPECT_EQ(sum, 250000ull); // 1 + 3 + ... + 999
    map[7] += 1;
    NT_EXPECT_EQ(map[7], 71u);
    map.set(7, 3);
    NT_EXPECT_EQ(*map.find(7u), 3u);
}

NT_TEST(HashMap, RandomizedAgainstReference) {
    HashMap<u32, u32> map;
    u32 reference[512] = {};
    bool present[512] = {};
    u32 state = 99;
    for (int step = 0; step < 50000; ++step) {
        const u32 key = lcg(state) % 512;
        if (lcg(state) % 3 == 0) {
            NT_EXPECT_EQ(map.remove(key), present[key]);
            present[key] = false;
        } else {
            const u32 value = lcg(state);
            map.set(key, value);
            reference[key] = value;
            present[key] = true;
        }
    }
    u32 count = 0;
    for (u32 key = 0; key < 512; ++key) {
        const u32* value = map.find(key);
        if (present[key]) {
            ++count;
            NT_EXPECT(value && *value == reference[key]);
        } else {
            NT_EXPECT(value == nullptr);
        }
    }
    NT_EXPECT_EQ(map.size(), count);
}

NT_TEST(HashMap, StringViewKeysAndSet) {
    HashMap<StringView, int> map;
    map.insert("apple", 1);
    map.insert("banana", 2);
    NT_EXPECT_EQ(*map.find(StringView("banana")), 2);
    NT_EXPECT(!map.contains(StringView("cherry")));

    HashSet<u32> set;
    NT_EXPECT(set.insert(3));
    NT_EXPECT(!set.insert(3));
    NT_EXPECT(set.contains(3u));
    NT_EXPECT(set.remove(3u));
    NT_EXPECT(set.empty());
}

NT_TEST(Deque, PushOfOwnElementSurvivesGrowth) {
    Deque<String> names;
    names.pushBack(String("a string too long to be stored in place"));
    for (u32 i = 0; i < 100; ++i) {
        names.pushBack(names[0]);
        names.pushFront(names[names.size() - 1]);
        NT_REQUIRE(names[0] == names[names.size() / 2] && names[names.size() - 1] == names[0]);
    }
}

NT_TEST(Deque, BothEnds) {
    Deque<int> deque;
    for (int i = 0; i < 20; ++i) {
        deque.pushBack(i);
        deque.pushFront(-i - 1);
    }
    NT_EXPECT_EQ(deque.size(), 40u);
    NT_EXPECT_EQ(deque.front(), -20);
    NT_EXPECT_EQ(deque.back(), 19);
    NT_EXPECT_EQ(deque[20], 0);
    NT_EXPECT_EQ(deque.takeFront(), -20);
    deque.popBack();
    NT_EXPECT_EQ(deque.back(), 18);

    Queue<int> queue;
    queue.pushBack(1);
    queue.pushBack(2);
    NT_EXPECT_EQ(queue.takeFront(), 1);
    NT_EXPECT_EQ(queue.takeFront(), 2);
    NT_EXPECT(queue.empty());
}

NT_TEST(RingBuffer, PushPopOverwrite) {
    RingBuffer<int, 3> ring;
    NT_EXPECT(ring.push(1));
    NT_EXPECT(ring.push(2));
    NT_EXPECT(ring.push(3));
    NT_EXPECT(!ring.push(4));
    ring.pushOverwrite(4);
    NT_EXPECT_EQ(ring[0], 2);
    NT_EXPECT_EQ(ring.back(), 4);
    int value = 0;
    NT_EXPECT(ring.tryPop(value) && value == 2);
    NT_EXPECT_EQ(ring.size(), 2u);
}

NT_TEST(BitSet, FixedAndDynamic) {
    BitSet<100> bits;
    bits.set(3);
    bits.set(64);
    bits.set(99);
    NT_EXPECT_EQ(bits.count(), 3u);
    NT_EXPECT_EQ(bits.findNext(), 3u);
    NT_EXPECT_EQ(bits.findNext(4), 64u);
    NT_EXPECT_EQ(bits.findNext(65), 99u);
    NT_EXPECT_EQ(bits.findNext(100), BitSet<100>::kNone);
    NT_EXPECT_EQ((~bits).count(), 97u);
    bits.setAll();
    NT_EXPECT(bits.all());

    DynamicBitSet dynamic;
    dynamic.resize(130);
    dynamic.set(129);
    dynamic.set(5);
    NT_EXPECT_EQ(dynamic.count(), 2u);
    NT_EXPECT_EQ(dynamic.findNext(6), 129u);
    dynamic.setAll();
    NT_EXPECT_EQ(dynamic.count(), 130u);
}

NT_TEST(SparseSet, InsertRemoveIterate) {
    SparseSet set;
    NT_EXPECT(set.insert(10));
    NT_EXPECT(set.insert(3));
    NT_EXPECT(set.insert(7));
    NT_EXPECT(!set.insert(3));
    NT_EXPECT(set.contains(7));
    set.remove(10);
    NT_EXPECT(!set.contains(10));
    NT_EXPECT_EQ(set.size(), 2u);
    u32 sum = 0;
    for (u32 id : set) {
        sum += id;
    }
    NT_EXPECT_EQ(sum, 10u);

    SparseMap<float> map;
    map.set(5, 1.5f);
    map.set(9, 2.5f);
    NT_EXPECT_EQ(*map.find(9), 2.5f);
    NT_EXPECT(map.remove(5));
    NT_EXPECT_EQ(map.values()[0], 2.5f);
}

NT_TEST(SlotMap, GenerationalHandles) {
    SlotMap<int> slots;
    const Handle a = slots.insert(1);
    const Handle b = slots.insert(2);
    NT_EXPECT_EQ(*slots.get(a), 1);
    NT_EXPECT(slots.remove(a));
    NT_EXPECT(slots.get(a) == nullptr);
    const Handle c = slots.insert(3); // reuses a's slot with a new generation
    NT_EXPECT_EQ(c.index, a.index);
    NT_EXPECT(c.generation != a.generation);
    NT_EXPECT(slots.get(a) == nullptr);
    NT_EXPECT_EQ(*slots.get(c), 3);
    NT_EXPECT_EQ(*slots.get(b), 2);
    int sum = 0;
    slots.forEach([&](Handle, int& v) { sum += v; });
    NT_EXPECT_EQ(sum, 5);
}

NT_TEST(IntrusiveList, LinkAndUnlink) {
    Task a(1), b(2), c(3);
    {
        IntrusiveList<Task> list;
        list.pushBack(a);
        list.pushBack(c);
        list.insertBefore(c, b);
        NT_EXPECT_EQ(list.size(), 3u);
        int order = 0;
        for (Task& task : list) {
            order = order * 10 + task.id;
        }
        NT_EXPECT_EQ(order, 123);
        list.remove(b);
        NT_EXPECT(!b.isLinked());
        NT_EXPECT_EQ(list.popFront().id, 1);
        NT_EXPECT_EQ(list.front().id, 3);
    }
    NT_EXPECT(!c.isLinked()); // the list unlinks remaining elements when destroyed
}

NT_TEST(Algorithm, SortAndSearch) {
    Array<u32> values;
    u32 state = 7;
    for (int i = 0; i < 10000; ++i) {
        values.push(lcg(state) % 1000);
    }
    sort(values.span());
    NT_EXPECT(isSorted(Span<const u32>(values.span())));
    sort(values.span(), Greater<u32>{});
    NT_EXPECT(isSorted(Span<const u32>(values.span()), Greater<u32>{}));

    int sorted[] = {1, 3, 3, 3, 7, 9};
    const Span<const int> view = sorted;
    NT_EXPECT_EQ(lowerBound(view, 3), 1u);
    NT_EXPECT_EQ(upperBound(view, 3), 4u);
    NT_EXPECT_EQ(binarySearch(view, 7), 4u);
    NT_EXPECT_EQ(binarySearch(view, 4), kNotFound);
    NT_EXPECT_EQ(find(view, 9), 5u);
    NT_EXPECT_EQ(findIf(view, [](int v) { return v > 3; }), 4u);
    reverse(Span<int>(sorted));
    NT_EXPECT_EQ(sorted[0], 9);

    // Adversarial inputs for quicksort.
    Array<int> descending;
    for (int i = 0; i < 5000; ++i) {
        descending.push(5000 - i);
    }
    sort(descending.span());
    NT_EXPECT_EQ(descending[0], 1);
    Array<int> same;
    same.resize(3000);
    sort(same.span());
    NT_EXPECT(isSorted(Span<const int>(same.span())));
}
