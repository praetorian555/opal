#pragma once

#include <atomic>

#include "opal/export.h"
#include "opal/type-traits.h"
#include "opal/types.h"

namespace Opal
{

/**
 * How an atomic operation orders the memory accesses around it.
 *
 * Relaxed orders nothing but the operation itself. Acquire on a read makes every write the matching release was ordered
 * before visible to this thread. Release on a write publishes everything this thread did before it. AcqRel is both, for
 * read-modify-write operations. SeqCst adds a single total order across all SeqCst operations in the program.
 */
enum class MemoryOrder : u8
{
    Relaxed,
    Acquire,
    Release,
    AcqRel,
    SeqCst
};

namespace Impl
{

constexpr std::memory_order ToStdMemoryOrder(MemoryOrder order)
{
    switch (order)
    {
        case MemoryOrder::Relaxed:
            return std::memory_order_relaxed;
        case MemoryOrder::Acquire:
            return std::memory_order_acquire;
        case MemoryOrder::Release:
            return std::memory_order_release;
        case MemoryOrder::AcqRel:
            return std::memory_order_acq_rel;
        case MemoryOrder::SeqCst:
            break;
    }
    return std::memory_order_seq_cst;
}

}  // namespace Impl

/**
 * A value that several threads may read and write at once without tearing or a data race.
 *
 * The memory order is a template argument rather than a function argument so that it is a constant in every build,
 * including an unoptimised one.
 * @tparam T Type of the value. Must be trivially copyable and no wider than a machine word.
 */
template <typename T>
    requires IsPOD<T> && (sizeof(T) <= 8)
class Atomic
{
public:
    using value_type = T;

    /** True if operations on this type are lock free on every platform the library supports. */
    static constexpr bool k_is_always_lock_free = std::atomic<T>::is_always_lock_free;

    Atomic() = default;
    constexpr Atomic(T value) : m_value(value) {}

    Atomic(const Atomic&) = delete;
    Atomic& operator=(const Atomic&) = delete;
    Atomic(Atomic&&) = delete;
    Atomic& operator=(Atomic&&) = delete;

    ~Atomic() = default;

    /**
     * Read the value.
     * @tparam k_order Order to read with. Release and AcqRel do not apply to a read.
     * @return The value at the moment of the read.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T Load() const
    {
        static_assert(k_order != MemoryOrder::Release && k_order != MemoryOrder::AcqRel, "A load cannot release");
        return m_value.load(Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Write the value.
     * @tparam k_order Order to write with. Acquire and AcqRel do not apply to a write.
     * @param value The value to write.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    void Store(T value)
    {
        static_assert(k_order != MemoryOrder::Acquire && k_order != MemoryOrder::AcqRel, "A store cannot acquire");
        m_value.store(value, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Write the value and read what was there before, in one step.
     * @param value The value to write.
     * @return The value that was there before.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T Exchange(T value)
    {
        return m_value.exchange(value, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Write desired only if the current value is expected, in one step.
     * @tparam k_success Order to apply when the write happens.
     * @tparam k_failure Order to apply when it does not. Cannot release.
     * @param in_out_expected The value to compare against. On failure it is overwritten with what was actually there.
     * @param desired The value to write.
     * @return True if the write happened.
     */
    template <MemoryOrder k_success = MemoryOrder::SeqCst, MemoryOrder k_failure = MemoryOrder::SeqCst>
    bool CompareExchangeStrong(T& in_out_expected, T desired)
    {
        static_assert(k_failure != MemoryOrder::Release && k_failure != MemoryOrder::AcqRel, "A failed compare exchange cannot release");
        return m_value.compare_exchange_strong(in_out_expected, desired, Impl::ToStdMemoryOrder(k_success), Impl::ToStdMemoryOrder(k_failure));
    }

    /**
     * Write desired only if the current value is expected, in one step. May fail even when the values match, so it is
     * only useful inside a loop, where it is cheaper than CompareExchangeStrong on some platforms.
     * @tparam k_success Order to apply when the write happens.
     * @tparam k_failure Order to apply when it does not. Cannot release.
     * @param in_out_expected The value to compare against. On failure it is overwritten with what was actually there.
     * @param desired The value to write.
     * @return True if the write happened.
     */
    template <MemoryOrder k_success = MemoryOrder::SeqCst, MemoryOrder k_failure = MemoryOrder::SeqCst>
    bool CompareExchangeWeak(T& in_out_expected, T desired)
    {
        static_assert(k_failure != MemoryOrder::Release && k_failure != MemoryOrder::AcqRel, "A failed compare exchange cannot release");
        return m_value.compare_exchange_weak(in_out_expected, desired, Impl::ToStdMemoryOrder(k_success), Impl::ToStdMemoryOrder(k_failure));
    }

    /**
     * Add to the value and read what was there before, in one step.
     * @param operand The amount to add.
     * @return The value that was there before.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T FetchAdd(T operand)
        requires Integral<T>
    {
        return m_value.fetch_add(operand, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Subtract from the value and read what was there before, in one step.
     * @param operand The amount to subtract.
     * @return The value that was there before.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T FetchSub(T operand)
        requires Integral<T>
    {
        return m_value.fetch_sub(operand, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Bitwise-and the value with operand and read what was there before, in one step.
     * @param operand The bits to keep.
     * @return The value that was there before.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T FetchAnd(T operand)
        requires Integral<T>
    {
        return m_value.fetch_and(operand, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Bitwise-or the value with operand and read what was there before, in one step.
     * @param operand The bits to set.
     * @return The value that was there before.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T FetchOr(T operand)
        requires Integral<T>
    {
        return m_value.fetch_or(operand, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Bitwise-xor the value with operand and read what was there before, in one step.
     * @param operand The bits to flip.
     * @return The value that was there before.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    T FetchXor(T operand)
        requires Integral<T>
    {
        return m_value.fetch_xor(operand, Impl::ToStdMemoryOrder(k_order));
    }

    /**
     * Block until the value differs from old_value, then return. May also return without the value having changed, so
     * callers must re-check the condition in a loop.
     * @tparam k_order Order to read with. Release and AcqRel do not apply to a read.
     * @param old_value The value to wait away from.
     */
    template <MemoryOrder k_order = MemoryOrder::SeqCst>
    void Wait(T old_value) const
    {
        static_assert(k_order != MemoryOrder::Release && k_order != MemoryOrder::AcqRel, "A wait cannot release");
        m_value.wait(old_value, Impl::ToStdMemoryOrder(k_order));
    }

    /** Wake one thread waiting on this value. */
    void NotifyOne() { m_value.notify_one(); }

    /** Wake every thread waiting on this value. */
    void NotifyAll() { m_value.notify_all(); }

    /**
     * Address of the underlying value, for handing to a platform wait primitive such as futex or WaitOnAddress.
     * @return Address of the value.
     * @note Only for that purpose. Reading or writing through this pointer is a data race, since it bypasses every
     *       guarantee this type exists to provide.
     */
    T* GetStorageAddress()
    {
        static_assert(sizeof(std::atomic<T>) == sizeof(T), "Atomic storage is not the value it holds");
        static_assert(alignof(std::atomic<T>) >= alignof(T), "Atomic storage is underaligned for the value it holds");
        return reinterpret_cast<T*>(&m_value);
    }

private:
    std::atomic<T> m_value;
};

/**
 * Order the memory accesses on either side of this point without tying them to one atomic value, both in the compiler and in the
 * hardware. A SeqCst fence on each of two threads that each write one value and then read the other guarantees that at least
 * one of them sees the other's write.
 * @tparam k_order How strongly to order. Relaxed orders nothing.
 */
template <MemoryOrder k_order = MemoryOrder::SeqCst>
void CompilerAndHardwareFence()
{
    std::atomic_thread_fence(Impl::ToStdMemoryOrder(k_order));
}

/**
 * Stop the compiler from moving memory accesses across this point. Emits no instruction, so it orders nothing against other
 * threads by itself, only against code that interrupts this one: a signal handler, or AsymmetricThreadFenceHeavy on another
 * thread.
 * @tparam k_order How strongly to order. Relaxed orders nothing.
 */
template <MemoryOrder k_order = MemoryOrder::SeqCst>
void CompilerFence()
{
    std::atomic_signal_fence(Impl::ToStdMemoryOrder(k_order));
}

namespace Impl
{
/** Set once AsymmetricThreadFenceHeavy is known to work, after which the light half may skip its hardware fence. */
extern OPAL_API Atomic<bool> g_asymmetric_fence_ready;
}  // namespace Impl

/**
 * The cheap half of an asymmetric fence. Between two threads that each write one value and then read the other, one calling
 * this and the other AsymmetricThreadFenceHeavy, at least one of them sees the other's write, as with a SeqCst fence on both.
 * Meant for the side that runs often, paired with a heavy fence on the side that runs rarely.
 */
inline void AsymmetricThreadFenceLight()
{
#if defined(OPAL_PLATFORM_WINDOWS)
    // The heavy half cannot fail on Windows, so there is nothing to fall back from.
    CompilerFence();
#else
    if (Impl::g_asymmetric_fence_ready.Load<MemoryOrder::Relaxed>())
    {
        CompilerFence();
    }
    else
    {
        CompilerAndHardwareFence();
    }
#endif
}

/**
 * The expensive half of an asymmetric fence, pairing with AsymmetricThreadFenceLight on other threads. Takes microseconds and
 * briefly interrupts the other threads of the process, so it belongs on a path that is about to block anyway.
 */
OPAL_API void AsymmetricThreadFenceHeavy();

}  // namespace Opal
