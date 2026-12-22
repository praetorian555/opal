#if defined(OPAL_TEST_UNPROFILED)
#undef OPAL_PROFILING
#undef OPAL_PROFILER_TRACY
#endif

#include "opal/allocator.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/expected.h"
#include "opal/error-codes.h"
#include "opal/types.h"

int main()
{
    Opal::Expected<Opal::DynamicArray<Opal::i32>, Opal::ErrorCode> numbers = Opal::DynamicArray<Opal::i32>::Create(8, 3);
    if (!numbers.HasValue() || numbers.GetValue().GetSize() != 8 || *numbers.GetValue()[7] != 3)
    {
        return 1;
    }
    return &numbers.GetValue().GetAllocator() == Opal::GetDefaultAllocator() ? 0 : 2;
}
