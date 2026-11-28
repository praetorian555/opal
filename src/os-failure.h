#pragma once

#include "opal/error-codes.h"
#include "opal/types.h"

// Records why an OS call failed, for GetLastOSError. Private to the library sources that report ErrorCode::OSFailure: each one returns
// what these return, so no OSFailure leaves the library without its reason recorded.

namespace Opal::Impl
{

/**
 * Records an error number as the calling thread's last OS error.
 * @param code GetLastError() value on Windows, errno value elsewhere, or zero for a failure the OS gave no number for.
 * @return ErrorCode::OSFailure.
 */
ErrorCode RecordOSFailure(i32 code);

/**
 * Records the error the OS holds for the calling thread right now: GetLastError() on Windows, errno elsewhere. Call it before anything
 * else can overwrite that.
 * @return ErrorCode::OSFailure.
 */
ErrorCode RecordOSFailure();

}  // namespace Opal::Impl
