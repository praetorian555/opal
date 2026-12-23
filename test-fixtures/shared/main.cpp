#if defined(OPAL_TEST_UNPROFILED)
#undef OPAL_PROFILING
#undef OPAL_PROFILER_TRACY
#endif

#include "opal/allocator.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/expected.h"
#include "opal/error-codes.h"
#include "opal/types.h"

#if defined(OPAL_TEST_PLUGIN)
#include "opal/profile.h"

#include "plugin.h"

static bool SharesTracyClientWithPlugin()
{
    OPAL_PROFILE_RUN(5);
    OPAL_PROFILE_MESSAGE("Program message");
    return GetPluginTracyClient() == &tracy::GetProfiler() && RecordPluginMarkers() == 5;
}
#else
static bool SharesTracyClientWithPlugin()
{
    return true;
}
#endif

int main()
{
    if (!SharesTracyClientWithPlugin())
    {
        return 3;
    }
    Opal::Expected<Opal::DynamicArray<Opal::i32>, Opal::ErrorCode> numbers = Opal::DynamicArray<Opal::i32>::Create(8, 3);
    if (!numbers.HasValue() || numbers.GetValue().GetSize() != 8 || *numbers.GetValue()[7] != 3)
    {
        return 1;
    }
    return &numbers.GetValue().GetAllocator() == Opal::GetDefaultAllocator() ? 0 : 2;
}
