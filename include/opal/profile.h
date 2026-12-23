#pragma once

#include "opal/types.h"
#if defined(OPAL_PROFILING)
#include "opal/export.h"
#endif

namespace Opal
{
#if defined(OPAL_PROFILING)
/**
 * @return The ID given to the innermost OPAL_PROFILE_RUN scope open on the calling thread, or 0 when none is open. Opal's executors
 *         open one around every Runnable::Run they make, with the ID of that work.
 */
[[nodiscard]] OPAL_API u64 GetCurrentProfileId() noexcept;
#else
/** @return 0, since a build without profiling has no profile IDs. */
[[nodiscard]] inline u64 GetCurrentProfileId() noexcept
{
    return 0;
}
#endif
}  // namespace Opal

// CPU markers are statements. Arguments run once when enabled, even without a viewer, and never otherwise.
// Scope and counter names are narrow string literals. Messages and thread labels are NUL-terminated UTF-8
// of at most 255 bytes, borrowed for the call. See docs/profiling.md.
#if defined(OPAL_PROFILER_TRACY)

#include <cstring>
#include <tracy/Tracy.hpp>

#include "opal/defines.h"
#include "opal/error-codes.h"

OPAL_START_EXPORTED_TYPES

namespace Opal::Impl
{
template <typename T>
inline void ProfileCounter(const char* name, T value)
{
    TracyPlot(name, static_cast<double>(value));
}

inline void ProfileMessage(const char* text)
{
    TracyMessage(text, std::strlen(text));
}

OPAL_API void ProfileThread(const char* name);

/** A zone for OPAL_PROFILE_SCOPE_ID, open for the lifetime of the object. */
class OPAL_API ProfileIdScope
{
public:
    /**
     * Open the zone.
     * @param location Where the zone is and what it is called. Must stay valid until the process ends.
     * @param id ID the zone carries as the text #<id>. 0 gives it no text.
     */
    ProfileIdScope(const ::tracy::SourceLocationData* location, u64 id) noexcept;

private:
    ::tracy::ScopedZone m_zone;
};

/** A zone for OPAL_PROFILE_RUN, which also makes its ID the calling thread's current profile ID for the lifetime of the object. */
class OPAL_API ProfileRunScope
{
public:
    /**
     * Open the zone and make id the current profile ID.
     * @param location Where the zone is and what it is called. Must stay valid until the process ends.
     * @param id ID the zone carries as the text #<id>, and that GetCurrentProfileId returns until the object is destroyed.
     */
    ProfileRunScope(const ::tracy::SourceLocationData* location, u64 id) noexcept;

    /** Close the zone and give the calling thread back the current profile ID it had before. */
    ~ProfileRunScope();

    ProfileRunScope(const ProfileRunScope&) = delete;
    ProfileRunScope& operator=(const ProfileRunScope&) = delete;
    ProfileRunScope(ProfileRunScope&&) = delete;
    ProfileRunScope& operator=(ProfileRunScope&&) = delete;

private:
    ::tracy::ScopedZone m_zone;
    u64 m_previous_id;
};

/**
 * Record a message for OPAL_PROFILE_MESSAGE_ID.
 * @param text NUL-terminated UTF-8 of at most 255 bytes.
 * @param id ID that follows the text as #<id>. 0 records the text alone.
 */
OPAL_API void ProfileMessageId(const char* text, u64 id) noexcept;

/** Record that an executor refused work, as the message "Opal refused #<id> <name of error>". */
OPAL_API void ProfileRefused(u64 id, ErrorCode error) noexcept;

/** Names of the three plots a named ThreadPool keeps. They stay valid until the process ends. */
struct ProfilePlotNames
{
    const char* queued = nullptr;
    const char* running = nullptr;
    const char* queue_wait = nullptr;
};

/**
 * Get the plot names for a pool name. Every pool with the same name gets the same names.
 * @param name The pool name, which need only live for the call.
 * @param size Size of the name in bytes.
 * @return The names, or null when the name is empty, when a plot name would be longer than 255 bytes, or when there is no memory for
 *         them.
 */
[[nodiscard]] OPAL_API const ProfilePlotNames* FindPoolPlotNames(const char8* name, u64 size) noexcept;
}  // namespace Opal::Impl

OPAL_END_EXPORTED_TYPES

#define OPAL_IMPL_PROFILE_ZONE(name, id)                                                                                         \
    static constexpr ::tracy::SourceLocationData OPAL_CONCAT(opal_profile_location_, id){name, __func__, __FILE__, __LINE__, 0}; \
    ::tracy::ScopedZone OPAL_CONCAT(opal_profile_zone_, id)(&OPAL_CONCAT(opal_profile_location_, id))

#define OPAL_IMPL_PROFILE_ID_ZONE(name, id, counter)                                                                                  \
    static constexpr ::tracy::SourceLocationData OPAL_CONCAT(opal_profile_location_, counter){name, __func__, __FILE__, __LINE__, 0}; \
    const ::Opal::Impl::ProfileIdScope OPAL_CONCAT(opal_profile_zone_, counter)(&OPAL_CONCAT(opal_profile_location_, counter), id)

#define OPAL_IMPL_PROFILE_RUN(name, id, counter)                                                                                      \
    static constexpr ::tracy::SourceLocationData OPAL_CONCAT(opal_profile_location_, counter){name, __func__, __FILE__, __LINE__, 0}; \
    const ::Opal::Impl::ProfileRunScope OPAL_CONCAT(opal_profile_run_, counter)(&OPAL_CONCAT(opal_profile_location_, counter), id)

#define OPAL_PROFILE_SCOPE(name) OPAL_IMPL_PROFILE_ZONE(name, __COUNTER__)
#define OPAL_PROFILE_FUNCTION() OPAL_IMPL_PROFILE_ZONE(nullptr, __COUNTER__)
#define OPAL_PROFILE_COUNTER(name, value) ::Opal::Impl::ProfileCounter(name, value)
#define OPAL_PROFILE_MESSAGE(text) ::Opal::Impl::ProfileMessage(text)
#define OPAL_PROFILE_THREAD(name) ::Opal::Impl::ProfileThread(name)
#define OPAL_PROFILE_FRAME() ::tracy::Profiler::SendFrameMark(nullptr)
#define OPAL_PROFILE_SCOPE_ID(name, id) OPAL_IMPL_PROFILE_ID_ZONE(name, id, __COUNTER__)
#define OPAL_PROFILE_RUN(id) OPAL_IMPL_PROFILE_RUN("Opal run", id, __COUNTER__)
#define OPAL_PROFILE_MESSAGE_ID(text, id) ::Opal::Impl::ProfileMessageId(text, id)

#else

namespace Opal::Impl
{
void ProfileText(const char* text);

void ProfileId(u64 id);

template <typename T>
    requires requires(T value) { static_cast<double>(value); }
void ProfileValue(T value);
}  // namespace Opal::Impl

#define OPAL_IMPL_PROFILE_DISCARD(...) \
    do                                 \
    {                                  \
        if constexpr (false)           \
        {                              \
            __VA_ARGS__;               \
        }                              \
    } while (false)

#define OPAL_PROFILE_SCOPE(name) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileText(name))
#define OPAL_PROFILE_FUNCTION() ((void)0)
#define OPAL_PROFILE_COUNTER(name, value) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileText(name), ::Opal::Impl::ProfileValue(value))
#define OPAL_PROFILE_MESSAGE(text) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileText(text))
#define OPAL_PROFILE_THREAD(name) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileText(name))
#define OPAL_PROFILE_FRAME() ((void)0)
#define OPAL_PROFILE_SCOPE_ID(name, id) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileText(name), ::Opal::Impl::ProfileId(id))
#define OPAL_PROFILE_RUN(id) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileId(id))
#define OPAL_PROFILE_MESSAGE_ID(text, id) OPAL_IMPL_PROFILE_DISCARD(::Opal::Impl::ProfileText(text), ::Opal::Impl::ProfileId(id))

#endif
