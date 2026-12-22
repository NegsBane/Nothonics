#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Hash.h>

namespace nt {

// A stable reference into a SlotMap. Stale handles (to removed elements) are detected.
struct Handle {
    u32 index = kMaxU32;
    u32 generation = 0; // 0 is never a live generation

    constexpr bool valid() const { return generation != 0; }
    friend constexpr bool operator==(Handle, Handle) = default;
};

template <>
struct Hasher<Handle> {
    constexpr u64 operator()(Handle handle) const {
        return hashMix((static_cast<u64>(handle.generation) << 32) | handle.index);
    }
};

// Stores values in slots addressed by generation-checked handles. Insert and remove are O(1);
// freed slots are reused, and reuse bumps the slot's generation so old handles stop resolving.
template <typename T>
class SlotMap {
public:
    SlotMap() : SlotMap(heapAllocator()) {}
    explicit SlotMap(Allocator& allocator) : m_slots(allocator) {}

    u32 size() const { return m_size; }
    bool empty() const { return m_size == 0; }

    template <typename... Args>
    Handle emplace(Args&&... args) {
        u32 index;
        if (m_freeHead != kMaxU32) {
            index = m_freeHead;
            m_freeHead = m_slots[index].nextFree;
        } else {
            index = m_slots.size();
            m_slots.emplace();
        }
        Slot& slot = m_slots[index];
        slot.construct(nt::forward<Args>(args)...);
        ++m_size;
        return Handle{index, slot.generation};
    }

    Handle insert(const T& value) { return emplace(value); }
    Handle insert(T&& value) { return emplace(nt::move(value)); }

    T* get(Handle handle) {
        if (handle.index >= m_slots.size()) {
            return nullptr;
        }
        Slot& slot = m_slots[handle.index];
        return (slot.alive && slot.generation == handle.generation) ? slot.value() : nullptr;
    }
    const T* get(Handle handle) const { return const_cast<SlotMap*>(this)->get(handle); }

    bool contains(Handle handle) const { return get(handle) != nullptr; }

    bool remove(Handle handle) {
        if (!get(handle)) {
            return false;
        }
        Slot& slot = m_slots[handle.index];
        slot.destroy();
        slot.nextFree = m_freeHead;
        m_freeHead = handle.index;
        --m_size;
        return true;
    }

    void clear() {
        for (u32 i = 0; i < m_slots.size(); ++i) {
            if (m_slots[i].alive) {
                remove(Handle{i, m_slots[i].generation});
            }
        }
    }

    // Calls fn(Handle, T&) for every live element.
    template <typename Fn>
    void forEach(Fn&& fn) {
        for (u32 i = 0; i < m_slots.size(); ++i) {
            Slot& slot = m_slots[i];
            if (slot.alive) {
                fn(Handle{i, slot.generation}, *slot.value());
            }
        }
    }

private:
    struct Slot {
        alignas(T) u8 storage[sizeof(T)];
        u32 generation = 1;
        u32 nextFree = kMaxU32;
        bool alive = false;

        Slot() = default;
        Slot(Slot&& other) noexcept : generation(other.generation), nextFree(other.nextFree), alive(other.alive) {
            if (alive) {
                NT_PLACEMENT_NEW(storage) T(nt::move(*other.value()));
                other.value()->~T();
                other.alive = false;
            }
        }
        Slot(const Slot&) = delete;
        Slot& operator=(const Slot&) = delete;
        Slot& operator=(Slot&&) = delete;
        ~Slot() {
            if (alive) {
                value()->~T();
            }
        }

        T* value() { return reinterpret_cast<T*>(storage); }

        template <typename... Args>
        void construct(Args&&... args) {
            NT_PLACEMENT_NEW(storage) T(nt::forward<Args>(args)...);
            alive = true;
        }

        void destroy() {
            value()->~T();
            alive = false;
            if (++generation == 0) {
                generation = 1; // skip 0 on wrap-around
            }
        }
    };

    Array<Slot> m_slots;
    u32 m_freeHead = kMaxU32;
    u32 m_size = 0;
};

} // namespace nt
