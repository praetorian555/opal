#include "test-helpers.h"

#include <cstdio>
#include <limits>
#include <utility>

#include "opal/container/dynamic-array.h"
#include "opal/container/scope-ptr.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string-view.h"
#include "opal/profile.h"
#include "opal/scope-guard.h"
#include "opal/sort.h"
#include "opal/threading/atomic.h"
#include "opal/threading/executor.h"
#include "opal/threading/future.h"
#include "opal/threading/task-queue.h"
#include "opal/threading/thread-pool.h"
#include "opal/threading/thread.h"

#if defined(OPAL_PROFILER_TRACY)
#include <tracy/Tracy.hpp>

#include "opal/process.h"
#include "opal/time.h"
#endif

using namespace Opal;

namespace
{
constexpr bool k_profiling =
#if defined(OPAL_PROFILING)
    true;
#else
    false;
#endif

constexpr i32 k_marker_evaluations =
#if defined(OPAL_PROFILING)
    1;
#else
    0;
#endif

constexpr u64 ExpectedCurrentId(u64 id)
{
    return k_profiling ? id : 0;
}

constexpr u64 k_not_seen = std::numeric_limits<u64>::max();
constexpr u64 k_outer_run_id = 0x0A11'0001;
constexpr u64 k_inner_run_id = 0x0A11'0002;
constexpr u64 k_first_sibling_run_id = 0x0A11'0003;
constexpr u64 k_second_sibling_run_id = 0x0A11'0004;
constexpr u64 k_returning_run_id = 0x0A11'0005;

constexpr size_t k_nested_capacity = 2;
constexpr u32 k_nested_children = 6;

constexpr size_t k_saturated_capacity = 2;
constexpr u32 k_saturated_jobs = 6;

constexpr u32 k_abandoned_jobs = 3;

constexpr size_t k_shutdown_capacity = 1024;
constexpr u32 k_shutdown_children = 8;
constexpr u32 k_shutdown_queued = 4;
constexpr u32 k_shutdown_probe_limit = 1000;
constexpr u32 k_shutdown_first_child_slot = 1;
constexpr u32 k_shutdown_first_queued_slot = k_shutdown_first_child_slot + k_shutdown_children;
constexpr u32 k_shutdown_first_probe_slot = k_shutdown_first_queued_slot + k_shutdown_queued;
constexpr u32 k_shutdown_slot_count = k_shutdown_first_probe_slot + k_shutdown_probe_limit;

constexpr size_t k_long_pool_name_size = 300;

#if defined(OPAL_PROFILING)
constexpr u32 k_id_thread_count = 4;
constexpr u32 k_ids_per_thread = 250;
#endif

class Gate
{
public:
    void Open()
    {
        m_open.Store<MemoryOrder::Release>(1);
        m_open.NotifyAll();
    }

    void Wait() const
    {
        while (m_open.Load<MemoryOrder::Acquire>() == 0)
        {
            m_open.Wait<MemoryOrder::Acquire>(0);
        }
    }

private:
    Atomic<u32> m_open = 0;
};

class Tally
{
public:
    void Add()
    {
        m_value.FetchAdd<MemoryOrder::AcqRel>(1);
        m_value.NotifyAll();
    }

    void WaitFor(u32 target) const
    {
        for (u32 seen = m_value.Load<MemoryOrder::Acquire>(); seen < target; seen = m_value.Load<MemoryOrder::Acquire>())
        {
            m_value.Wait<MemoryOrder::Acquire>(seen);
        }
    }

    [[nodiscard]] u32 Get() const { return m_value.Load<MemoryOrder::Acquire>(); }

private:
    Atomic<u32> m_value = 0;
};

class PlainRunnable final : public Runnable
{
public:
    void Run() override {}
};

class ProbeRunnable final : public Runnable
{
public:
    void Run() override
    {
        m_seen_current.Store(GetCurrentProfileId());
        m_runs.FetchAdd(1);
    }

    [[nodiscard]] u64 GetSeenCurrent() const { return m_seen_current.Load(); }
    [[nodiscard]] u32 GetRuns() const { return m_runs.Load(); }

private:
    Atomic<u64> m_seen_current = k_not_seen;
    Atomic<u32> m_runs = 0;
};

SharedPtr<ProbeRunnable> MakeProbe()
{
    SharedPtr<ProbeRunnable> probe(GetDefaultAllocator());
    REQUIRE(probe.IsValid());
    return probe;
}

template <typename Function, typename... Args>
ThreadHandle CreateThreadOrFail(Function&& function, Args&&... args)
{
    Expected<ThreadHandle, ErrorCode> handle = CreateThread(std::forward<Function>(function), std::forward<Args>(args)...);
    REQUIRE(handle.HasValue());
    return handle.GetValue();
}

ScopePtr<ThreadPool> CreatePoolOrFail(size_t thread_count, size_t channel_capacity = 128, StringViewUtf8 name = {})
{
    ThreadPoolDesc desc;
    desc.thread_count = thread_count;
    desc.channel_capacity = channel_capacity;
    desc.name = name;
    Expected<ScopePtr<ThreadPool>, ErrorCode> pool = ThreadPool::Create(desc);
    REQUIRE(pool.HasValue());
    return Move(pool.GetValue());
}

ScopePtr<ThreadPool> CreatePoolFromTemporaryName(StringViewUtf8 name)
{
    Expected<DynamicArray<char8>, ErrorCode> copy = DynamicArray<char8>::Create(name.GetData(), name.GetSize());
    REQUIRE(copy.HasValue());
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1, 128, StringViewUtf8(copy.GetValue().GetData(), copy.GetValue().GetSize()));
    for (char8& code_unit : copy.GetValue())
    {
        code_unit = '#';
    }
    return pool;
}

template <typename T>
Future<T> TakeSubmitted(Expected<Future<T>, ErrorCode>&& submitted)
{
    REQUIRE(submitted.HasValue());
    return Move(submitted.GetValue());
}

template <typename T>
T TakeValue(Future<T>& future)
{
    REQUIRE(future.IsValid());
    Expected<T, ErrorCode> result = future.Get();
    REQUIRE(result.HasValue());
    return Move(result.GetValue());
}

void PushId(DynamicArray<u64>& ids, u64 id)
{
    REQUIRE(ids.PushBack(id) == ErrorCode::Success);
}

struct IdSummary
{
    u64 zero = 0;
    u64 repeated = 0;
};

IdSummary SummarizeIds(DynamicArray<u64>& ids)
{
    Sort(ids);
    IdSummary summary;
    for (size_t i = 0; i < ids.GetSize(); ++i)
    {
        const u64 id = ids.GetUnchecked(i);
        if (id == 0)
        {
            ++summary.zero;
        }
        else if (i > 0 && id == ids.GetUnchecked(i - 1))
        {
            ++summary.repeated;
        }
    }
    return summary;
}

void CheckJobIds(DynamicArray<u64>& ids)
{
    const IdSummary summary = SummarizeIds(ids);
    CHECK(summary.zero == (k_profiling ? size_t{0} : ids.GetSize()));
    CHECK(summary.repeated == 0);
}

struct IdMarkerCalls
{
    i32 scope_id = 0;
    i32 run_id = 0;
    i32 message_text = 0;
    i32 message_id = 0;
};

u64 MarkWithIds(u64 scope_id, u64 run_id, const char8* text, u64 message_id, IdMarkerCalls& calls)
{
    OPAL_PROFILE_SCOPE_ID("Profile id scope", (++calls.scope_id, scope_id));
    OPAL_PROFILE_RUN((++calls.run_id, run_id));
    OPAL_PROFILE_MESSAGE_ID((++calls.message_text, text), (++calls.message_id, message_id));
    return GetCurrentProfileId();
}

u64 CurrentInsideReturningRun(u64 id)
{
    OPAL_PROFILE_RUN(id);
    return GetCurrentProfileId();
}

struct SiblingIdCalls
{
    i32 first_scope = 0;
    i32 second_scope = 0;
    i32 run = 0;
    i32 early_scope = 0;
    i32 late_scope = 0;
};

i32 MarkSiblingIdScopes(bool return_early, u64 first_id, u64 second_id, u64 run_id, SiblingIdCalls& calls, u64& current_inside)
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_SCOPE_ID("Profile first id sibling", (++calls.first_scope, first_id));
    OPAL_PROFILE_SCOPE("Profile plain sibling");
    OPAL_PROFILE_SCOPE_ID("Profile second id sibling", (++calls.second_scope, second_id));
    OPAL_PROFILE_RUN((++calls.run, run_id));
    {
        OPAL_PROFILE_SCOPE_ID("Profile early id scope", (++calls.early_scope, first_id));
        if (return_early)
        {
            current_inside = GetCurrentProfileId();
            return 11;
        }
    }
    {
        OPAL_PROFILE_SCOPE_ID("Profile late id scope", (++calls.late_scope, second_id));
        current_inside = GetCurrentProfileId();
        return 23;
    }
}

struct NestingRecord
{
    bool outer_running = false;
    u32 child_runs = 0;
    u32 nested_child_runs = 0;
    u32 child_id_mismatches = 0;
    u32 outer_id_mismatches = 0;
    u32 zero_ids = 0;
    u32 rejected = 0;
};

class NestedChild final : public Runnable
{
public:
    explicit NestedChild(NestingRecord& record) : m_record(&record) {}

    void Run() override
    {
        ++m_record->child_runs;
        if (m_record->outer_running)
        {
            ++m_record->nested_child_runs;
        }
        if (GetCurrentProfileId() != GetProfileId())
        {
            ++m_record->child_id_mismatches;
        }
        if (GetProfileId() == 0)
        {
            ++m_record->zero_ids;
        }
    }

private:
    NestingRecord* m_record;
};

class FillingTask final : public Runnable
{
public:
    FillingTask(ThreadPool& pool, NestingRecord& record) : m_pool(&pool), m_record(&record) {}

    void Run() override
    {
        const u64 own_id = GetProfileId();
        if (own_id == 0)
        {
            ++m_record->zero_ids;
        }
        if (GetCurrentProfileId() != own_id)
        {
            ++m_record->outer_id_mismatches;
        }
        m_record->outer_running = true;
        for (u32 i = 0; i < k_nested_children; ++i)
        {
            SharedPtr<NestedChild> child(&m_pool->GetAllocator(), *m_record);
            if (!child.IsValid() || m_pool->Post(SharedPtr<Runnable>(Move(child))) != ErrorCode::Success)
            {
                ++m_record->rejected;
            }
            if (GetCurrentProfileId() != own_id)
            {
                ++m_record->outer_id_mismatches;
            }
        }
        m_record->outer_running = false;
    }

private:
    ThreadPool* m_pool;
    NestingRecord* m_record;
};

struct SaturatedResult
{
    u32 index = 0;
    u64 profile_id = 0;
};

void RunSaturatedPool()
{
    Gate gate;
    Tally blocker_started;
    Tally posts_returned;
    Future<SaturatedResult> jobs[k_saturated_jobs];
    u32 refused = 0;
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1, k_saturated_capacity, "Saturated");
    auto open_gate = MakeScopeGuard([&gate] { gate.Open(); });

    Future<u64> blocker = TakeSubmitted(pool->Submit(
        [&gate, &blocker_started]
        {
            blocker_started.Add();
            gate.Wait();
            return GetCurrentProfileId();
        }));
    blocker_started.WaitFor(1);

    const ThreadHandle poster = CreateThreadOrFail(
        [](Ref<ThreadPool> in_pool, Future<SaturatedResult>* out_jobs, Ref<Tally> in_posts_returned, u32* out_refused)
        {
            OPAL_PROFILE_THREAD("Profile poster");
            for (u32 i = 0; i < k_saturated_jobs; ++i)
            {
                Expected<Future<SaturatedResult>, ErrorCode> submitted =
                    in_pool->Submit([i] { return SaturatedResult{i, GetCurrentProfileId()}; });
                if (submitted.HasValue())
                {
                    out_jobs[i] = Move(submitted.GetValue());
                }
                else
                {
                    ++*out_refused;
                }
                in_posts_returned->Add();
            }
        },
        Ref(*pool), &jobs[0], Ref(posts_returned), &refused);
    posts_returned.WaitFor(2);
    gate.Open();
    JoinThread(poster);
    pool->WaitForAll();

    CHECK(refused == 0);
    CHECK(posts_returned.Get() == k_saturated_jobs);
    DynamicArray<u64> ids;
    PushId(ids, TakeValue(blocker));
    for (u32 i = 0; i < k_saturated_jobs; ++i)
    {
        const SaturatedResult result = TakeValue(jobs[i]);
        CHECK(result.index == i);
        PushId(ids, result.profile_id);
    }
    CheckJobIds(ids);
}

void RunRefusedThenInline()
{
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1);
    CHECK(pool->Post(SharedPtr<Runnable>{}) == ErrorCode::InvalidArgument);
    pool->Close();

    SharedPtr<ProbeRunnable> job = MakeProbe();
    const u64 id = job->GetProfileId();
    CHECK((id != 0) == k_profiling);
    SharedPtr<Runnable> work(job.Clone());
    CHECK(pool->Post(Move(work)) == ErrorCode::ChannelClosed);
    REQUIRE(work.IsValid());
    CHECK(work->GetProfileId() == id);
    {
        OPAL_PROFILE_RUN(id);
        work->Run();
    }
    CHECK(job->GetRuns() == 1);
    CHECK(job->GetSeenCurrent() == id);
    CHECK(work->GetProfileId() == id);
    CHECK(GetCurrentProfileId() == 0);
}

void RunRefusedContinuation()
{
    TaskQueue queue;
    CHECK(queue.Post(SharedPtr<Runnable>{}) == ErrorCode::InvalidArgument);
    queue.Close();

    Expected<Promise<i32>, ErrorCode> promise = Promise<i32>::Create();
    REQUIRE(promise.HasValue());
    i32 continuation_runs = 0;
    Future<i32> next = promise.GetValue().GetFuture().Then(queue,
                                                           [&continuation_runs](Expected<i32, ErrorCode>&& value)
                                                           {
                                                               ++continuation_runs;
                                                               return value.HasValue() ? value.GetValue() + 1 : 0;
                                                           });
    REQUIRE(next.IsValid());
    CHECK(promise.GetValue().SetValue(4));

    Expected<i32, ErrorCode> result = next.Get();
    REQUIRE_FALSE(result.HasValue());
    CHECK(result.GetError() == ErrorCode::ChannelClosed);
    CHECK(queue.RunPending() == 0);
    CHECK(continuation_runs == 0);
    CHECK(GetCurrentProfileId() == 0);
}

void RunAbandonedQueue()
{
    i32 runs = 0;
    Future<i32> jobs[k_abandoned_jobs];
    {
        TaskQueue queue;
        for (u32 i = 0; i < k_abandoned_jobs; ++i)
        {
            jobs[i] = TakeSubmitted(queue.Submit(
                [&runs, i]
                {
                    ++runs;
                    return static_cast<i32>(i);
                }));
        }
        CHECK(queue.GetPendingCount() == k_abandoned_jobs);
    }
    for (Future<i32>& job : jobs)
    {
        REQUIRE(job.IsValid());
        Expected<i32, ErrorCode> result = job.Get();
        REQUIRE_FALSE(result.HasValue());
        CHECK(result.GetError() == ErrorCode::BrokenPromise);
    }
    CHECK(runs == 0);
}

struct ShutdownChildren
{
    Future<u64> futures[k_shutdown_children];
    u32 rejected = 0;
};

Expected<Future<u64>, ErrorCode> SubmitCountedJob(ThreadPool& pool, u32* run_count)
{
    return pool.Submit(
        [run_count]
        {
            ++*run_count;
            return GetCurrentProfileId();
        });
}

void RunShutdown()
{
    Expected<DynamicArray<u32>, ErrorCode> created_runs = DynamicArray<u32>::Create(k_shutdown_slot_count);
    REQUIRE(created_runs.HasValue());
    DynamicArray<u32> runs = Move(created_runs.GetValue());
    u32* run_slots = runs.GetData();
    DynamicArray<Future<u64>> probes;
    REQUIRE(probes.Reserve(k_shutdown_probe_limit) == ErrorCode::Success);
    Future<u64> queued[k_shutdown_queued];
    ShutdownChildren children;
    u32 late_runs = 0;
    Gate gate;
    Tally parent_started;
    Tally closing;
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1, k_shutdown_capacity, "Shutdown");
    auto open_gate = MakeScopeGuard([&gate] { gate.Open(); });

    ThreadPool* parent_pool = pool.Get();
    Future<u64> parent = TakeSubmitted(pool->Submit(
        [parent_pool, run_slots, &gate, &parent_started, &children]
        {
            ++run_slots[0];
            parent_started.Add();
            gate.Wait();
            for (u32 i = 0; i < k_shutdown_children; ++i)
            {
                Expected<Future<u64>, ErrorCode> child = SubmitCountedJob(*parent_pool, run_slots + k_shutdown_first_child_slot + i);
                if (child.HasValue())
                {
                    children.futures[i] = Move(child.GetValue());
                }
                else
                {
                    ++children.rejected;
                }
            }
            return GetCurrentProfileId();
        }));
    parent_started.WaitFor(1);

    for (u32 i = 0; i < k_shutdown_queued; ++i)
    {
        queued[i] = TakeSubmitted(SubmitCountedJob(*pool, run_slots + k_shutdown_first_queued_slot + i));
    }

    const ThreadHandle closer = CreateThreadOrFail(
        [](Ref<ThreadPool> in_pool, Ref<Tally> in_closing)
        {
            in_closing->Add();
            in_pool->Close();
        },
        Ref(*pool), Ref(closing));
    closing.WaitFor(1);

    u32 refused_probes = 0;
    for (u32 i = 0; i < k_shutdown_probe_limit && refused_probes == 0; ++i)
    {
        Expected<Future<u64>, ErrorCode> probe = SubmitCountedJob(*pool, run_slots + k_shutdown_first_probe_slot + i);
        if (probe.HasValue())
        {
            OPAL_VERIFY(probes.PushBack(Move(probe.GetValue())) == ErrorCode::Success, "Room for every probe was reserved");
            YieldCurrentThread();
        }
        else
        {
            CHECK(probe.GetError() == ErrorCode::ChannelClosed);
            ++refused_probes;
        }
    }
    gate.Open();
    JoinThread(closer);

    CHECK(children.rejected == 0);
    DynamicArray<u64> ids;
    PushId(ids, TakeValue(parent));
    for (Future<u64>& child : children.futures)
    {
        PushId(ids, TakeValue(child));
    }
    for (Future<u64>& job : queued)
    {
        PushId(ids, TakeValue(job));
    }
    for (Future<u64>& probe : probes)
    {
        PushId(ids, TakeValue(probe));
    }
    CheckJobIds(ids);

    const u32 accepted_slots = k_shutdown_first_probe_slot + static_cast<u32>(probes.GetSize());
    u32 wrong_run_counts = 0;
    for (u32 slot = 0; slot < k_shutdown_slot_count; ++slot)
    {
        const u32 expected_runs = slot < accepted_slots ? 1u : 0u;
        if (runs.GetUnchecked(slot) != expected_runs)
        {
            ++wrong_run_counts;
        }
    }
    CHECK(wrong_run_counts == 0);
    CHECK(pool->GetThreadCount() == 0);

    Expected<Future<u64>, ErrorCode> late = SubmitCountedJob(*pool, &late_runs);
    REQUIRE_FALSE(late.HasValue());
    CHECK(late.GetError() == ErrorCode::ChannelClosed);
    CHECK(late_runs == 0);
}

struct ParentEndResult
{
    bool parent_scope_ended = false;
    u64 profile_id = 0;
};

void RunParentEndsFirst()
{
    Gate gate;
    Tally blocker_started;
    Atomic<u32> parent_scope_ended = 0;
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1);
    auto open_gate = MakeScopeGuard([&gate] { gate.Open(); });

    Future<u64> blocker = TakeSubmitted(pool->Submit(
        [&gate, &blocker_started]
        {
            blocker_started.Add();
            gate.Wait();
            return GetCurrentProfileId();
        }));
    blocker_started.WaitFor(1);

    Future<ParentEndResult> child;
    {
        OPAL_PROFILE_SCOPE("Profile parent scope");
        child = TakeSubmitted(
            pool->Submit([&parent_scope_ended]
                         { return ParentEndResult{parent_scope_ended.Load<MemoryOrder::Acquire>() == 1, GetCurrentProfileId()}; }));
    }
    parent_scope_ended.Store<MemoryOrder::Release>(1);
    gate.Open();

    const ParentEndResult result = TakeValue(child);
    CHECK(result.parent_scope_ended);
    DynamicArray<u64> ids;
    PushId(ids, TakeValue(blocker));
    PushId(ids, result.profile_id);
    CheckJobIds(ids);
}

struct LoadResult
{
    i32 value = 0;
    u64 profile_id = 0;
};

void RunInstallOnOwner()
{
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1);
    Future<LoadResult> loaded = TakeSubmitted(pool->Submit([] { return LoadResult{42, GetCurrentProfileId()}; }));
    const LoadResult load = TakeValue(loaded);
    CHECK(load.value == 42);
    CHECK((load.profile_id != 0) == k_profiling);

    i32 installed = 0;
    {
        OPAL_PROFILE_SCOPE_ID("Profile install", load.profile_id);
        installed = load.value;
        OPAL_PROFILE_MESSAGE_ID("Profile installed", load.profile_id);
    }
    CHECK(installed == 42);
    CHECK(GetCurrentProfileId() == 0);
}

void CheckPoolRuns(ThreadPool& pool, i32 first_value)
{
    Future<i32> first = TakeSubmitted(pool.Submit([first_value] { return first_value; }));
    Future<i32> second = TakeSubmitted(pool.Submit([first_value] { return first_value + 1; }));
    pool.WaitForAll();
    const i32 first_result = TakeValue(first);
    const i32 second_result = TakeValue(second);
    CHECK(first_result == first_value);
    CHECK(second_result == first_value + 1);
}

void RunPlotPools()
{
    {
        ScopePtr<ThreadPool> loader = CreatePoolFromTemporaryName("Loader");
        CheckPoolRuns(*loader, 10);
    }
    {
        ScopePtr<ThreadPool> loader_again = CreatePoolFromTemporaryName("Loader");
        CheckPoolRuns(*loader_again, 20);
    }
    OPAL_PROFILE_MESSAGE("Profile Loader destroyed");

    ScopePtr<ThreadPool> unnamed = CreatePoolOrFail(1);
    CheckPoolRuns(*unnamed, 30);

    Expected<DynamicArray<char8>, ErrorCode> long_name = DynamicArray<char8>::Create(k_long_pool_name_size, 'L');
    REQUIRE(long_name.HasValue());
    ScopePtr<ThreadPool> long_named =
        CreatePoolOrFail(1, 128, StringViewUtf8(long_name.GetValue().GetData(), long_name.GetValue().GetSize()));
    CheckPoolRuns(*long_named, 40);
}
}  // namespace

TEST_CASE("Profile ID markers evaluate each argument once when enabled and never when disabled", "[Profile][T-1]")
{
    IdMarkerCalls calls;
    const u64 first = MarkWithIds(k_outer_run_id, k_inner_run_id, "Profile id message", k_outer_run_id, calls);
    CHECK(first == ExpectedCurrentId(k_inner_run_id));
    CHECK(calls.scope_id == k_marker_evaluations);
    CHECK(calls.run_id == k_marker_evaluations);
    CHECK(calls.message_text == k_marker_evaluations);
    CHECK(calls.message_id == k_marker_evaluations);
    CHECK(GetCurrentProfileId() == 0);

    const u64 second = MarkWithIds(0, k_returning_run_id, "Profile id message without an id", 0, calls);
    CHECK(second == ExpectedCurrentId(k_returning_run_id));
    CHECK(calls.scope_id == 2 * k_marker_evaluations);
    CHECK(calls.run_id == 2 * k_marker_evaluations);
    CHECK(calls.message_text == 2 * k_marker_evaluations);
    CHECK(calls.message_id == 2 * k_marker_evaluations);

    char8 longest_text[256];
    for (char8& code_unit : longest_text)
    {
        code_unit = 'M';
    }
    longest_text[255] = '\0';
    const u64 largest = std::numeric_limits<u64>::max();
    const u64 third = MarkWithIds(largest, largest, longest_text, largest, calls);
    CHECK(third == ExpectedCurrentId(largest));
    CHECK(calls.scope_id == 3 * k_marker_evaluations);
    CHECK(calls.run_id == 3 * k_marker_evaluations);
    CHECK(calls.message_text == 3 * k_marker_evaluations);
    CHECK(calls.message_id == 3 * k_marker_evaluations);
    CHECK(GetCurrentProfileId() == 0);
}

TEST_CASE("ID markers share a block with other markers and close on an early return", "[Profile][T-1]")
{
    SiblingIdCalls calls;
    u64 current = k_not_seen;
    const i32 early = MarkSiblingIdScopes(true, k_outer_run_id, k_inner_run_id, k_first_sibling_run_id, calls, current);
    CHECK(early == 11);
    CHECK(current == ExpectedCurrentId(k_first_sibling_run_id));
    CHECK(GetCurrentProfileId() == 0);
    CHECK(calls.first_scope == k_marker_evaluations);
    CHECK(calls.second_scope == k_marker_evaluations);
    CHECK(calls.run == k_marker_evaluations);
    CHECK(calls.early_scope == k_marker_evaluations);
    CHECK(calls.late_scope == 0);

    current = k_not_seen;
    const i32 late = MarkSiblingIdScopes(false, k_outer_run_id, k_inner_run_id, k_second_sibling_run_id, calls, current);
    CHECK(late == 23);
    CHECK(current == ExpectedCurrentId(k_second_sibling_run_id));
    CHECK(GetCurrentProfileId() == 0);
    CHECK(calls.first_scope == 2 * k_marker_evaluations);
    CHECK(calls.second_scope == 2 * k_marker_evaluations);
    CHECK(calls.run == 2 * k_marker_evaluations);
    CHECK(calls.early_scope == 2 * k_marker_evaluations);
    CHECK(calls.late_scope == k_marker_evaluations);
}

TEST_CASE("Profile IDs are u64 and GetProfileId reads a const Runnable", "[Profile][T-1][T-2]")
{
    STATIC_REQUIRE(k_is_same_value<decltype(std::declval<const Runnable&>().GetProfileId()), u64>);
    STATIC_REQUIRE(k_is_same_value<decltype(GetCurrentProfileId()), u64>);

    PlainRunnable runnable;
    const Runnable& as_const = runnable;
    const u64 id = as_const.GetProfileId();
    CHECK((id != 0) == k_profiling);
    CHECK(runnable.GetProfileId() == id);
}

#if !defined(OPAL_PROFILING)
TEST_CASE("A disabled build gives Runnable no profile ID and no current ID", "[Profile][T-1]")
{
    STATIC_REQUIRE(sizeof(Runnable) == sizeof(void*));

    PlainRunnable runnable;
    PlainRunnable copy(runnable);
    CHECK(runnable.GetProfileId() == 0);
    CHECK(copy.GetProfileId() == 0);
    CHECK(GetCurrentProfileId() == 0);
    {
        OPAL_PROFILE_RUN(k_outer_run_id);
        CHECK(GetCurrentProfileId() == 0);
    }

    TaskQueue queue;
    SharedPtr<ProbeRunnable> job = MakeProbe();
    CHECK(job->GetProfileId() == 0);
    REQUIRE(queue.Post(SharedPtr<Runnable>(job.Clone())) == ErrorCode::Success);
    Future<u64> queued = TakeSubmitted(queue.Submit([] { return GetCurrentProfileId(); }));
    CHECK(queue.RunPending() == 2);
    CHECK(job->GetRuns() == 1);
    CHECK(job->GetSeenCurrent() == 0);
    const u64 seen = TakeValue(queued);
    CHECK(seen == 0);
}

TEST_CASE("A pool task sees no profile ID in a disabled build", "[Profile][T-1]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    ScopePtr<ThreadPool> pool = CreatePoolOrFail(2);
    SharedPtr<ProbeRunnable> job = MakeProbe();
    REQUIRE(pool->Post(SharedPtr<Runnable>(job.Clone())) == ErrorCode::Success);
    Future<u64> submitted = TakeSubmitted(pool->Submit([] { return GetCurrentProfileId(); }));
    pool->WaitForAll();

    CHECK(job->GetRuns() == 1);
    CHECK(job->GetSeenCurrent() == 0);
    CHECK(job->GetProfileId() == 0);
    const u64 seen = TakeValue(submitted);
    CHECK(seen == 0);
    CHECK(GetCurrentProfileId() == 0);
}
#endif

#if defined(OPAL_PROFILING)
TEST_CASE("Runnables built on four threads get distinct nonzero profile IDs", "[Profile][T-2]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    Expected<DynamicArray<u64>, ErrorCode> created = DynamicArray<u64>::Create(k_id_thread_count * k_ids_per_thread);
    REQUIRE(created.HasValue());
    DynamicArray<u64> ids = Move(created.GetValue());
    u64* slots = ids.GetData();
    Gate start;
    DynamicArray<ThreadHandle> threads;
    REQUIRE(threads.Reserve(k_id_thread_count) == ErrorCode::Success);
    {
        auto finish_threads = MakeScopeGuard(
            [&start, &threads]
            {
                start.Open();
                for (const ThreadHandle& thread : threads)
                {
                    JoinThread(thread);
                }
            });
        for (u32 t = 0; t < k_id_thread_count; ++t)
        {
            const ThreadHandle thread = CreateThreadOrFail(
                [](Ref<Gate> in_start, u64* out_ids)
                {
                    in_start->Wait();
                    for (u32 i = 0; i < k_ids_per_thread; ++i)
                    {
                        PlainRunnable runnable;
                        out_ids[i] = runnable.GetProfileId();
                    }
                },
                Ref(start), slots + t * k_ids_per_thread);
            REQUIRE(threads.PushBack(thread) == ErrorCode::Success);
        }
    }

    const IdSummary summary = SummarizeIds(ids);
    CHECK(summary.zero == 0);
    CHECK(summary.repeated == 0);
}

TEST_CASE("A copied Runnable gets a profile ID of its own and assignment keeps the target's", "[Profile][T-2]")
{
    PlainRunnable source;
    const u64 source_id = source.GetProfileId();
    PlainRunnable copy(source);
    CHECK(source_id != 0);
    CHECK(copy.GetProfileId() != 0);
    CHECK(copy.GetProfileId() != source_id);
    CHECK(source.GetProfileId() == source_id);

    PlainRunnable target;
    const u64 target_id = target.GetProfileId();
    CHECK(target_id != 0);
    CHECK(target_id != source_id);
    target = source;
    CHECK(target.GetProfileId() == target_id);
    CHECK(source.GetProfileId() == source_id);
}

TEST_CASE("Work a closed pool refuses keeps its profile ID through an inline run and a later post", "[Profile][T-2]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1);
    pool->Close();
    SharedPtr<ProbeRunnable> job = MakeProbe();
    const u64 id = job->GetProfileId();
    CHECK(id != 0);

    SharedPtr<Runnable> work(job.Clone());
    CHECK(pool->Post(Move(work)) == ErrorCode::ChannelClosed);
    REQUIRE(work.IsValid());
    CHECK(work->GetProfileId() == id);
    CHECK(pool->Post(Move(work)) == ErrorCode::ChannelClosed);
    REQUIRE(work.IsValid());
    CHECK(work->GetProfileId() == id);

    {
        OPAL_PROFILE_RUN(id);
        work->Run();
        CHECK(GetCurrentProfileId() == id);
    }
    CHECK(GetCurrentProfileId() == 0);
    CHECK(job->GetRuns() == 1);
    CHECK(job->GetSeenCurrent() == id);
    CHECK(job->GetProfileId() == id);

    TaskQueue queue;
    REQUIRE(queue.Post(Move(work)) == ErrorCode::Success);
    CHECK(queue.RunPending() == 1);
    CHECK(job->GetRuns() == 2);
    CHECK(job->GetSeenCurrent() == id);
    CHECK(job->GetProfileId() == id);
    CHECK(GetCurrentProfileId() == 0);
}

namespace
{
struct ContinuationIds
{
    u64 task = 0;
    u64 continuation = 0;
};
}  // namespace

TEST_CASE("Submitted tasks, posted work and continuations each run under a profile ID of their own", "[Profile][T-2]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    CHECK(GetCurrentProfileId() == 0);
    TaskQueue queue;
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(2);
    Future<u64> first = TakeSubmitted(pool->Submit([] { return GetCurrentProfileId(); }));
    Future<u64> second = TakeSubmitted(pool->Submit([] { return GetCurrentProfileId(); }));
    SharedPtr<ProbeRunnable> posted = MakeProbe();
    REQUIRE(pool->Post(SharedPtr<Runnable>(posted.Clone())) == ErrorCode::Success);
    pool->WaitForAll();
    CHECK(GetCurrentProfileId() == 0);

    const u64 first_id = TakeValue(first);
    const u64 second_id = TakeValue(second);
    CHECK(first_id != 0);
    CHECK(second_id != 0);
    CHECK(first_id != second_id);
    CHECK(posted->GetRuns() == 1);
    CHECK(posted->GetProfileId() != 0);
    CHECK(posted->GetSeenCurrent() == posted->GetProfileId());

    Future<u64> queued = TakeSubmitted(queue.Submit([] { return GetCurrentProfileId(); }));
    SharedPtr<ProbeRunnable> queued_work = MakeProbe();
    REQUIRE(queue.Post(SharedPtr<Runnable>(queued_work.Clone())) == ErrorCode::Success);
    CHECK(queue.RunPending() == 2);
    CHECK(GetCurrentProfileId() == 0);
    const u64 queued_id = TakeValue(queued);
    CHECK(queued_id != 0);
    CHECK(queued_id != first_id);
    CHECK(queued_id != second_id);
    CHECK(queued_work->GetRuns() == 1);
    CHECK(queued_work->GetSeenCurrent() == queued_work->GetProfileId());

    Future<u64> task = TakeSubmitted(pool->Submit([] { return GetCurrentProfileId(); }));
    Future<ContinuationIds> continued =
        task.Then(queue, [](Expected<u64, ErrorCode>&& task_id)
                  { return ContinuationIds{task_id.HasValue() ? task_id.GetValue() : u64{0}, GetCurrentProfileId()}; });
    REQUIRE(continued.IsValid());
    while (!continued.IsReady())
    {
        queue.WaitFor(100);
        queue.RunPending();
    }
    const ContinuationIds ids = TakeValue(continued);
    CHECK(ids.task != 0);
    CHECK(ids.continuation != 0);
    CHECK(ids.continuation != ids.task);
    CHECK(GetCurrentProfileId() == 0);

    u64 other_thread_current = k_not_seen;
    {
        OPAL_PROFILE_RUN(k_outer_run_id);
        const ThreadHandle other =
            CreateThreadOrFail([](u64* out_current) { *out_current = GetCurrentProfileId(); }, &other_thread_current);
        JoinThread(other);
        CHECK(GetCurrentProfileId() == k_outer_run_id);
    }
    CHECK(other_thread_current == 0);
    CHECK(GetCurrentProfileId() == 0);
}
#endif

TEST_CASE("Runs made to free room in a full channel set the current profile ID and restore the outer one", "[Profile][T-3]")
{
    OPAL_SKIP_WITHOUT_THREADS();

    NestingRecord record;
    ScopePtr<ThreadPool> pool = CreatePoolOrFail(1, k_nested_capacity, "Nested");
    SharedPtr<FillingTask> outer(&pool->GetAllocator(), *pool, record);
    REQUIRE(outer.IsValid());
    REQUIRE(pool->Post(SharedPtr<Runnable>(Move(outer))) == ErrorCode::Success);
    pool->WaitForAll();

    CHECK(record.rejected == 0);
    CHECK(record.child_runs == k_nested_children);
    CHECK(record.nested_child_runs > 0);
    CHECK(record.child_id_mismatches == 0);
    CHECK(record.outer_id_mismatches == 0);
    CHECK(record.zero_ids == (k_profiling ? 0u : k_nested_children + 1));
    CHECK(GetCurrentProfileId() == 0);
}

TEST_CASE("Nested profile run scopes restore the outer current ID", "[Profile][T-3]")
{
    CHECK(GetCurrentProfileId() == 0);
    {
        OPAL_PROFILE_RUN(k_outer_run_id);
        CHECK(GetCurrentProfileId() == ExpectedCurrentId(k_outer_run_id));
        {
            OPAL_PROFILE_RUN(k_inner_run_id);
            CHECK(GetCurrentProfileId() == ExpectedCurrentId(k_inner_run_id));
        }
        CHECK(GetCurrentProfileId() == ExpectedCurrentId(k_outer_run_id));
        {
            OPAL_PROFILE_RUN(k_first_sibling_run_id);
            OPAL_PROFILE_RUN(k_second_sibling_run_id);
            CHECK(GetCurrentProfileId() == ExpectedCurrentId(k_second_sibling_run_id));
        }
        CHECK(GetCurrentProfileId() == ExpectedCurrentId(k_outer_run_id));
        const u64 returned = CurrentInsideReturningRun(k_returning_run_id);
        CHECK(returned == ExpectedCurrentId(k_returning_run_id));
        CHECK(GetCurrentProfileId() == ExpectedCurrentId(k_outer_run_id));
    }
    CHECK(GetCurrentProfileId() == 0);
}

TEST_CASE("A saturated pool completes every job a blocked poster submitted", "[Profile][T-4]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    RunSaturatedPool();
}

TEST_CASE("Work a closed pool refuses runs inline under its own profile ID", "[Profile][T-5]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    RunRefusedThenInline();
}

TEST_CASE("A continuation refused by a closed TaskQueue reports ChannelClosed", "[Profile][T-5]")
{
    RunRefusedContinuation();
}

TEST_CASE("A TaskQueue destroyed with work queued abandons it without running it", "[Profile][T-6]")
{
    RunAbandonedQueue();
}

TEST_CASE("Closing a pool runs every accepted job once, including jobs that running jobs submit", "[Profile][T-7]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    RunShutdown();
}

TEST_CASE("A job submitted from a scope that ends before the job starts completes", "[Profile][T-8]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    RunParentEndsFirst();
}

TEST_CASE("A task hands its current profile ID back with its result for the owner thread", "[Profile][T-9]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    RunInstallOnOwner();
}

TEST_CASE("Named, renamed, unnamed and overlong-named pools run their work", "[Profile][T-10]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    RunPlotPools();
}

#if defined(OPAL_PROFILER_TRACY)
TEST_CASE("Capture Opal work across threads", "[Profile][.ProfileCapture][T-4][T-5][T-6][T-7][T-8][T-9][T-10]")
{
    const Expected<StringUtf8, ErrorCode> opt_in = GetEnvironmentVariable("OPAL_TEST_PROFILE_CAPTURE");
    if (!opt_in.HasValue() || opt_in.GetValue() != "1")
    {
        SKIP("Set OPAL_TEST_PROFILE_CAPTURE=1 to run the Tracy capture scenario");
    }

    std::fputs("Waiting up to 30 seconds for a Tracy v0.11.1 connection.\n", stderr);
    const f64 deadline_ms = GetMilliSeconds() + 30000.0;
    while (!TracyIsConnected && GetMilliSeconds() < deadline_ms)
    {
        SleepCurrentThread(20);
    }
    REQUIRE(TracyIsConnected);

    OPAL_PROFILE_MESSAGE("Opal profile threads capture begin");
    OPAL_PROFILE_MESSAGE("Opal profile threads T-10");
    RunPlotPools();
    OPAL_PROFILE_MESSAGE("Opal profile threads T-4");
    RunSaturatedPool();
    OPAL_PROFILE_MESSAGE("Opal profile threads T-5");
    RunRefusedThenInline();
    RunRefusedContinuation();
    OPAL_PROFILE_MESSAGE("Opal profile threads T-6");
    RunAbandonedQueue();
    OPAL_PROFILE_MESSAGE("Opal profile threads T-7");
    RunShutdown();
    OPAL_PROFILE_MESSAGE("Opal profile threads T-8");
    RunParentEndsFirst();
    OPAL_PROFILE_MESSAGE("Opal profile threads T-9");
    RunInstallOnOwner();
    OPAL_PROFILE_MESSAGE("Opal profile threads capture end");
    CHECK(TracyIsConnected);
}
#endif
