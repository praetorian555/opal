#pragma once

#include "opal/export.h"
#include "opal/threading/atomic.h"
#include <thread>
#include <tuple>
#include <type_traits>

#include "opal/allocator.h"
#include "opal/bit.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/expected.h"
#include "opal/container/string-view.h"
#include "opal/error-codes.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

namespace Impl
{

struct ThreadDataBase
{
    AllocatorBase* allocator = nullptr;

    ThreadDataBase(AllocatorBase* a) : allocator(a) {}
    virtual ~ThreadDataBase() = default;
    virtual void Invoke() = 0;
};

template <typename Function, typename... Args>
struct ThreadData : ThreadDataBase
{
    Function function;
    std::tuple<std::decay_t<Args>...> args;

    explicit ThreadData(AllocatorBase* alloc, Function&& f, Args&&... a)
        : ThreadDataBase(alloc), function(std::forward<Function>(f)), args(std::forward<Args>(a)...)
    {
    }

    void Invoke() override { std::apply(function, std::move(args)); }
};

}  // namespace Impl

using ThreadId = u64;
static constexpr ThreadId k_invalid_thread_id = 0;

struct OPAL_API ThreadHandle
{
    void* native_handle = nullptr;
    ThreadId id = k_invalid_thread_id;

    bool operator==(const ThreadHandle& other) const;
};

/**
 * Get the thread id from a thread handle. This is a numeric value that can be printed and compared.
 * On Windows, this is the value returned by GetThreadId / GetCurrentThreadId.
 * On Linux, this is the value returned by gettid.
 * @param handle Thread handle.
 * @return Thread id.
 */
OPAL_API ThreadId GetThreadId(const ThreadHandle& handle);

namespace Impl
{
/** Takes ownership of @p data. Destroys it when the thread does not start, since nothing else will. */
OPAL_API Expected<ThreadHandle, ErrorCode> CreateThread(ThreadDataBase* data);
}  // namespace Impl

/**
 * Creates and starts a new thread using the @p function for a body and @p args for function arguments.
 * @tparam Function Type of function used for a thread body.
 * @tparam Args Variable list of types of the function arguments.
 * @param allocator Allocator for the state the thread needs to start, which the thread gives back as it finishes. Must be thread
 * safe. If nullptr, the default allocator is used.
 * @param function Function used for the thread body.
 * @param args Arguments passed to the function.
 * @return Handle of the started thread, ErrorCode::InvalidArgument when the allocator is not thread safe, ErrorCode::OutOfMemory
 *         when the thread state could not be allocated, or ErrorCode::OSFailure when the OS refused to start the thread.
 */
template <typename Function, typename... Args>
[[nodiscard]] Expected<ThreadHandle, ErrorCode> CreateThread(AllocatorBase* allocator, Function&& function, Args&&... args)
{
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    if (!allocator->IsThreadSafe())
    {
        return Expected<ThreadHandle, ErrorCode>(ErrorCode::InvalidArgument);
    }

    Impl::ThreadDataBase* data =
        Opal::New<Impl::ThreadData<Function, Args...>>(allocator, allocator, std::forward<Function>(function), std::forward<Args>(args)...);
    if (data == nullptr) [[unlikely]]
    {
        return Expected<ThreadHandle, ErrorCode>(ErrorCode::OutOfMemory);
    }
    return Impl::CreateThread(data);
}

/**
 * Creates and starts a new thread, taking the state it needs to start from the default allocator.
 * @param function Function used for the thread body.
 * @param args Arguments passed to the function.
 * @return Handle of the started thread, ErrorCode::OutOfMemory when the thread state could not be allocated, or ErrorCode::OSFailure
 *         when the OS refused to start the thread.
 */
template <typename Function, typename... Args>
    requires(!std::is_convertible_v<Function, AllocatorBase*>)
[[nodiscard]] Expected<ThreadHandle, ErrorCode> CreateThread(Function&& function, Args&&... args)
{
    AllocatorBase* default_allocator = nullptr;
    return CreateThread(default_allocator, std::forward<Function>(function), std::forward<Args>(args)...);
}

/**
 * Wait for a thread to exit.
 * @param handle Handle of a thread to wait for.
 */
OPAL_API void JoinThread(ThreadHandle handle);

/**
 * Detach a thread, allowing it to run independently. The thread will clean up its own resources
 * when it finishes. After detaching, the handle should not be used with JoinThread.
 * @param handle Handle of a thread to detach.
 */
OPAL_API void DetachThread(ThreadHandle handle);

/**
 * Get a thread handle of a current thread.
 * @return Thread handle.
 */
OPAL_API ThreadHandle GetCurrentThreadHandle();

/**
 * Suspend the calling thread for at least the given time.
 * @param milliseconds How long to sleep. Zero gives up the rest of the time slice, as YieldCurrentThread does.
 * @note The OS may oversleep by up to a scheduler tick. On Windows that is about 15.6 ms unless the process has raised the
 *       timer resolution.
 */
OPAL_API void SleepCurrentThread(u64 milliseconds);

/** Give up the rest of the calling thread's time slice to another thread that is ready to run, if there is one. */
OPAL_API void YieldCurrentThread();

/**
 * Name a thread, for debuggers, profilers and crash dumps.
 * @param handle Thread to name. GetCurrentThreadHandle names the calling thread. On macOS it must be the calling thread.
 * @param name Name to give it. Code units that are not valid UTF-8 are replaced. The OS keeps only the first 15 bytes on Linux
 *             and Android and the first 63 on macOS, so a longer name is cut to the last whole code point that fits.
 * @return ErrorCode::Success, ErrorCode::OutOfMemory when the name could not be converted for the OS, or ErrorCode::OSFailure
 *         when the OS refused it or, on macOS, when the handle is not the calling thread's.
 */
OPAL_API ErrorCode SetThreadName(ThreadHandle handle, StringViewUtf8 name);

/** Value of PhysicalCoreInfo::l3_domain when the OS reports no L3 cache for the core. */
inline constexpr u32 k_unknown_l3_domain = ~0u;

struct PhysicalCoreInfo
{
    u32 id = 0;
    BitMask<u64> logical_cores;
    bool is_hyperthreaded = false;
    /** Index into CpuInfo::l3_domains of the L3 cache this core uses, or k_unknown_l3_domain. */
    u32 l3_domain = k_unknown_l3_domain;

    [[nodiscard]] bool operator==(const PhysicalCoreInfo& other) const { return id == other.id; }
};

/**
 * Logical cores that share one L3 cache. A CPU built from several dies or core complexes, such as a Zen CPU with more than one
 * CCD, has one per complex, and moving data between cores is several times slower across two of them than within one.
 */
struct CacheDomainInfo
{
    u32 id = 0;
    BitMask<u64> logical_cores;
    /** Size of the cache in bytes, or 0 when the OS does not report it. */
    u64 size_bytes = 0;
};

struct CpuInfo
{
    u32 logical_cores_count = 0;
    DynamicArray<PhysicalCoreInfo> physical_processors;
    /** One entry per L3 cache, ordered by the lowest logical core each holds. Empty when the OS reports no L3. */
    DynamicArray<CacheDomainInfo> l3_domains;
};

/**
 * Get info about the physical and logical cores of the processor. It returns the total number of logical
 * cores in the system, as well as a list of physical cores. Each physical core has a bit mask representing
 * logical cores that belong to it. Logical cores are indexed starting from 0.
 *
 * On Windows, this uses GetLogicalProcessorInformationEx to enumerate processor cores and their
 * SMT relationships. On Linux, this reads per-CPU topology files from sysfs
 * (/sys/devices/system/cpu/cpuN/topology/) and groups logical CPUs by their (package_id, core_id) pair.
 *
 * Also reports which logical cores share an L3 cache, from the cache relations on Windows and from
 * /sys/devices/system/cpu/cpuN/cache/ on Linux.
 *
 * @param allocator Allocator for the arrays in the result and for what is needed while reading the topology. If nullptr, the
 * default allocator is used.
 * @return CpuInfo containing the logical core count, an array of PhysicalCoreInfo entries and the L3 domains,
 *         ErrorCode::OutOfMemory when the result could not be grown, or ErrorCode::OSFailure when the topology could not be read.
 * @note Limited to 64 logical cores due to BitMask<u64>.
 */
[[nodiscard]] OPAL_API Expected<CpuInfo, ErrorCode> GetCpuInfo(AllocatorBase* allocator = nullptr);

/**
 * Calls GetCpuInfo and prints all the gathered data using the logger with the "General" category.
 * @return Whatever GetCpuInfo reported. Nothing is printed when it failed.
 */
OPAL_API ErrorCode PrintCpuInfo();

/**
 * Pin the thread to a specific logical core.
 * @param handle Handle to a thread to pin.
 * @param logical_core_id Logical core id. Values always start from 0 and go to number of logical
 * cores minus one.
 * macOS does not let a thread be pinned, so there this does nothing.
 */
OPAL_API void SetThreadAffinity(ThreadHandle handle, u32 logical_core_id);

}  // namespace Opal

OPAL_END_EXPORTED_TYPES
