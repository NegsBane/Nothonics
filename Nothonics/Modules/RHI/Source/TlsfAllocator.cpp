#include <Nothonics/Core/Assert.h>
#include <Nothonics/RHI/TlsfAllocator.h>

namespace nt::rhi {

namespace {

u32 highestBit(u64 value) { return 63u - static_cast<u32>(__builtin_clzll(value)); }
u32 lowestBit64(u64 value) { return static_cast<u32>(__builtin_ctzll(value)); }
u32 lowestBit32(u32 value) { return static_cast<u32>(__builtin_ctz(value)); }

} // namespace

// Sizes below 2^kSecondLevelBits share first level 0 with a linear second level; larger sizes
// map to (floor(log2), next kSecondLevelBits bits).
void TlsfAllocator::mapping(u64 size, u32& first, u32& second) {
    if (size < kSecondLevels) {
        first = 0;
        second = static_cast<u32>(size);
        return;
    }
    const u32 log2 = highestBit(size);
    first = log2 - kSecondLevelBits + 1;
    second = static_cast<u32>((size >> (log2 - kSecondLevelBits)) & (kSecondLevels - 1));
}

void TlsfAllocator::reset(u64 size) {
    m_nodes.clear();
    m_unusedNodes.clear();
    m_firstBitmap = 0;
    for (u32 f = 0; f < kFirstLevels; ++f) {
        m_secondBitmap[f] = 0;
        for (u32 s = 0; s < kSecondLevels; ++s) m_heads[f][s] = kNone;
    }
    m_capacity = size;
    m_free = 0;
    m_allocations = 0;
    if (size == 0) {
        return;
    }
    const u32 node = newNode();
    m_nodes[node] = Node{0, size, kNone, kNone, kNone, kNone, true};
    insertFree(node);
    m_free = size;
}

u32 TlsfAllocator::newNode() {
    if (!m_unusedNodes.empty()) {
        const u32 node = m_unusedNodes.back();
        m_unusedNodes.pop();
        return node;
    }
    m_nodes.push(Node{});
    return m_nodes.size() - 1;
}

void TlsfAllocator::insertFree(u32 node) {
    Node& n = m_nodes[node];
    u32 first, second;
    mapping(n.size, first, second);
    n.free = true;
    n.prevFree = kNone;
    n.nextFree = m_heads[first][second];
    if (n.nextFree != kNone) m_nodes[n.nextFree].prevFree = node;
    m_heads[first][second] = node;
    m_firstBitmap |= 1ull << first;
    m_secondBitmap[first] |= 1u << second;
}

void TlsfAllocator::removeFree(u32 node) {
    Node& n = m_nodes[node];
    u32 first, second;
    mapping(n.size, first, second);
    if (n.prevFree != kNone) {
        m_nodes[n.prevFree].nextFree = n.nextFree;
    } else {
        m_heads[first][second] = n.nextFree;
        if (n.nextFree == kNone) {
            m_secondBitmap[first] &= ~(1u << second);
            if (m_secondBitmap[first] == 0) m_firstBitmap &= ~(1ull << first);
        }
    }
    if (n.nextFree != kNone) m_nodes[n.nextFree].prevFree = n.prevFree;
    n.free = false;
}

// A free node at least `size` bytes: rounds the request up to the next class so any node in it fits.
u32 TlsfAllocator::findFree(u64 size) const {
    if (size >= kSecondLevels) {
        size += (1ull << (highestBit(size) - kSecondLevelBits)) - 1;
    }
    u32 first, second;
    mapping(size, first, second);
    if (first >= kFirstLevels) return kNone;
    u32 secondMap = m_secondBitmap[first] & (~0u << second);
    if (secondMap == 0) {
        const u64 firstMap = first + 1 < 64 ? m_firstBitmap & (~0ull << (first + 1)) : 0;
        if (firstMap == 0) return kNone;
        first = lowestBit64(firstMap);
        secondMap = m_secondBitmap[first];
    }
    return m_heads[first][lowestBit32(secondMap)];
}

TlsfAllocator::Allocation TlsfAllocator::allocate(u64 size, u64 alignment) {
    NT_ASSERT(alignment && (alignment & (alignment - 1)) == 0, "Alignment must be a power of two");
    if (size == 0) size = 1;
    // Worst case the start needs alignment - 1 bytes of padding.
    u32 node = findFree(size + alignment - 1);
    if (node == kNone) {
        // A smaller node may still work if it happens to be aligned; try the exact class.
        node = findFree(size);
        if (node == kNone) return {};
        const Node& n = m_nodes[node];
        const u64 aligned = (n.offset + alignment - 1) & ~(alignment - 1);
        if (aligned + size > n.offset + n.size) return {};
    }
    removeFree(node);

    const u64 aligned = (m_nodes[node].offset + alignment - 1) & ~(alignment - 1);
    const u64 padding = aligned - m_nodes[node].offset;
    if (padding > 0) {
        // Give the padding back as its own free node (or to the free previous neighbor).
        const u32 prev = m_nodes[node].prevPhysical;
        if (prev != kNone && m_nodes[prev].free) {
            removeFree(prev);
            m_nodes[prev].size += padding;
            insertFree(prev);
        } else {
            const u32 pad = newNode();
            Node& n = m_nodes[node];
            m_nodes[pad] = Node{n.offset, padding, n.prevPhysical, node, kNone, kNone, false};
            if (n.prevPhysical != kNone) m_nodes[n.prevPhysical].nextPhysical = pad;
            m_nodes[node].prevPhysical = pad;
            insertFree(pad);
        }
        m_nodes[node].offset = aligned;
        m_nodes[node].size -= padding;
    }

    const u64 remainder = m_nodes[node].size - size;
    if (remainder > 0) {
        const u32 rest = newNode();
        Node& n = m_nodes[node];
        m_nodes[rest] = Node{n.offset + size, remainder, node, n.nextPhysical, kNone, kNone, false};
        if (m_nodes[node].nextPhysical != kNone) m_nodes[m_nodes[node].nextPhysical].prevPhysical = rest;
        m_nodes[node].nextPhysical = rest;
        m_nodes[node].size = size;
        insertFree(rest);
    }

    m_free -= size;
    ++m_allocations;
    Allocation allocation;
    allocation.offset = m_nodes[node].offset;
    allocation.size = size;
    allocation.node = node;
    return allocation;
}

void TlsfAllocator::free(const Allocation& allocation) {
    if (!allocation.valid()) return;
    u32 node = allocation.node;
    NT_ASSERT(node < m_nodes.size() && !m_nodes[node].free, "Freeing an allocation twice");
    m_free += m_nodes[node].size;
    --m_allocations;

    // Merge with free neighbors.
    const u32 next = m_nodes[node].nextPhysical;
    if (next != kNone && m_nodes[next].free) {
        removeFree(next);
        m_nodes[node].size += m_nodes[next].size;
        m_nodes[node].nextPhysical = m_nodes[next].nextPhysical;
        if (m_nodes[next].nextPhysical != kNone) m_nodes[m_nodes[next].nextPhysical].prevPhysical = node;
        m_unusedNodes.push(next);
    }
    const u32 prev = m_nodes[node].prevPhysical;
    if (prev != kNone && m_nodes[prev].free) {
        removeFree(prev);
        m_nodes[prev].size += m_nodes[node].size;
        m_nodes[prev].nextPhysical = m_nodes[node].nextPhysical;
        if (m_nodes[node].nextPhysical != kNone) m_nodes[m_nodes[node].nextPhysical].prevPhysical = prev;
        m_unusedNodes.push(node);
        node = prev;
    }
    insertFree(node);
}

u64 TlsfAllocator::largestFreeRange() const {
    if (m_firstBitmap == 0) return 0;
    const u32 first = highestBit(m_firstBitmap);
    u64 largest = 0;
    for (u32 second = 0; second < kSecondLevels; ++second) {
        for (u32 node = m_heads[first][second]; node != kNone; node = m_nodes[node].nextFree) {
            if (m_nodes[node].size > largest) largest = m_nodes[node].size;
        }
    }
    return largest;
}

} // namespace nt::rhi
