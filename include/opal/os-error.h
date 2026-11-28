#pragma once

#include "opal/container/expected.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/types.h"

namespace Opal
{

/**
 * @brief The operating system's own error number behind the last ErrorCode::OSFailure returned on the calling thread.
 * @return A GetLastError() value on Windows and an errno value elsewhere, or zero when the OS gave no number for that failure or
 *         no call on this thread has returned ErrorCode::OSFailure. A call that succeeds or returns another code leaves it as it was.
 */
[[nodiscard]] i32 GetLastOSError();

/**
 * @brief Describe an error number from GetLastOSError in the operating system's own words.
 * @param code Error number to describe.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return The description on one line, without a closing period, or ErrorCode::OutOfMemory. A number the OS has no description
 *         for, zero included, is described as such rather than failing.
 */
[[nodiscard]] Expected<StringUtf8, ErrorCode> DescribeOSError(i32 code, AllocatorBase* allocator = nullptr);

}  // namespace Opal
