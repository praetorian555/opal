#pragma once

#include <utility>

#include "opal/allocator.h"
#include "opal/container/expected.h"
#include "opal/container/ref.h"
#include "opal/error-codes.h"
#include "opal/type-traits.h"

namespace Opal
{

/**
 * Ownership wrapper around object of type T.
 * Internal object can only be created in the constructor of the scope pointer and this pointer is responsible for the object's
 * lifetime. The object is destroyed as the type it was handed over as, so a ScopePtr of a base class owns an object of a derived
 * class correctly whether or not the base has a virtual destructor or comes first among the bases.
 * @tparam T
 */
template <typename T>
class ScopePtr
{
public:
    ScopePtr() = default;

    /**
     * Takes ownership of an object.
     * @param allocator Allocator the object was made with, by New<U>. If nullptr, the default allocator.
     * @param object Object to own, or nullptr for an invalid ScopePtr.
     */
    template <typename U>
        requires Convertible<U*, T*>
    ScopePtr(AllocatorBase* allocator, U* object)
        : m_ptr(static_cast<T*>(object)),
          m_owned(const_cast<void*>(static_cast<const void*>(object))),
          m_destroy(&Impl::DestroyAs<U>),
          m_allocator(allocator != nullptr ? allocator : GetDefaultAllocator())
    {
    }

    /**
     * Construct an object and return the ScopePtr that owns it, for a caller that passes a failed allocation on or ends on it.
     * @tparam Derived Type to construct. Must be convertible to T*. Defaults to T.
     * @param allocator Allocator used for the object. If nullptr, the default allocator is used.
     * @param args Arguments forwarded to the constructor of Derived.
     * @return The pointer, never invalid, or ErrorCode::OutOfMemory when the allocator could not supply storage.
     */
    template <typename Derived = T, typename... Args>
        requires Convertible<Derived*, T*>
    [[nodiscard]] static Expected<ScopePtr, ErrorCode> Create(AllocatorBase* allocator, Args&&... args)
    {
        if (allocator == nullptr)
        {
            allocator = GetDefaultAllocator();
        }
        Derived* object = New<Derived>(allocator, std::forward<Args>(args)...);
        if (object == nullptr) [[unlikely]]
        {
            return ErrorCode::OutOfMemory;
        }
        return ScopePtr(allocator, object);
    }

    ScopePtr(const ScopePtr& other) = delete;
    ScopePtr& operator=(const ScopePtr& other) = delete;

    ScopePtr(ScopePtr&& other) noexcept
        : m_ptr(other.m_ptr), m_owned(other.m_owned), m_destroy(other.m_destroy), m_allocator(other.m_allocator)
    {
        other.Forget();
    }

    template <typename U>
        requires Convertible<U*, T*>
    ScopePtr(ScopePtr<U>&& other) noexcept
        : m_ptr(static_cast<T*>(other.m_ptr)), m_owned(other.m_owned), m_destroy(other.m_destroy), m_allocator(other.m_allocator)
    {
        other.Forget();
    }

    ScopePtr& operator=(ScopePtr&& other)
    {
        if (this != &other)
        {
            Reset();
            m_ptr = other.m_ptr;
            m_owned = other.m_owned;
            m_destroy = other.m_destroy;
            m_allocator = other.m_allocator;
            other.Forget();
        }
        return *this;
    }

    ~ScopePtr() { Reset(); }

    T* operator->() const { return m_ptr; }
    T& operator*() const { return *m_ptr; }
    T* Get() const { return m_ptr; }
    [[nodiscard]] AllocatorBase* GetAllocator() const { return m_allocator; }

    /** Returns a non-owning Ref wrapper around the managed object. */
    Ref<T> ToRef() { return Ref<T>(m_ptr); }
    /** Returns a non-owning const Ref wrapper around the managed object. */
    Ref<const T> ToRef() const { return Ref<const T>(m_ptr); }

    void Reset()
    {
        if (m_ptr != nullptr)
        {
            m_destroy(m_allocator, m_owned);
        }
        Forget();
    }

    [[nodiscard]] bool IsValid() const { return m_ptr != nullptr; }

    explicit operator bool() const { return IsValid(); }

    bool operator==(const ScopePtr& other) const { return m_ptr == other.m_ptr; }
    bool operator==(const T* ptr) const { return m_ptr == ptr; }
    bool operator==(decltype(nullptr)) const { return m_ptr == nullptr; }

private:
    template <typename U>
    friend class ScopePtr;

    void Forget()
    {
        m_ptr = nullptr;
        m_owned = nullptr;
        m_destroy = nullptr;
        m_allocator = nullptr;
    }

    T* m_ptr = nullptr;
    // The object at the address it was made at, and what destroys it as the type it was made as.
    void* m_owned = nullptr;
    Impl::DestroyFunction m_destroy = nullptr;
    AllocatorBase* m_allocator = nullptr;
};

/**
 * Create a ScopePtr that owns a newly constructed object.
 * @tparam Base Type stored in the ScopePtr.
 * @tparam Derived Actual type to construct. Must be convertible to Base*. Defaults to Base.
 * @tparam Args Constructor argument types.
 * @param allocator Allocator used for the object. If nullptr, the default allocator is used.
 * @param args Arguments forwarded to the constructor of Derived.
 * @return ScopePtr<Base> owning the newly constructed Derived object, or an invalid ScopePtr when the allocator could not supply
 *         storage.
 */
template <typename Base, typename Derived = Base, typename... Args>
    requires Convertible<Derived*, Base*>
ScopePtr<Base> MakeScoped(AllocatorBase* allocator, Args&&... args)
{
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    Derived* object = New<Derived>(allocator, std::forward<Args>(args)...);
    return ScopePtr<Base>(allocator, object);
}

}  // namespace Opal
