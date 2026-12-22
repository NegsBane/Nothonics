#pragma once

// Helpers shared by the Geometry sources.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

namespace nt::geometry::detail {

inline Vec3 safeNormalize(Vec3 v, Vec3 fallback) {
    const f32 l = lengthSquared(v);
    return l > 1e-30f ? v * (1.0f / sqrt(l)) : fallback;
}
inline Vec2 safeNormalize(Vec2 v, Vec2 fallback) {
    const f32 l = lengthSquared(v);
    return l > 1e-30f ? v * (1.0f / sqrt(l)) : fallback;
}

// Open-addressing table of indices keyed by a hash plus an equality test.
class DedupTable {
public:
    explicit DedupTable(u32 expected) {
        u32 capacity = 16;
        while (capacity < expected * 2) capacity *= 2;
        m_hashes.resize(capacity);
        m_values.resize(capacity);
        for (u32& v : m_values) v = 0xFFFFFFFFu;
        m_mask = capacity - 1;
    }
    // The index of an equal entry, or `value` after inserting it.
    template <typename Equal>
    u32 findOrInsert(u64 hash, u32 value, Equal&& equal) {
        if ((m_count + 1) * 2 > m_mask + 1) grow();
        u32 slot = static_cast<u32>(hash) & m_mask;
        while (m_values[slot] != 0xFFFFFFFFu) {
            if (m_hashes[slot] == hash && equal(m_values[slot])) return m_values[slot];
            slot = (slot + 1) & m_mask;
        }
        m_hashes[slot] = hash;
        m_values[slot] = value;
        ++m_count;
        return value;
    }

private:
    void grow() {
        Array<u64> hashes = static_cast<Array<u64>&&>(m_hashes);
        Array<u32> values = static_cast<Array<u32>&&>(m_values);
        const u32 capacity = (m_mask + 1) * 2;
        m_hashes = Array<u64>();
        m_values = Array<u32>();
        m_hashes.resize(capacity);
        m_values.resize(capacity);
        for (u32& v : m_values) v = 0xFFFFFFFFu;
        m_mask = capacity - 1;
        for (u32 i = 0; i < values.size(); ++i) {
            if (values[i] == 0xFFFFFFFFu) continue;
            u32 slot = static_cast<u32>(hashes[i]) & m_mask;
            while (m_values[slot] != 0xFFFFFFFFu) slot = (slot + 1) & m_mask;
            m_hashes[slot] = hashes[i];
            m_values[slot] = values[i];
        }
    }
    Array<u64> m_hashes;
    Array<u32> m_values;
    u32 m_mask = 0;
    u32 m_count = 0;
};

// Gives positions at exactly the same place the same group; returns the group count.
inline u32 groupByPosition(Span<const Vec3> positions, Array<u32>& group) {
    group.resize(positions.size());
    DedupTable table(positions.size());
    Array<u32> first;
    for (u32 v = 0; v < positions.size(); ++v) {
        Vec3 p = positions[v];
        if (p.x == 0.0f) p.x = 0.0f; // -0 == +0
        if (p.y == 0.0f) p.y = 0.0f;
        if (p.z == 0.0f) p.z = 0.0f;
        const u32 g = table.findOrInsert(hash64(&p, sizeof(p)), first.size(), [&](u32 candidate) {
            const Vec3 q = positions[first[candidate]];
            return q.x == p.x && q.y == p.y && q.z == p.z;
        });
        if (g == first.size()) first.push(v);
        group[v] = g;
    }
    return first.size();
}

// Items bucketed by key (compressed rows): build once, then items(key) lists a bucket.
struct Buckets {
    Array<u32> offsets;
    Array<u32> values;
    template <typename KeyOf>
    void build(u32 keys, u32 items, KeyOf&& keyOf) {
        offsets.resize(keys + 1);
        for (u32& o : offsets) o = 0;
        for (u32 i = 0; i < items; ++i) ++offsets[keyOf(i) + 1];
        for (u32 k = 0; k < keys; ++k) offsets[k + 1] += offsets[k];
        values.resize(items);
        Array<u32> cursor = offsets;
        for (u32 i = 0; i < items; ++i) values[cursor[keyOf(i)]++] = i;
    }
    Span<const u32> items(u32 key) const { return Span<const u32>(values.data() + offsets[key], offsets[key + 1] - offsets[key]); }
};

// Hash of an unordered edge.
inline u64 edgeKey(u32 a, u32 b) { return a < b ? (static_cast<u64>(a) << 32) | b : (static_cast<u64>(b) << 32) | a; }
inline u64 directedKey(u32 a, u32 b) { return (static_cast<u64>(a) << 32) | b; }

} // namespace nt::geometry::detail
