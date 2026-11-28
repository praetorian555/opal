#include "test-helpers.h"

#include <stdexcept>
#include <thread>

#include "opal/allocator.h"
#include "opal/exceptions.h"
#include "opal/threading/thread.h"

TEST_CASE("Malloc allocator", "[Allocator]")
{
    Opal::MallocAllocator allocator;

    SECTION("Basic alloc and free")
    {
        void* memory = allocator.Alloc(16, 16);
        REQUIRE(memory != nullptr);
        allocator.Free(memory);
    }
    SECTION("Alignment is respected")
    {
        constexpr Opal::u64 alignments[] = {8, 16, 32, 64, 128, 256};
        for (Opal::u64 alignment : alignments)
        {
            void* memory = allocator.Alloc(1, alignment);
            REQUIRE(memory != nullptr);
            REQUIRE(reinterpret_cast<Opal::u64>(memory) % alignment == 0);
            allocator.Free(memory);
        }
    }
    SECTION("Alignment with various sizes")
    {
        constexpr Opal::u64 sizes[] = {1, 3, 7, 13, 100, 1000};
        for (Opal::u64 size : sizes)
        {
            void* memory = allocator.Alloc(size, 64);
            REQUIRE(memory != nullptr);
            REQUIRE(reinterpret_cast<Opal::u64>(memory) % 64 == 0);
            allocator.Free(memory);
        }
    }
}

TEST_CASE("System memory allocator", "[Allocator]")
{
    SECTION("Working allocator")
    {
        Opal::SystemMemoryAllocator* allocator = nullptr;
        const Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(100), .commit_step_size = OPAL_MB(100)};
        REQUIRE_NOTHROW(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
        REQUIRE(allocator != nullptr);
        REQUIRE(strcmp(allocator->GetName(), "System Memory Allocator") == 0);
        REQUIRE(allocator->GetCommitedSize() == OPAL_MB(100));

        const Opal::u64 page_size = allocator->GetPageSize();
        REQUIRE(page_size > 0);
        void* first_alloc = nullptr;
        REQUIRE_NOTHROW(first_alloc = allocator->Alloc(16, 16));
        REQUIRE(first_alloc != nullptr);
        REQUIRE(reinterpret_cast<Opal::u64>(first_alloc) % page_size == 0);
        void* second_alloc = nullptr;
        REQUIRE_NOTHROW(second_alloc = allocator->Alloc(16, 16));
        REQUIRE(second_alloc != nullptr);
        REQUIRE(reinterpret_cast<Opal::u64>(second_alloc) % page_size == 0);
        REQUIRE(reinterpret_cast<Opal::u64>(first_alloc) + page_size == reinterpret_cast<Opal::u64>(second_alloc));
        allocator->Reset();

        first_alloc = nullptr;
        REQUIRE_NOTHROW(first_alloc = allocator->Alloc(OPAL_MB(150), 16));
        REQUIRE(first_alloc != nullptr);
        REQUIRE(allocator->GetCommitedSize() == OPAL_MB(200));
        REQUIRE(allocator->Commit(OPAL_MB(50)) == Opal::ErrorCode::Success);
        REQUIRE(allocator->GetCommitedSize() == OPAL_MB(250));

        delete allocator;
    }
    SECTION("Invalid reserved size")
    {
        Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = 0, .bytes_to_initially_alloc = OPAL_MB(100), .commit_step_size = OPAL_MB(100)};
        Opal::SystemMemoryAllocator* allocator = nullptr;
        REQUIRE_CONTRACT_VIOLATION(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
        delete allocator;
    }
    SECTION("Initial commit size larger than reserved size")
    {
        Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = OPAL_MB(100), .bytes_to_initially_alloc = OPAL_MB(150), .commit_step_size = OPAL_MB(100)};
        Opal::SystemMemoryAllocator* allocator = nullptr;
        REQUIRE_CONTRACT_VIOLATION(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
        delete allocator;
    }
    SECTION("Growing beyond initial commit")
    {
        Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = OPAL_MB(10), .bytes_to_initially_alloc = OPAL_KB(4), .commit_step_size = OPAL_KB(4)};
        Opal::SystemMemoryAllocator* allocator = nullptr;
        REQUIRE_NOTHROW(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
        REQUIRE(allocator != nullptr);

        const Opal::u64 initial_committed = allocator->GetCommitedSize();
        REQUIRE(allocator->Commit(OPAL_KB(8)) == Opal::ErrorCode::Success);
        REQUIRE(allocator->GetCommitedSize() > initial_committed);

        // Write to memory beyond the initial commit region
        Opal::u8* mem = static_cast<Opal::u8*>(allocator->GetMemory());
        const Opal::u64 offset = initial_committed;
        mem[offset] = 0xAB;
        mem[offset + 1] = 0xCD;
        REQUIRE(mem[offset] == 0xAB);
        REQUIRE(mem[offset + 1] == 0xCD);

        delete allocator;
    }
    SECTION("Not enough reserved memory")
    {
        Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = OPAL_MB(10), .bytes_to_initially_alloc = OPAL_MB(1), .commit_step_size = OPAL_MB(1)};
        Opal::SystemMemoryAllocator* allocator = nullptr;
        REQUIRE_NOTHROW(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
        REQUIRE(allocator != nullptr);

        const Opal::u64 committed_before = allocator->GetCommitedSize();
        void* first_alloc = nullptr;
        REQUIRE_NOTHROW(first_alloc = allocator->Alloc(OPAL_MB(15), 16));
        REQUIRE(first_alloc == nullptr);
        REQUIRE(allocator->GetCommitedSize() == committed_before);
        REQUIRE(allocator->Commit(OPAL_MB(15)) == Opal::ErrorCode::OutOfMemory);

        delete allocator;
    }
    SECTION("Failed reservation")
    {
        // More than the address space holds. On the web a size past 2^53 does not fail: heap growth cannot take it as a number.
#if defined(OPAL_PLATFORM_WEB)
        constexpr Opal::u64 k_too_much = Opal::u64{1} << 40;
#else
        constexpr Opal::u64 k_too_much = Opal::u64{1} << 62;
#endif
        Opal::SystemMemoryAllocatorDesc desc{.bytes_to_reserve = k_too_much, .bytes_to_initially_alloc = 0, .commit_step_size = OPAL_MB(1)};
        Opal::SystemMemoryAllocator allocator("System Memory Allocator", desc);
        REQUIRE_FALSE(allocator.IsValid());
        REQUIRE(allocator.GetMemory() == nullptr);
        REQUIRE(allocator.Alloc(64, 16) == nullptr);
        REQUIRE(allocator.Commit(OPAL_KB(4)) == Opal::ErrorCode::OutOfMemory);
        REQUIRE(allocator.GetCommitedSize() == 0);
    }
    SECTION("Failed reservation in a linear allocator")
    {
#if defined(OPAL_PLATFORM_WEB)
        constexpr Opal::u64 k_too_much = Opal::u64{1} << 40;
#else
        constexpr Opal::u64 k_too_much = Opal::u64{1} << 62;
#endif
        Opal::SystemMemoryAllocatorDesc desc{.bytes_to_reserve = k_too_much, .bytes_to_initially_alloc = 0, .commit_step_size = OPAL_MB(1)};
        Opal::LinearAllocator allocator("Linear Allocator", desc);
        REQUIRE_FALSE(allocator.IsValid());
        REQUIRE(allocator.Alloc(64, 16) == nullptr);
    }
}

TEST_CASE("Linear allocator", "[Allocator]")
{
    const Opal::SystemMemoryAllocatorDesc desc{
        .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(100), .commit_step_size = OPAL_MB(100)};
    Opal::LinearAllocator* allocator = nullptr;
    REQUIRE_NOTHROW(allocator = new Opal::LinearAllocator("Linear Allocator", desc));
    void* memory = allocator->Alloc(16, 8);
    REQUIRE(memory != nullptr);
    allocator->Free(memory);
    allocator->Reset();
    void* memory2 = allocator->Alloc(1024, 8);
    REQUIRE(memory2 != nullptr);
    REQUIRE(memory == memory2);
    delete allocator;
}

TEST_CASE("Null allocator", "[Allocator]")
{
    Opal::NullAllocator allocator;
    void* memory = nullptr;
    REQUIRE_NOTHROW(memory = allocator.Alloc(16, 16));
    REQUIRE(memory == nullptr);
    allocator.Free(memory);
}

TEST_CASE("Default allocator", "[Allocator]")
{
    // MallocAllocator is pushed in main-test.cpp before tests run.
    Opal::AllocatorBase* allocator = Opal::GetDefaultAllocator();
    REQUIRE(strcmp(allocator->GetName(), "MallocAllocator") == 0);
    void* memory = allocator->Alloc(16, 16);
    REQUIRE(memory != nullptr);
    allocator->Free(memory);

    const Opal::SystemMemoryAllocatorDesc desc{
        .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(100), .commit_step_size = OPAL_MB(100)};
    Opal::LinearAllocator* linear_allocator = nullptr;
    REQUIRE_NOTHROW(linear_allocator = new Opal::LinearAllocator("Linear Allocator", desc));
    Opal::PushDefault pd(linear_allocator);
    allocator = Opal::GetDefaultAllocator();
    REQUIRE(strcmp(allocator->GetName(), "Linear Allocator") == 0);
    void* memory2 = allocator->Alloc(16, 16);
    REQUIRE(memory2 != nullptr);
    REQUIRE(memory != memory2);

    Opal::MallocAllocator malloc_allocator;
    Opal::PushDefault pd2(&malloc_allocator);
    allocator = Opal::GetDefaultAllocator();
    REQUIRE(strcmp(allocator->GetName(), "MallocAllocator") == 0);
    void* memory3 = allocator->Alloc(16, 16);
    REQUIRE(memory3 != nullptr);
    allocator->Free(memory3);
    delete linear_allocator;
}

TEST_CASE("New and delete", "[Allocator]")
{
    Opal::SystemMemoryAllocator* allocator = nullptr;
    const Opal::SystemMemoryAllocatorDesc desc{
        .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(100), .commit_step_size = OPAL_MB(100)};
    REQUIRE_NOTHROW(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
    Opal::PushDefault pd(allocator);
    int* a = Opal::New<int>(Opal::GetDefaultAllocator(), 5);
    REQUIRE(a != nullptr);
    REQUIRE(*a == 5);
    Opal::Delete(Opal::GetDefaultAllocator(), a);

    int* b = Opal::New<int, 32>(Opal::GetDefaultAllocator(), 10);
    REQUIRE(b != nullptr);
    REQUIRE(*b == 10);
    REQUIRE(reinterpret_cast<Opal::u64>(b) % 32 == 0);
    Opal::Delete(Opal::GetDefaultAllocator(), b);
    delete allocator;
}

namespace
{
struct Tracked
{
    virtual ~Tracked() { ++s_destroyed; }
    static inline Opal::i32 s_destroyed = 0;
};
}  // namespace

TEST_CASE("Delete of nullptr does nothing", "[Allocator]")
{
    Opal::Delete(Opal::GetDefaultAllocator(), static_cast<Tracked*>(nullptr));
    Opal::Delete(nullptr, static_cast<Tracked*>(nullptr));
    REQUIRE(Tracked::s_destroyed == 0);
}

TEST_CASE("ScratchAsDefault", "[Allocator]")
{
    Opal::LinearAllocator linear_allocator("Linear Allocator");
    Opal::PushScratchAllocator(&linear_allocator);
    Opal::LinearAllocator* scratch = Opal::GetScratchAllocator();

    SECTION("Pushes scratch as default and pops on destroy")
    {
        Opal::AllocatorBase* original_default = Opal::GetDefaultAllocator();
        {
            Opal::ScratchAsDefault sd;
            REQUIRE(Opal::GetDefaultAllocator() == static_cast<Opal::AllocatorBase*>(scratch));
        }
        REQUIRE(Opal::GetDefaultAllocator() == original_default);
    }
    SECTION("Resets to mark on destroy by default")
    {
        Opal::u64 mark_before = scratch->Mark();
        {
            Opal::ScratchAsDefault sd;
            Opal::GetDefaultAllocator()->Alloc(256, 8);
            REQUIRE(scratch->Mark() > mark_before);
        }
        REQUIRE(scratch->Mark() == mark_before);
    }
    SECTION("Does not reset when should_reset_on_destroy is false")
    {
        Opal::u64 mark_before = scratch->Mark();
        {
            Opal::ScratchAsDefault sd(false);
            Opal::GetDefaultAllocator()->Alloc(256, 8);
            REQUIRE(scratch->Mark() > mark_before);
        }
        REQUIRE(scratch->Mark() > mark_before);
        // Clean up by resetting manually
        scratch->Reset(mark_before);
    }
    SECTION("Nested scopes restore correctly")
    {
        Opal::u64 mark_outer = scratch->Mark();
        {
            Opal::ScratchAsDefault sd_outer;
            Opal::GetDefaultAllocator()->Alloc(128, 8);
            Opal::u64 mark_inner = scratch->Mark();
            {
                Opal::ScratchAsDefault sd_inner;
                Opal::GetDefaultAllocator()->Alloc(256, 8);
                REQUIRE(scratch->Mark() > mark_inner);
            }
            REQUIRE(scratch->Mark() == mark_inner);
        }
        REQUIRE(scratch->Mark() == mark_outer);
    }
}

struct ThreadAllocatorResult
{
    bool threw = false;
    Opal::AllocatorBase* allocator = nullptr;
};

namespace
{
// These tests are about which allocator the thread sees, not about the start failing, so they unwrap here.
template <typename Function, typename... Args>
Opal::ThreadHandle CreateThreadOrFail(Function&& function, Args&&... args)
{
    OPAL_SKIP_WITHOUT_THREADS();
    Opal::Expected<Opal::ThreadHandle, Opal::ErrorCode> handle =
        Opal::CreateThread(std::forward<Function>(function), std::forward<Args>(args)...);
    REQUIRE(handle.HasValue());
    return handle.GetValue();
}
}  // namespace

TEST_CASE("Thread-local allocator stacks", "[Allocator]")
{
    SECTION("New thread has same allocator as default as the current thread default")
    {
        ThreadAllocatorResult result;
        Opal::AllocatorBase* new_allocator = nullptr;
        Opal::ThreadHandle handle = CreateThreadOrFail(
            [&new_allocator](ThreadAllocatorResult&) { new_allocator = Opal::GetDefaultAllocator(); }, Opal::Ref(result));
        Opal::JoinThread(handle);
        REQUIRE(new_allocator == Opal::GetDefaultAllocator());
    }
    SECTION("Push on child thread does not affect main thread")
    {
        Opal::AllocatorBase* main_allocator = Opal::GetDefaultAllocator();

        Opal::MallocAllocator child_allocator;
        ThreadAllocatorResult result;
        Opal::ThreadHandle handle = CreateThreadOrFail(
            [](Opal::MallocAllocator& alloc, ThreadAllocatorResult& out)
            {
                Opal::PushDefaultAllocator(&alloc);
                out.allocator = Opal::GetDefaultAllocator();
                Opal::PopDefaultAllocator();
            },
            Opal::Ref(child_allocator), Opal::Ref(result));
        Opal::JoinThread(handle);

        REQUIRE(result.allocator != nullptr);
        REQUIRE(strcmp(result.allocator->GetName(), "MallocAllocator") == 0);
        REQUIRE(Opal::GetDefaultAllocator() == main_allocator);
    }
    SECTION("Push on main thread does not affect child thread")
    {
        // Create thread before pushing LinearAllocator, since CreateThread requires a thread-safe default allocator.
        const Opal::ThreadHandle handle = CreateThreadOrFail([]() {});
        Opal::JoinThread(handle);

        // Verify that main thread's stack is unaffected.
        const Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(1), .commit_step_size = OPAL_MB(1)};
        Opal::LinearAllocator linear("Thread Test Allocator", desc);
        const Opal::PushDefault pd(&linear);
        REQUIRE(strcmp(Opal::GetDefaultAllocator()->GetName(), "Thread Test Allocator") == 0);
    }
    SECTION("Each child thread has independent stack")
    {
        Opal::MallocAllocator alloc1;
        const Opal::SystemMemoryAllocatorDesc desc{
            .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(1), .commit_step_size = OPAL_MB(1)};
        Opal::LinearAllocator alloc2("Child Linear Allocator", desc);

        ThreadAllocatorResult result1;
        ThreadAllocatorResult result2;

        Opal::ThreadHandle handle1 = CreateThreadOrFail(
            [](Opal::MallocAllocator& alloc, ThreadAllocatorResult& out)
            {
                Opal::PushDefaultAllocator(&alloc);
                out.allocator = Opal::GetDefaultAllocator();
                Opal::PopDefaultAllocator();
            },
            Opal::Ref(alloc1), Opal::Ref(result1));

        Opal::ThreadHandle handle2 = CreateThreadOrFail(
            [](Opal::LinearAllocator& alloc, ThreadAllocatorResult& out)
            {
                Opal::PushDefaultAllocator(&alloc);
                out.allocator = Opal::GetDefaultAllocator();
                Opal::PopDefaultAllocator();
            },
            Opal::Ref(alloc2), Opal::Ref(result2));

        Opal::JoinThread(handle1);
        Opal::JoinThread(handle2);

        REQUIRE(result1.allocator == &alloc1);
        REQUIRE(result2.allocator == &alloc2);
    }
    SECTION("Push is allowed to be the first stack touch on a thread")
    {
        OPAL_SKIP_WITHOUT_THREADS();
        // std::thread on purpose: Opal::CreateThread reads the default allocator while starting the thread, which hides
        // the case where a push is the very first thing that touches the stack.
        Opal::MallocAllocator child_allocator;
        Opal::AllocatorBase* pushed = nullptr;
        Opal::AllocatorBase* after_pop = nullptr;
        std::thread worker(
            [&child_allocator, &pushed, &after_pop]()
            {
                {
                    const Opal::PushDefault pd(&child_allocator);
                    pushed = Opal::GetDefaultAllocator();
                }
                after_pop = Opal::GetDefaultAllocator();
            });
        worker.join();

        REQUIRE(pushed == &child_allocator);
        REQUIRE(after_pop != nullptr);
        REQUIRE(after_pop != &child_allocator);
    }
}

namespace
{
// Wraps a MallocAllocator and records how many blocks went out and came back.
struct CountingAllocator final : Opal::AllocatorBase
{
    CountingAllocator() : AllocatorBase("CountingAllocator") {}

    void* Alloc(Opal::u64 size, Opal::u64 alignment) override
    {
        void* memory = m_inner.Alloc(size, alignment);
        if (memory != nullptr)
        {
            ++alloc_count;
        }
        return memory;
    }

    void Free(void* ptr) override
    {
        if (ptr != nullptr)
        {
            ++free_count;
        }
        m_inner.Free(ptr);
    }

    [[nodiscard]] bool IsThreadSafe() const override { return true; }

    Opal::i32 alloc_count = 0;
    Opal::i32 free_count = 0;

private:
    Opal::MallocAllocator m_inner;
};

struct ThrowsOpalException
{
    ThrowsOpalException() { throw Opal::Exception("constructor failed"); }
};

struct ThrowsStandardException
{
    ThrowsStandardException() { throw std::runtime_error("constructor failed"); }
};
}  // namespace

TEST_CASE("Opal exceptions are standard exceptions", "[Exceptions]")
{
    SECTION("The base is catchable as std::exception")
    {
        bool caught = false;
        try
        {
            throw Opal::Exception("a message");
        } catch (const std::exception& e)
        {
            caught = true;
            REQUIRE(strcmp(e.what(), "a message") == 0);
        }
        REQUIRE(caught);
    }
    SECTION("A derived exception is catchable as std::exception")
    {
        bool caught = false;
        try
        {
            throw Opal::OutOfMemoryException("TestAllocator", 128);
        } catch (const std::exception& e)
        {
            caught = true;
            REQUIRE(strstr(e.what(), "TestAllocator") != nullptr);
        }
        REQUIRE(caught);
    }
    SECTION("what and What report the same message")
    {
        const Opal::OutOfBoundsException ex(Opal::u64{5}, Opal::u64{0}, Opal::u64{3});
        REQUIRE(strcmp(ex.what(), *ex.What()) == 0);
    }
}

TEST_CASE("New releases the block when a constructor throws", "[Allocator]")
{
    SECTION("Opal exception")
    {
        CountingAllocator allocator;
        REQUIRE_THROWS_AS(Opal::New<ThrowsOpalException>(&allocator), Opal::Exception);
        REQUIRE(allocator.alloc_count == 1);
        REQUIRE(allocator.free_count == 1);
    }
    SECTION("Standard exception")
    {
        CountingAllocator allocator;
        REQUIRE_THROWS_AS(Opal::New<ThrowsStandardException>(&allocator), std::runtime_error);
        REQUIRE(allocator.alloc_count == 1);
        REQUIRE(allocator.free_count == 1);
    }
    SECTION("An allocator that cannot allocate returns nullptr and never constructs")
    {
        Opal::NullAllocator allocator;
        REQUIRE(Opal::New<ThrowsOpalException>(&allocator) == nullptr);
    }
}
