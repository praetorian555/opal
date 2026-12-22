#pragma once

#include "opal/defines.h"

#if !defined(OPAL_API)
#define OPAL_API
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
#if defined(OPAL_PLATFORM_LINUX) && __has_cpp_attribute(gnu::retain)
#define OPAL_IMPL_KEPT_BY_LINKER [[gnu::used, gnu::retain]]
#else
#define OPAL_IMPL_KEPT_BY_LINKER [[gnu::used]]
#endif
namespace
{
OPAL_IMPL_KEPT_BY_LINKER void (*const opal_settings_reference)() = &OPAL_IMPL_SETTINGS_SYMBOL;
}  // namespace
#endif
