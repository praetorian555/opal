#pragma once

#include "opal/allocator.h"
#include "opal/assert.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/expected.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/logging.h"
#include "opal/types.h"

namespace OpalTestHelper
{
OPAL_TEST_HELPER_API Opal::AllocatorBase* GetDefaultAllocator();
OPAL_TEST_HELPER_API Opal::AllocatorBase* SetDefaultAllocator(Opal::AllocatorBase* allocator);

OPAL_TEST_HELPER_API Opal::Logger* GetLogger();
OPAL_TEST_HELPER_API void SetLogger(Opal::Logger* logger);

OPAL_TEST_HELPER_API Opal::ContractViolationHandler GetContractViolationHandler();
OPAL_TEST_HELPER_API void SetContractViolationHandler(Opal::ContractViolationHandler handler);

OPAL_TEST_HELPER_API Opal::i32 GetLastOSError();
OPAL_TEST_HELPER_API void RecordOSFailure(Opal::i32 code);

OPAL_TEST_HELPER_API Opal::Expected<Opal::DynamicArray<Opal::i32>, Opal::ErrorCode> MakeNumbers(Opal::u64 count);
OPAL_TEST_HELPER_API Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> MakeLongText();
OPAL_TEST_HELPER_API Opal::ErrorCode AppendAndDestroy(Opal::StringUtf8&& text);
OPAL_TEST_HELPER_API Opal::Expected<Opal::SharedPtr<Opal::i64>, Opal::ErrorCode> MakeShared(Opal::i64 value);

OPAL_TEST_HELPER_API void ViolateContract();

#if defined(OPAL_PROFILER_TRACY)
OPAL_TEST_HELPER_API const void* GetTracyClient();
OPAL_TEST_HELPER_API Opal::u64 GetCurrentProfileId();
OPAL_TEST_HELPER_API Opal::u64 GetCurrentProfileIdInsideRun(Opal::u64 id);
OPAL_TEST_HELPER_API const void* FindPoolPlotNames(const Opal::char8* name, Opal::u64 size);
OPAL_TEST_HELPER_API Opal::i32 RecordEveryMarker(Opal::u64 id);
#endif
}  // namespace OpalTestHelper
