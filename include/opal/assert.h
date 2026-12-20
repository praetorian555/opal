#pragma once

#include <assert.h>

#include "opal/defines.h"
#include "opal/export.h"
#include "opal/types.h"

namespace Opal
{

/** Called when a contract check fails, after the report is written. It is not expected to return; the default one aborts. */
using ContractViolationHandler = void (*)(const char* message);

/**
 * Install the handler run when a contract check fails. Pass nullptr to restore the default.
 * @note Not thread-safe. Set it before the threads that could trip a check are started.
 */
OPAL_API void SetContractViolationHandler(ContractViolationHandler handler);

/** @return The handler currently installed. Never nullptr. */
OPAL_API ContractViolationHandler GetContractViolationHandler();

/**
 * Called with each line of the report a failed contract check writes, before the handler runs: what was violated, the condition
 * and where it is checked, and the call stack that led there. A line has no newline at its end.
 */
using ContractReportWriter = void (*)(const char* line);

/**
 * Install what the report of a failed contract check is written with. Pass nullptr to restore the default, which is the logger
 * once one is in use and stderr before that.
 * @note Not thread-safe. Set it before the threads that could trip a check are started.
 */
OPAL_API void SetContractReportWriter(ContractReportWriter writer);

/** @return The writer the next report goes to. Never nullptr. */
OPAL_API ContractReportWriter GetContractReportWriter();

/**
 * Writes the report of a failed contract check, runs the installed handler, then aborts if it returned anyway.
 * @param message What was violated.
 * @param condition Text of the condition that did not hold. May be nullptr.
 * @param file Source file the check is in. May be nullptr.
 * @param line Line the check is on.
 */
[[noreturn]] OPAL_API void HandleContractViolation(const char* message, const char* condition, const char* file, i32 line);

/** As above, for a violation with no condition written in the source to point at. */
[[noreturn]] OPAL_API void HandleContractViolation(const char* message);

namespace Impl
{
/** Set where reports go while no writer is installed. The logger takes this over from stderr when it is first used. */
OPAL_API void SetDefaultContractReportWriter(ContractReportWriter writer);

/**
 * What a failed OPAL_VERIFY calls when its description takes no arguments. The form for a format string with arguments is in
 * opal/container/string-format.h.
 */
[[noreturn]] inline void FailContract(const char* condition, const char* file, i32 line, const char* description)
{
    HandleContractViolation(description, condition, file, line);
}
}  // namespace Impl

}  // namespace Opal

// A condition that is known when compiling, as one on a template argument is, would otherwise be reported by MSVC as constant.
#if defined(OPAL_COMPILER_MSVC)
#define OPAL_ALLOW_CONSTANT_CONDITION __pragma(warning(suppress : 4127))
#else
#define OPAL_ALLOW_CONSTANT_CONDITION
#endif

// Checks a contract in every build. When the condition does not hold, the program writes what was violated and the call stack
// that led there, runs the contract violation handler and ends. For what a caller must never get wrong, where losing the check in
// a release build would turn the mistake into memory read or written out of bounds.
// The description is a text, or, where opal/container/string-format.h is included, a format string literal followed by its
// arguments, which are evaluated only when the check fails: OPAL_VERIFY(index < size, "Index {} of {}", index, size).
#define OPAL_VERIFY(condition, ...)                                                      \
    do                                                                                   \
    {                                                                                    \
        OPAL_ALLOW_CONSTANT_CONDITION                                                    \
        if (!(condition)) [[unlikely]]                                                   \
        {                                                                                \
            ::Opal::Impl::FailContract(#condition, __FILE__, __LINE__, __VA_ARGS__);     \
        }                                                                                \
    } while (false)

// OPAL_VERIFY in a debug build and nothing in a release one, where the condition is not evaluated either. For a check too costly
// to keep on a hot path, or one whose failure a release build can live with.
#if defined(OPAL_DEBUG)
#define OPAL_ASSERT(condition, ...) OPAL_VERIFY(condition, __VA_ARGS__)
#else
#define OPAL_ASSERT(condition, ...)
#endif
