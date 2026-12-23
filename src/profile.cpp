#include "opal/profile.h"

#if defined(OPAL_PROFILING)

#include <cstring>
#include <new>

#include "opal/container/in-place-string.h"
#include "opal/container/string-format.h"
#include "opal/threading/atomic.h"
#include "opal/threading/executor.h"

#if defined(OPAL_FINISH_CAPTURE_BEFORE_EXIT)
#include <corecrt_startup.h>

#include "opal/threading/thread.h"

namespace
{
void FinishCapture()
{
    tracy::GetProfiler().RequestShutdown();
    while (!tracy::GetProfiler().HasShutdownFinished())
    {
        Opal::SleepCurrentThread(1);
    }
}

[[maybe_unused]] const int g_finish_capture_registration = _crt_atexit(&FinishCapture);
}  // namespace
#endif

namespace
{
constexpr Opal::u64 k_max_text_size = 255;
constexpr Opal::u64 k_max_id_digits = 20;

constexpr char k_queued_suffix[] = "/Queued";
constexpr char k_running_suffix[] = "/Running";
constexpr char k_queue_wait_suffix[] = "/Queue wait us";

struct PoolPlotEntry
{
    PoolPlotEntry* next = nullptr;
    Opal::Impl::ProfilePlotNames names;
    const char* pool_name = nullptr;
    Opal::u64 pool_name_size = 0;
};

Opal::Atomic<Opal::u64> g_next_profile_id = 1;
Opal::Atomic<PoolPlotEntry*> g_pool_plots = nullptr;
thread_local Opal::u64 t_current_profile_id = 0;

void SetZoneId(tracy::ScopedZone& zone, Opal::u64 id)
{
    if (!TracyIsConnected)
    {
        return;
    }
    Opal::InPlaceStringUtf8<1 + k_max_id_digits> text;
    if (Opal::AppendFormat(text, "#{}", id) == Opal::ErrorCode::Success)
    {
        zone.Text(text.GetData(), text.GetSize());
    }
}

char* CopyPlotName(char* destination, const Opal::char8* name, Opal::u64 size, const char* suffix, Opal::u64 suffix_size)
{
    std::memcpy(destination, name, size);
    std::memcpy(destination + size, suffix, suffix_size + 1);
    return destination + size + suffix_size + 1;
}

PoolPlotEntry* CreatePoolPlotEntry(const Opal::char8* name, Opal::u64 size)
{
    constexpr Opal::u64 k_queued_size = sizeof(k_queued_suffix) - 1;
    constexpr Opal::u64 k_running_size = sizeof(k_running_suffix) - 1;
    constexpr Opal::u64 k_queue_wait_size = sizeof(k_queue_wait_suffix) - 1;
    const Opal::u64 bytes = sizeof(PoolPlotEntry) + 4 * (size + 1) + k_queued_size + k_running_size + k_queue_wait_size;
    void* storage = tracy::tracy_malloc(bytes);
    if (storage == nullptr)
    {
        return nullptr;
    }
    auto* entry = new (storage) PoolPlotEntry{};
    char* cursor = reinterpret_cast<char*>(entry + 1);
    entry->pool_name = cursor;
    entry->pool_name_size = size;
    cursor = CopyPlotName(cursor, name, size, "", 0);
    entry->names.queued = cursor;
    cursor = CopyPlotName(cursor, name, size, k_queued_suffix, k_queued_size);
    entry->names.running = cursor;
    cursor = CopyPlotName(cursor, name, size, k_running_suffix, k_running_size);
    entry->names.queue_wait = cursor;
    CopyPlotName(cursor, name, size, k_queue_wait_suffix, k_queue_wait_size);
    return entry;
}

PoolPlotEntry* FindPoolPlotEntry(PoolPlotEntry* entry, const Opal::char8* name, Opal::u64 size)
{
    for (; entry != nullptr; entry = entry->next)
    {
        if (entry->pool_name_size == size && std::memcmp(entry->pool_name, name, size) == 0)
        {
            return entry;
        }
    }
    return nullptr;
}
}  // namespace

Opal::u64 Opal::Impl::NextProfileId() noexcept
{
    return g_next_profile_id.FetchAdd<MemoryOrder::Relaxed>(1);
}

Opal::u64 Opal::GetCurrentProfileId() noexcept
{
    return t_current_profile_id;
}

Opal::Impl::ProfileIdScope::ProfileIdScope(const tracy::SourceLocationData* location, u64 id) noexcept : m_zone(location)
{
    if (id != 0)
    {
        SetZoneId(m_zone, id);
    }
}

Opal::Impl::ProfileRunScope::ProfileRunScope(const tracy::SourceLocationData* location, u64 id) noexcept
    : m_zone(location), m_previous_id(t_current_profile_id)
{
    SetZoneId(m_zone, id);
    t_current_profile_id = id;
}

Opal::Impl::ProfileRunScope::~ProfileRunScope()
{
    t_current_profile_id = m_previous_id;
}

void Opal::Impl::ProfileMessageId(const char* text, u64 id) noexcept
{
    if (!TracyIsConnected)
    {
        return;
    }
    if (id == 0)
    {
        ProfileMessage(text);
        return;
    }
    InPlaceStringUtf8<k_max_text_size + 2 + k_max_id_digits> message;
    (void)AppendFormat(message, "{} #{}", text, id);
    TracyMessage(message.GetData(), message.GetSize());
}

void Opal::Impl::ProfileRefused(u64 id, ErrorCode error) noexcept
{
    if (!TracyIsConnected)
    {
        return;
    }
    InPlaceStringUtf8<64> message;
    (void)AppendFormat(message, "Opal refused #{} {}", id, error);
    TracyMessage(message.GetData(), message.GetSize());
}

const Opal::Impl::ProfilePlotNames* Opal::Impl::FindPoolPlotNames(const char8* name, u64 size) noexcept
{
    if (size == 0 || size + sizeof(k_queue_wait_suffix) - 1 > k_max_text_size)
    {
        return nullptr;
    }
    PoolPlotEntry* head = g_pool_plots.Load<MemoryOrder::Acquire>();
    PoolPlotEntry* created = nullptr;
    while (true)
    {
        PoolPlotEntry* found = FindPoolPlotEntry(head, name, size);
        if (found != nullptr)
        {
            if (created != nullptr)
            {
                tracy::tracy_free(created);
            }
            return &found->names;
        }
        if (created == nullptr)
        {
            created = CreatePoolPlotEntry(name, size);
            if (created == nullptr)
            {
                return nullptr;
            }
        }
        created->next = head;
        if (g_pool_plots.CompareExchangeWeak<MemoryOrder::AcqRel, MemoryOrder::Acquire>(head, created))
        {
            TracyPlotConfig(created->names.queued, tracy::PlotFormatType::Number, true, true, 0);
            TracyPlotConfig(created->names.running, tracy::PlotFormatType::Number, true, true, 0);
            return &created->names;
        }
    }
}

#endif
