#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <thread>

#include "opal/profile.h"

#include "test-helpers.h"

#include "opal/threading/thread-pool.h"

#if defined(OPAL_PROFILER_TRACY)
#include <tracy/Tracy.hpp>

#include "opal/process.h"

#if defined(OPAL_TEST_SHARED)
#include "shared-helper.h"
#endif
#endif

using namespace Opal;

namespace
{
constexpr i32 k_marker_evaluations =
#if defined(OPAL_PROFILING)
    1;
#else
    0;
#endif

struct MarkerCalls
{
    i32 counter = 0;
    i32 message = 0;
    i32 thread = 0;
};

i32 MarkedFunction(bool return_early, [[maybe_unused]] MarkerCalls& calls)
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_SCOPE("Profile outer");
    OPAL_PROFILE_SCOPE("Profile peer");
    OPAL_PROFILE_COUNTER("Profile calls", ++calls.counter);
    OPAL_PROFILE_MESSAGE((++calls.message, "Profile function message"));
    OPAL_PROFILE_THREAD((++calls.thread, "Profile Main"));

    {
        OPAL_PROFILE_SCOPE("Profile nested");
        if (return_early)
        {
            return 11;
        }
    }

    {
        OPAL_PROFILE_SCOPE("Profile after nested");
        return 23;
    }
}

void CheckZonePaths()
{
    MarkerCalls calls;
    CHECK(MarkedFunction(true, calls) == 11);
    CHECK(calls.counter == k_marker_evaluations);
    CHECK(calls.message == k_marker_evaluations);
    CHECK(calls.thread == k_marker_evaluations);
    CHECK(MarkedFunction(false, calls) == 23);
    CHECK(calls.counter == 2 * k_marker_evaluations);
    CHECK(calls.message == 2 * k_marker_evaluations);
    CHECK(calls.thread == 2 * k_marker_evaluations);
}

void CheckPlotsAndMessages()
{
    i32 samples = 0;
    [[maybe_unused]] const auto sample = [&samples](auto value)
    {
        ++samples;
        return value;
    };

    OPAL_PROFILE_COUNTER("Profile numeric", sample(i32{-7}));
    CHECK(samples == k_marker_evaluations);
    OPAL_PROFILE_COUNTER("Profile numeric", sample(u32{0}));
    CHECK(samples == 2 * k_marker_evaluations);
    OPAL_PROFILE_COUNTER("Profile numeric", sample(i64{-9'000'000'000}));
    CHECK(samples == 3 * k_marker_evaluations);
    OPAL_PROFILE_COUNTER("Profile numeric", sample(std::numeric_limits<u64>::max()));
    CHECK(samples == 4 * k_marker_evaluations);
    OPAL_PROFILE_COUNTER("Profile numeric", sample(f32{1.25F}));
    CHECK(samples == 5 * k_marker_evaluations);
    OPAL_PROFILE_COUNTER("Profile numeric", sample(f64{-2.5}));
    CHECK(samples == 6 * k_marker_evaluations);

    i32 messages = 0;
    char8 text[] = "Profile mutable A";
    OPAL_PROFILE_MESSAGE((++messages, text));
    CHECK(messages == k_marker_evaluations);
    text[sizeof(text) - 2] = 'B';
    OPAL_PROFILE_MESSAGE((++messages, text));
    CHECK(messages == 2 * k_marker_evaluations);
    text[sizeof(text) - 2] = 'X';
    CHECK(text[sizeof(text) - 2] == 'X');
}

ScopePtr<ThreadPool> MakeNamedPool()
{
    const auto name = std::make_unique<char8[]>(sizeof("Loader"));
    std::memcpy(name.get(), "Loader", sizeof("Loader"));
    ThreadPoolDesc desc;
    desc.name = name.get();
    auto pool = ThreadPool::Create(desc);
    REQUIRE(pool.HasValue());
    return std::move(pool).GetValue();
}

void CheckPoolWork(ThreadPool& pool)
{
    auto first = pool.Submit(
        []
        {
            OPAL_PROFILE_SCOPE("Profile first task");
            return 17;
        });
    REQUIRE(first.HasValue());
    auto second = pool.Submit(
        []
        {
            OPAL_PROFILE_SCOPE("Profile second task");
            return 29;
        });
    REQUIRE(second.HasValue());

    pool.WaitForAll();
    pool.Close();

    auto first_result = first.GetValue().Get();
    auto second_result = second.GetValue().Get();
    REQUIRE(first_result.HasValue());
    REQUIRE(second_result.HasValue());
    CHECK(first_result.GetValue() == 17);
    CHECK(second_result.GetValue() == 29);
    CHECK(pool.GetThreadCount() == 0);
}
}  // namespace

TEST_CASE("Profile markers evaluate arguments only in enabled builds", "[Profile][AC-2][AC-3][AC-4]")
{
    CheckZonePaths();
    OPAL_PROFILE_FRAME();
}

TEST_CASE("Profile plots and temporary messages evaluate each value once when enabled", "[Profile][AC-5]")
{
    CheckPlotsAndMessages();
}

TEST_CASE("Named and unnamed profiled pools complete their tasks", "[Profile][AC-6]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    CheckPoolWork(*MakeNamedPool());

    auto pool = ThreadPool::Create(1);
    REQUIRE(pool.HasValue());
    CheckPoolWork(*pool.GetValue());
}

#if defined(OPAL_PROFILER_TRACY)
TEST_CASE("Capture Opal CPU markers", "[Profile][.ProfileCapture][AC-4][AC-5][AC-6][AC-7]")
{
    const auto opt_in = Opal::GetEnvironmentVariable("OPAL_TEST_PROFILE_CAPTURE");
    if (!opt_in.HasValue() || opt_in.GetValue() != "1")
    {
        SKIP("Set OPAL_TEST_PROFILE_CAPTURE=1 to run the Tracy capture scenario");
    }

    using namespace std::chrono_literals;

    std::fputs("Waiting up to 30 seconds for a Tracy v0.11.1 connection.\n", stderr);
    const auto deadline = std::chrono::steady_clock::now() + 30s;
    while (!TracyIsConnected && std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::sleep_for(20ms);
    }
    REQUIRE(TracyIsConnected);

    OPAL_PROFILE_THREAD("Profile Main");
    OPAL_PROFILE_MESSAGE("Opal profile capture begin");
    OPAL_PROFILE_FRAME();
    CheckZonePaths();
    CheckPlotsAndMessages();

    auto named_pool = MakeNamedPool();
    auto unnamed_pool = ThreadPool::Create(1);
    REQUIRE(unnamed_pool.HasValue());

    std::thread other(
        []
        {
            OPAL_PROFILE_THREAD(std::string("Profile Extra").c_str());
            OPAL_PROFILE_SCOPE("Profile extra thread work");
        });
    other.join();

    CheckPoolWork(*named_pool);
    OPAL_PROFILE_FRAME();
    OPAL_PROFILE_MESSAGE("Opal profile between frames");
    CheckPoolWork(*unnamed_pool.GetValue());

    OPAL_PROFILE_FRAME();
    OPAL_PROFILE_MESSAGE("Opal profile capture end");
#if defined(OPAL_TEST_SHARED)
    CHECK(OpalTestHelper::RecordEveryMarker(7) == 6);
#endif
    CHECK(TracyIsConnected);
}
#endif
