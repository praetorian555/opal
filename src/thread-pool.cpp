#include "opal/threading/thread-pool.h"

#if defined(OPAL_PROFILER_TRACY)
#include <atomic>
#include <common/TracyVersion.hpp>
#include <cstring>
#include <new>
#endif

#include "opal/container/in-place-string.h"
#include "opal/container/string-format.h"
#include "opal/profile.h"
#include "opal/scope-guard.h"
#include "opal/threading/cpu-pause.h"
#include "opal/try.h"
#if defined(OPAL_PROFILING)
#include "opal/time.h"
#endif

#if defined(OPAL_PROFILER_TRACY)
static_assert(tracy::Version::Major == 0 && tracy::Version::Minor == 11 && tracy::Version::Patch == 1,
              "Opal::Impl::ProfileThread publishes thread names through Tracy 0.11.1 internals. Check it against this client.");

namespace tracy
{
std::atomic<ThreadNameData*>& GetThreadNameData();
}

void Opal::Impl::ProfileThread(const char* name)
{
    thread_local const char* t_last_name = nullptr;
    if (t_last_name != nullptr && std::strcmp(t_last_name, name) == 0)
    {
        return;
    }

    const size_t bytes = std::strlen(name) + 1;
    void* storage = tracy::tracy_malloc(sizeof(tracy::ThreadNameData) + bytes);
    if (storage == nullptr)
    {
        return;
    }
    auto* data = new (storage) tracy::ThreadNameData{};
    char* copy = reinterpret_cast<char*>(data + 1);
    std::memcpy(copy, name, bytes);
    data->id = tracy::GetThreadHandle();
    data->name = copy;
    auto& names = tracy::GetThreadNameData();
    data->next = names.load(std::memory_order_relaxed);
    while (!names.compare_exchange_weak(data->next, data, std::memory_order_release, std::memory_order_relaxed))
    {
    }
    t_last_name = copy;
}
#endif

#if defined(OPAL_PROFILING)
struct Opal::Impl::RunnableProfileAccess
{
    static void ClearAcceptedTime(Runnable& work) { work.m_accepted_us.Store<MemoryOrder::Relaxed>(0.0); }
    static void SetAcceptedTime(Runnable& work, f64 time_us) { work.m_accepted_us.Store<MemoryOrder::Relaxed>(time_us); }

    static bool TrySetAcceptedTime(Runnable& work, f64 time_us)
    {
        f64 expected = 0.0;
        return work.m_accepted_us.CompareExchangeStrong<MemoryOrder::Release, MemoryOrder::Relaxed>(expected, time_us);
    }

    static f64 TakeAcceptedTime(Runnable& work) { return work.m_accepted_us.Exchange<MemoryOrder::Acquire>(-1.0); }
};
#endif

namespace
{
using ReceiverType = Opal::ReceiverMPMC<Opal::SharedPtr<Opal::Runnable>, true>;

thread_local const Opal::ThreadPool* t_worker_pool = nullptr;

// Set while a worker runs a queued task inside Post to make room in a full channel.
thread_local bool t_is_making_room = false;

// Tasks submitted into a full channel by a task that a worker ran to make room. The Post that ran it sends them before returning.
thread_local Opal::DynamicArray<Opal::SharedPtr<Opal::Runnable>> t_deferred;

#if defined(OPAL_PROFILING)
void PlotCount(const char* name, Opal::Atomic<Opal::i64>& count, Opal::i64 change)
{
    Opal::Impl::ProfileCounter(name, count.FetchAdd<Opal::MemoryOrder::Relaxed>(change) + change);
}

Opal::SharedPtr<Opal::Runnable> BeginAccepting(const Opal::Impl::ThreadPoolPlots& plots, Opal::SharedPtr<Opal::Runnable>& work)
{
    if (plots.names == nullptr)
    {
        return {};
    }
    Opal::Impl::RunnableProfileAccess::ClearAcceptedTime(*work.Get());
    return work.Clone();
}

void FinishAccepting(Opal::Impl::ThreadPoolPlots& plots, Opal::SharedPtr<Opal::Runnable>& accepted)
{
    if (!accepted.IsValid())
    {
        return;
    }
    PlotCount(plots.names->queued, plots.queued, 1);
    if (!Opal::Impl::RunnableProfileAccess::TrySetAcceptedTime(*accepted.Get(), Opal::GetMicroSeconds()))
    {
        PlotCount(plots.names->queued, plots.queued, -1);
    }
    accepted.Reset();
}

void AcceptDeferred(Opal::Impl::ThreadPoolPlots& plots, Opal::SharedPtr<Opal::Runnable>& accepted)
{
    if (!accepted.IsValid())
    {
        return;
    }
    Opal::Impl::RunnableProfileAccess::SetAcceptedTime(*accepted.Get(), Opal::GetMicroSeconds());
    PlotCount(plots.names->queued, plots.queued, 1);
    accepted.Reset();
}

void CountStarted(Opal::Impl::ThreadPoolPlots& plots, Opal::Runnable& task)
{
    if (plots.names == nullptr)
    {
        return;
    }
    const Opal::f64 accepted_us = Opal::Impl::RunnableProfileAccess::TakeAcceptedTime(task);
    Opal::f64 wait_us = 0.0;
    if (accepted_us > 0.0)
    {
        PlotCount(plots.names->queued, plots.queued, -1);
        const Opal::f64 elapsed_us = Opal::GetMicroSeconds() - accepted_us;
        wait_us = elapsed_us > 0.0 ? elapsed_us : 0.0;
    }
    PlotCount(plots.names->running, plots.running, 1);
    Opal::Impl::ProfileCounter(plots.names->queue_wait, wait_us);
}

void CountFinished(Opal::Impl::ThreadPoolPlots& plots)
{
    if (plots.names != nullptr)
    {
        PlotCount(plots.names->running, plots.running, -1);
    }
}
#endif
}  // namespace

struct Opal::ThreadPool::Worker
{
#if defined(OPAL_PROFILING)
    InPlaceStringUtf8<255> name;
#endif

    void operator()(ReceiverType receiver, ThreadPool* pool) const;
};

void Opal::ThreadPool::Worker::operator()(ReceiverType receiver, ThreadPool* pool) const
{
#if defined(OPAL_PROFILING)
    if (!name.IsEmpty())
    {
        OPAL_PROFILE_THREAD(name.GetData());
    }
#endif
    t_worker_pool = pool;
    while (true)
    {
        auto result = receiver.Receive();
        if (!result.HasValue())
        {
            break;
        }
        pool->RunTask(result.GetValue());
    }
    t_worker_pool = nullptr;
}

Opal::Expected<Opal::ScopePtr<Opal::ThreadPool>, Opal::ErrorCode> Opal::ThreadPool::Create(size_t thread_count, size_t channel_capacity,
                                                                                         AllocatorBase* allocator)
{
    ThreadPoolDesc desc;
    desc.thread_count = thread_count;
    desc.channel_capacity = channel_capacity;
    desc.allocator = allocator;
    return Create(desc);
}

Opal::Expected<Opal::ScopePtr<Opal::ThreadPool>, Opal::ErrorCode> Opal::ThreadPool::Create(const ThreadPoolDesc& desc)
{
    using Result = Expected<ScopePtr<ThreadPool>, ErrorCode>;
    AllocatorBase* allocator = desc.allocator != nullptr ? desc.allocator : GetDefaultAllocator();
    if (!allocator->IsThreadSafe())
    {
        return Result(ErrorCode::InvalidArgument);
    }
    if (!desc.worker_cores.IsEmpty())
    {
        if (desc.worker_cores.GetSize() != desc.thread_count)
        {
            return Result(ErrorCode::InvalidArgument);
        }
        for (const u32 core : desc.worker_cores)
        {
            if (core >= 64)
            {
                return Result(ErrorCode::InvalidArgument);
            }
        }
    }
    ScopePtr<ThreadPool> pool = MakeScoped<ThreadPool>(allocator, CreateKey{}, desc.channel_capacity, allocator);
    if (!pool.IsValid() || !pool->m_communicator.transmitter.IsValid())
    {
        return Result(ErrorCode::OutOfMemory);
    }
    auto close_on_failure = MakeScopeGuard([&pool] { pool->Close(); });
#if defined(OPAL_PROFILING)
    pool->m_plots.names = Impl::FindPoolPlotNames(desc.name.GetData(), desc.name.GetSize());
#endif
    OPAL_TRY(pool->StartWorkers(desc));
    close_on_failure.Dismiss();
    return Result(std::move(pool));
}

Opal::ThreadPool::ThreadPool(CreateKey, size_t channel_capacity, AllocatorBase* allocator)
    : m_allocator(allocator), m_threads(allocator), m_communicator(channel_capacity, allocator)
{
}

Opal::ErrorCode Opal::ThreadPool::StartWorkers(const ThreadPoolDesc& desc)
{
    const size_t thread_count = desc.thread_count;
    // Room for every handle before the first thread starts, so that a started thread can never fail to be recorded and then be left
    // running unjoined.
    const ErrorCode reserved = m_threads.Reserve(thread_count);
    if (reserved != ErrorCode::Success)
    {
        return reserved;
    }
    for (size_t i = 0; i < thread_count; ++i)
    {
        Worker worker;
#if defined(OPAL_PROFILING)
        if (!desc.name.IsEmpty() && AppendFormat(worker.name, "{} {}", desc.name, i) != ErrorCode::Success)
        {
            worker.name.Clear();
        }
#endif
        Expected<ThreadHandle, ErrorCode> thread_handle =
            CreateThread(m_allocator, std::move(worker), m_communicator.receiver.Clone(), this);
        if (!thread_handle.HasValue())
        {
            return thread_handle.GetError();
        }
        const ThreadHandle handle = thread_handle.GetValue();
        OPAL_VERIFY(m_threads.PushBack(std::move(thread_handle).GetValue()) == ErrorCode::Success, "Room for every thread was reserved");
        if (!desc.worker_cores.IsEmpty())
        {
            SetThreadAffinity(handle, desc.worker_cores.GetUnchecked(i));
        }
        if (!desc.name.IsEmpty())
        {
            Expected<StringUtf8, ErrorCode> name = Format("{} {}", StringViewUtf8(desc.name), i);
            if (name.HasValue())
            {
                (void)SetThreadName(handle, name.GetValue());
            }
        }
    }
    return ErrorCode::Success;
}

Opal::ThreadPool::~ThreadPool()
{
    Close();
}

void Opal::ThreadPool::WaitForAll()
{
    if (!m_is_closed.Load<MemoryOrder::Acquire>())
    {
        WaitForAccepted();
    }
}

void Opal::ThreadPool::WaitForAccepted()
{
    while (true)
    {
        // Read the completed count first. A task only completes after it was sent, so if as many tasks have been sent by the later
        // reading as had completed by the earlier one, every task sent by then had finished and none was running to send more.
        // The other order is not enough: children a running task sends after the send count is read can complete in time to
        // make up the difference while their parent is still sending.
        const u64 completed = m_completed_count.Load<MemoryOrder::Acquire>();
        const size_t sent = m_communicator.transmitter.GetSendCount();
        if (completed >= sent)
        {
            return;
        }
        m_completed_count.Wait<MemoryOrder::Acquire>(completed);
    }
}

void Opal::ThreadPool::Close()
{
    if (m_is_closed.Exchange(true))
    {
        return;
    }
    // A submission that saw the pool open is let finish sending, so its task is in the channel before the channel closes.
    for (u32 submitting = m_submitting.Load(); submitting != 0; submitting = m_submitting.Load())
    {
        m_submitting.Wait(submitting);
    }
    if (m_communicator.transmitter.IsValid())
    {
        // Tasks still running may submit more, and nothing may be sent into the channel once it is closed. With every accepted
        // task finished, none is left to submit, so the channel can close.
        if (!m_threads.IsEmpty())
        {
            WaitForAccepted();
        }
        m_communicator.transmitter.Close();
    }
    for (const ThreadHandle& thread : m_threads)
    {
        JoinThread(thread);
    }
    m_threads.Clear();
}

void Opal::ThreadPool::EndSubmission()
{
    if (m_submitting.FetchSub(1) == 1 && m_is_closed.Load())
    {
        m_submitting.NotifyAll();
    }
}

bool Opal::ThreadPool::IsCurrentThreadWorker() const
{
    return t_worker_pool == this;
}

Opal::ErrorCode Opal::ThreadPool::Post(SharedPtr<Runnable>&& work)
{
    if (!work.IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
#if defined(OPAL_PROFILING)
    const u64 profile_id = work->GetProfileId();
    OPAL_PROFILE_SCOPE_ID("Opal post", profile_id);
    const ErrorCode accepted = Accept(std::move(work));
    if (accepted != ErrorCode::Success)
    {
        Impl::ProfileRefused(profile_id, accepted);
    }
    return accepted;
#else
    return Accept(std::move(work));
#endif
}

Opal::ErrorCode Opal::ThreadPool::Accept(SharedPtr<Runnable>&& work)
{
    const bool is_from_worker = IsCurrentThreadWorker();
    if (!is_from_worker)
    {
        m_submitting.FetchAdd(1);
        if (m_is_closed.Load())
        {
            EndSubmission();
            return ErrorCode::ChannelClosed;
        }
    }
#if defined(OPAL_PROFILING)
    SharedPtr<Runnable> accepted = BeginAccepting(m_plots, work);
#endif
    if (!is_from_worker)
    {
        m_communicator.transmitter.Send(std::move(work));
        EndSubmission();
#if defined(OPAL_PROFILING)
        FinishAccepting(m_plots, accepted);
#endif
        return ErrorCode::Success;
    }
    // A task run to make room that finds the channel full leaves its work to the Post that ran it, instead of running yet another
    // task: every task that submits more would otherwise nest one level deeper, without limit.
    if (t_is_making_room)
    {
        if (m_communicator.transmitter.TrySend(std::move(work)))
        {
#if defined(OPAL_PROFILING)
            FinishAccepting(m_plots, accepted);
#endif
            return ErrorCode::Success;
        }
        const ErrorCode deferred = t_deferred.PushBack(std::move(work));
#if defined(OPAL_PROFILING)
        if (deferred == ErrorCode::Success)
        {
            AcceptDeferred(m_plots, accepted);
        }
#endif
        return deferred;
    }
    SendMakingRoom(std::move(work));
#if defined(OPAL_PROFILING)
    FinishAccepting(m_plots, accepted);
#endif
    while (!t_deferred.IsEmpty())
    {
        SharedPtr<Runnable> deferred = std::move(t_deferred.GetUnchecked(t_deferred.GetSize() - 1));
        (void)t_deferred.PopBack();
        SendMakingRoom(std::move(deferred));
    }
    return ErrorCode::Success;
}

void Opal::ThreadPool::SendMakingRoom(SharedPtr<Runnable>&& work)
{
    // A worker that waited for room could wait forever: when every worker is sending into a full channel, none is left to empty
    // it. Running a queued task instead makes the room.
    while (!m_communicator.transmitter.TrySend(std::move(work)))
    {
        SharedPtr<Runnable> queued;
        if (m_communicator.receiver.TryReceive(queued) == ErrorCode::Success)
        {
            t_is_making_room = true;
            RunTask(queued);
            t_is_making_room = false;
        }
        else
        {
            CpuPause();
        }
    }
}

void Opal::ThreadPool::RunTask(SharedPtr<Runnable>& task)
{
#if defined(OPAL_PROFILING)
    CountStarted(m_plots, *task.Get());
#endif
    {
        OPAL_PROFILE_RUN(task->GetProfileId());
        task->Run();
    }
#if defined(OPAL_PROFILING)
    CountFinished(m_plots);
#endif
    task.Reset();
    m_completed_count.FetchAdd<MemoryOrder::Release>(1);
    m_completed_count.NotifyAll();
}
