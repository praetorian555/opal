#pragma once

#include "opal/container/expected.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/types.h"

namespace Opal
{

/**
 * @brief The operating system's own error number behind the last ErrorCode::OSFailure returned on the calling thread.
 * @return A GetLastError() value on Windows and an errno value elsewhere, or zero when the OS gave no number for that failure or
 *         no call on this thread has returned ErrorCode::OSFailure. A call that succeeds or returns another code leaves it as it was.
 */
[[nodiscard]] OPAL_API i32 GetLastOSError();

/**
 * @brief Describe an error number from GetLastOSError in the operating system's own words.
 * @param code Error number to describe.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return The description on one line, without a closing period, or ErrorCode::OutOfMemory. A number the OS has no description
 *         for, zero included, is described as such rather than failing.
 */
[[nodiscard]] OPAL_API Expected<StringUtf8, ErrorCode> DescribeOSError(i32 code, AllocatorBase* allocator = nullptr);

/**
 * @brief Record an error number as the calling thread's last OS error, for GetLastOSError to report. Every ErrorCode::OSFailure the
 * library returns goes through this, and code built on Opal that reports OSFailure from its own OS calls should too.
 * @param code GetLastError() or WSAGetLastError() value on Windows, errno value elsewhere, or zero for a failure the OS gave no
 *        number for.
 * @return ErrorCode::OSFailure, so that a failure can be recorded and returned in one: `return RecordOSFailure(error);`.
 */
OPAL_API ErrorCode RecordOSFailure(i32 code);

/**
 * @brief Record the error the OS holds for the calling thread right now: GetLastError() on Windows, errno elsewhere. Call it right
 * after the failed call, before anything else - a cleanup such as closing a handle - can overwrite that.
 * @return ErrorCode::OSFailure.
 */
OPAL_API ErrorCode RecordOSFailure();

}  // namespace Opal
