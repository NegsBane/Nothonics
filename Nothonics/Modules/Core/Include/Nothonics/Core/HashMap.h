#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

template <typename T>
struct EqualTo {
    template <typename U>
    constexpr bool operator()(const T& a, const U& b) const {
        return a == b;
    }
};

// Open-addressing hash map with Robin Hood probing and backward-shift deletion (no tombstones).
// Keys and values are stored inline in one allocation. Pointers to values stay valid until the
// map grows or the element is removed.
//
// Lookups accept any key type K2 for which Hash{}(K2) and Equal{}(K, K2) work (for example
// StringView for String keys).
template <typename K, typename V, typename Hash = Hasher<K>, typename Equal = EqualTo<K>>
class HashMap {
public:
    struct Entry {
        K key;
        V value;
    };

    HashMap() : HashMap(heapAllocator()) {}
    explicit HashMap(Allocator& allocator) : m_allocator(&allocator) {}

    HashMap(const HashMap& other) : m_allocator(other.m_allocator) {
        reserve(other.m_size);
        for (const Entry& entry : other) {
            insert(entry.key, entry.value);
        }
    }

    HashMap(HashMap&& other) noexcept
        : m_entries(other.m_entries), m_distances(other.m_distances), m_capacity(other.m_capacity),
          m_size(other.m_size), m_allocator(other.m_allocator) {
        other.m_entries = nullptr;
        other.m_distances = nullptr;
        other.m_capacity = 0;
        other.m_size = 0;
    }

    HashMap& operator=(const HashMap& other) {
        if (this != &other) {
            clear();
            reserve(other.m_size);
            for (const Entry& entry : other) {
                insert(entry.key, entry.value);
            }
        }
        return *this;
    }

    HashMap& operator=(HashMap&& other) noexcept {
        if (this != &other) {
            destroyAll();
            releaseStorage();
            m_entries = other.m_entries;
            m_distances = other.m_distances;
            m_capacity = other.m_capacity;
            m_size = other.m_size;
            m_allocator = other.m_allocator;
            other.m_entries = nullptr;
            other.m_distances = nullptr;
            other.m_capacity = 0;
            other.m_size = 0;
        }
        return *this;
    }

    ~HashMap() {
        destroyAll();
        releaseStorage();
    }

    u32 size() const { return m_size; }
    u32 capacity() const { return m_capacity; }
    bool empty() const { return m_size == 0; }

    // Ensures `count` elements fit without growing.
    void reserve(u32 count) {
        u32 capacity = m_capacity ? m_capacity : kMinCapacity;
        while (static_cast<u64>(count) * kLoadDenominator > static_cast<u64>(capacity) * kLoadNumerator) {
            capacity *= 2;
        }
        if (capacity != m_capacity) {
            rehash(capacity);
        }
    }

    struct InsertResult {
        V* value;
        bool inserted; // false if the key already existed (its value is left unchanged)
    };

    template <typename KeyArg, typename... ValueArgs>
    InsertResult emplace(KeyArg&& key, ValueArgs&&... valueArgs) {
        if (V* existing = find(key)) {
            return {existing, false};
        }
        reserve(m_size + 1);
        Entry entry{K(nt::forward<KeyArg>(key)), V(nt::forward<ValueArgs>(valueArgs)...)};
        return {insertNew(nt::move(entry)), true};
    }

    InsertResult insert(const K& key, const V& value) { return emplace(key, value); }
    InsertResult insert(K&& key, V&& value) { return emplace(nt::move(key), nt::move(value)); }

    // Inserts or replaces.
    V& set(const K& key, V value) {
        InsertResult result = emplace(key, nt::move(value));
        if (!result.inserted) {
            *result.value = nt::move(value);
        }
        return *result.value;
    }

    // The value for `key`, default-constructed and inserted if missing.
    V& operator[](const K& key) { return *emplace(key).value; }

    template <typename Q>
    V* find(const Q& key) {
        const u32 index = findIndex(key);
        return index == kMaxU32 ? nullptr : &m_entries[index].value;
    }

    template <typename Q>
    const V* find(const Q& key) const {
        const u32 index = findIndex(key);
        return index == kMaxU32 ? nullptr : &m_entries[index].value;
    }

    template <typename Q>
    bool contains(const Q& key) const {
        return findIndex(key) != kMaxU32;
    }

    template <typename Q>
    bool remove(const Q& key) {
        u32 index = findIndex(key);
        if (index == kMaxU32) {
            return false;
        }
        m_entries[index].~Entry();
        // Backward shift: pull following displaced entries one slot closer to home.
        u32 next = (index + 1) & (m_capacity - 1);
        while (m_distances[next] > 1) {
            NT_PLACEMENT_NEW(&m_entries[index]) Entry(nt::move(m_entries[next]));
            m_entries[next].~Entry();
            m_distances[index] = static_cast<u8>(m_distances[next] - 1);
            index = next;
            next = (next + 1) & (m_capacity - 1);
        }
        m_distances[index] = 0;
        --m_size;
        return true;
    }

    void clear() {
        destroyAll();
        if (m_distances) {
            zeroMemory(m_distances, m_capacity);
        }
        m_size = 0;
    }

    template <typename EntryType, typename MapType>
    class IteratorBase {
    public:
        IteratorBase(MapType* map, u32 index) : m_map(map), m_index(index) { skipEmpty(); }
        EntryType& operator*() const { return m_map->m_entries[m_index]; }
        EntryType* operator->() const { return &m_map->m_entries[m_index]; }
        IteratorBase& operator++() {
            ++m_index;
            skipEmpty();
            return *this;
        }
        bool operator==(const IteratorBase& other) const { return m_index == other.m_index; }
        bool operator!=(const IteratorBase& other) const { return m_index != other.m_index; }

    private:
        void skipEmpty() {
            while (m_index < m_map->m_capacity && m_map->m_distances[m_index] == 0) {
                ++m_index;
            }
        }
        MapType* m_map;
        u32 m_index;
    };

    using Iterator = IteratorBase<Entry, HashMap>;
    using ConstIterator = IteratorBase<const Entry, const HashMap>;

    Iterator begin() { return Iterator(this, 0); }
    Iterator end() { return Iterator(this, m_capacity); }
    ConstIterator begin() const { return ConstIterator(this, 0); }
    ConstIterator end() const { return ConstIterator(this, m_capacity); }

private:
    static constexpr u32 kMinCapacity = 8;
    static constexpr u32 kLoadNumerator = 7; // grow above 7/8 full
    static constexpr u32 kLoadDenominator = 8;
    static constexpr u8 kMaxDistance = 250;

    template <typename Q>
    u32 findIndex(const Q& key) const {
        if (m_size == 0) {
            return kMaxU32;
        }
        const u32 mask = m_capacity - 1;
        u32 index = static_cast<u32>(Hash{}(key)) & mask;
        for (u8 distance = 1; m_distances[index] >= distance; ++distance) {
            if (Equal{}(m_entries[index].key, key)) {
                return index;
            }
            index = (index + 1) & mask;
        }
        return kMaxU32;
    }

    // Inserts a key known to be absent; capacity must already allow it.
    V* insertNew(Entry&& entry) {
        const u32 mask = m_capacity - 1;
        u32 index = static_cast<u32>(Hash{}(entry.key)) & mask;
        u8 distance = 1;
        Entry carried = nt::move(entry);
        V* result = nullptr;
        for (;;) {
            if (m_distances[index] == 0) {
                NT_PLACEMENT_NEW(&m_entries[index]) Entry(nt::move(carried));
                m_distances[index] = distance;
                ++m_size;
                return result ? result : &m_entries[index].value;
            }
            if (m_distances[index] < distance) {
                // Robin Hood: the resident is closer to home than we are; take its slot.
                nt::swap(carried, m_entries[index]);
                const u8 residentDistance = m_distances[index];
                m_distances[index] = distance;
                distance = residentDistance;
                if (!result) {
                    result = &m_entries[index].value;
                }
            }
            index = (index + 1) & mask;
            ++distance;
            NT_ASSERT(distance < kMaxDistance, "HashMap probe sequence too long (poor hash function?)");
        }
    }

    void rehash(u32 capacity) {
        Entry* oldEntries = m_entries;
        u8* oldDistances = m_distances;
        const u32 oldCapacity = m_capacity;

        const usize entryBytes = alignUp(sizeof(Entry) * capacity, kDefaultAlignment);
        u8* memory = static_cast<u8*>(m_allocator->allocate(entryBytes + capacity, kAlignment));
        NT_VERIFY(memory != nullptr, "HashMap allocation failed");
        m_entries = reinterpret_cast<Entry*>(memory);
        m_distances = memory + entryBytes;
        zeroMemory(m_distances, capacity);
        m_capacity = capacity;
        m_size = 0;

        for (u32 i = 0; i < oldCapacity; ++i) {
            if (oldDistances[i] != 0) {
                insertNew(nt::move(oldEntries[i]));
                oldEntries[i].~Entry();
            }
        }
        if (oldEntries) {
            m_allocator->deallocate(oldEntries, alignUp(sizeof(Entry) * oldCapacity, kDefaultAlignment) + oldCapacity,
                                    kAlignment);
        }
    }

    void destroyAll() {
        if constexpr (!kIsTriviallyDestructible<Entry>) {
            for (u32 i = 0; i < m_capacity; ++i) {
                if (m_distances[i] != 0) {
                    m_entries[i].~Entry();
                }
            }
        }
    }

    void releaseStorage() {
        if (m_entries) {
            m_allocator->deallocate(m_entries, alignUp(sizeof(Entry) * m_capacity, kDefaultAlignment) + m_capacity,
                                    kAlignment);
            m_entries = nullptr;
            m_distances = nullptr;
            m_capacity = 0;
        }
    }

    static constexpr usize kAlignment = alignof(Entry) > kDefaultAlignment ? alignof(Entry) : kDefaultAlignment;

    Entry* m_entries = nullptr;
    u8* m_distances = nullptr; // 0 = empty, otherwise probe distance + 1
    u32 m_capacity = 0;
    u32 m_size = 0;
    Allocator* m_allocator;
};

// A set of unique keys (a HashMap without values).
template <typename K, typename Hash = Hasher<K>, typename Equal = EqualTo<K>>
class HashSet {
    struct Empty {};

public:
    HashSet() : HashSet(heapAllocator()) {}
    explicit HashSet(Allocator& allocator) : m_map(allocator) {}

    u32 size() const { return m_map.size(); }
    bool empty() const { return m_map.empty(); }
    void reserve(u32 count) { m_map.reserve(count); }
    void clear() { m_map.clear(); }

    // Returns false if the key was already present.
    bool insert(const K& key) { return m_map.emplace(key).inserted; }
    bool insert(K&& key) { return m_map.emplace(nt::move(key)).inserted; }

    template <typename Q>
    bool contains(const Q& key) const {
        return m_map.contains(key);
    }

    template <typename Q>
    bool remove(const Q& key) {
        return m_map.remove(key);
    }

    class ConstIterator {
    public:
        using Inner = typename HashMap<K, Empty, Hash, Equal>::ConstIterator;
        explicit ConstIterator(Inner inner) : m_inner(inner) {}
        const K& operator*() const { return (*m_inner).key; }
        ConstIterator& operator++() {
            ++m_inner;
            return *this;
        }
        bool operator!=(const ConstIterator& other) const { return m_inner != other.m_inner; }

    private:
        Inner m_inner;
    };

    ConstIterator begin() const { return ConstIterator(m_map.begin()); }
    ConstIterator end() const { return ConstIterator(m_map.end()); }

private:
    HashMap<K, Empty, Hash, Equal> m_map;
};

} // namespace nt
