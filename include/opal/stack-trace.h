#pragma once

#include "opal/export.h"
#include "opal/types.h"

namespace Opal
{

/**
 * Record the return addresses of the calls that led to this one, the innermost first.
 * @param out_frames Receives the addresses.
 * @param max_frame_count How many addresses out_frames has room for.
 * @param skip_frame_count How many of the innermost calls to leave out. The call to this function is always left out.
 * @return How many addresses were written. Zero on the web, where the stack cannot be walked.
 */
OPAL_API u32 CaptureStackTrace(void** out_frames, u32 max_frame_count, u32 skip_frame_count = 0);

/**
 * Describe an address CaptureStackTrace recorded: the function it is in, with the source file and line where the platform knows
 * them, and otherwise the module and the offset into it. Takes no memory from an allocator.
 *
 * How much is known depends on the build. Windows needs the program database beside the executable. Linux and macOS know the
 * functions a module exports, which for an executable means linking it with -rdynamic; the module and offset they give without
 * it are what addr2line and atos take.
 * @param frame Address to describe.
 * @param out_text Receives the description, null-terminated and cut short if it does not fit.
 * @param text_size How many code units out_text has room for, the terminator included.
 * @return How many code units were written, the terminator not counted.
 */
OPAL_API u64 DescribeStackFrame(const void* frame, char8* out_text, u64 text_size);

}  // namespace Opal
