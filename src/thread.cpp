#include "opal/threading/thread.h"

#include "opal/container/in-place-string.h"
#include "opal/container/scope-ptr.h"
#include "opal/container/string.h"
#include "opal/logging.h"
#include "opal/scope-guard.h"
#include "opal/threading/cpu-pause.h"
#include "opal/try.h"
#include "opal/os-error.h"
#include "work-allocator.h"

#include <stdio.h>

#if defined(OPAL_PLATFORM_WINDOWS)
#include "Windows.h"
#elif defined(OPAL_PLATFORM_POSIX)
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#if defined(OPAL_PLATFORM_MACOS)
#include <sys/sysctl.h>
#elif defined(OPAL_PLATFORM_LINUX)
#include <sys/syscall.h>
#endif

#include <dirent.h>
#include <errno.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

#if defined(OPAL_PLATFORM_WINDOWS)
DWORD WINAPI WindowsThread(LPVOID param)
{
    Opal::Impl::ThreadDataBase* data = static_cast<Opal::Impl::ThreadDataBase*>(param);
    data->Invoke();
    Delete(data->allocator, data);
    return 0;
}
#elif defined(OPAL_PLATFORM_POSIX)
Opal::u64 GetCurrentOsThreadId()
{
#if defined(OPAL_PLATFORM_MACOS)
    Opal::u64 id = 0;
    pthread_threadid_np(nullptr, &id);
    return id;
#elif defined(OPAL_PLATFORM_WEB)
    // The only thread there is. Not 0, which CreateThread reads as no id yet.
    return 1;
#else
    return static_cast<Opal::u64>(syscall(SYS_gettid));
#endif
}

// Handed to a new thread so it can report its kernel id back. Lives on the frame of the launcher rather than in the thread's own data,
// which the thread frees as it finishes and which the launcher would otherwise still be reading.
struct ThreadLaunch
{
    Opal::Impl::ThreadDataBase* data = nullptr;
    Opal::Atomic<Opal::u64> thread_id{0};
};

void* ThreadFunction(void* param)
{
    ThreadLaunch* launch = static_cast<ThreadLaunch*>(param);
    Opal::Impl::ThreadDataBase* data = launch->data;
    // Everything needed from `launch` is read above, because publishing the id releases the launcher, and its frame goes with it.
    launch->thread_id.Store<Opal::MemoryOrder::Release>(GetCurrentOsThreadId());
    launch = nullptr;
    data->Invoke();
    Delete(data->allocator, data);
    return nullptr;
}
#endif

Opal::Expected<Opal::ThreadHandle, Opal::ErrorCode> Opal::Impl::CreateThread(ThreadDataBase* data)
{
    using Result = Expected<ThreadHandle, ErrorCode>;
    auto free_data = MakeScopeGuard([data] { Delete(data->allocator, data); });
#if defined(OPAL_PLATFORM_WINDOWS)
    DWORD thread_id = 0;
    HANDLE thread_handle = ::CreateThread(nullptr, 0, WindowsThread, data, 0, &thread_id);
    if (thread_handle == nullptr)
    {
        return Result(RecordOSFailure());
    }
    free_data.Dismiss();
    return Result(ThreadHandle{.native_handle = thread_handle, .id = static_cast<u64>(thread_id)});
#elif defined(OPAL_PLATFORM_POSIX)
    ThreadLaunch launch;
    launch.data = data;
    pthread_t native_handle;
    if (const int error = pthread_create(&native_handle, nullptr, ThreadFunction, &launch); error != 0)
    {
        return Result(RecordOSFailure(error));
    }
    free_data.Dismiss();
    // Spin until the thread has stored its kernel thread id, and keep what it stored. Reading it a second time afterwards is not an
    // option: the thread may have finished and freed its data by then, and `launch` is only alive for as long as this loop.
    u64 thread_id = 0;
    SpinBackoff backoff;
    while ((thread_id = launch.thread_id.Load<MemoryOrder::Acquire>()) == 0)
    {
        backoff.Wait();
    }
    return Result(ThreadHandle{.native_handle = reinterpret_cast<void*>(native_handle), .id = thread_id});
#else
#error "Platform not supported"
#endif
}

bool Opal::ThreadHandle::operator==(const ThreadHandle& other) const
{
    return id == other.id;
}

Opal::ThreadId Opal::GetThreadId(const ThreadHandle& handle)
{
    return handle.id;
}

void Opal::JoinThread(ThreadHandle handle)
{
    if (handle.native_handle != nullptr)
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        ::WaitForSingleObject(handle.native_handle, INFINITE);
        ::CloseHandle(handle.native_handle);
#elif defined(OPAL_PLATFORM_POSIX)
        pthread_t native_handle = reinterpret_cast<pthread_t>(handle.native_handle);
        pthread_join(native_handle, nullptr);
#else
#error "Platform not supported"
#endif
    }
}

void Opal::DetachThread(ThreadHandle handle)
{
    if (handle.native_handle != nullptr)
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        ::CloseHandle(handle.native_handle);
#elif defined(OPAL_PLATFORM_POSIX)
        pthread_t native_handle = reinterpret_cast<pthread_t>(handle.native_handle);
        pthread_detach(native_handle);
#else
#error "Platform not supported"
#endif
    }
}

Opal::ThreadHandle Opal::GetCurrentThreadHandle()
{
#if defined(OPAL_PLATFORM_WINDOWS)
    const DWORD thread_id = ::GetCurrentThreadId();
    return {.native_handle = ::GetCurrentThread(), .id = static_cast<u64>(thread_id)};
#elif defined(OPAL_PLATFORM_POSIX)
    pthread_t thread_handle = pthread_self();
    const u64 tid = GetCurrentOsThreadId();
    return {.native_handle = reinterpret_cast<void*>(thread_handle), .id = tid};
#else
#error "Platform not supported"
#endif
}

void Opal::SleepCurrentThread(u64 milliseconds)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    constexpr u64 k_longest_sleep_ms = INFINITE - 1;
    do
    {
        const u64 sleep_ms = milliseconds < k_longest_sleep_ms ? milliseconds : k_longest_sleep_ms;
        ::Sleep(static_cast<DWORD>(sleep_ms));
        milliseconds -= sleep_ms;
    } while (milliseconds > 0);
#elif defined(OPAL_PLATFORM_POSIX)
    if (milliseconds == 0)
    {
        sched_yield();
        return;
    }
    struct timespec remaining;
    remaining.tv_sec = static_cast<time_t>(milliseconds / 1000);
    remaining.tv_nsec = static_cast<long>((milliseconds % 1000) * 1000000);
    while (nanosleep(&remaining, &remaining) != 0 && errno == EINTR)
    {
    }
#else
#error "Platform not supported"
#endif
}

void Opal::YieldCurrentThread()
{
#if defined(OPAL_PLATFORM_WINDOWS)
    ::SwitchToThread();
#elif defined(OPAL_PLATFORM_POSIX)
    sched_yield();
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::SetThreadName(ThreadHandle handle, StringViewUtf8 name)
{
    if (handle.native_handle == nullptr)
    {
        return RecordOSFailure(0);
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide wide_name(&work);
    const ErrorCode transcode_result = Transcode(name, wide_name, InvalidSequencePolicy::Replace);
    if (transcode_result != ErrorCode::Success)
    {
        return transcode_result;
    }
    const HRESULT result = ::SetThreadDescription(handle.native_handle, wide_name.GetData());
    if (SUCCEEDED(result))
    {
        return ErrorCode::Success;
    }
    return RecordOSFailure(HRESULT_FACILITY(result) == FACILITY_WIN32 ? HRESULT_CODE(result) : static_cast<i32>(result));
#elif defined(OPAL_PLATFORM_WEB)
    // Nothing on the web shows a thread's name, or has a call to set one.
    (void)name;
    return ErrorCode::Success;
#elif defined(OPAL_PLATFORM_POSIX)
    Impl::PathWork work(nullptr);
    StringUtf8 valid_name(&work);
    OPAL_TRY(Transcode(name, valid_name, InvalidSequencePolicy::Replace));
#if defined(OPAL_PLATFORM_MACOS)
    // macOS names only the calling thread.
    pthread_t native_handle = reinterpret_cast<pthread_t>(handle.native_handle);
    if (pthread_equal(native_handle, pthread_self()) == 0)
    {
        return RecordOSFailure(0);
    }
    constexpr size_t k_longest_name = 63;
#else
    constexpr size_t k_longest_name = 15;
#endif
    // The OS takes a name of k_longest_name bytes at most; a longer one is cut after the last whole code point that fits.
    InPlaceStringUtf8<k_longest_name> short_name;
    (void)AppendFormat(short_name, "{}", valid_name);
#if defined(OPAL_PLATFORM_MACOS)
    const int error = pthread_setname_np(*short_name);
    return error == 0 ? ErrorCode::Success : RecordOSFailure(error);
#else
    pthread_t native_handle = reinterpret_cast<pthread_t>(handle.native_handle);
    const int error = pthread_setname_np(native_handle, *short_name);
    return error == 0 ? ErrorCode::Success : RecordOSFailure(error);
#endif
#else
#error "Platform not supported"
#endif
}

namespace
{

#if !defined(OPAL_PLATFORM_WEB)
/** An L3 cache found while reading the topology, before the domains are numbered. */
struct L3Domain
{
    Opal::u64 logical_cores = 0;
    Opal::u64 size_bytes = 0;
};

/** Record an L3 cache unless one covering the same logical cores is already recorded. */
Opal::ErrorCode AddL3Domain(Opal::DynamicArray<L3Domain>& domains, Opal::u64 logical_cores, Opal::u64 size_bytes)
{
    if (logical_cores == 0)
    {
        return Opal::ErrorCode::Success;
    }
    for (const L3Domain& domain : domains)
    {
        if (domain.logical_cores == logical_cores)
        {
            return Opal::ErrorCode::Success;
        }
    }
    return domains.PushBack({logical_cores, size_bytes});
}

/** Number the domains in order of their lowest logical core, and point every physical core at the one it uses. */
Opal::ErrorCode FinishL3Domains(Opal::CpuInfo& info, Opal::DynamicArray<L3Domain>& domains)
{
    while (!domains.IsEmpty())
    {
        Opal::u64 lowest = 0;
        for (Opal::u64 i = 1; i < domains.GetSize(); ++i)
        {
            if (Opal::CountTrailingZeros(domains.GetUnchecked(i).logical_cores) <
                Opal::CountTrailingZeros(domains.GetUnchecked(lowest).logical_cores))
            {
                lowest = i;
            }
        }
        Opal::CacheDomainInfo domain;
        domain.id = static_cast<Opal::u32>(info.l3_domains.GetSize());
        domain.logical_cores = Opal::BitMask<Opal::u64>(domains.GetUnchecked(lowest).logical_cores);
        domain.size_bytes = domains.GetUnchecked(lowest).size_bytes;
        for (Opal::PhysicalCoreInfo& core : info.physical_processors)
        {
            if (core.logical_cores && ((domains.GetUnchecked(lowest).logical_cores >> core.logical_cores.GetLowestSetBitIndex()) & 1) != 0)
            {
                core.l3_domain = domain.id;
            }
        }
        if (info.l3_domains.PushBack(Opal::Move(domain)) != Opal::ErrorCode::Success) [[unlikely]]
        {
            return Opal::ErrorCode::OutOfMemory;
        }
        domains.GetUnchecked(lowest) = domains.GetUnchecked(domains.GetSize() - 1);
        (void)domains.PopBack();
    }
    return Opal::ErrorCode::Success;
}
#endif

#if defined(OPAL_PLATFORM_MACOS)
/** Read an integer sysctl. @return 0 if it could not be read. */
Opal::u64 ReadSysctl(const char* name)
{
    Opal::u64 value = 0;
    size_t size = sizeof(value);
    // A 32-bit value fills the low bytes, which on a little-endian machine leaves it read correctly.
    if (sysctlbyname(name, &value, &size, nullptr, 0) != 0)
    {
        return 0;
    }
    return value;
}
#elif defined(OPAL_PLATFORM_LINUX)
/** Read the first line of a sysfs file into buffer. @return False if the file could not be read. */
template <Opal::u64 N>
bool ReadLine(const char* path, Opal::InPlaceStringUtf8<N>& out_line)
{
    out_line.Clear();
    FILE* file = fopen(path, "r");
    if (file == nullptr)
    {
        return false;
    }
    OPAL_DEFER { fclose(file); };
    if (fgets(out_line.GetData(), static_cast<int>(out_line.GetCapacity() + 1), file) == nullptr)
    {
        return false;
    }
    out_line.TruncateAtNull();
    return true;
}

/** Parse a CPU list such as "0-7,16-23" into a mask. CPUs from 64 up are left out. */
Opal::u64 ParseCpuList(const char* text)
{
    Opal::u64 mask = 0;
    while (*text >= '0' && *text <= '9')
    {
        char* rest = nullptr;
        const unsigned long first = strtoul(text, &rest, 10);
        unsigned long last = first;
        if (*rest == '-')
        {
            last = strtoul(rest + 1, &rest, 10);
        }
        for (unsigned long cpu = first; cpu <= last && cpu < 64; ++cpu)
        {
            mask |= Opal::u64{1} << cpu;
        }
        text = *rest == ',' ? rest + 1 : rest;
    }
    return mask;
}

/** Parse a cache size such as "32768K" into bytes. */
Opal::u64 ParseCacheSize(const char* text)
{
    char* rest = nullptr;
    const Opal::u64 size = strtoull(text, &rest, 10);
    switch (*rest)
    {
        case 'K':
            return size * 1024;
        case 'M':
            return size * 1024 * 1024;
        case 'G':
            return size * 1024 * 1024 * 1024;
        default:
            return size;
    }
}
#endif

}  // namespace

Opal::Expected<Opal::CpuInfo, Opal::ErrorCode> Opal::GetCpuInfo(AllocatorBase* allocator)
{
    using Result = Expected<CpuInfo, ErrorCode>;
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    CpuInfo info{.logical_cores_count = 0,
                 .physical_processors = DynamicArray<PhysicalCoreInfo>(allocator),
                 .l3_domains = DynamicArray<CacheDomainInfo>(allocator)};
#if defined(OPAL_PLATFORM_WINDOWS)
    DWORD buffer_size = 0;
    PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX buffer = NULL;
    GetLogicalProcessorInformationEx(RelationAll, NULL, &buffer_size);
    buffer = static_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(allocator->Alloc(buffer_size, 1));
    if (buffer == nullptr)
    {
        return Result(ErrorCode::OutOfMemory);
    }
    OPAL_DEFER { allocator->Free(buffer); };
    if (GetLogicalProcessorInformationEx(RelationAll, buffer, &buffer_size) == FALSE)
    {
        return Result(RecordOSFailure());
    }
    BYTE* ptr = reinterpret_cast<BYTE*>(buffer);
    const BYTE* end = ptr + buffer_size;
    DynamicArray<L3Domain> l3_domains(allocator);

    while (ptr < end)
    {
        PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX lp_info = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);
        switch (lp_info->Relationship)
        {
            case RelationProcessorCore:
            {
                PhysicalCoreInfo pp_info;
                pp_info.id = static_cast<u32>(info.physical_processors.GetSize());
                pp_info.logical_cores = BitMask<u64>(lp_info->Processor.GroupMask[0].Mask);
                pp_info.is_hyperthreaded = lp_info->Processor.Flags == LTP_PC_SMT;
                info.logical_cores_count += pp_info.logical_cores.GetSetBitCount();
                if (info.physical_processors.PushBack(std::move(pp_info)) != ErrorCode::Success) [[unlikely]]
                {
                    return Result(ErrorCode::OutOfMemory);
                }
                break;
            }
            case RelationCache:
            {
                // Only processor group 0, as for the cores.
                const CACHE_RELATIONSHIP& cache = lp_info->Cache;
                if (cache.Level == 3 && cache.GroupMask.Group == 0 &&
                    AddL3Domain(l3_domains, cache.GroupMask.Mask, cache.CacheSize) != ErrorCode::Success) [[unlikely]]
                {
                    return Result(ErrorCode::OutOfMemory);
                }
                break;
            }
            default:
            {
                // Ignore other info
                break;
            }
        }
        ptr += lp_info->Size;
    }

    if (FinishL3Domains(info, l3_domains) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }
    return Result(Move(info));
#elif defined(OPAL_PLATFORM_MACOS)
    // macOS reports counts, not which logical cores share a physical one, so they are numbered in order: each physical core takes
    // the next logical_count / physical_count logical cores.
    u64 logical_count = ReadSysctl("hw.logicalcpu");
    const u64 physical_count = ReadSysctl("hw.physicalcpu");
    if (logical_count == 0 || physical_count == 0)
    {
        return Result(RecordOSFailure(0));
    }
    logical_count = logical_count < 64 ? logical_count : 64;
    const u64 per_core = logical_count / physical_count > 0 ? logical_count / physical_count : 1;
    u64 all_cores = 0;
    for (u64 first = 0; first + per_core <= logical_count; first += per_core)
    {
        PhysicalCoreInfo pp_info;
        pp_info.id = static_cast<u32>(info.physical_processors.GetSize());
        const u64 mask = (per_core == 64 ? ~u64{0} : ((u64{1} << per_core) - 1)) << first;
        pp_info.logical_cores = BitMask<u64>(mask);
        pp_info.is_hyperthreaded = per_core > 1;
        info.logical_cores_count += static_cast<u32>(per_core);
        all_cores |= mask;
        if (info.physical_processors.PushBack(std::move(pp_info)) != ErrorCode::Success) [[unlikely]]
        {
            return Result(ErrorCode::OutOfMemory);
        }
    }
    // Apple silicon has no L3; an Intel Mac has one, shared by every core.
    DynamicArray<L3Domain> l3_domains(allocator);
    const u64 l3_size = ReadSysctl("hw.l3cachesize");
    if (l3_size > 0 && AddL3Domain(l3_domains, all_cores, l3_size) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }
    if (FinishL3Domains(info, l3_domains) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }
    return Result(Move(info));
#elif defined(OPAL_PLATFORM_LINUX)
    DIR* cpu_dir = opendir("/sys/devices/system/cpu");
    if (cpu_dir == nullptr)
    {
        return Result(RecordOSFailure());
    }
    OPAL_DEFER { closedir(cpu_dir); };

    struct CoreAccum
    {
        u32 package_id;
        u32 core_id;
        u64 mask;
    };
    DynamicArray<CoreAccum> accums(allocator);
    DynamicArray<L3Domain> l3_domains(allocator);

    struct dirent* entry;
    while ((entry = readdir(cpu_dir)) != nullptr)
    {
        // Looking for directories which names start with cpu<number>, these are logical cores
        if (strncmp(entry->d_name, "cpu", 3) != 0 || entry->d_name[3] < '0' || entry->d_name[3] > '9')
        {
            continue;
        }

        // Extract logical core id from the directory name
        u32 logical_id = static_cast<u32>(atoi(entry->d_name + 3));
        if (logical_id >= 64)
        {
            continue;
        }

        const StringViewUtf8 cpu_name(entry->d_name);
        InPlaceStringUtf8<320> path;
        InPlaceStringUtf8<31> buf;

        // Extract physical core id inside the package
        if (AppendFormat(path, "/sys/devices/system/cpu/{}/topology/core_id", cpu_name) != ErrorCode::Success ||
            !ReadLine(*path, buf))
        {
            continue;
        }
        u32 core_id = static_cast<u32>(atoi(*buf));

        // Extract package id
        path.Clear();
        if (AppendFormat(path, "/sys/devices/system/cpu/{}/topology/physical_package_id", cpu_name) != ErrorCode::Success ||
            !ReadLine(*path, buf))
        {
            continue;
        }
        u32 package_id = static_cast<u32>(atoi(*buf));

        // The L3 this logical core uses, if sysfs reports one. The index directories are not numbered by level.
        for (u32 index = 0; index < 16; ++index)
        {
            path.Clear();
            if (AppendFormat(path, "/sys/devices/system/cpu/{}/cache/index{}/level", cpu_name, index) != ErrorCode::Success ||
                !ReadLine(*path, buf))
            {
                break;
            }
            if (atoi(*buf) != 3)
            {
                continue;
            }
            InPlaceStringUtf8<511> list;
            path.Clear();
            if (AppendFormat(path, "/sys/devices/system/cpu/{}/cache/index{}/shared_cpu_list", cpu_name, index) != ErrorCode::Success ||
                !ReadLine(*path, list))
            {
                break;
            }
            u64 size_bytes = 0;
            path.Clear();
            if (AppendFormat(path, "/sys/devices/system/cpu/{}/cache/index{}/size", cpu_name, index) == ErrorCode::Success &&
                ReadLine(*path, buf))
            {
                size_bytes = ParseCacheSize(*buf);
            }
            if (AddL3Domain(l3_domains, ParseCpuList(*list), size_bytes) != ErrorCode::Success) [[unlikely]]
            {
                return Result(ErrorCode::OutOfMemory);
            }
            break;
        }

        bool found = false;
        for (u64 i = 0; i < accums.GetSize(); ++i)
        {
            if (accums.GetUnchecked(i).package_id == package_id && accums.GetUnchecked(i).core_id == core_id)
            {
                accums.GetUnchecked(i).mask |= (1ULL << logical_id);
                found = true;
                break;
            }
        }
        if (!found)
        {
            if (accums.PushBack({package_id, core_id, 1ULL << logical_id}) != ErrorCode::Success) [[unlikely]]
            {
                return Result(ErrorCode::OutOfMemory);
            }
        }
    }

    for (u64 i = 0; i < accums.GetSize(); ++i)
    {
        PhysicalCoreInfo pp_info;
        pp_info.id = static_cast<u32>(i);
        pp_info.logical_cores = BitMask<u64>(accums.GetUnchecked(i).mask);
        pp_info.is_hyperthreaded = pp_info.logical_cores.GetSetBitCount() > 1;
        info.logical_cores_count += pp_info.logical_cores.GetSetBitCount();
        if (info.physical_processors.PushBack(std::move(pp_info)) != ErrorCode::Success) [[unlikely]]
        {
            return Result(ErrorCode::OutOfMemory);
        }
    }

    if (FinishL3Domains(info, l3_domains) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }
    return Result(Move(info));
#elif defined(OPAL_PLATFORM_WEB)
    // The page runs on one thread, however many cores the machine has.
    PhysicalCoreInfo pp_info;
    pp_info.id = 0;
    pp_info.logical_cores = BitMask<u64>(u64{1});
    pp_info.is_hyperthreaded = false;
    info.logical_cores_count = 1;
    if (info.physical_processors.PushBack(std::move(pp_info)) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }
    return Result(Move(info));
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::PrintCpuInfo()
{
    Expected<CpuInfo, ErrorCode> cpu_info = GetCpuInfo();
    if (!cpu_info.HasValue())
    {
        return cpu_info.GetError();
    }
    const CpuInfo& info = cpu_info.GetValue();
    Logger& logger = GetLogger();
    logger.Info("General", "CPU Info:");
    logger.Info("General", "  Logical cores count: {}", info.logical_cores_count);
    logger.Info("General", "  Physical cores count: {}", static_cast<u32>(info.physical_processors.GetSize()));
    for (u64 i = 0; i < info.physical_processors.GetSize(); ++i)
    {
        const PhysicalCoreInfo& core = info.physical_processors.GetUnchecked(i);
        logger.Info("General", "  Physical core {}:", core.id);
        logger.Info("General", "    Hyperthreaded: {}", core.is_hyperthreaded ? "yes" : "no");
        InPlaceStringUtf8<300> logical_cores_str;
        for (const u32 bit : core.logical_cores)
        {
            (void)AppendFormat(logical_cores_str, "{} ", bit);
        }
        logger.Info("General", "    Logical cores: {}", logical_cores_str);
    }
    for (const CacheDomainInfo& domain : info.l3_domains)
    {
        InPlaceStringUtf8<300> logical_cores_str;
        for (const u32 bit : domain.logical_cores)
        {
            (void)AppendFormat(logical_cores_str, "{} ", bit);
        }
        logger.Info("General", "  L3 cache {}: {} KB, logical cores: {}", domain.id, domain.size_bytes / 1024, logical_cores_str);
    }
    return ErrorCode::Success;
}

void Opal::SetThreadAffinity(ThreadHandle handle, u32 logical_core_id)
{
    if (handle.native_handle != nullptr)
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        const DWORD_PTR mask = 1ULL << logical_core_id;
        SetThreadAffinityMask(handle.native_handle, mask);
#elif defined(OPAL_PLATFORM_MACOS)
        // macOS does not let a thread be pinned to a core.
        (void)logical_core_id;
#elif defined(OPAL_PLATFORM_WEB)
        // No thread gets this far, since none can be started.
        (void)logical_core_id;
#elif defined(OPAL_PLATFORM_LINUX)
        cpu_set_t cpu_set;
        CPU_ZERO(&cpu_set);
        CPU_SET(logical_core_id, &cpu_set);
        // By the kernel thread id rather than pthread_setaffinity_np, which Bionic does not have. The id is SYS_gettid's.
        sched_setaffinity(static_cast<pid_t>(handle.id), sizeof(cpu_set), &cpu_set);
#else
#error "Platform not supported"
#endif
    }
}
