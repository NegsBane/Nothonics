#pragma once

#include <Nothonics/Core/Array.h>

namespace nt {

// A set of small integer ids with O(1) insert, remove and lookup, and dense iteration.
// `sparse` maps id -> position in `dense`; removal swaps the last id into the hole.
class SparseSet {
public:
    static constexpr u32 kInvalid = kMaxU32;

    SparseSet() : SparseSet(heapAllocator()) {}
    explicit SparseSet(Allocator& allocator) : m_sparse(allocator), m_dense(allocator) {}

    u32 size() const { return m_dense.size(); }
    bool empty() const { return m_dense.empty(); }

    bool contains(u32 id) const { return id < m_sparse.size() && m_sparse[id] != kInvalid; }

    // Position of `id` in the dense array, or kInvalid.
    u32 indexOf(u32 id) const { return id < m_sparse.size() ? m_sparse[id] : kInvalid; }

    // Returns false if already present.
    bool insert(u32 id) {
        if (contains(id)) {
            return false;
        }
        if (id >= m_sparse.size()) {
            const u32 oldSize = m_sparse.size();
            m_sparse.resize(id + 1);
            for (u32 i = oldSize; i <= id; ++i) {
                m_sparse[i] = kInvalid;
            }
        }
        m_sparse[id] = m_dense.size();
        m_dense.push(id);
        return true;
    }

    // Returns the dense position the id occupied (where the last id now lives), or kInvalid.
    u32 remove(u32 id) {
        if (!contains(id)) {
            return kInvalid;
        }
        const u32 index = m_sparse[id];
        const u32 last = m_dense.back();
        m_dense[index] = last;
        m_sparse[last] = index;
        m_dense.pop();
        m_sparse[id] = kInvalid;
        return index;
    }

    void clear() {
        for (u32 id : m_dense) {
            m_sparse[id] = kInvalid;
        }
        m_dense.clear();
    }

    Span<const u32> ids() const { return m_dense.span(); }
    const u32* begin() const { return m_dense.begin(); }
    const u32* end() const { return m_dense.end(); }

private:
    Array<u32> m_sparse;
    Array<u32> m_dense;
};

// A SparseSet with a value per id, stored densely in the same order as the ids.
template <typename T>
class SparseMap {
public:
    SparseMap() : SparseMap(heapAllocator()) {}
    explicit SparseMap(Allocator& allocator) : m_set(allocator), m_values(allocator) {}

    u32 size() const { return m_set.size(); }
    bool empty() const { return m_set.empty(); }
    bool contains(u32 id) const { return m_set.contains(id); }

    T* find(u32 id) {
        const u32 index = m_set.indexOf(id);
        return index == SparseSet::kInvalid ? nullptr : &m_values[index];
    }

    // Inserts or replaces.
    T& set(u32 id, T value) {
        if (T* existing = find(id)) {
            *existing = nt::move(value);
            return *existing;
        }
        m_set.insert(id);
        return m_values.push(nt::move(value));
    }

    bool remove(u32 id) {
        const u32 index = m_set.remove(id);
        if (index == SparseSet::kInvalid) {
            return false;
        }
        m_values.removeAtSwap(index);
        return true;
    }

    void clear() {
        m_set.clear();
        m_values.clear();
    }

    Span<const u32> ids() const { return m_set.ids(); }
    Span<T> values() { return m_values.span(); }
    Span<const T> values() const { return m_values.span(); }

private:
    SparseSet m_set;
    Array<T> m_values;
};

} // namespace nt
