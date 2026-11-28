#pragma once

#include "opal/types.h"

// How whole-file reads and writes split their transfer. Private to the library sources and to the tests that exercise the split.

namespace Opal::Impl
{

/**
 * Set the most bytes a whole-file read or write hands the OS in one call. The default keeps each call below the 4 GiB a Win32
 * ReadFile or WriteFile can take; a test lowers it so that a small file takes many calls.
 * @param size New most bytes per call. Zero restores the default.
 * @return The value it replaced.
 */
u64 SetFileTransferPieceSize(u64 size);

}  // namespace Opal::Impl
