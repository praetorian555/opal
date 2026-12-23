#include "test-helpers.h"

#include "allocation-failure.h"

#include "opal/allocator.h"
#include "opal/assert.h"
#include "opal/logging.h"
#include "opal/os-error.h"
#include "opal/profile.h"
#include "opal/scope-guard.h"
#include "opal/small-block-allocator.h"
#include "opal/threading/thread-pool.h"
#include "opal/threading/thread.h"

#if defined(OPAL_TEST_SHARED)
#include "shared-helper.h"
#endif

using namespace Opal;

#if !defined(OPAL_TEST_SHARED)
TEST_CASE("A static build defines OPAL_API as nothing", "[Shared][S-1]")
{
#if defined(OPAL_API)
    constexpr i32 k_after_opal_api = OPAL_API 1;
    CHECK(k_after_opal_api == 1);
#else
    FAIL("OPAL_API is not defined");
#endif
}
#endif

TEST_CASE("A thread that used a SmallBlockAllocator gives its memory back, and a named pool closes", "[Shared][S-9]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    FailingAllocator upstream;
    bool allocated_on_thread = false;
    {
        SmallBlockAllocator small(&upstream);
        Expected<ThreadHandle, ErrorCode> thread = CreateThread(
            [](SmallBlockAllocator* allocator, bool* out_allocated)
            {
                void* first = allocator->Alloc(32, 8);
                void* second = allocator->Alloc(256, 16);
                *out_allocated = first != nullptr && second != nullptr;
                allocator->Free(first);
                allocator->Free(second);
            },
            &small, &allocated_on_thread);
        REQUIRE(thread.HasValue());
        JoinThread(thread.GetValue());
    }
    CHECK(allocated_on_thread);
    CHECK(upstream.GetAllocationCount() > 0);
    CHECK(upstream.GetLiveCount() == 0);

    ThreadPoolDesc desc;
    desc.thread_count = 2;
    desc.name = "Shared";
    Expected<ScopePtr<ThreadPool>, ErrorCode> pool = ThreadPool::Create(desc);
    REQUIRE(pool.HasValue());
    Expected<Future<i32>, ErrorCode> submitted = pool.GetValue()->Submit([] { return 7; });
    REQUIRE(submitted.HasValue());
    pool.GetValue()->Close();
    Expected<i32, ErrorCode> result = submitted.GetValue().Get();
    REQUIRE(result.HasValue());
    CHECK(result.GetValue() == 7);
    CHECK(pool.GetValue()->GetThreadCount() == 0);
}

#if defined(OPAL_TEST_SHARED)
namespace
{
struct NotThreadSafeAllocator final : AllocatorBase
{
    NotThreadSafeAllocator() : AllocatorBase("NotThreadSafeAllocator") {}

    void* Alloc(u64, u64) override { return nullptr; }
    void Free(void*) override {}
    [[nodiscard]] bool IsThreadSafe() const override { return false; }
};

void IgnoreContractViolation(const char*) {}
}  // namespace

TEST_CASE("The program and a library that both link the shared Opal see one default allocator", "[Shared][S-4]")
{
    AllocatorBase* const previous = GetDefaultAllocator();
    AllocatorBase* const helper_previous = OpalTestHelper::GetDefaultAllocator();
    auto restore = MakeScopeGuard(
        [previous, helper_previous]
        {
            (void)OpalTestHelper::SetDefaultAllocator(helper_previous);
            (void)SetDefaultAllocator(previous);
        });
    CHECK(helper_previous == previous);

    FailingAllocator program_allocator;
    (void)SetDefaultAllocator(&program_allocator);
    CHECK(OpalTestHelper::GetDefaultAllocator() == &program_allocator);

    FailingAllocator helper_allocator;
    CHECK(OpalTestHelper::SetDefaultAllocator(&helper_allocator) == &program_allocator);
    CHECK(GetDefaultAllocator() == &helper_allocator);
}

TEST_CASE("The program and a library that both link the shared Opal see one logger", "[Shared][S-4]")
{
    Logger* const previous = &GetLogger();
    Logger* const helper_previous = OpalTestHelper::GetLogger();
    auto restore = MakeScopeGuard(
        [previous, helper_previous]
        {
            OpalTestHelper::SetLogger(helper_previous);
            SetLogger(previous);
        });
    CHECK(helper_previous == previous);

    Logger program_logger;
    SetLogger(&program_logger);
    CHECK(OpalTestHelper::GetLogger() == &program_logger);

    Logger helper_logger;
    OpalTestHelper::SetLogger(&helper_logger);
    CHECK(&GetLogger() == &helper_logger);
}

TEST_CASE("The program and a library that both link the shared Opal see one contract violation handler", "[Shared][S-4]")
{
    const ContractViolationHandler previous = GetContractViolationHandler();
    const ContractViolationHandler helper_previous = OpalTestHelper::GetContractViolationHandler();
    auto restore = MakeScopeGuard(
        [previous, helper_previous]
        {
            OpalTestHelper::SetContractViolationHandler(helper_previous);
            SetContractViolationHandler(previous);
        });
    CHECK(helper_previous == previous);

    SetContractViolationHandler(&IgnoreContractViolation);
    CHECK(OpalTestHelper::GetContractViolationHandler() == &IgnoreContractViolation);

    OpalTestHelper::SetContractViolationHandler(previous);
    CHECK(GetContractViolationHandler() == previous);
}

TEST_CASE("The program and a library that both link the shared Opal see one last OS error per thread", "[Shared][S-4]")
{
    OpalTestHelper::RecordOSFailure(1234);
    CHECK(GetLastOSError() == 1234);

    (void)RecordOSFailure(4321);
    CHECK(OpalTestHelper::GetLastOSError() == 4321);
}

TEST_CASE("A container the library builds allocates from the allocator the program installed", "[Shared][S-4]")
{
    FailingAllocator program_allocator;
    {
        const ScopedDefaultAllocator scoped(&program_allocator);
        Expected<DynamicArray<i32>, ErrorCode> numbers = OpalTestHelper::MakeNumbers(64);
        REQUIRE(numbers.HasValue());
        CHECK(&numbers.GetValue().GetAllocator() == &program_allocator);
        CHECK(program_allocator.GetAllocationCount() > 0);
    }
    CHECK(program_allocator.GetLiveCount() == 0);
}

TEST_CASE("Containers move between the program and the library and are freed on either side", "[Shared][S-5]")
{
    FailingAllocator counting;
    const ScopedDefaultAllocator scoped(&counting);

    {
        Expected<DynamicArray<i32>, ErrorCode> made = OpalTestHelper::MakeNumbers(16);
        REQUIRE(made.HasValue());
        CHECK(counting.GetAllocationCount() > 0);
        DynamicArray<i32> numbers = Move(made.GetValue());
        for (i32 i = 0; i < 1000; ++i)
        {
            REQUIRE(numbers.PushBack(i) == ErrorCode::Success);
        }
        CHECK(numbers.GetSize() == 1016);
        CHECK(*numbers[15] == 15);
        CHECK(*numbers[1015] == 999);
    }
    CHECK(counting.GetLiveCount() == 0);

    const u64 before_text = counting.GetAllocationCount();
    {
        Expected<StringUtf8, ErrorCode> made = OpalTestHelper::MakeLongText();
        REQUIRE(made.HasValue());
        CHECK(counting.GetAllocationCount() > before_text);
        StringUtf8 text = Move(made.GetValue());
        REQUIRE(text.Append(500, 'x') == ErrorCode::Success);
        CHECK(text.GetSize() == 600);
    }
    CHECK(counting.GetLiveCount() == 0);

    {
        Expected<StringUtf8, ErrorCode> mine = StringUtf8::Create(100, 'p');
        REQUIRE(mine.HasValue());
        CHECK(OpalTestHelper::AppendAndDestroy(Move(mine.GetValue())) == ErrorCode::Success);
    }
    CHECK(counting.GetLiveCount() == 0);

    const u64 before_shared = counting.GetAllocationCount();
    {
        Expected<SharedPtr<i64>, ErrorCode> made = OpalTestHelper::MakeShared(42);
        REQUIRE(made.HasValue());
        CHECK(counting.GetAllocationCount() > before_shared);
        SharedPtr<i64> first = Move(made.GetValue());
        SharedPtr<i64> second = first.Clone();
        CHECK(*second.Get() == 42);
        first.Reset();
        CHECK(*second.Get() == 42);
    }
    CHECK(counting.GetLiveCount() == 0);
}

TEST_CASE("A contract violation inside the shared library or the helper reaches the handler the program installed", "[Shared][S-6]")
{
    REQUIRE(OpalTestHelper::GetContractViolationHandler() == GetContractViolationHandler());

    NotThreadSafeAllocator not_thread_safe;
    REQUIRE_CONTRACT_VIOLATION(SetDefaultAllocator(&not_thread_safe));
    REQUIRE_CONTRACT_VIOLATION(OpalTestHelper::ViolateContract());
}

#if defined(OPAL_PROFILER_TRACY)
TEST_CASE("The program and a library that both link the shared Opal record to one Tracy client", "[Shared][Profile][S-12]")
{
    CHECK(OpalTestHelper::GetTracyClient() == &tracy::GetProfiler());
    CHECK(OpalTestHelper::RecordEveryMarker(7) == 6);
}

TEST_CASE("The program and a library that both link the shared Opal see one current profile ID per thread", "[Shared][Profile][S-12]")
{
    CHECK(OpalTestHelper::GetCurrentProfileId() == 0);
    {
        OPAL_PROFILE_RUN(11);
        CHECK(OpalTestHelper::GetCurrentProfileId() == 11);
        CHECK(OpalTestHelper::GetCurrentProfileIdInsideRun(12) == 12);
        CHECK(GetCurrentProfileId() == 11);
    }
    CHECK(OpalTestHelper::GetCurrentProfileId() == 0);
}

TEST_CASE("Pools of one name share their plots across the program and a library", "[Shared][Profile][S-12]")
{
    const StringViewUtf8 name = "Shared plots";
    const void* const names = Impl::FindPoolPlotNames(name.GetData(), name.GetSize());
    CHECK(names != nullptr);
    CHECK(OpalTestHelper::FindPoolPlotNames(name.GetData(), name.GetSize()) == names);
}
#endif
#endif
