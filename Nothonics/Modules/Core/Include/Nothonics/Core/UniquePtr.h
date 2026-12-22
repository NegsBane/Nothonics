#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>

namespace nt {

// Sole owner of an object created with newObject; destroys it through the same allocator.
// The pointer type must be the object's exact type (no base-class ownership), because the
// allocator is told the object's size on release.
template <typename T>
class UniquePtr {
public:
    UniquePtr() = default;
    UniquePtr(nullptr_t) {}
    UniquePtr(T* object, Allocator& allocator) : m_object(object), m_allocator(&allocator) {}

    UniquePtr(UniquePtr&& other) noexcept : m_object(other.m_object), m_allocator(other.m_allocator) {
        other.m_object = nullptr;
    }
    UniquePtr& operator=(UniquePtr&& other) noexcept {
        if (this != &other) {
            reset();
            m_object = other.m_object;
            m_allocator = other.m_allocator;
            other.m_object = nullptr;
        }
        return *this;
    }
    UniquePtr(const UniquePtr&) = delete;
    UniquePtr& operator=(const UniquePtr&) = delete;
    ~UniquePtr() { reset(); }

    void reset() {
        if (m_object) {
            deleteObject(*m_allocator, m_object);
            m_object = nullptr;
        }
    }

    // Gives up ownership without destroying the object.
    [[nodiscard]] T* release() {
        T* object = m_object;
        m_object = nullptr;
        return object;
    }

    T* get() const { return m_object; }
    Allocator* allocator() const { return m_allocator; }
    explicit operator bool() const { return m_object != nullptr; }
    T* operator->() const {
        NT_ASSERT(m_object != nullptr, "Dereferencing a null UniquePtr");
        return m_object;
    }
    T& operator*() const { return *operator->(); }

private:
    T* m_object = nullptr;
    Allocator* m_allocator = nullptr;
};

// Creates an object with `allocator` and returns its owner.
template <typename T, typename... Args>
UniquePtr<T> makeUniqueIn(Allocator& allocator, Args&&... args) {
    return UniquePtr<T>(newObject<T>(allocator, nt::forward<Args>(args)...), allocator);
}

// Creates an object on the heap and returns its owner.
template <typename T, typename... Args>
UniquePtr<T> makeUnique(Args&&... args) {
    return makeUniqueIn<T>(heapAllocator(), nt::forward<Args>(args)...);
}

} // namespace nt
