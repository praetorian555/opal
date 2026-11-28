#pragma once

#include <atomic>

#include "test-helpers.h"

#include "opal/allocator.h"
#include "opal/logging.h"

/** Which allocations a FailingAllocator refuses. */
enum class AllocationFailure : Opal::u8
{
    /** The one at the index and every one after it, as when a budget runs out. */
    FromIndex,
    /** Only the one at the index, as when memory is short for a moment. */
    OnlyAtIndex,
};

/**
 * Passes allocations through to the heap except the one with index `fail_at`, counting from zero, which it refuses by returning
 * null, and with AllocationFailure::FromIndex every one after it as well. It counts the blocks it handed out and has not had back,
 * so a test can check that nothing is left over once the objects that used it are gone. It can be used from more than one thread.
 */
struct FailingAllocator final : Opal::AllocatorBase
{
    explicit FailingAllocator(Opal::u64 fail_at = ~Opal::u64{}, AllocationFailure failure = AllocationFailure::FromIndex)
        : AllocatorBase("FailingAllocator"), m_fail_at(fail_at), m_failure(failure)
    {
    }

    void* Alloc(Opal::u64 size, Opal::u64 alignment) override
    {
        const Opal::u64 index = m_allocation_count.fetch_add(1);
        const Opal::u64 fail_at = m_fail_at.load();
        if (index == fail_at || (m_failure == AllocationFailure::FromIndex && index > fail_at))
        {
            m_has_failed.store(true);
            return nullptr;
        }
        void* memory = m_inner.Alloc(size, alignment);
        if (memory != nullptr)
        {
            m_live_count.fetch_add(1);
        }
        return memory;
    }

    void Free(void* ptr) override
    {
        if (ptr != nullptr)
        {
            m_live_count.fetch_sub(1);
            m_inner.Free(ptr);
        }
    }

    [[nodiscard]] bool IsThreadSafe() const override { return true; }

    /** Lets the next `count` allocations through and refuses the one after them, as if a budget were topped up. */
    void AllowNext(Opal::u64 count) { m_fail_at.store(m_allocation_count.load() + count); }

    /** @return How many allocations were asked for, failed ones included. */
    [[nodiscard]] Opal::u64 GetAllocationCount() const { return m_allocation_count.load(); }

    /** @return How many blocks were handed out and not given back. */
    [[nodiscard]] Opal::i64 GetLiveCount() const { return m_live_count.load(); }

    /** @return Whether an allocation was refused. */
    [[nodiscard]] bool HasFailed() const { return m_has_failed.load(); }

private:
    Opal::MallocAllocator m_inner;
    std::atomic<Opal::u64> m_fail_at = 0;
    AllocationFailure m_failure = AllocationFailure::FromIndex;
    std::atomic<Opal::u64> m_allocation_count = 0;
    std::atomic<Opal::i64> m_live_count = 0;
    std::atomic<bool> m_has_failed = false;
};

/** One pass of CheckEachAllocationFailing, with the one kind of failure. */
template <typename Operation>
void CheckEachAllocationFailingOnce(Operation& operation, AllocationFailure failure, Opal::u64 max_runs)
{
    for (Opal::u64 fail_at = 0; fail_at < max_runs; ++fail_at)
    {
        FailingAllocator allocator(fail_at, failure);
        bool succeeded = false;
        {
            ScopedDefaultAllocator default_allocator(&allocator);
            succeeded = operation(allocator);
        }
        INFO("Run with allocation " << fail_at << (failure == AllocationFailure::FromIndex ? " and every one after it" : " alone")
                                    << " failing");
        REQUIRE(allocator.GetLiveCount() == 0);
        if (!allocator.HasFailed())
        {
            REQUIRE(succeeded);
            return;
        }
        REQUIRE_FALSE(succeeded);
    }
    FAIL("The operation was still allocating after " << max_runs << " runs");
}

/**
 * Run `operation` with its first allocation failing, then its second, and so on, until a run has no allocation fail; first with
 * every allocation after the failed one failing too, then with only the one failing. The operation gets the FailingAllocator,
 * which is also the default allocator for the length of each run, and returns whether it succeeded. It builds whatever it uses
 * inside itself, so that everything it allocated is given back by the time it returns.
 *
 * Checks that a run in which an allocation failed reports failure, that the run in which none failed succeeds, and that no run
 * leaves memory behind. The operation checks for itself what a failure has to leave the objects it touched as. The global logger
 * is made before the first run, so that it does not take its memory from a run's allocator.
 */
template <typename Operation>
void CheckEachAllocationFailing(Operation&& operation, Opal::u64 max_runs = 100'000)
{
    (void)Opal::GetLogger();
    for (const AllocationFailure failure : {AllocationFailure::FromIndex, AllocationFailure::OnlyAtIndex})
    {
        CheckEachAllocationFailingOnce(operation, failure, max_runs);
    }
}
