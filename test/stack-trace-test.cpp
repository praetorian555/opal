#include <stdint.h>
#include <string.h>

#include "test-helpers.h"

#include "opal/stack-trace.h"

using namespace Opal;

TEST_CASE("CaptureStackTrace", "[StackTrace]")
{
    constexpr u32 k_frame_count = 64;
    void* frames[k_frame_count] = {};

    SECTION("Nowhere to write to")
    {
        REQUIRE(CaptureStackTrace(nullptr, k_frame_count) == 0);
        REQUIRE(CaptureStackTrace(frames, 0) == 0);
        REQUIRE(frames[0] == nullptr);
    }
#if defined(OPAL_PLATFORM_WEB)
    SECTION("The web has no stack to walk")
    {
        REQUIRE(CaptureStackTrace(frames, k_frame_count) == 0);
    }
#else
    SECTION("Records the calls that led here")
    {
        const u32 count = CaptureStackTrace(frames, k_frame_count);
        REQUIRE(count > 0);
        REQUIRE(count <= k_frame_count);
        for (u32 i = 0; i < count; ++i)
        {
            REQUIRE(frames[i] != nullptr);
        }
    }
    SECTION("Stops at the room it was given")
    {
        REQUIRE(CaptureStackTrace(frames, 1) == 1);
        REQUIRE(frames[0] != nullptr);
        REQUIRE(frames[1] == nullptr);
    }
    SECTION("Leaves out the innermost calls it is asked to")
    {
        void* skipped[k_frame_count] = {};
        const u32 count = CaptureStackTrace(frames, k_frame_count);
        const u32 skipped_count = CaptureStackTrace(skipped, k_frame_count, 1);
        REQUIRE(count > 1);
        REQUIRE(count < k_frame_count);
        REQUIRE(skipped_count == count - 1);
        REQUIRE(skipped[0] == frames[1]);
    }
    SECTION("Leaving out more calls than there are gives none")
    {
        REQUIRE(CaptureStackTrace(frames, k_frame_count, 100000) == 0);
    }
#endif
}

TEST_CASE("DescribeStackFrame", "[StackTrace]")
{
    constexpr u64 k_text_size = 1024;
    char8 text[k_text_size] = {};
    void* frames[8] = {};
    const u32 count = CaptureStackTrace(frames, 8);
    // On the web nothing is captured, and any address is described by its value.
    const void* frame = count > 0 ? frames[0] : static_cast<const void*>(&count);

    SECTION("No room for the text")
    {
        text[0] = 'x';
        REQUIRE(DescribeStackFrame(frame, nullptr, k_text_size) == 0);
        REQUIRE(DescribeStackFrame(frame, text, 0) == 0);
        REQUIRE(text[0] == 'x');
    }
    SECTION("Describes an address")
    {
        const u64 size = DescribeStackFrame(frame, text, k_text_size);
        REQUIRE(size > 0);
        REQUIRE(size < k_text_size);
        REQUIRE(strlen(text) == size);
    }
    SECTION("Describes every captured address")
    {
        for (u32 i = 0; i < count; ++i)
        {
            const u64 size = DescribeStackFrame(frames[i], text, k_text_size);
            REQUIRE(size > 0);
            REQUIRE(strlen(text) == size);
        }
    }
    SECTION("Cuts the text short when it does not fit")
    {
        char8 small_text[8];
        memset(small_text, 'x', sizeof(small_text));
        const u64 size = DescribeStackFrame(frame, small_text, 4);
        REQUIRE(size <= 3);
        REQUIRE(small_text[size] == 0);
        REQUIRE(small_text[4] == 'x');
    }
    SECTION("Room for the terminator alone")
    {
        text[0] = 'x';
        REQUIRE(DescribeStackFrame(frame, text, 1) == 0);
        REQUIRE(text[0] == 0);
    }
    SECTION("An address in no module is described by its value")
    {
        const u64 size = DescribeStackFrame(reinterpret_cast<const void*>(static_cast<uintptr_t>(16)), text, k_text_size);
        REQUIRE(size > 0);
        REQUIRE(strcmp(text, "0x10") == 0);
    }
}
