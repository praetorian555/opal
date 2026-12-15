#pragma once

#include "opal/allocator.h"
#include "opal/assert.h"
#include "opal/container/expected.h"
#include "opal/error-codes.h"
#include "opal/threading/atomic.h"

namespace Opal
{

enum class ThreadingPolicy : u8
{
    ThreadSafe,
    SingleThread,
};

namespace Impl
{

template <ThreadingPolicy Policy>
struct RefCountType;

template <>
struct RefCountType<ThreadingPolicy::ThreadSafe>
{
    using Type = Atomic<size_t>;

    static void Store(Type* refcount, size_t value) { refcount->Store<MemoryOrder::Relaxed>(value); }
    static void Increment(Type* refcount) { refcount->FetchAdd<MemoryOrder::Relaxed>(1); }
    static size_t DecrementAndGet(Type* refcount) { return refcount->FetchSub<MemoryOrder::AcqRel>(1); }
};

template <>
struct RefCountType<ThreadingPolicy::SingleThread>
{
    using Type = size_t;

    static void Store(Type* refcount, size_t value) { *refcount = value; }
    static void Increment(Type* refcount) { ++(*refcount); }
    static size_t DecrementAndGet(Type* refcount)
    {
        const size_t prev = *refcount;
        --(*refcount);
        return prev;
    }
};

/** Shared by every owner of one object: the count, and the object as it was made, which is what the last owner destroys. */
template <ThreadingPolicy Policy>
struct SharedControlBlock
{
    typename RefCountType<Policy>::Type refcount;
    void* object = nullptr;
    DestroyFunction destroy = nullptr;
};

}  // namespace Impl

/**
 * Reference counting wrapper around objects of the desired type.
 *
 * The wrapped object is constructed when the shared pointer is created. When the last shared pointer
 * that refers to the same object is destroyed or reset, the object is destroyed as well.
 *
 * Copy construction and copy assignment are deleted. Use Clone() to create a new shared pointer that
 * shares ownership. Move construction and move assignment are supported.
 *
 * @tparam T Object type stored inside the shared pointer.
 * @tparam Policy Threading policy that controls how reference counting is performed. When set to
 *         ThreadingPolicy::ThreadSafe (the default), the reference count is an atomic variable and
 *         the allocator must be thread-safe. When set to ThreadingPolicy::SingleThread, the reference
 *         count is a plain integer, avoiding the overhead of atomic operations.
 */
template <typename T, ThreadingPolicy Policy = ThreadingPolicy::ThreadSafe>
class SharedPtr
{
    using RefCountOps = Impl::RefCountType<Policy>;
    using ControlBlock = Impl::SharedControlBlock<Policy>;

public:
    /** Default constructor. Creates an invalid shared pointer that holds no object. */
    SharedPtr() = default;

    /**
     * Constructs a shared pointer and the managed object in-place.
     * If the object or the reference count cannot be allocated, the shared pointer is left invalid and owns nothing.
     * @param allocator Allocator used for the object and reference count. If nullptr, the default allocator is used.
     * @param args Arguments forwarded to the constructor of T.
     * A ThreadSafe policy with an allocator that is not thread-safe is a contract violation.
     */
    template <typename... Args>
    explicit SharedPtr(AllocatorBase* allocator, Args&&... args)
    {
        allocator = ResolveAllocator(allocator);
        T* object = New<T>(allocator, std::forward<Args>(args)...);
        if (object != nullptr) [[likely]]
        {
            Adopt(allocator, object);
        }
    }

    /**
     * Constructs a shared pointer that takes ownership of an existing raw pointer.
     * If the object pointer is nullptr, or the reference count cannot be allocated, the shared pointer is left invalid. In the
     * second case the object is destroyed, so ownership is not leaked.
     * @param allocator Allocator used for the reference count and for destroying the object. If nullptr, the default
     *        allocator is used.
     * @param object Raw pointer to the object to manage. Must have been made by New<U> with the same allocator. It is destroyed
     *        as a U, so a SharedPtr of a base class owns an object of a derived class correctly whether or not the base has a
     *        virtual destructor or comes first among the bases.
     * A ThreadSafe policy with an allocator that is not thread-safe is a contract violation.
     */
    template <typename U>
        requires Convertible<U*, T*>
    SharedPtr(AllocatorBase* allocator, U* object)
    {
        if (object != nullptr)
        {
            Adopt(ResolveAllocator(allocator), object);
        }
    }

    /**
     * Construct an object and return the SharedPtr that owns it, for a caller that passes a failed allocation on or ends on it.
     * @tparam Derived Type to construct. Must be convertible to T*. Defaults to T.
     * @param allocator Allocator used for the object and reference count. If nullptr, the default allocator is used.
     * @param args Arguments forwarded to the constructor of Derived.
     * @return The pointer, never invalid, or ErrorCode::OutOfMemory when the object or its reference count could not be
     *         allocated. In the second case the object is destroyed.
     * A ThreadSafe policy with an allocator that is not thread-safe is a contract violation.
     */
    template <typename Derived = T, typename... Args>
        requires Convertible<Derived*, T*>
    [[nodiscard]] static Expected<SharedPtr, ErrorCode> Create(AllocatorBase* allocator, Args&&... args)
    {
        allocator = ResolveAllocator(allocator);
        Derived* object = New<Derived>(allocator, std::forward<Args>(args)...);
        if (object == nullptr) [[unlikely]]
        {
            return ErrorCode::OutOfMemory;
        }
        SharedPtr pointer;
        pointer.Adopt(allocator, object);
        if (pointer.m_control == nullptr) [[unlikely]]
        {
            return ErrorCode::OutOfMemory;
        }
        return Move(pointer);
    }

    /** Destructor. Decrements the reference count and destroys the managed object if this was the last owner. */
    ~SharedPtr() { Reset(); }

    SharedPtr(const SharedPtr&) = delete;
    SharedPtr& operator=(const SharedPtr&) = delete;

    /** Move constructor. Transfers ownership from other, leaving other in an invalid state. */
    SharedPtr(SharedPtr&& other) noexcept : m_object(other.m_object), m_allocator(other.m_allocator), m_control(other.m_control)
    {
        other.m_object = nullptr;
        other.m_allocator = nullptr;
        other.m_control = nullptr;
    }

    /**
     * Converting move constructor. Transfers ownership from a SharedPtr of a convertible type.
     * Both shared pointers must use the same threading policy.
     * @tparam U Source type, must be convertible to T*.
     */
    template <typename U>
        requires Convertible<U*, T*>
    explicit SharedPtr(SharedPtr<U, Policy>&& other) noexcept
        : m_object(static_cast<T*>(other.m_object)), m_allocator(other.m_allocator), m_control(other.m_control)
    {
        other.m_object = nullptr;
        other.m_allocator = nullptr;
        other.m_control = nullptr;
    }

    /** Move assignment operator. Releases the current object (if any) and transfers ownership from other. */
    SharedPtr& operator=(SharedPtr&& other) noexcept
    {
        if (*this == other)
        {
            return *this;
        }
        Reset();
        m_object = other.m_object;
        m_control = other.m_control;
        m_allocator = other.m_allocator;
        other.m_object = nullptr;
        other.m_control = nullptr;
        other.m_allocator = nullptr;
        return *this;
    }

    /** Returns a raw pointer to the managed object. */
    T* operator->() { return m_object; }
    /** Returns a const raw pointer to the managed object. */
    const T* operator->() const { return m_object; }

    /**
     * Creates a new SharedPtr that shares ownership of the managed object. The reference count is incremented.
     * If this shared pointer is invalid, the returned clone is also invalid.
     * @param allocator Ignored. The managed object can only be freed by the allocator that originally created it.
     *        This parameter exists for API compatibility with Opal::Clone(source, allocator).
     * @return A new SharedPtr that points to the same object.
     */
    SharedPtr Clone([[maybe_unused]] AllocatorBase* allocator = nullptr) const
    {
        SharedPtr clone;
        if (!IsValid())
        {
            return clone;
        }
        clone.m_object = m_object;
        clone.m_control = m_control;
        RefCountOps::Increment(&m_control->refcount);
        clone.m_allocator = m_allocator;
        return clone;
    }

    /**
     * Releases ownership of the managed object. If this was the last owner, the object is destroyed.
     * After this call, the shared pointer is in an invalid state.
     */
    void Reset()
    {
        if (m_control != nullptr && RefCountOps::DecrementAndGet(&m_control->refcount) == 1)
        {
            m_control->destroy(m_allocator, m_control->object);
            Delete(m_allocator, m_control);
        }
        m_object = nullptr;
        m_control = nullptr;
        m_allocator = nullptr;
    }

    /**
     * Checks whether this shared pointer manages a valid object.
     * @return True if the managed object pointer is not nullptr.
     */
    [[nodiscard]] bool IsValid() const { return m_object != nullptr; }

    /**
     * Compares two shared pointers for equality based on the managed object pointer.
     * Two shared pointers are equal if they point to the same object.
     */
    bool operator==(const SharedPtr& other) const { return m_object == other.m_object; }

    /** Returns a raw pointer to the managed object. */
    T* Get() { return m_object; }
    /** Returns a const raw pointer to the managed object. */
    const T* Get() const { return m_object; }

    /** Returns a Ref wrapper around the managed object. */
    Ref<T> GetRef() { return Ref<T>(m_object); }
    /** Returns a const Ref wrapper around the managed object. */
    Ref<const T> GetRef() const { return Ref<const T>(m_object); }

    /** Returns a non-owning Ref wrapper around the managed object. */
    Ref<T> ToRef() { return Ref<T>(m_object); }
    /** Returns a non-owning const Ref wrapper around the managed object. */
    Ref<const T> ToRef() const { return Ref<const T>(m_object); }

private:
    template <typename U, ThreadingPolicy P>
    friend class SharedPtr;

    /** Substitute the default allocator for nullptr, and reject an allocator the threading policy cannot use. */
    static AllocatorBase* ResolveAllocator(AllocatorBase* allocator)
    {
        if (allocator == nullptr)
        {
            allocator = GetDefaultAllocator();
        }
        if constexpr (Policy == ThreadingPolicy::ThreadSafe)
        {
            OPAL_VERIFY(allocator->IsThreadSafe(), "A thread-safe SharedPtr needs a thread-safe allocator");
        }
        return allocator;
    }

    /** Take ownership of a non-null object made as a U. Destroys it and stays invalid when the control block cannot be allocated. */
    template <typename U>
    void Adopt(AllocatorBase* allocator, U* object)
    {
        m_control = New<ControlBlock>(allocator);
        if (m_control == nullptr) [[unlikely]]
        {
            Delete(allocator, object);
            return;
        }
        m_control->object = const_cast<void*>(static_cast<const void*>(object));
        m_control->destroy = &Impl::DestroyAs<U>;
        RefCountOps::Store(&m_control->refcount, 1);
        m_object = static_cast<T*>(object);
        m_allocator = allocator;
    }

    T* m_object = nullptr;
    AllocatorBase* m_allocator = nullptr;
    ControlBlock* m_control = nullptr;
};

/**
 * Constructs an object of type Derived and returns a SharedPtr<Base>.
 * Useful for creating shared pointers to polymorphic types without manual New/cast.
 * @tparam Base Base type for the returned SharedPtr.
 * @tparam Derived Derived type to construct. Must be convertible to Base*. Defaults to Base.
 * @tparam Policy Threading policy for the SharedPtr.
 * @param allocator Allocator used for the object and reference count. If nullptr, the default allocator is used.
 * @param args Arguments forwarded to the constructor of Derived.
 * @return SharedPtr<Base, Policy> owning the newly constructed Derived object, or an invalid SharedPtr when the object or its
 *         reference count could not be allocated.
 * A ThreadSafe policy with an allocator that is not thread-safe is a contract violation.
 */
template <typename Base, typename Derived = Base, ThreadingPolicy Policy = ThreadingPolicy::ThreadSafe, typename... Args>
    requires Convertible<Derived*, Base*>
SharedPtr<Base, Policy> MakeShared(AllocatorBase* allocator, Args&&... args)
{
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    Derived* object = New<Derived>(allocator, std::forward<Args>(args)...);
    return SharedPtr<Base, Policy>(allocator, object);
}

}  // namespace Opal
