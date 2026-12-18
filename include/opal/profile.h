#pragma once

// CPU markers are statements. Arguments run once when enabled, even without a viewer, and never otherwise.
// Scope and counter names are narrow string literals. Messages and thread labels are NUL-terminated UTF-8
// of at most 255 bytes, borrowed for the call. See docs/profiling.md.
#if defined(OPAL_PROFILER_TRACY)

#include <cstring>
#include <tracy/Tracy.hpp>

#include "opal/defines.h"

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

void ProfileThread(const char* name);
}  // namespace Opal::Impl

#define OPAL_IMPL_PROFILE_ZONE(name, id)                                                                                         \
    static constexpr ::tracy::SourceLocationData OPAL_CONCAT(opal_profile_location_, id){name, __func__, __FILE__, __LINE__, 0}; \
    ::tracy::ScopedZone OPAL_CONCAT(opal_profile_zone_, id)(&OPAL_CONCAT(opal_profile_location_, id))

#define OPAL_PROFILE_SCOPE(name) OPAL_IMPL_PROFILE_ZONE(name, __COUNTER__)
#define OPAL_PROFILE_FUNCTION() OPAL_IMPL_PROFILE_ZONE(nullptr, __COUNTER__)
#define OPAL_PROFILE_COUNTER(name, value) ::Opal::Impl::ProfileCounter(name, value)
#define OPAL_PROFILE_MESSAGE(text) ::Opal::Impl::ProfileMessage(text)
#define OPAL_PROFILE_THREAD(name) ::Opal::Impl::ProfileThread(name)
#define OPAL_PROFILE_FRAME() ::tracy::Profiler::SendFrameMark(nullptr)

#else

namespace Opal::Impl
{
void ProfileText(const char* text);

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

#endif
