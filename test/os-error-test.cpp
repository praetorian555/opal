#include "test-helpers.h"

#include <errno.h>

#include "opal/allocator.h"
#include "opal/os-error.h"
#include "opal/paths.h"
#include "opal/threading/thread.h"

using namespace Opal;

namespace
{

constexpr const char* k_missing_directory = "opal-os-error-test-directory-that-does-not-exist";

bool IsNotFound(i32 code)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    // ERROR_FILE_NOT_FOUND and ERROR_PATH_NOT_FOUND.
    return code == 2 || code == 3;
#else
    return code == ENOENT;
#endif
}

bool EndsCleanly(const StringUtf8& text)
{
    if (text.IsEmpty())
    {
        return false;
    }
    const char8 last = text.Back().GetValue();
    return last != '.' && last != ' ' && last != '\n' && last != '\r';
}

}  // namespace

TEST_CASE("A call that fails with OSFailure records the OS error", "[OSError]")
{
    REQUIRE(Paths::SetCurrentWorkingDirectory(k_missing_directory) == ErrorCode::OSFailure);
    const i32 code = GetLastOSError();
    REQUIRE(IsNotFound(code));

    SECTION("A call that succeeds leaves it as it was")
    {
        REQUIRE(Paths::GetCurrentWorkingDirectory().HasValue());
        REQUIRE(GetLastOSError() == code);
    }
    SECTION("It is described in the OS's words")
    {
        Expected<StringUtf8, ErrorCode> description = DescribeOSError(code);
        REQUIRE(description.HasValue());
        REQUIRE(EndsCleanly(description.GetValue()));
    }
}

TEST_CASE("Each thread has its own last OS error", "[OSError]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    REQUIRE(Paths::SetCurrentWorkingDirectory(k_missing_directory) == ErrorCode::OSFailure);
    const i32 main_code = GetLastOSError();

    i32 code_at_start = -1;
    i32 code_after_failure = -1;
    Expected<ThreadHandle, ErrorCode> thread = CreateThread(
        [&code_at_start, &code_after_failure]
        {
            code_at_start = GetLastOSError();
            if (Paths::SetCurrentWorkingDirectory("") == ErrorCode::OSFailure)
            {
                code_after_failure = GetLastOSError();
            }
        });
    REQUIRE(thread.HasValue());
    JoinThread(thread.GetValue());

    REQUIRE(code_at_start == 0);
    REQUIRE(code_after_failure > 0);
    REQUIRE(GetLastOSError() == main_code);
}

TEST_CASE("Describe an OS error", "[OSError]")
{
    SECTION("Zero says no number was given")
    {
        Expected<StringUtf8, ErrorCode> description = DescribeOSError(0);
        REQUIRE(description.HasValue());
        REQUIRE(description.GetValue() == "No error number was given");
    }
    SECTION("A number the OS does not know is still described")
    {
        Expected<StringUtf8, ErrorCode> description = DescribeOSError(0x7654321);
        REQUIRE(description.HasValue());
        REQUIRE(EndsCleanly(description.GetValue()));
    }
    SECTION("On the given allocator")
    {
        NullAllocator allocator;
        Expected<StringUtf8, ErrorCode> description = DescribeOSError(0, &allocator);
        REQUIRE(description.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("Code built on Opal records its own OS errors", "[OSError]")
{
    REQUIRE(RecordOSFailure(1234) == ErrorCode::OSFailure);
    REQUIRE(GetLastOSError() == 1234);

    errno = ENOENT;
#if defined(OPAL_PLATFORM_WINDOWS)
    REQUIRE(RecordOSFailure(0) == ErrorCode::OSFailure);
#else
    REQUIRE(RecordOSFailure() == ErrorCode::OSFailure);
    REQUIRE(GetLastOSError() == ENOENT);
#endif
}
