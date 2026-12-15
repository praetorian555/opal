#include "test-helpers.h"

#include "opal/assert.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/string-format.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"

using namespace Opal;

namespace
{
bool g_handler_called = false;

// Not const, so the comparison below is not a constant expression. MSVC reports one as C4127, which this build treats as an error.
u64 g_size = 4;

// Long-jumping out of a contract handler is not something the library promises. This one records and returns, which
// HandleContractViolation is documented to treat as a handler that did not do its job.
void RecordViolation(const char*)
{
    g_handler_called = true;
}

struct ScopedContractHandler
{
    explicit ScopedContractHandler(ContractViolationHandler handler) { SetContractViolationHandler(handler); }
    ~ScopedContractHandler() { SetContractViolationHandler(nullptr); }
};
}  // namespace

TEST_CASE("Contract violation handler", "[Assert]")
{
    SECTION("Defaults to a handler that is never null")
    {
        REQUIRE(GetContractViolationHandler() != nullptr);
    }
    SECTION("Can be installed and restored")
    {
        ContractViolationHandler original = GetContractViolationHandler();
        {
            const ScopedContractHandler scoped(&RecordViolation);
            REQUIRE(GetContractViolationHandler() == &RecordViolation);
        }
        REQUIRE(GetContractViolationHandler() == original);
    }
    SECTION("A passing OPAL_VERIFY leaves the handler alone in every build")
    {
        g_handler_called = false;
        const ScopedContractHandler scoped(&RecordViolation);
        OPAL_VERIFY(1 < g_size, "Index out of bounds");
        REQUIRE_FALSE(g_handler_called);
    }
}

namespace
{
struct ViolationThrown
{
};

void ThrowViolation(const char*)
{
    throw ViolationThrown{};
}

DynamicArray<StringUtf8> g_report_lines;
u64 g_report_line_count_when_handler_ran = 0;
i32 g_writer_call_count = 0;
bool g_was_condition_evaluated = false;

void RecordReportLine(const char* line)
{
    REQUIRE(g_report_lines.PushBack(StringUtf8::Create(line).GetValue()) == ErrorCode::Success);
}

void RecordLineCountThenThrow(const char*)
{
    g_report_line_count_when_handler_ran = g_report_lines.GetSize();
    throw ViolationThrown{};
}

void FailACheckWhileWriting(const char*)
{
    ++g_writer_call_count;
    OPAL_VERIFY(g_size > 100, "A check inside the report writer");
}

struct ScopedReportWriter
{
    explicit ScopedReportWriter(ContractReportWriter writer) { SetContractReportWriter(writer); }
    ~ScopedReportWriter() { SetContractReportWriter(nullptr); }
};

bool ReportHas(const char8* text)
{
    for (const StringUtf8& line : g_report_lines)
    {
        if (Contains(line, text))
        {
            return true;
        }
    }
    return false;
}

[[maybe_unused]] bool MarkConditionEvaluated()
{
    g_was_condition_evaluated = true;
    return false;
}

void FailVerify()
{
    OPAL_VERIFY(g_size < 2, "Size is too large");
}

void FailAssert()
{
    OPAL_ASSERT(MarkConditionEvaluated(), "Never holds");
}

void FailWithNoCondition()
{
    HandleContractViolation("Waited where nothing could wake it");
}

void FailWithNoMessage()
{
    HandleContractViolation(nullptr);
}
}  // namespace

TEST_CASE("Failed contract check", "[Assert]")
{
    const ScopedContractHandler handler(&ThrowViolation);
    const ScopedReportWriter writer(&RecordReportLine);
    g_report_lines.Clear();

    SECTION("OPAL_VERIFY runs the handler")
    {
        REQUIRE_THROWS_AS(FailVerify(), ViolationThrown);
    }
    SECTION("The report says what was violated, which condition and where")
    {
        REQUIRE_THROWS_AS(FailVerify(), ViolationThrown);
        REQUIRE(g_report_lines.GetSize() >= 4);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: Size is too large");
        REQUIRE(*g_report_lines[1] == "  condition: g_size < 2");
        REQUIRE(StartsWith(*g_report_lines[2], "  at "));
        REQUIRE(Contains(*g_report_lines[2], "assert-test.cpp:"));
        REQUIRE(ReportHas("call stack"));
    }
#if !defined(OPAL_PLATFORM_WEB)
    SECTION("The report lists the call stack, innermost call first")
    {
        REQUIRE_THROWS_AS(FailVerify(), ViolationThrown);
        REQUIRE(g_report_lines.GetSize() >= 6);
        REQUIRE(*g_report_lines[3] == "  call stack:");
        REQUIRE(StartsWith(*g_report_lines[4], "    #0 "));
        REQUIRE(StartsWith(*g_report_lines[5], "    #1 "));
        REQUIRE(g_report_lines[4]->GetSize() > 7);
    }
#endif
    SECTION("The report is written before the handler runs")
    {
        g_report_line_count_when_handler_ran = 0;
        const ScopedContractHandler recording_handler(&RecordLineCountThenThrow);
        REQUIRE_THROWS_AS(FailVerify(), ViolationThrown);
        REQUIRE(g_report_line_count_when_handler_ran == g_report_lines.GetSize());
        REQUIRE(g_report_line_count_when_handler_ran >= 4);
    }
    SECTION("A violation with no condition to point at")
    {
        REQUIRE_THROWS_AS(FailWithNoCondition(), ViolationThrown);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: Waited where nothing could wake it");
        REQUIRE_FALSE(ReportHas("condition:"));
        REQUIRE_FALSE(ReportHas("  at "));
        REQUIRE(ReportHas("call stack"));
    }
    SECTION("A violation with no message")
    {
        REQUIRE_THROWS_AS(FailWithNoMessage(), ViolationThrown);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: (no message)");
    }
    SECTION("OPAL_ASSERT checks in a debug build and does nothing in a release one")
    {
        g_was_condition_evaluated = false;
#if defined(OPAL_DEBUG)
        REQUIRE_THROWS_AS(FailAssert(), ViolationThrown);
        REQUIRE(g_was_condition_evaluated);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: Never holds");
        REQUIRE(*g_report_lines[1] == "  condition: MarkConditionEvaluated()");
#else
        REQUIRE_NOTHROW(FailAssert());
        REQUIRE_FALSE(g_was_condition_evaluated);
        REQUIRE(g_report_lines.IsEmpty());
#endif
    }
    SECTION("A check failing inside the report writer starts no second report")
    {
        g_writer_call_count = 0;
        {
            const ScopedReportWriter failing_writer(&FailACheckWhileWriting);
            REQUIRE_THROWS_AS(FailVerify(), ViolationThrown);
            REQUIRE(g_writer_call_count == 1);
        }
        const ScopedReportWriter recording_writer(&RecordReportLine);
        REQUIRE_THROWS_AS(FailVerify(), ViolationThrown);
        REQUIRE(g_report_lines.GetSize() >= 4);
    }
    SECTION("The writer is never null")
    {
        REQUIRE(GetContractReportWriter() == &RecordReportLine);
        SetContractReportWriter(nullptr);
        REQUIRE(GetContractReportWriter() != nullptr);
        REQUIRE(GetContractReportWriter() != &RecordReportLine);
    }
}

namespace
{
constexpr u64 k_long_description_size = 3000;
constexpr u64 k_description_limit = 1023;

i32 g_argument_evaluation_count = 0;

u64 CountedArgument(u64 value)
{
    ++g_argument_evaluation_count;
    return value;
}

void FailVerifyWithArguments()
{
    OPAL_VERIFY(g_size < 2, "Size is {} and the limit is {}", g_size, CountedArgument(2));
}

void PassVerifyWithArguments()
{
    OPAL_VERIFY(g_size > 2, "Size is {} and the limit is {}", g_size, CountedArgument(2));
}

void FailVerifyWithALongDescription()
{
    char8 text[k_long_description_size];
    for (u64 i = 0; i < k_long_description_size; ++i)
    {
        text[i] = static_cast<char8>('a' + (i % 26));
    }
    OPAL_VERIFY(g_size < 2, "{}", StringViewUtf8(text, k_long_description_size));
}

void FailVerifyWithABraceInPlainText()
{
    OPAL_VERIFY(g_size < 2, "A '}' was expected {here");
}

void FailAssertWithArguments()
{
    OPAL_ASSERT(g_size < 2, "Size is {}, counted {}", g_size, CountedArgument(1));
}
}  // namespace

TEST_CASE("A contract check with a format string and arguments", "[Assert]")
{
    const ScopedContractHandler handler(&ThrowViolation);
    const ScopedReportWriter writer(&RecordReportLine);
    g_report_lines.Clear();
    g_argument_evaluation_count = 0;

    SECTION("The report has the formatted description, the condition and the place")
    {
        REQUIRE_THROWS_AS(FailVerifyWithArguments(), ViolationThrown);
        REQUIRE(g_report_lines.GetSize() >= 3);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: Size is 4 and the limit is 2");
        REQUIRE(*g_report_lines[1] == "  condition: g_size < 2");
        REQUIRE(StartsWith(*g_report_lines[2], "  at "));
        REQUIRE(Contains(*g_report_lines[2], "assert-test.cpp:"));
    }
    SECTION("The arguments are evaluated only when the check fails")
    {
        PassVerifyWithArguments();
        REQUIRE(g_argument_evaluation_count == 0);
        REQUIRE(g_report_lines.IsEmpty());
        REQUIRE_THROWS_AS(FailVerifyWithArguments(), ViolationThrown);
        REQUIRE(g_argument_evaluation_count == 1);
    }
    SECTION("A description too long for its buffer is cut off")
    {
        REQUIRE_THROWS_AS(FailVerifyWithALongDescription(), ViolationThrown);
        REQUIRE(g_report_lines.GetSize() >= 1);
        const StringViewUtf8 start("Opal contract violation: ");
        REQUIRE(StartsWith(*g_report_lines[0], "Opal contract violation: abcdefghijklmnopqrstuvwxyzabc"));
        REQUIRE(g_report_lines[0]->GetSize() >= 1000);
        REQUIRE(g_report_lines[0]->GetSize() <= start.GetSize() + k_description_limit);
    }
    SECTION("A text with no arguments is not read as a format string")
    {
        REQUIRE_THROWS_AS(FailVerifyWithABraceInPlainText(), ViolationThrown);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: A '}' was expected {here");
    }
    SECTION("OPAL_ASSERT formats in a debug build and evaluates nothing in a release one")
    {
#if defined(OPAL_DEBUG)
        REQUIRE_THROWS_AS(FailAssertWithArguments(), ViolationThrown);
        REQUIRE(g_argument_evaluation_count == 1);
        REQUIRE(*g_report_lines[0] == "Opal contract violation: Size is 4, counted 1");
#else
        REQUIRE_NOTHROW(FailAssertWithArguments());
        REQUIRE(g_argument_evaluation_count == 0);
        REQUIRE(g_report_lines.IsEmpty());
#endif
    }
}
