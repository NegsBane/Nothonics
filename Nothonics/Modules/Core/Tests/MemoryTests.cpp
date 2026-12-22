#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/FrameAllocator.h>
#include <Nothonics/Core/LinearAllocator.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/PoolAllocator.h>
#include <Nothonics/Core/StackAllocator.h>
#include <Nothonics/Core/TaggedHeap.h>
#include <Nothonics/Core/TrackingAllocator.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

bool aligned(const void* pointer, usize alignment) { return (reinterpret_cast<uptr>(pointer) % alignment) == 0; }

struct Particle {
    float x, y, z;
    int id;
};

} // namespace

NT_TEST(LinearAllocator, FixedBuffer) {
    alignas(64) static u8 buffer[512];
    LinearAllocator linear(buffer, sizeof(buffer));
    void* a = linear.allocate(100, 16);
    void* b = linear.allocate(100, 64);
    NT_REQUIRE(a && b);
    NT_EXPECT(aligned(b, 64));
    NT_EXPECT(linear.allocate(400, 16) == nullptr); // does not fit
    const LinearAllocator::Marker marker = linear.mark();
    void* c = linear.allocate(8, 16);
    NT_EXPECT(c != nullptr);
    linear.rewind(marker);
    NT_EXPECT_EQ(linear.allocate(8, 16), c); // same spot after rewind
    linear.reset();
    NT_EXPECT_EQ(linear.allocate(100, 16), a);
}

NT_TEST(LinearAllocator, GrowingBlocks) {
    TrackingAllocator tracker("linear-test");
    {
        LinearAllocator linear(1024, tracker);
        for (int i = 0; i < 100; ++i) {
            NT_REQUIRE(linear.allocate(100, 16) != nullptr);
        }
        NT_EXPECT(tracker.stats().currentAllocations > 5u); // spilled into several blocks
        void* big = linear.allocate(10000, 16);             // larger than a block
        NT_EXPECT(big != nullptr);
        linear.reset();
        NT_EXPECT_EQ(tracker.stats().currentAllocations, 1u); // only the first block kept

        // Containers can allocate from it.
        Array<int> values(linear);
        for (int i = 0; i < 1000; ++i) {
            values.push(i);
        }
        NT_EXPECT_EQ(values[999], 999);
    }
    NT_EXPECT_EQ(tracker.stats().currentAllocations, 0u);
}

NT_TEST(StackAllocator, LifoOrder) {
    StackAllocator stack(1024);
    void* a = stack.allocate(100, 16);
    void* b = stack.allocate(50, 32);
    NT_REQUIRE(a && b);
    NT_EXPECT(aligned(b, 32));
    const usize usedWithB = stack.used();
    stack.deallocate(b, 50, 32);
    NT_EXPECT(stack.used() < usedWithB);
    void* c = stack.allocate(50, 32);
    NT_EXPECT_EQ(c, b);
    stack.deallocate(c, 50, 32);
    stack.deallocate(a, 100, 16);
    NT_EXPECT_EQ(stack.used(), 0u);
    NT_EXPECT(stack.allocate(2000, 16) == nullptr);
}

NT_TEST(PoolAllocator, ReuseAndGrowth) {
    ObjectPool<Particle> pool(4);
    Particle* items[10];
    for (int i = 0; i < 10; ++i) {
        items[i] = pool.create(Particle{1, 2, 3, i});
        NT_REQUIRE(items[i] != nullptr);
    }
    NT_EXPECT_EQ(pool.liveCount(), 10u);
    NT_EXPECT_EQ(items[7]->id, 7);
    Particle* freed = items[3];
    pool.destroy(freed);
    Particle* reused = pool.create(Particle{0, 0, 0, 99});
    NT_EXPECT_EQ(reused, freed); // the most recently freed block is reused first
    for (int i = 0; i < 10; ++i) {
        pool.destroy(i == 3 ? reused : items[i]);
    }
    NT_EXPECT_EQ(pool.liveCount(), 0u);
}

NT_TEST(FrameAllocator, RotatesFrames) {
    FrameAllocator frames(4096, 2);
    int* frame0 = frames.allocateArray<int>(10);
    frame0[0] = 42;
    frames.beginFrame();
    int* frame1 = frames.allocateArray<int>(10);
    NT_EXPECT(frame1 != frame0);
    NT_EXPECT_EQ(frame0[0], 42); // still valid one frame later
    frames.beginFrame();         // back to frame 0's allocator, which is reset
    NT_EXPECT_EQ(frames.allocateArray<int>(10), frame0);
}

NT_TEST(TaggedHeap, FreeByTag) {
    TaggedHeap heap(64 * 1024);
    const u64 tagA = 1;
    const u64 tagB = 2;
    for (int i = 0; i < 100; ++i) {
        NT_REQUIRE(heap.allocate(tagA, 2000) != nullptr); // ~200 KB: several blocks
    }
    void* b = heap.allocate(tagB, 128, 64);
    NT_EXPECT(aligned(b, 64));
    const u32 inUse = heap.blocksInUse();
    NT_EXPECT(inUse >= 4u);
    heap.freeTag(tagA);
    NT_EXPECT_EQ(heap.blocksInUse(), 1u); // only tag B's block remains
    NT_EXPECT_EQ(heap.freeBlockCount(), inUse - 1);
    TaggedAllocator allocator(heap, 3);
    Array<int> values(allocator); // reuses a freed block
    values.resize(1000);
    NT_EXPECT_EQ(heap.freeBlockCount(), inUse - 2);
}

NT_TEST(TrackingAllocator, StatsAndLeaks) {
    setConsoleLogEnabled(false); // the leak report below is expected
    {
        TrackingAllocator tracker("tracking-test");
        void* a = tracker.allocate(100, 16);
        void* b = tracker.allocate(300, 16);
        NT_EXPECT_EQ(tracker.stats().currentBytes, 400u);
        tracker.deallocate(a, 100, 16);
        NT_EXPECT_EQ(tracker.stats().currentBytes, 300u);
        NT_EXPECT_EQ(tracker.stats().peakBytes, 400u);
        NT_EXPECT_EQ(tracker.stats().totalAllocations, 2u);
        NT_EXPECT_EQ(tracker.leakCount(), 1u);
        NT_EXPECT_EQ(tracker.reportLeaks(), 1u);
        tracker.deallocate(b, 300, 16);
        NT_EXPECT_EQ(tracker.leakCount(), 0u);
    }
    setConsoleLogEnabled(true);
}

NT_TEST(Heap, Statistics) {
    const AllocationStats before = heapStats();
    void* memory = heapAllocator().allocate(1000, 16);
    const AllocationStats during = heapStats();
    NT_EXPECT_EQ(during.currentBytes - before.currentBytes, 1000u);
    NT_EXPECT_EQ(during.totalAllocations - before.totalAllocations, 1u);
    NT_EXPECT(during.peakBytes >= during.currentBytes);
    heapAllocator().deallocate(memory, 1000, 16);
    NT_EXPECT_EQ(heapStats().currentBytes, before.currentBytes);
}
