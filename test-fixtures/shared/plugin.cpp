#include "plugin.h"

#include "opal/profile.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace
{
struct FinishedCaptureCheck
{
    ~FinishedCaptureCheck()
    {
        if (!tracy::GetProfiler().HasShutdownFinished())
        {
            TerminateProcess(GetCurrentProcess(), 9);
        }
    }
};

const FinishedCaptureCheck g_finished_capture_check;
}  // namespace
#endif

const void* GetPluginTracyClient()
{
    return &tracy::GetProfiler();
}

Opal::u64 RecordPluginMarkers()
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_COUNTER("Plugin counter", 1);
    OPAL_PROFILE_MESSAGE("Plugin message");
    return Opal::GetCurrentProfileId();
}
