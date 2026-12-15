#include "test-helpers.h"

#include "opal/assert.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/try.h"

using namespace Opal;

namespace
{

i32 g_evaluation_count = 0;

ErrorCode Step(ErrorCode result)
{
    ++g_evaluation_count;
    return result;
}

Expected<i32, ErrorCode> Number(i32 value, ErrorCode error = ErrorCode::Success)
{
    ++g_evaluation_count;
    if (error != ErrorCode::Success)
    {
        return error;
    }
    return value;
}

Expected<i32&, ErrorCode> Element(i32* values, u64 size, u64 index)
{
    if (index >= size)
    {
        return ErrorCode::OutOfBounds;
    }
    return values[index];
}

Expected<StringUtf8, ErrorCode> Text(const char8* text, ErrorCode error = ErrorCode::Success)
{
    if (error != ErrorCode::Success)
    {
        return error;
    }
    return StringUtf8::Create(text).GetValue();
}

Expected<i32, bool> Flag(bool is_set)
{
    if (!is_set)
    {
        return Unexpected(false);
    }
    return Expected<i32, bool>(4);
}

ErrorCode RunSteps(ErrorCode first, ErrorCode second, i32& out_reached)
{
    out_reached = 0;
    OPAL_TRY(Step(first));
    out_reached = 1;
    OPAL_TRY(Step(second));
    out_reached = 2;
    return ErrorCode::Success;
}

Expected<i32, ErrorCode> RunStepThenGiveSeven(ErrorCode step)
{
    OPAL_TRY(Step(step));
    return 7;
}

ErrorCode CheckNumber(ErrorCode error)
{
    OPAL_TRY(Number(5, error));
    return ErrorCode::Success;
}

ErrorCode CheckNamed(const Expected<i32, ErrorCode>& named)
{
    OPAL_TRY(named);
    return ErrorCode::Success;
}

ErrorCode TwoOnOneLine(ErrorCode first, ErrorCode second)
{
    // clang-format off
    OPAL_TRY(Step(first)); OPAL_TRY(Step(second));
    // clang-format on
    return ErrorCode::Success;
}

Expected<i32, ErrorCode> Sum(ErrorCode first_error, ErrorCode second_error)
{
    OPAL_TRY_LET(const i32 first, Number(2, first_error));
    OPAL_TRY_LET(i32 second, Number(3, second_error));
    return first + second;
}

ErrorCode AssignNumber(i32& out_number, ErrorCode error)
{
    OPAL_TRY_LET(out_number, Number(9, error));
    return ErrorCode::Success;
}

ErrorCode Increment(i32* values, u64 size, u64 index)
{
    OPAL_TRY_LET(i32& element, Element(values, size, index));
    ++element;
    return ErrorCode::Success;
}

Expected<u64, ErrorCode> GetTextSize(const char8* text, ErrorCode error)
{
    OPAL_TRY_LET(const StringUtf8 owned, Text(text, error));
    return owned.GetSize();
}

Expected<StringUtf8, ErrorCode> PassTextOn(const char8* text, ErrorCode error)
{
    OPAL_TRY_LET(auto owned, Text(text, error));
    return owned;
}

Expected<u64, ErrorCode> GetSizeOfNamed(const char8* text)
{
    Expected<StringUtf8, ErrorCode> named = Text(text);
    OPAL_TRY_LET(const StringUtf8 owned, Move(named));
    return owned.GetSize();
}

Expected<i32, bool> AddOneToFlag(bool is_set)
{
    OPAL_TRY_LET(const i32 value, Flag(is_set));
    return Expected<i32, bool>(value + 1);
}

bool IsFlagSet(bool is_set)
{
    OPAL_TRY(Flag(is_set));
    return true;
}

}  // namespace

TEST_CASE("OPAL_TRY", "[Try]")
{
    g_evaluation_count = 0;
    i32 reached = -1;

    SECTION("Goes on when every step succeeds")
    {
        REQUIRE(RunSteps(ErrorCode::Success, ErrorCode::Success, reached) == ErrorCode::Success);
        REQUIRE(reached == 2);
        REQUIRE(g_evaluation_count == 2);
    }
    SECTION("Returns the error of the first step that fails")
    {
        REQUIRE(RunSteps(ErrorCode::OutOfMemory, ErrorCode::OutOfBounds, reached) == ErrorCode::OutOfMemory);
        REQUIRE(reached == 0);
        REQUIRE(g_evaluation_count == 1);
    }
    SECTION("Returns the error of a later step")
    {
        REQUIRE(RunSteps(ErrorCode::Success, ErrorCode::OutOfBounds, reached) == ErrorCode::OutOfBounds);
        REQUIRE(reached == 1);
        REQUIRE(g_evaluation_count == 2);
    }
    SECTION("In a function that returns an Expected")
    {
        Expected<i32, ErrorCode> value = RunStepThenGiveSeven(ErrorCode::Success);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 7);

        Expected<i32, ErrorCode> error = RunStepThenGiveSeven(ErrorCode::InvalidArgument);
        REQUIRE_FALSE(error.HasValue());
        REQUIRE(error.GetError() == ErrorCode::InvalidArgument);
    }
    SECTION("On an expression that gives an Expected")
    {
        REQUIRE(CheckNumber(ErrorCode::Success) == ErrorCode::Success);
        REQUIRE(CheckNumber(ErrorCode::OutOfMemory) == ErrorCode::OutOfMemory);
        REQUIRE(g_evaluation_count == 2);
    }
    SECTION("On an Expected that has a name")
    {
        const Expected<i32, ErrorCode> value(5);
        const Expected<i32, ErrorCode> error(ErrorCode::NotFound);
        REQUIRE(CheckNamed(value) == ErrorCode::Success);
        REQUIRE(CheckNamed(error) == ErrorCode::NotFound);
        REQUIRE(error.GetError() == ErrorCode::NotFound);
    }
    SECTION("Twice on one line")
    {
        REQUIRE(TwoOnOneLine(ErrorCode::Success, ErrorCode::Success) == ErrorCode::Success);
        REQUIRE(TwoOnOneLine(ErrorCode::Success, ErrorCode::TimedOut) == ErrorCode::TimedOut);
    }
    SECTION("Inside a lambda it returns from the lambda")
    {
        const auto run = [](ErrorCode step) -> ErrorCode
        {
            OPAL_TRY(Step(step));
            return ErrorCode::Success;
        };
        REQUIRE(run(ErrorCode::NotImplemented) == ErrorCode::NotImplemented);
        REQUIRE(run(ErrorCode::Success) == ErrorCode::Success);
    }
    SECTION("With an error type of the caller's own")
    {
        REQUIRE(IsFlagSet(true));
        REQUIRE_FALSE(IsFlagSet(false));
    }
}

TEST_CASE("OPAL_TRY_LET", "[Try]")
{
    g_evaluation_count = 0;

    SECTION("Declares what it is given")
    {
        Expected<i32, ErrorCode> sum = Sum(ErrorCode::Success, ErrorCode::Success);
        REQUIRE(sum.HasValue());
        REQUIRE(sum.GetValue() == 5);
        REQUIRE(g_evaluation_count == 2);
    }
    SECTION("Returns the error of the first expression that fails")
    {
        Expected<i32, ErrorCode> sum = Sum(ErrorCode::OutOfMemory, ErrorCode::OutOfBounds);
        REQUIRE_FALSE(sum.HasValue());
        REQUIRE(sum.GetError() == ErrorCode::OutOfMemory);
        REQUIRE(g_evaluation_count == 1);
    }
    SECTION("Returns the error of a later expression")
    {
        Expected<i32, ErrorCode> sum = Sum(ErrorCode::Success, ErrorCode::OutOfBounds);
        REQUIRE_FALSE(sum.HasValue());
        REQUIRE(sum.GetError() == ErrorCode::OutOfBounds);
    }
    SECTION("Assigns to something that exists")
    {
        i32 number = 0;
        REQUIRE(AssignNumber(number, ErrorCode::Success) == ErrorCode::Success);
        REQUIRE(number == 9);
        number = 1;
        REQUIRE(AssignNumber(number, ErrorCode::OutOfMemory) == ErrorCode::OutOfMemory);
        REQUIRE(number == 1);
    }
    SECTION("Binds a reference")
    {
        i32 values[3] = {10, 20, 30};
        REQUIRE(Increment(values, 3, 1) == ErrorCode::Success);
        REQUIRE(values[1] == 21);
        REQUIRE(Increment(values, 3, 3) == ErrorCode::OutOfBounds);
        REQUIRE(values[0] == 10);
        REQUIRE(values[2] == 30);
    }
    SECTION("Moves a value that cannot be copied")
    {
        Expected<u64, ErrorCode> size = GetTextSize("a text too long to be stored inline in a string", ErrorCode::Success);
        REQUIRE(size.HasValue());
        REQUIRE(size.GetValue() == 47);
        REQUIRE(GetTextSize("text", ErrorCode::PathNotFound).GetErrorOr(ErrorCode::Success) == ErrorCode::PathNotFound);
    }
    SECTION("Declares with auto")
    {
        Expected<StringUtf8, ErrorCode> text = PassTextOn("a text too long to be stored inline in a string", ErrorCode::Success);
        REQUIRE(text.HasValue());
        REQUIRE(text.GetValue() == "a text too long to be stored inline in a string");
        REQUIRE(PassTextOn("text", ErrorCode::NotEmpty).GetErrorOr(ErrorCode::Success) == ErrorCode::NotEmpty);
    }
    SECTION("Takes the value of an Expected that has a name once it is moved")
    {
        Expected<u64, ErrorCode> size = GetSizeOfNamed("a text too long to be stored inline in a string");
        REQUIRE(size.HasValue());
        REQUIRE(size.GetValue() == 47);
    }
    SECTION("With an error type of the caller's own")
    {
        Expected<i32, bool> value = AddOneToFlag(true);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 5);
        Expected<i32, bool> error = AddOneToFlag(false);
        REQUIRE_FALSE(error.HasValue());
        REQUIRE_FALSE(error.GetError());
    }
}

namespace
{

enum class EngineError : u8
{
    None,
    NoMemory,
    FromOpal,
    ShaderFailed,
};

struct DetailedError
{
    DetailedError(ErrorCode opal_code) : code(opal_code) {}

    ErrorCode code;
    i32 line = 0;
};

struct ReportedError
{
    ReportedError(EngineError engine_error) : engine(engine_error) {}

    EngineError engine;
};

struct GuardedError
{
    explicit GuardedError(ErrorCode opal_code) : code(opal_code) {}

    ErrorCode code;
};

struct PlainError
{
    ErrorCode code;
    i32 line;
};

}  // namespace

template <>
struct Opal::ErrorConversion<ErrorCode, EngineError>
{
    static EngineError Convert(ErrorCode error) { return error == ErrorCode::OutOfMemory ? EngineError::NoMemory : EngineError::FromOpal; }
};

namespace
{

Expected<i32, EngineError> EngineNumber(ErrorCode step, i32& reached)
{
    reached = 0;
    OPAL_TRY(Step(step));
    reached = 1;
    OPAL_TRY_LET(const i32 number, Number(41, step));
    return number + 1;
}

EngineError EngineStep(ErrorCode step)
{
    OPAL_TRY(Number(1, step));
    OPAL_TRY(Step(step));
    return EngineError::None;
}

Expected<StringUtf8, DetailedError> DetailedText(ErrorCode error)
{
    OPAL_TRY(Step(error));
    OPAL_TRY_LET(StringUtf8 text, Text("opal", error));
    return text;
}

Expected<i32, ReportedError> ReportedNumber(ErrorCode step)
{
    i32 reached = 0;
    OPAL_TRY_LET(const i32 number, EngineNumber(step, reached));
    return number;
}

static_assert(std::is_convertible_v<Impl::TryFailure<ErrorCode>, ErrorCode>);
static_assert(std::is_convertible_v<Impl::TryFailure<ErrorCode>, Expected<i32, ErrorCode>>);
static_assert(std::is_convertible_v<Impl::TryFailure<ErrorCode>, EngineError>);
static_assert(std::is_convertible_v<Impl::TryFailure<ErrorCode>, Expected<StringUtf8, EngineError>>);
static_assert(std::is_convertible_v<Impl::TryFailure<ErrorCode>, DetailedError>);
static_assert(std::is_convertible_v<Impl::TryFailure<EngineError>, Expected<i32, ReportedError>>);

static_assert(!std::is_convertible_v<Impl::TryFailure<EngineError>, ErrorCode>);
static_assert(!std::is_convertible_v<Impl::TryFailure<EngineError>, Expected<i32, ErrorCode>>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, GuardedError>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, Expected<i32, GuardedError>>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, PlainError>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, Expected<i32, PlainError>>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, bool>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, i32>);
static_assert(!std::is_convertible_v<Impl::TryFailure<ErrorCode>, Expected<ErrorCode, bool>>);

}  // namespace

TEST_CASE("OPAL_TRY converts to the error type of the function", "[Try]")
{
    g_evaluation_count = 0;

    SECTION("Through a specialization of ErrorConversion, into an Expected")
    {
        i32 reached = -1;
        Expected<i32, EngineError> value = EngineNumber(ErrorCode::Success, reached);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 42);
        REQUIRE(reached == 1);

        Expected<i32, EngineError> no_memory = EngineNumber(ErrorCode::OutOfMemory, reached);
        REQUIRE_FALSE(no_memory.HasValue());
        REQUIRE(no_memory.GetError() == EngineError::NoMemory);
        REQUIRE(reached == 0);

        Expected<i32, EngineError> other = EngineNumber(ErrorCode::OutOfBounds, reached);
        REQUIRE_FALSE(other.HasValue());
        REQUIRE(other.GetError() == EngineError::FromOpal);
    }
    SECTION("Through a specialization of ErrorConversion, into the error itself")
    {
        REQUIRE(EngineStep(ErrorCode::Success) == EngineError::None);
        REQUIRE(EngineStep(ErrorCode::OutOfMemory) == EngineError::NoMemory);
        REQUIRE(EngineStep(ErrorCode::TimedOut) == EngineError::FromOpal);
    }
    SECTION("Through a converting constructor")
    {
        Expected<StringUtf8, DetailedError> text = DetailedText(ErrorCode::Success);
        REQUIRE(text.HasValue());
        REQUIRE(text.GetValue() == "opal");

        Expected<StringUtf8, DetailedError> error = DetailedText(ErrorCode::PathNotFound);
        REQUIRE_FALSE(error.HasValue());
        REQUIRE(error.GetError().code == ErrorCode::PathNotFound);
        REQUIRE(error.GetError().line == 0);
    }
    SECTION("One conversion after another")
    {
        Expected<i32, ReportedError> value = ReportedNumber(ErrorCode::Success);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 42);

        Expected<i32, ReportedError> error = ReportedNumber(ErrorCode::OutOfMemory);
        REQUIRE_FALSE(error.HasValue());
        REQUIRE(error.GetError().engine == EngineError::NoMemory);
    }
    SECTION("The expression is still evaluated once")
    {
        i32 reached = -1;
        g_evaluation_count = 0;
        REQUIRE_FALSE(EngineNumber(ErrorCode::OutOfBounds, reached).HasValue());
        REQUIRE(g_evaluation_count == 1);
    }
}

namespace
{

template <typename First, typename Second>
ErrorCode StepOf(ErrorCode result)
{
    return result;
}

template <typename First, typename Second>
Expected<i32, ErrorCode> NumberOf(i32 value, ErrorCode error)
{
    if (error != ErrorCode::Success)
    {
        return error;
    }
    return value;
}

ErrorCode StepWithTemplateArguments(ErrorCode error)
{
    OPAL_TRY(StepOf<i32, f32>(error));
    return ErrorCode::Success;
}

Expected<i32, ErrorCode> NumberWithTemplateArguments(ErrorCode error)
{
    OPAL_TRY_LET(const i32 number, NumberOf<i32, f32>(4, error));
    return number;
}

}  // namespace

TEST_CASE("OPAL_TRY and OPAL_TRY_LET take an expression with a comma outside parentheses", "[Try]")
{
    REQUIRE(StepWithTemplateArguments(ErrorCode::Success) == ErrorCode::Success);
    REQUIRE(StepWithTemplateArguments(ErrorCode::OutOfMemory) == ErrorCode::OutOfMemory);

    Expected<i32, ErrorCode> number = NumberWithTemplateArguments(ErrorCode::Success);
    REQUIRE(number.HasValue());
    REQUIRE(number.GetValue() == 4);

    Expected<i32, ErrorCode> failed = NumberWithTemplateArguments(ErrorCode::OutOfBounds);
    REQUIRE_FALSE(failed.HasValue());
    REQUIRE(failed.GetError() == ErrorCode::OutOfBounds);
}

namespace
{

struct SuccessViolation
{
};

void ThrowSuccessViolation(const char*)
{
    throw SuccessViolation{};
}

StringUtf8 g_kept_report;

void KeepReportLine(const char* line)
{
    (void)g_kept_report.Append(StringViewUtf8(line));
    (void)g_kept_report.Append(StringViewUtf8("\n"));
}

struct ScopedKeptReport
{
    ScopedKeptReport()
    {
        g_kept_report.Clear();
        SetContractViolationHandler(&ThrowSuccessViolation);
        SetContractReportWriter(&KeepReportLine);
    }
    ~ScopedKeptReport()
    {
        SetContractReportWriter(nullptr);
        SetContractViolationHandler(nullptr);
    }
};

bool KeptReportHas(StringViewUtf8 text)
{
    return g_kept_report.Contains(text);
}

struct OwnError
{
    i32 code = 0;
};

Expected<i32, OwnError> NumberWithOwnError(bool fail)
{
    ++g_evaluation_count;
    if (fail)
    {
        return OwnError{7};
    }
    return 3;
}

void VerifyStep(ErrorCode error)
{
    OPAL_VERIFY_SUCCESS(Step(error));
}

void VerifyNumber(ErrorCode error)
{
    OPAL_VERIFY_SUCCESS(Number(5, error));
}

void VerifyNumberWithOwnError(bool fail)
{
    OPAL_VERIFY_SUCCESS(NumberWithOwnError(fail));
}

void VerifyStepWithTemplateArguments(ErrorCode error)
{
    OPAL_VERIFY_SUCCESS(StepOf<i32, f32>(error));
}

}  // namespace

TEST_CASE("OPAL_VERIFY_SUCCESS", "[Try]")
{
    const ScopedKeptReport report;
    g_evaluation_count = 0;

    SECTION("Goes on when the expression succeeded, having evaluated it once")
    {
        VerifyStep(ErrorCode::Success);
        REQUIRE(g_evaluation_count == 1);
        VerifyNumber(ErrorCode::Success);
        REQUIRE(g_evaluation_count == 2);
        VerifyNumberWithOwnError(false);
        REQUIRE(g_evaluation_count == 3);
        VerifyStepWithTemplateArguments(ErrorCode::Success);
        REQUIRE(g_kept_report.IsEmpty());
    }
    SECTION("Ends the program on a failed ErrorCode, naming the expression and where it stands")
    {
        REQUIRE_THROWS_AS(VerifyStep(ErrorCode::OutOfMemory), SuccessViolation);
        REQUIRE(g_evaluation_count == 1);
        REQUIRE(KeptReportHas("A call that cannot fail here failed"));
        REQUIRE(KeptReportHas("condition: Step(error)"));
        REQUIRE(KeptReportHas("try-test.cpp:"));
    }
    SECTION("Ends the program on a failed Expected")
    {
        REQUIRE_THROWS_AS(VerifyNumber(ErrorCode::OutOfBounds), SuccessViolation);
        REQUIRE(g_evaluation_count == 1);
        REQUIRE(KeptReportHas("condition: Number(5, error)"));
    }
    SECTION("Ends the program on a failed Expected with an error type of its own")
    {
        REQUIRE_THROWS_AS(VerifyNumberWithOwnError(true), SuccessViolation);
        REQUIRE(KeptReportHas("condition: NumberWithOwnError(fail)"));
    }
    SECTION("Takes an expression with a comma outside parentheses")
    {
        REQUIRE_THROWS_AS(VerifyStepWithTemplateArguments(ErrorCode::OutOfMemory), SuccessViolation);
        REQUIRE(KeptReportHas("condition: StepOf<i32, f32>(error)"));
    }
}
