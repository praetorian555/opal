#include "test-helpers.h"

#include "opal/container/dynamic-array.h"
#include "opal/scope-guard.h"
#include "opal/try.h"

using namespace Opal;

namespace
{

ErrorCode AppendThenFail(DynamicArray<i32>& log, ErrorCode second_step)
{
    REQUIRE(log.PushBack(1) == ErrorCode::Success);
    auto undo = MakeScopeGuard([&log] { log.Clear(); });
    OPAL_TRY(second_step);
    undo.Dismiss();
    return ErrorCode::Success;
}

}  // namespace

TEST_CASE("ScopeGuard runs its function when it goes out of scope", "[ScopeGuard]")
{
    i32 runs = 0;
    {
        auto guard = MakeScopeGuard([&runs] { ++runs; });
        REQUIRE(guard.IsActive());
        REQUIRE(runs == 0);
    }
    REQUIRE(runs == 1);
}

TEST_CASE("ScopeGuard does not run once dismissed", "[ScopeGuard]")
{
    i32 runs = 0;
    {
        auto guard = MakeScopeGuard([&runs] { ++runs; });
        guard.Dismiss();
        REQUIRE_FALSE(guard.IsActive());
    }
    REQUIRE(runs == 0);
}

TEST_CASE("ScopeGuard moved runs once, from where it was moved to", "[ScopeGuard]")
{
    i32 runs = 0;
    {
        auto first = MakeScopeGuard([&runs] { ++runs; });
        {
            ScopeGuard second(Move(first));
            REQUIRE_FALSE(first.IsActive());
            REQUIRE(second.IsActive());
        }
        REQUIRE(runs == 1);
    }
    REQUIRE(runs == 1);
}

TEST_CASE("ScopeGuard undoes work when a later step fails", "[ScopeGuard]")
{
    DynamicArray<i32> log;
    SECTION("A failure undoes the work")
    {
        REQUIRE(AppendThenFail(log, ErrorCode::OutOfMemory) == ErrorCode::OutOfMemory);
        REQUIRE(log.IsEmpty());
    }
    SECTION("Success keeps the work")
    {
        REQUIRE(AppendThenFail(log, ErrorCode::Success) == ErrorCode::Success);
        REQUIRE(log.GetSize() == 1);
    }
}

TEST_CASE("OPAL_DEFER runs at the end of the scope, last written first", "[ScopeGuard]")
{
    DynamicArray<i32> order;
    {
        OPAL_DEFER { (void)order.PushBack(1); };
        OPAL_DEFER { (void)order.PushBack(2); };
        REQUIRE(order.IsEmpty());
    }
    REQUIRE(order.GetSize() == 2);
    REQUIRE(*order[0] == 2);
    REQUIRE(*order[1] == 1);
}

TEST_CASE("OPAL_DEFER runs on an early return", "[ScopeGuard]")
{
    i32 runs = 0;
    const auto run = [&runs](bool leave_early)
    {
        OPAL_DEFER { ++runs; };
        if (leave_early)
        {
            return 1;
        }
        return 2;
    };
    REQUIRE(run(true) == 1);
    REQUIRE(run(false) == 2);
    REQUIRE(runs == 2);
}
