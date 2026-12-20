#pragma once

#include "opal/defines.h"

#if !defined(OPAL_API)
#if defined(OPAL_SHARED) && defined(OPAL_PLATFORM_WINDOWS)
#if defined(OPAL_SHARED_BUILD)
#define OPAL_API __declspec(dllexport)
#else
#define OPAL_API __declspec(dllimport)
#endif
#elif defined(OPAL_SHARED)
#define OPAL_API __attribute__((visibility("default")))
#else
#define OPAL_API
#endif
#endif

#define OPAL_START_EXPORTED_TYPES   \
    OPAL_START_DISABLE_WARNINGS     \
    OPAL_DISABLE_MSVC_WARNING(4251) \
    OPAL_DISABLE_MSVC_WARNING(4275)
#define OPAL_END_EXPORTED_TYPES OPAL_END_DISABLE_WARNINGS

#if defined(OPAL_DEBUG)
#define OPAL_IMPL_SETTINGS_BUILD debug
#else
#define OPAL_IMPL_SETTINGS_BUILD release
#endif
#if defined(OPAL_PROFILING)
#define OPAL_IMPL_SETTINGS_PROFILING profiled
#else
#define OPAL_IMPL_SETTINGS_PROFILING unprofiled
#endif
#define OPAL_IMPL_SETTINGS_SYMBOL \
    OPAL_CONCAT(OPAL_CONCAT(OPAL_CONCAT(opal_settings_, OPAL_IMPL_SETTINGS_BUILD), _), OPAL_IMPL_SETTINGS_PROFILING)

extern "C" OPAL_API void OPAL_IMPL_SETTINGS_SYMBOL(void);

#if defined(OPAL_COMPILER_MSVC)
#pragma comment(linker, "/include:" OPAL_TOSTRING(OPAL_IMPL_SETTINGS_SYMBOL))
#else
namespace
{
[[gnu::used]] void (*const opal_settings_reference)() = &OPAL_IMPL_SETTINGS_SYMBOL;
}  // namespace
#endif
