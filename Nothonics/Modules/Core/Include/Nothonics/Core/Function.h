#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

template <typename Signature>
class FunctionRef;

// A non-owning reference to a callable. Cheap to copy; the callable must outlive it.
// Use for callbacks that are invoked during a call and not stored. The compiler warns about one made from a temporary.
template <typename R, typename... Args>
class FunctionRef<R(Args...)> {
public:
    template <typename F>
        requires(!kIsSame<RemoveCVRefT<F>, FunctionRef> && !kIsPointer<DecayT<F>>)
    FunctionRef(F&& callable [[clang::lifetimebound]]) : m_invoke(&invokeObject<RemoveReferenceT<F>>) {
        m_target.object = const_cast<void*>(static_cast<const void*>(&callable));
    }

    FunctionRef(R (*function)(Args...)) : m_invoke(&invokeFunction) {
        NT_ASSERT(function != nullptr, "FunctionRef to a null function");
        m_target.function = function;
    }

    R operator()(Args... args) const { return m_invoke(m_target, nt::forward<Args>(args)...); }

private:
    union Target {
        void* object;
        R (*function)(Args...);
    };

    template <typename F>
    static R invokeObject(Target target, Args... args) {
        return (*static_cast<F*>(target.object))(nt::forward<Args>(args)...);
    }
    static R invokeFunction(Target target, Args... args) { return target.function(nt::forward<Args>(args)...); }

    Target m_target;
    R (*m_invoke)(Target, Args...);
};

template <typename Signature, usize Capacity = 32>
class Delegate;

// An owning callable with inline storage: never allocates. Move-only.
// The callable (for example a lambda and its captures) must fit in Capacity bytes.
template <typename R, typename... Args, usize Capacity>
class Delegate<R(Args...), Capacity> {
public:
    Delegate() = default;
    Delegate(nullptr_t) {}

    template <typename F>
        requires(!kIsSame<RemoveCVRefT<F>, Delegate> && !kIsSame<RemoveCVRefT<F>, nullptr_t>)
    Delegate(F&& callable) {
        using Callable = DecayT<F>;
        static_assert(sizeof(Callable) <= Capacity, "Callable is too large for this Delegate's inline storage");
        static_assert(alignof(Callable) <= kStorageAlignment, "Callable is over-aligned");
        NT_PLACEMENT_NEW(m_storage) Callable(nt::forward<F>(callable));
        m_invoke = [](void* storage, Args... args) -> R {
            return (*static_cast<Callable*>(storage))(nt::forward<Args>(args)...);
        };
        m_manage = [](void* destination, void* source) {
            if (destination) {
                NT_PLACEMENT_NEW(destination) Callable(nt::move(*static_cast<Callable*>(source)));
            }
            static_cast<Callable*>(source)->~Callable();
        };
    }

    Delegate(Delegate&& other) noexcept { takeFrom(other); }
    Delegate& operator=(Delegate&& other) noexcept {
        if (this != &other) {
            reset();
            takeFrom(other);
        }
        return *this;
    }
    Delegate(const Delegate&) = delete;
    Delegate& operator=(const Delegate&) = delete;
    ~Delegate() { reset(); }

    void reset() {
        if (m_manage) {
            m_manage(nullptr, m_storage);
        }
        m_invoke = nullptr;
        m_manage = nullptr;
    }

    explicit operator bool() const { return m_invoke != nullptr; }

    R operator()(Args... args) const {
        NT_ASSERT(m_invoke != nullptr, "Calling an empty Delegate");
        return m_invoke(const_cast<u8*>(m_storage), nt::forward<Args>(args)...);
    }

private:
    static constexpr usize kStorageAlignment = 16;

    void takeFrom(Delegate& other) {
        if (other.m_manage) {
            other.m_manage(m_storage, other.m_storage);
            m_invoke = other.m_invoke;
            m_manage = other.m_manage;
            other.m_invoke = nullptr;
            other.m_manage = nullptr;
        }
    }

    alignas(kStorageAlignment) u8 m_storage[Capacity];
    R (*m_invoke)(void*, Args...) = nullptr;
    void (*m_manage)(void* destination, void* source) = nullptr;
};

} // namespace nt
