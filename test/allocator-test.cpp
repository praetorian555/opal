#include "test-helpers.h"

#include <stdexcept>
#include <thread>

#include "opal/allocator.h"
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

TEST_CASE("Linear allocator uses the whole reservation when its commit step is larger than what is left", "[Allocator]")
{
    const Opal::SystemMemoryAllocatorDesc desc{
        .bytes_to_reserve = OPAL_KB(128), .bytes_to_initially_alloc = 0, .commit_step_size = OPAL_KB(96)};
    Opal::LinearAllocator allocator("Linear Allocator", desc);
    REQUIRE(allocator.IsValid());
    REQUIRE(allocator.Alloc(OPAL_KB(80), 8) != nullptr);
    REQUIRE(allocator.Alloc(OPAL_KB(40), 8) != nullptr);
    REQUIRE(allocator.Alloc(OPAL_KB(16), 8) == nullptr);
}

TEST_CASE("Linear allocator resets to a mark", "[Allocator]")
{
    Opal::LinearAllocator allocator("Linear Allocator");
    REQUIRE(allocator.IsValid());
    REQUIRE(allocator.Alloc(16, 8) != nullptr);
    const Opal::u64 mark = allocator.Mark();
    void* after_mark = allocator.Alloc(64, 8);
    REQUIRE(after_mark != nullptr);

    SECTION("What was allocated after the mark is handed out again")
    {
        allocator.Reset(mark);
        REQUIRE(allocator.Mark() == mark);
        REQUIRE(allocator.Alloc(64, 8) == after_mark);
    }
    SECTION("A mark past what is allocated is a contract violation")
    {
        const Opal::u64 later_mark = allocator.Mark();
        allocator.Reset(mark);
        REQUIRE_CONTRACT_VIOLATION(allocator.Reset(later_mark));
        REQUIRE(allocator.Mark() == mark);
    }
}

TEST_CASE("Linear allocator resizes a block where it is", "[Allocator]")
{
    const Opal::SystemMemoryAllocatorDesc desc{
        .bytes_to_reserve = OPAL_KB(128), .bytes_to_initially_alloc = OPAL_KB(4), .commit_step_size = OPAL_KB(4)};
    Opal::LinearAllocator allocator("Linear Allocator", desc);
    REQUIRE(allocator.IsValid());
    Opal::u8* first = static_cast<Opal::u8*>(allocator.Alloc(64, 8));
    Opal::u8* last = static_cast<Opal::u8*>(allocator.Alloc(64, 8));
    REQUIRE(first != nullptr);
    REQUIRE(last != nullptr);
    const Opal::u64 mark = allocator.Mark();

    SECTION("The last block grows, and the next allocation starts where it now ends")
    {
        memset(last, 0x5A, 64);
        REQUIRE(allocator.Resize(last, 64, 256));
        REQUIRE(allocator.Mark() == mark + 192);
        REQUIRE(last[0] == 0x5A);
        REQUIRE(last[63] == 0x5A);
        REQUIRE(allocator.Alloc(8, 8) == last + 256);
    }
    SECTION("The last block grows past what is committed")
    {
        REQUIRE(allocator.Resize(last, 64, OPAL_KB(64)));
        memset(last, 0x5A, OPAL_KB(64));
        REQUIRE(last[OPAL_KB(64) - 1] == 0x5A);
    }
    SECTION("The last block shrinks, and what it gave up is handed out again")
    {
        REQUIRE(allocator.Resize(last, 64, 16));
        REQUIRE(allocator.Mark() == mark - 48);
        REQUIRE(allocator.Alloc(8, 8) == last + 16);
    }
    SECTION("Growing past the reservation is refused and changes nothing")
    {
        REQUIRE_FALSE(allocator.Resize(last, 64, OPAL_KB(256)));
        REQUIRE(allocator.Mark() == mark);
        REQUIRE(allocator.Alloc(8, 8) == last + 64);
    }
    SECTION("A block with another one after it cannot grow")
    {
        REQUIRE_FALSE(allocator.Resize(first, 64, 128));
        REQUIRE(allocator.Mark() == mark);
    }
    SECTION("A block with another one after it can shrink, which gives nothing back")
    {
        REQUIRE(allocator.Resize(first, 64, 16));
        REQUIRE(allocator.Mark() == mark);
    }
}

TEST_CASE("Allocators that cannot resize a block where it is refuse", "[Allocator]")
{
    Opal::MallocAllocator malloc_allocator;
    void* memory = malloc_allocator.Alloc(64, 8);
    REQUIRE(memory != nullptr);
    REQUIRE_FALSE(malloc_allocator.Resize(memory, 64, 128));
    REQUIRE_FALSE(malloc_allocator.Resize(memory, 64, 32));
    malloc_allocator.Free(memory);

    Opal::NullAllocator null_allocator;
    REQUIRE_FALSE(null_allocator.Resize(&null_allocator, 0, 8));
}

TEST_CASE("Allocators that own memory cannot be copied or moved", "[Allocator]")
{
    STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Opal::SystemMemoryAllocator>);
    STATIC_REQUIRE_FALSE(std::is_move_constructible_v<Opal::SystemMemoryAllocator>);
    STATIC_REQUIRE_FALSE(std::is_copy_assignable_v<Opal::SystemMemoryAllocator>);
    STATIC_REQUIRE_FALSE(std::is_move_assignable_v<Opal::SystemMemoryAllocator>);
    STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Opal::LinearAllocator>);
    STATIC_REQUIRE_FALSE(std::is_move_constructible_v<Opal::LinearAllocator>);
    STATIC_REQUIRE_FALSE(std::is_copy_assignable_v<Opal::LinearAllocator>);
    STATIC_REQUIRE_FALSE(std::is_move_assignable_v<Opal::LinearAllocator>);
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
    Opal::AllocatorBase* system = Opal::GetDefaultAllocator();
    REQUIRE(system != nullptr);
    REQUIRE(strcmp(system->GetName(), "MallocAllocator") == 0);
    void* memory = system->Alloc(16, 16);
    REQUIRE(memory != nullptr);
    system->Free(memory);

    SECTION("Setting one returns the one before it")
    {
        Opal::MallocAllocator replacement;
        REQUIRE(Opal::SetDefaultAllocator(&replacement) == system);
        REQUIRE(Opal::GetDefaultAllocator() == &replacement);
        REQUIRE(Opal::SetDefaultAllocator(system) == &replacement);
        REQUIRE(Opal::GetDefaultAllocator() == system);
    }
    SECTION("Null goes back to the one the process started with")
    {
        Opal::MallocAllocator replacement;
        Opal::SetDefaultAllocator(&replacement);
        REQUIRE(Opal::SetDefaultAllocator(nullptr) == &replacement);
        REQUIRE(Opal::GetDefaultAllocator() == system);
    }
    SECTION("An allocator that is not thread safe cannot be the default")
    {
        Opal::LinearAllocator linear("Linear Allocator");
        REQUIRE_CONTRACT_VIOLATION(Opal::SetDefaultAllocator(&linear));
        REQUIRE(Opal::GetDefaultAllocator() == system);
    }
}

TEST_CASE("New and delete", "[Allocator]")
{
    Opal::SystemMemoryAllocator* allocator = nullptr;
    const Opal::SystemMemoryAllocatorDesc desc{
        .bytes_to_reserve = OPAL_GB(1), .bytes_to_initially_alloc = OPAL_MB(100), .commit_step_size = OPAL_MB(100)};
    REQUIRE_NOTHROW(allocator = new Opal::SystemMemoryAllocator("System Memory Allocator", desc));
    int* a = Opal::New<int>(allocator, 5);
    REQUIRE(a != nullptr);
    REQUIRE(*a == 5);
    Opal::Delete(allocator, a);

    int* b = Opal::New<int, 32>(allocator, 10);
    REQUIRE(b != nullptr);
    REQUIRE(*b == 10);
    REQUIRE(reinterpret_cast<Opal::u64>(b) % 32 == 0);
    Opal::Delete(allocator, b);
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

TEST_CASE("The default allocator is one for every thread", "[Allocator]")
{
    SECTION("A new thread sees the default the process has")
    {
        Opal::AllocatorBase* seen = nullptr;
        const Opal::ThreadHandle handle = CreateThreadOrFail([&seen]() { seen = Opal::GetDefaultAllocator(); });
        Opal::JoinThread(handle);
        REQUIRE(seen == Opal::GetDefaultAllocator());
    }
    SECTION("A default set on one thread is the default on the others")
    {
        Opal::MallocAllocator replacement;
        Opal::AllocatorBase* seen = nullptr;
        {
            const ScopedDefaultAllocator scope(&replacement);
            const Opal::ThreadHandle handle = CreateThreadOrFail([&seen]() { seen = Opal::GetDefaultAllocator(); });
            Opal::JoinThread(handle);
        }
        REQUIRE(seen == &replacement);
        REQUIRE(Opal::GetDefaultAllocator() != &replacement);
    }
    SECTION("A default set on another thread is the default here")
    {
        OPAL_SKIP_WITHOUT_THREADS();
        Opal::MallocAllocator replacement;
        Opal::AllocatorBase* previous = nullptr;
        std::thread worker([&replacement, &previous]() { previous = Opal::SetDefaultAllocator(&replacement); });
        worker.join();
        REQUIRE(Opal::GetDefaultAllocator() == &replacement);
        Opal::SetDefaultAllocator(previous);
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

struct ThrowsStandardException
{
    ThrowsStandardException() { throw std::runtime_error("constructor failed"); }
};
}  // namespace

TEST_CASE("New releases the block when a constructor throws", "[Allocator]")
{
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
        REQUIRE(Opal::New<ThrowsStandardException>(&allocator) == nullptr);
    }
}
